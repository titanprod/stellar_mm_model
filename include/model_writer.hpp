#ifndef MODEL_WRITER_HPP
#define MODEL_WRITER_HPP

#include "atomic_trading_data.hpp"
#include "global_declarations.hpp"
#include <string>
#include <atomic>
#include <chrono>

class ModelWriter {
private:
    AtomicTradingData* trading_data;
    
    
public:
    ModelWriter();
    ~ModelWriter();
    
    // Called from your WebSocket order book updates
    void on_order_book_update(double best_bid, double best_ask);

    std::string generateQuoteId();
    
    // Optional: Direct spread update
    void update_spreads(double optimal_bid, double optimal_ask, double mid_price, const std::string& quoteId);
    
private:
    double calculate_optimal_bid(double best_bid, double best_ask);
    double calculate_optimal_ask(double best_bid, double best_ask);
};

#endif