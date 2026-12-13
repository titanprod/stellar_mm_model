#ifndef ATOMIC_TRADING_DATA_HPP
#define ATOMIC_TRADING_DATA_HPP

#include <atomic>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <chrono>

// Forward declaration for OrderInfo
struct OrderInfo {
    std::string  orderId;  // MUST be first field in both programs
    std::string customOrderId;
    std::string quoteId;
    double price;
    double midPrice;
    std::chrono::steady_clock::time_point createdAt;
    std::chrono::system_clock::time_point createdAtSys;
    bool is_ask_side;
    double spread;
};

// IPC-friendly struct for order log transmission
struct OrderLogEntry {
    char orderId[64];
    char customOrderId[64];
    char quoteId[32];
    double price;
    double midPrice;
    double spread;

    uint64_t createdAt;       // steady_clock (ns)
    uint64_t createdAtSys;    // system_clock (ms)

    bool is_ask_side;
    bool is_filled; // NOT USED FOR NOW in the communication, should be received directly from API
};

// Platform-independent atomic double
class AtomicDouble {
private:
    std::atomic<uint64_t> bits;

public:
    AtomicDouble(double value = 0.0);
    void store(double value, std::memory_order order = std::memory_order_seq_cst);
    double load(std::memory_order order = std::memory_order_seq_cst) const;
};

// Cache line size
constexpr size_t CACHE_LINE_SIZE = 64;

// Main trading data structure
struct alignas(CACHE_LINE_SIZE) AtomicTradingData {
    // ORIGINAL TRADING DATA 
    AtomicDouble optimal_bid;
    AtomicDouble optimal_ask;
    AtomicDouble mid_price;
    std::atomic<uint64_t> timestamp; // NOT USED FOR NOW in communication between execution and model
    std::atomic<uint64_t> timestamp_sys;

    
    
    alignas(CACHE_LINE_SIZE) std::atomic<bool> bid_updated;
    alignas(CACHE_LINE_SIZE) std::atomic<bool> ask_updated;
    
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> bid_read_count;
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> ask_read_count;
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> write_count;

    // Quote ID storage for current spread
    alignas(CACHE_LINE_SIZE) char current_quote_id[64];

    // DEBUG CHANNEL
    alignas(CACHE_LINE_SIZE) OrderLogEntry order_log_entries[100]; 
    alignas(CACHE_LINE_SIZE) std::atomic<size_t> order_log_entries_count;  
    alignas(CACHE_LINE_SIZE) std::atomic<bool> order_log_updated;

    AtomicTradingData();
};

// Shared memory manager
class AtomicTradingDataManager {
public:
    // ORIGINAL FUNCTIONS
    static AtomicTradingData* create_or_open(const char* name);
    static void close(AtomicTradingData* data);
    static void write_data(AtomicTradingData* data, double bid, double ask, double mid, const std::string& quoteId = "");
    static bool read_bid_data(AtomicTradingData* data, double& bid, double& mid, uint64_t& ts);
    static bool read_ask_data(AtomicTradingData* data, double& ask, double& mid, uint64_t& ts);
    static void get_stats(AtomicTradingData* data, uint64_t& bid_reads, uint64_t& ask_reads, uint64_t& writes); // NOT USED FOR NOW

    // NEW DEBUG FUNCTIONS
    static void write_order_log_debug(AtomicTradingData* data, const std::vector<OrderInfo>& orders);
    static bool read_order_log_debug(AtomicTradingData* data, std::vector<OrderInfo>& snapshot);
    static void print_order_log_debug(AtomicTradingData* data); // NOT USED FOR NOW
};

#endif 