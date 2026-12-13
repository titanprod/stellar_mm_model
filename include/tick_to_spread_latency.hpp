#ifndef TICK_TO_SPREAD_LATENCY_HPP
#define TICK_TO_SPREAD_LATENCY_HPP

#include <chrono>
#include <vector>
#include <mutex>
#include <iostream>
#include <atomic>
#include <string>
#include <iomanip>
#include <sstream>

class TickToSpreadLatency {
public:
    struct LatencyMeasurement {
        std::chrono::system_clock::time_point tick_received;
        std::chrono::system_clock::time_point spread_calculated;
        std::chrono::microseconds latency;
        double spread_value;
    };

    TickToSpreadLatency();
    ~TickToSpreadLatency();

    // Simple timepoint recording - NO quote_id needed
    void record_tick_reception();
    void record_spread_calculated(double spread_value = 0.0);

    // Get latency information
    std::chrono::microseconds get_last_latency() const;
    double get_last_spread() const;

    // Reporting
    void print_stats_report() const;
    
    // Get raw data for analysis
    const std::vector<LatencyMeasurement>& get_measurements() const;

    // Clear data
    void clear_measurements();

private:
    mutable std::mutex mutex_;
    std::vector<LatencyMeasurement> measurements_;
    
    std::string format_time_point(const std::chrono::system_clock::time_point& tp, 
                                 const char* format = "%H:%M:%S") const;
};

#endif // TICK_TO_SPREAD_LATENCY_HPP