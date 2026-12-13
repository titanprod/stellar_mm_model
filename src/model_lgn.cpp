#include "model_lgn.hpp"
#include "model_writer.hpp"
#include "stellar_config.hpp"
#include <cmath>
#include <sstream>
#include <string>
#include <iostream>
#include <iomanip>
#include <chrono>
#include <thread>
#include <deque>
#include <numeric>

ModelLgn::ModelLgn() : Model(), 
    lgn_parameter(0.0400),
    o_ask(0.0),
    o_bid(0.0),
    reference_mid(0.0),
    reference_set(false),
    adjustment_threshold(0.0030), // 0.20%
    adjustment_factor(1.5),       // 50% reduction
    moving_average_window(300)    // Last 300 mid prices
{
    // Initialize model writer for shared memory
    m_model_writer = std::make_shared<ModelWriter>();
    
    // Set the callback to capture order book updates
    setOrderBookUpdateCallback([this](double best_bid, double best_ask) {
        this->on_order_book_update(best_bid, best_ask);
    });
    
    std::cout << "ModelLgn initialized with lgn_parameter: " << lgn_parameter << std::endl;
    std::cout << "Moving average window: " << moving_average_window << " mid prices" << std::endl;
    std::cout << "Adjustment threshold: " << (adjustment_threshold * 100) << "%" << std::endl;
    std::cout << "Adjustment factor: " << (adjustment_factor * 100) << "% reduction" << std::endl;
}

void ModelLgn::updateMovingAverage(double mid_price) {
    mid_price_history.push_back(mid_price);
    
    // Keep only the last N values
    if (mid_price_history.size() > moving_average_window) {
        mid_price_history.pop_front();
    }
    
    // Calculate moving average
    if (!mid_price_history.empty()) {
        double sum = std::accumulate(mid_price_history.begin(), mid_price_history.end(), 0.0);
        reference_mid = sum / mid_price_history.size();
    }
    
    // Debug output when we reach the full window
    if (mid_price_history.size() == moving_average_window) {
        std::cout << "=== MOVING AVERAGE WINDOW FULL ===" << std::endl;
        std::cout << "Reference Mid (MA): " << std::fixed << std::setprecision(8) << reference_mid << std::endl;
        std::cout << "Window size: " << mid_price_history.size() << std::endl;
        std::cout << "================================" << std::endl;
    }
}

