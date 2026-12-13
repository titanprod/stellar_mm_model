#include "tick_to_spread_latency.hpp"
#include <algorithm>
#include <numeric>
#include <cmath>
#include <sstream>
#include <iomanip>

TickToSpreadLatency::TickToSpreadLatency() = default;
TickToSpreadLatency::~TickToSpreadLatency() = default;

std::string TickToSpreadLatency::format_time_point(const std::chrono::system_clock::time_point& tp, 
                                                  const char* format) const {
    auto time_t = std::chrono::system_clock::to_time_t(tp);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t), format);
    return ss.str();
}

void TickToSpreadLatency::record_tick_reception() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    LatencyMeasurement measurement;
    measurement.tick_received = std::chrono::system_clock::now();
    measurement.latency = std::chrono::microseconds(0);
    measurement.spread_value = 0.0;
    
    measurements_.push_back(measurement);
    
    // Keep only recent measurements
    if (measurements_.size() > 1000) {
        measurements_.erase(measurements_.begin());
    }
}

void TickToSpreadLatency::record_spread_calculated(double spread_value) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (measurements_.empty()) return;
    
    auto& latest = measurements_.back();
    latest.spread_calculated = std::chrono::system_clock::now();
    latest.spread_value = spread_value;
    latest.latency = std::chrono::duration_cast<std::chrono::microseconds>(
        latest.spread_calculated - latest.tick_received);
    
    //std::cout << "[MODEL-LATENCY] Tick-to-Spread: " 
      //       << latest.latency.count() << "μs"
          //  << " (Spread: " << spread_value << ")\n";
}

std::chrono::microseconds TickToSpreadLatency::get_last_latency() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (measurements_.empty()) return std::chrono::microseconds(0);
    return measurements_.back().latency;
}

double TickToSpreadLatency::get_last_spread() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (measurements_.empty()) return 0.0;
    return measurements_.back().spread_value;
}

void TickToSpreadLatency::print_stats_report() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    auto report_time = std::chrono::system_clock::now();
    
    if (measurements_.empty()) {
        std::cout << "\n=== TICK-TO-SPREAD LATENCY REPORT ===\n";
        std::cout << "Report Time: " << format_time_point(report_time, "%Y-%m-%d %H:%M:%S") << "\n";
        std::cout << "No measurements available\n";
        std::cout << "======================================\n";
        return;
    }
    
    // Get only completed measurements
    std::vector<std::chrono::microseconds> latencies;
    std::vector<double> spreads;
    
    for (const auto& m : measurements_) {
        if (m.spread_calculated.time_since_epoch().count() > 0) {
            latencies.push_back(m.latency);
            spreads.push_back(m.spread_value);
        }
    }
    
    if (latencies.empty()) {
        std::cout << "\n=== TICK-TO-SPREAD LATENCY REPORT ===\n";
        std::cout << "Report Time: " << format_time_point(report_time, "%Y-%m-%d %H:%M:%S") << "\n";
        std::cout << "No completed measurements (spreads not calculated yet)\n";
        std::cout << "Pending ticks: " << measurements_.size() << "\n";
        std::cout << "======================================\n";
        return;
    }
    
    // Calculate statistics
    auto sum = std::accumulate(latencies.begin(), latencies.end(), std::chrono::microseconds(0));
    auto avg = sum / latencies.size();
    auto min = *std::min_element(latencies.begin(), latencies.end());
    auto max = *std::max_element(latencies.begin(), latencies.end());
    
    double avg_spread = std::accumulate(spreads.begin(), spreads.end(), 0.0) / spreads.size();
    double min_spread = *std::min_element(spreads.begin(), spreads.end());
    double max_spread = *std::max_element(spreads.begin(), spreads.end());
    
    // Calculate standard deviation
   // double variance = 0.0;
    //for (const auto& lat : latencies) {
      //  double diff = lat.count() - avg.count();
       // variance += diff * diff;
   // }
   // double stddev = std::sqrt(variance / latencies.size());
    
    std::cout << "\n=== TICK-TO-SPREAD LATENCY REPORT ===\n";
    std::cout << "Report Time: " << format_time_point(report_time, "%Y-%m-%d %H:%M:%S") << "\n";
    std::cout << "Samples: " << latencies.size() << "\n";
    std::cout << "Average Latency: " << avg.count() << "μs (" << avg.count()/1000.0 << "ms)\n";
    std::cout << "Min Latency: " << min.count() << "μs (" << min.count()/1000.0 << "ms)\n";
    std::cout << "Max Latency: " << max.count() << "μs (" << max.count()/1000.0 << "ms)\n";
    //std::cout << "Std Dev: " << stddev << "μs (" << stddev/1000.0 << "ms)\n";
    std::cout << "Avg Spread: " << avg_spread << "\n";
    std::cout << "Min Spread: " << min_spread << "\n";
    std::cout << "Max Spread: " << max_spread << "\n";
    std::cout << "Last: " << (measurements_.empty() ? 0 : measurements_.back().latency.count()) << "μs\n";
    
    // Show recent measurements
    std::cout << "\nRecent measurements (last 5):\n";
    int count = 0;
    for (auto it = measurements_.rbegin(); it != measurements_.rend() && count < 5; ++it, ++count) {
        if (it->spread_calculated.time_since_epoch().count() > 0) {
            std::cout << "  " << format_time_point(it->tick_received) 
                      << " - " << it->latency.count() << "μs"
                      << " - Spread: " << it->spread_value
                      << "\n";
        }
    }
    std::cout << "======================================\n";
}

const std::vector<TickToSpreadLatency::LatencyMeasurement>& TickToSpreadLatency::get_measurements() const {
    return measurements_;
}

void TickToSpreadLatency::clear_measurements() {
    std::lock_guard<std::mutex> lock(mutex_);
    measurements_.clear();
}