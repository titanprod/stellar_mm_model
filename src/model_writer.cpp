#include "model_writer.hpp"
#include "global_declarations.hpp"
#include <iostream>
#include <chrono>




// Atomic counter for quote IDs
std::atomic<uint64_t> quoteCounter{0};

std::string ModelWriter::generateQuoteId() {
    // A per-process unique session prefix (timestamp in nanoseconds)
    static const uint64_t sessionId =
        std::chrono::system_clock::now().time_since_epoch().count();

    // Monotonic local counter
    uint64_t localId = ++quoteCounter;

    // Combine sessionId and counter
    return "Q" + std::to_string(sessionId) + "_" + std::to_string(localId);
}

ModelWriter::ModelWriter() : trading_data(nullptr) {
    trading_data = AtomicTradingDataManager::create_or_open("trading_data");
    if (!trading_data) {
        throw std::runtime_error("Failed to create trading data shared memory");
    }
    std::cout << "ModelWriter initialized - ready to write spreads to shared memory\n";
}

ModelWriter::~ModelWriter() {
    AtomicTradingDataManager::close(trading_data);
}

void ModelWriter::on_order_book_update(double best_bid, double best_ask) {
  

    // Calculate your optimal spreads (from your existing model logic)
    double optimal_bid = calculate_optimal_bid(best_bid, best_ask);
    double optimal_ask = calculate_optimal_ask(best_bid, best_ask);
    double mid_price = (best_bid + best_ask) / 2.0;
    
    std::string quoteId = generateQuoteId();
    
  
    

}
 
void ModelWriter::update_spreads(double optimal_bid, double optimal_ask, double mid_price, const std::string& quoteId) {
    std::cout << "DEBUG: Writing to shared memory - Bid: " << optimal_bid
              << ", Ask: " << optimal_ask << ", Mid: " << mid_price 
              << ", QuoteID: " << quoteId << std::endl;
               // DEBUG: Check if latency tracker exists
 
    
 
    
    AtomicTradingDataManager::write_data(trading_data, optimal_bid, optimal_ask, mid_price, quoteId);
    
    // Optional: Log every Nth update to avoid spam
    static int update_count = 0;
    if (++update_count % 100 == 0) {
        std::cout << "ModelWriter: Updated spreads - Bid: " << optimal_bid
                  << ", Ask: " << optimal_ask << ", Mid: " << mid_price 
                  << ", QuoteID: " << quoteId << std::endl;
    }


}

double ModelWriter::calculate_optimal_bid(double best_bid, double best_ask) {
    // YOUR EXISTING BID CALCULATION LOGIC HERE
    // Example: return best_bid * 0.999; // 0.1% below best bid
    return best_bid - 0.1; // Simple example
}

double ModelWriter::calculate_optimal_ask(double best_bid, double best_ask) {

 
    // YOUR EXISTING ASK CALCULATION LOGIC HERE  
    // Example: return best_ask * 1.001; // 0.1% above best ask
    return best_ask + 0.1; // Simple example
}