void ModelLgn::optimal_lgn_spread(double mid, double best_bid, double best_ask) {
    // Update moving average reference
    updateMovingAverage(mid);
    
    // Calculate normal spreads first
    double normal_ask = best_ask + (lgn_parameter * mid);
    double normal_bid = best_bid - (lgn_parameter * mid);
    
    // Apply conditional adjustments based on moving average reference
    double price_change_ratio = 0.0;
    bool adjustment_applied = false;
    std::string adjustment_type = "NONE";
    
    if (mid_price_history.size() >= moving_average_window) {
        price_change_ratio = (mid - reference_mid) / reference_mid;
        
        if (price_change_ratio >= adjustment_threshold) {
            // Mid is 0.20% or more ABOVE reference: reduce ASK by 50% compared to mid
            //double ask_distance_from_mid = normal_ask - mid;
            double bid_distance_from_mid = mid - normal_bid;
            o_ask = normal_ask;
            o_bid = mid - (bid_distance_from_mid * adjustment_factor);
            //o_ask = mid + (ask_distance_from_mid * adjustment_factor);
            //o_bid = normal_bid; // Keep bid normal
            adjustment_applied = true;
            adjustment_type = "BID_DECREASE";
            
            std::cout << "DEBUG: ASK ADJUSTMENT - Mid " << (price_change_ratio * 100) 
                      << "% above moving average" << std::endl;
            std::cout << "DEBUG: MA Reference: " << reference_mid << ", Current Mid: " << mid << std::endl;
            std::cout << "DEBUG: Original ask: " << normal_ask << ", Adjusted ask: " << o_ask 
                      << " (50% reduction from mid)" << std::endl;
                      
        } else if (price_change_ratio <= -adjustment_threshold) {
            // Mid is 0.20% or more BELOW reference: reduce BID by 50% compared to mid
            //double bid_distance_from_mid = mid - normal_bid;
            double ask_distance_from_mid = normal_ask - mid;
            o_bid = normal_bid;
            o_ask = mid + (ask_distance_from_mid * adjustment_factor);
            //o_bid = mid - (bid_distance_from_mid * adjustment_factor);
            //o_ask = normal_ask; // Keep ask normal
            adjustment_applied = true;
            adjustment_type = "ASK_INCREASE";
            
            std::cout << "DEBUG: BID ADJUSTMENT - Mid " << (-price_change_ratio * 100) 
                      << "% below moving average" << std::endl;
            std::cout << "DEBUG: MA Reference: " << reference_mid << ", Current Mid: " << mid << std::endl;
            std::cout << "DEBUG: Original bid: " << normal_bid << ", Adjusted bid: " << o_bid 
                      << " (50% reduction from mid)" << std::endl;
                      
        } else {
            // Within threshold: use normal spreads
            o_ask = normal_ask;
            o_bid = normal_bid;
            adjustment_type = "NORMAL";
        }
    } else {
        // Not enough data for moving average: use normal spreads
        o_ask = normal_ask;
        o_bid = normal_bid;
        adjustment_type = "INITIAL (Collecting data: " + 
                         std::to_string(mid_price_history.size()) + "/" + 
                         std::to_string(moving_average_window) + ")";
    }
    
    // Ensure prices are positive and finite
    if (o_bid <= 0 || !std::isfinite(o_bid)) {
        o_bid = best_bid * 0.999;
    }
    if (o_ask <= 0 || !std::isfinite(o_ask) || o_ask > best_ask * 2.0) {
        o_ask = best_ask * 1.001;
    }
    
    // Final safety check
    if (o_bid <= 0 || o_ask <= 0 || !std::isfinite(o_bid) || !std::isfinite(o_ask) || o_bid >= o_ask) {
        o_bid = best_bid * 0.999;
        o_ask = best_ask * 1.001;
        adjustment_type = "SAFETY_ADJUSTMENT";
    }
    
    // Rounding to Stellar precision (7 decimals) - was 2 decimals for the CEX
    const double scale = std::pow(10.0, StellarConfig::PRICE_DECIMALS);
    auto roundPrice = [scale](double p) { return std::round(p * scale) / scale; };

    o_ask = roundPrice(o_ask);
    o_bid = roundPrice(o_bid);

    // Guard again AFTER rounding: bid must stay strictly below ask
    if (o_bid <= 0 || o_ask <= 0 || o_bid >= o_ask) {
        o_bid = roundPrice(best_bid * 0.999);
        o_ask = roundPrice(best_ask * 1.001);
        adjustment_type = "SAFETY_ADJUSTMENT (post-rounding)";
    }

    // Debug output for adjustments
    if (adjustment_applied) {
        std::cout << "=== ADJUSTMENT APPLIED: " << adjustment_type << " ===" << std::endl;
        std::cout << "Moving Average Reference: " << std::fixed << std::setprecision(8) << reference_mid << std::endl;
        std::cout << "Current Mid: " << std::fixed << std::setprecision(8) << mid << std::endl;
        std::cout << "Price Change: " << std::fixed << std::setprecision(4) << (price_change_ratio * 100) << "%" << std::endl;
        std::cout << "Data Points: " << mid_price_history.size() << "/" << moving_average_window << std::endl;
        std::cout << "Final Bid: " << std::fixed << std::setprecision(8) << o_bid << std::endl;
        std::cout << "Final Ask: " << std::fixed << std::setprecision(8) << o_ask << std::endl;
        std::cout << "=============================" << std::endl;
    }
}

void ModelLgn::on_order_book_update(double best_bid, double best_ask) {
    if (best_bid <= 0 || best_ask <= 0 || best_bid >= best_ask) {
        return; // Invalid market data
    }
    
    double mid = (best_bid + best_ask) / 2.0;
    
    // Calculate optimal spreads with conditional adjustments
    optimal_lgn_spread(mid, best_bid, best_ask);
    
    // Write to shared memory via ModelWriter
    if (m_model_writer) {
        std::string quoteId = m_model_writer->generateQuoteId();
        m_model_writer->update_spreads(o_bid, o_ask, mid, quoteId);
    }
    
    // Display results
    displayOptimalSpreads();
}

