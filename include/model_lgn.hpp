#ifndef MODEL_LGN_HPP
#define MODEL_LGN_HPP

#include "model.hpp"
#include "model_writer.hpp"
#include <atomic>
#include <mutex>

class ModelLgn : public Model {
private:
    double lgn_parameter;  // Fixed spread parameter
    double o_ask;
    double o_bid;
    
    std::shared_ptr<ModelWriter> m_model_writer;
    
    mutable std::mutex m_display_mutex;
    
    void optimal_lgn_spread(double mid, double best_bid, double best_ask);
    void displayOptimalSpreads() const;


    double reference_mid;
    bool reference_set;
    double adjustment_threshold;
    double adjustment_factor;
    
    void setReferenceMid(double mid_price);

    size_t moving_average_window;
    std::deque<double> mid_price_history;
    
    void updateMovingAverage(double mid_price);

public:
    ModelLgn();
    virtual ~ModelLgn() = default;
    
    void on_order_book_update(double best_bid, double best_ask);
   void execute(); 
    
    // Getters for testing
    double get_optimal_bid() const { return o_bid; }
    double get_optimal_ask() const { return o_ask; }
    double get_lgn_parameter() const { return lgn_parameter; }
};

#endif