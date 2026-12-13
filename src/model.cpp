#include "model.hpp"
#include "stellar_config.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <thread>

#include <curl/curl.h>

using json = nlohmann::json;

// ----------------------------------------------------------------------------
// libcurl write callback
// ----------------------------------------------------------------------------
static size_t WriteCallback(void* contents, size_t size, size_t nmemb, std::string* data) {
    data->append(static_cast<char*>(contents), size * nmemb);
    return size * nmemb;
}

// ----------------------------------------------------------------------------
// Construction / destruction
// ----------------------------------------------------------------------------
Model::Model()
    : m_mid_price(0.0),
      m_base_asset(StellarConfig::BASE_ASSET.label()),
      m_quote_asset(StellarConfig::COUNTER_ASSET.label()),
      m_pair_label(StellarConfig::pairLabel()),
      m_poll_running(false),
      m_running(true),
      m_order_book_callback(nullptr),
      m_trade_message_callback(nullptr)
{
    curl_global_init(CURL_GLOBAL_DEFAULT);

    std::cout << "Model initialized for " << m_pair_label
              << " on Stellar testnet (Horizon: " << StellarConfig::HORIZON_URL << ")" << std::endl;
}

Model::~Model() {
    // Safety net: a joinable std::thread at destruction would call std::terminate
    m_poll_running = false;
    if (m_poll_thread.joinable()) {
        m_poll_thread.join();
    }
}

// ----------------------------------------------------------------------------
// Lifecycle (names kept from the Binance version)
// ----------------------------------------------------------------------------
void Model::run() {
    // Nothing to start: no WebSocket event loop anymore.
    // Kept so ModelLgn::execute() compiles unchanged.
}

void Model::connectOrderBook() {
    if (m_poll_running) return;

    m_poll_running = true;
    m_poll_thread = std::thread([this]() { pollLoop(); });

    std::cout << "Polling Horizon order book for " << m_pair_label
              << " every " << StellarConfig::POLL_INTERVAL_MS << " ms..." << std::endl;
}

void Model::connectTradeStream() {
    // Trade stream is disabled at this stage (display of bid/ask only).
    std::cout << "Trade stream disabled (not needed at this stage)" << std::endl;
}

void Model::disconnect() {
    m_poll_running = false;
    if (m_poll_thread.joinable()) {
        m_poll_thread.join();
        std::cout << "Disconnected from Horizon order book polling" << std::endl;
    }
}

void Model::stop() {
    std::cout << "Model::stop() called" << std::endl;
    m_running = false;

    disconnect();

    m_bids.clear();
    m_asks.clear();

    std::cout << "Model stopped completely" << std::endl;
}

// ----------------------------------------------------------------------------
// Order book snapshot from Horizon: GET /order_book
//
// Response shape:
//   { "bids": [ {"price_r":{"n":..,"d":..}, "price":"0.1244500", "amount":"123.4567890"}, ... ],
//     "asks": [ ... ],
//     "base": {...}, "counter": {...} }
//
// Base = selling asset (XLM), so price = USDC per 1 XLM.
// Horizon already returns bids descending and asks ascending; the std::map
// ordering guarantees it anyway.
// ----------------------------------------------------------------------------
bool Model::fetchSnapshot() {
    const std::string url = StellarConfig::orderBookUrl();

    for (int attempt = 0; attempt < StellarConfig::SNAPSHOT_RETRIES; attempt++) {
        if (!m_poll_running) return false;  // shutting down

        if (attempt > 0) {
            std::cout << "Retry attempt " << attempt << " for order book snapshot..." << std::endl;
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }

        CURL* curl = curl_easy_init();
        if (!curl) {
            std::cout << "curl_easy_init failed" << std::endl;
            continue;
        }

        std::string response;
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "libcurl/1.0");
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, static_cast<long>(StellarConfig::HTTP_TIMEOUT_S));
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);  // required when curl is used from threads

        CURLcode res = curl_easy_perform(curl);
        long http_code = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
        curl_easy_cleanup(curl);

        if (res != CURLE_OK) {
            std::cout << "Failed to fetch order book (attempt " << attempt << "): "
                      << curl_easy_strerror(res) << std::endl;
            continue;
        }

        if (http_code != 200) {
            std::cout << "Horizon returned HTTP " << http_code << ": "
                      << response.substr(0, 300) << std::endl;
            continue;
        }

        try {
            json snapshot = json::parse(response);

            if (!snapshot.contains("bids") || !snapshot.contains("asks")) {
                std::cout << "Unexpected Horizon response: " << response.substr(0, 300) << std::endl;
                continue;
            }

            // Build into local maps first so a parse error never leaves a half-updated book
            std::map<double, double, std::greater<double>> new_bids;
            std::map<double, double> new_asks;

            for (const auto& level : snapshot["bids"]) {
                double price = std::stod(level["price"].get<std::string>());
                double amount = std::stod(level["amount"].get<std::string>());
                if (price > 0 && amount > 0) new_bids[price] += amount;
            }

            for (const auto& level : snapshot["asks"]) {
                double price = std::stod(level["price"].get<std::string>());
                double amount = std::stod(level["amount"].get<std::string>());
                if (price > 0 && amount > 0) new_asks[price] += amount;
            }

            m_bids.swap(new_bids);
            m_asks.swap(new_asks);
            return true;

        } catch (const std::exception& e) {
            std::cout << "Error parsing order book (attempt " << attempt << "): " << e.what() << std::endl;
        }
    }

    std::cout << "Failed to fetch order book after "
              << StellarConfig::SNAPSHOT_RETRIES << " attempts" << std::endl;
    return false;
}