void ModelLgn::displayOptimalSpreads() const {
    std::lock_guard<std::mutex> lock(m_display_mutex);
    
    // Get current market data
    double best_bid = 0.0, best_ask = 0.0;
    if (!m_bids.empty()) best_bid = m_bids.begin()->first;
    if (!m_asks.empty()) best_ask = m_asks.begin()->first;
    
    double market_spread = (best_ask > 0 && best_bid > 0) ? (best_ask - best_bid) : 0.0;
    double our_spread = (o_ask > 0 && o_bid > 0 && o_bid < o_ask) ? (o_ask - o_bid) : 0.0;
    double current_mid = (best_bid + best_ask) / 2.0;
    
    std::cout << "\n=== MODEL LGN OPTIMAL SPREADS ===" << std::endl;
    std::cout << "LGN Parameter: " << std::fixed << std::setprecision(6) << lgn_parameter 
              << " (" << (lgn_parameter * 100) << "%)" << std::endl;
    
    if (mid_price_history.size() >= moving_average_window) {
        double price_change = ((current_mid - reference_mid) / reference_mid) * 100;
        std::cout << "Reference Mid (MA): " << std::fixed << std::setprecision(8) << reference_mid << std::endl;
        std::cout << "Price Change from MA: " << std::fixed << std::setprecision(4) << price_change << "%" << std::endl;
        std::cout << "Data Points: " << mid_price_history.size() << "/" << moving_average_window << std::endl;
    } else {
        std::cout << "Building moving average: " << mid_price_history.size() 
                  << "/" << moving_average_window << " data points" << std::endl;
    }
    
    std::cout << "Market Bid: " << std::fixed << std::setprecision(8) << best_bid << std::endl;
    std::cout << "Market Ask: " << std::fixed << std::setprecision(8) << best_ask << std::endl;
    std::cout << "Market Spread: " << std::fixed << std::setprecision(8) << market_spread << std::endl;
    std::cout << "Optimal Bid: " << std::fixed << std::setprecision(8) << o_bid << std::endl;
    std::cout << "Optimal Ask: " << std::fixed << std::setprecision(8) << o_ask << std::endl;
    std::cout << "Our Spread: " << std::fixed << std::setprecision(8) << our_spread << std::endl;
    std::cout << "==================================" << std::endl;
}

void ModelLgn::execute() {
    std::cout << "Starting ModelLgn - Adaptive Spread Model" << std::endl;
    std::cout << "LGN Parameter: " << lgn_parameter << " (" << (lgn_parameter * 100) << "%)" << std::endl;
    std::cout << "Moving average window: " << moving_average_window << " mid prices" << std::endl;
    std::cout << "Conditional adjustments: ±" << (adjustment_threshold * 100) 
              << "% threshold, " << (adjustment_factor * 100) << "% reduction" << std::endl;
    
    // Start WebSocket clients
    run();
    
    // Connect to streams
    connectOrderBook();
    // Trade stream disabled at this stage (display of bid/ask only)
    
    std::cout << "ModelLgn running. Press Ctrl+C to stop..." << std::endl;
    std::cout << "Building moving average reference (" << moving_average_window << " data points needed)..." << std::endl;
    
    // Simple blocking wait until stopped
    while (m_running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        
        // Check if we should stop (signal received)
        if (!m_running) {
            break;
        }
    }
    
    // Clean shutdown
    std::cout << "Initiating cleanup..." << std::endl;
    disconnect();
    stop();
    
    std::cout << "ModelLgn stopped gracefully" << std::endl;
    std::cout << "Final moving average statistics:" << std::endl;
    std::cout << "Data points collected: " << mid_price_history.size() << std::endl;
    if (!mid_price_history.empty()) {
        std::cout << "Final reference mid: " << std::fixed << std::setprecision(8) << reference_mid << std::endl;
    }
}