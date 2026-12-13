#pragma once

// ============================================================================
// Model (base class) - Stellar DEX (SDEX) version
//
// Data source : Horizon testnet  GET /order_book  (polled with libcurl)
// Pair        : see stellar_config.hpp (XLM/USDC)
// No keys, no signing, no WebSocket: order book data is public.
//
// Public method names (run / connectOrderBook / connectTradeStream /
// disconnect / stop) are kept from the Binance version so ModelLgn and
// main_lgn.cpp keep compiling unchanged.
// ============================================================================

#include <atomic>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <iomanip>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

class Model {
public:
    Model();
    virtual ~Model();

    // Implemented by derived classes (e.g. ModelLgn)
    virtual void execute() = 0;

    void run();                 // kept for compatibility (no-op now)
    virtual void stop();

    void connectOrderBook();    // starts the Horizon polling thread
    void connectTradeStream();  // DISABLED for now (no-op, kept for compatibility)
    void disconnect();          // stops the polling thread
    void printOrderBook() const;

    // ---- Order book callback ----
    typedef std::function<void(double, double)> OrderBookUpdateCallback;
    void setOrderBookUpdateCallback(OrderBookUpdateCallback callback) {
        m_order_book_callback = callback;
    }
    void setOrderBookCallback(OrderBookUpdateCallback callback) {
        m_order_book_callback = callback;
    }

    void updateOrderBookData(double best_bid, double best_ask);

    // ---- Mid price ----
    std::atomic<double> m_mid_price;
    void calculateAndSetMidPrice(double best_bid, double best_ask);
    double getMidPrice() const { return m_mid_price.load(); }

    // ---- Trade message callback (stream disabled for now, kept for API) ----
    using TradeMessageCallback = std::function<void(bool, double, double, uint64_t)>;
    void setTradeMessageCallback(TradeMessageCallback callback) {
        m_trade_message_callback = callback;
    }

protected:
    // Asset labels (set from stellar_config.hpp)
    std::string m_base_asset;    // "XLM"
    std::string m_quote_asset;   // "USDC"
    std::string m_pair_label;    // "XLM/USDC"

    // Polling thread
    std::thread m_poll_thread;
    std::atomic<bool> m_poll_running;
    void pollLoop();

    // Shared flag used by ModelLgn::execute() loop
    std::atomic<bool> m_running;

    // Order book data (written only by the polling thread)
    std::map<double, double, std::greater<double>> m_bids; // descending
    std::map<double, double> m_asks;                       // ascending

    OrderBookUpdateCallback m_order_book_callback;
    TradeMessageCallback m_trade_message_callback;

    // Fetch one order book snapshot from Horizon and replace m_bids / m_asks.
    // Returns false (and leaves the previous book untouched) on any failure.
    bool fetchSnapshot();
};