// ----------------------------------------------------------------------------
// Polling loop (runs in m_poll_thread)
// ----------------------------------------------------------------------------
void Model::pollLoop() {
    using clock = std::chrono::steady_clock;

    auto last_success = clock::now();
    int empty_book_count = 0;

    while (m_poll_running) {
        if (fetchSnapshot()) {
            last_success = clock::now();

            std::cout << "Received order book update: bids=" << m_bids.size()
                      << ", asks=" << m_asks.size() << std::endl;

            if (m_bids.empty() || m_asks.empty()) {
                // Expected on a thin testnet book: skip quietly (log first and every 20th time)
                if (empty_book_count++ % 20 == 0) {
                    std::cout << "Order book has no " << (m_bids.empty() ? "bids" : "asks")
                              << " for " << m_pair_label << " - waiting for liquidity..." << std::endl;
                }
            } else {
                empty_book_count = 0;

                const double best_bid = m_bids.begin()->first;
                const double best_ask = m_asks.begin()->first;

                if (best_bid < best_ask) {
                    calculateAndSetMidPrice(best_bid, best_ask);
                    if (m_order_book_callback) {
                        m_order_book_callback(best_bid, best_ask);
                    }
                } else {
                    std::cout << "Invalid book (bid >= ask): " << std::fixed << std::setprecision(7)
                              << best_bid << " / " << best_ask << " - skipped" << std::endl;
                }
            }
        } else {
            auto silent_s = std::chrono::duration_cast<std::chrono::seconds>(
                                clock::now() - last_success).count();
            if (silent_s >= 30) {
                std::cout << "WARNING: no successful order book update for "
                          << silent_s << "s" << std::endl;
            }
        }

        // Sleep until the next poll, in short slices so stop() returns quickly
        for (int waited = 0;
             waited < StellarConfig::POLL_INTERVAL_MS && m_poll_running;
             waited += 100) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
}

// ----------------------------------------------------------------------------
// Display / helpers
// ----------------------------------------------------------------------------
void Model::printOrderBook() const {
    std::cout << "\n=== ORDER BOOK " << m_pair_label << " ===" << std::endl;
    std::cout << "BIDS (descending):" << std::endl;
    int count = 0;
    for (const auto& [price, quantity] : m_bids) {
        if (count++ >= 10) break;
        std::cout << "  " << std::fixed << std::setprecision(8) << price
                  << " : " << std::setprecision(8) << quantity << std::endl;
    }

    std::cout << "ASKS (ascending):" << std::endl;
    count = 0;
    for (const auto& [price, quantity] : m_asks) {
        if (count++ >= 10) break;
        std::cout << "  " << std::fixed << std::setprecision(8) << price
                  << " : " << std::setprecision(8) << quantity << std::endl;
    }
    std::cout << "==================\n" << std::endl;
}

void Model::calculateAndSetMidPrice(double best_bid, double best_ask) {
    m_mid_price = (best_bid + best_ask) / 2.0;
}

void Model::updateOrderBookData(double best_bid, double best_ask) {
    // Manual injection of a top-of-book (kept from the original API)
    m_bids.clear();
    m_asks.clear();

    m_bids[best_bid] = 1.0;
    m_asks[best_ask] = 1.0;

    calculateAndSetMidPrice(best_bid, best_ask);

    if (m_order_book_callback) {
        m_order_book_callback(best_bid, best_ask);
    }
}
