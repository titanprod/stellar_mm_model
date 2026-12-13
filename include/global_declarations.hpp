#ifndef GLOBAL_DECLARATIONS_HPP
#define GLOBAL_DECLARATIONS_HPP

#include <memory>
#include "tick_to_spread_latency.hpp"

// Forward declarations
class TickToSpreadLatency;



// ✅ ADD: Global trading symbol
extern const std::string GLOBAL_TRADING_SYMBOL;

extern double GLOBAL_VOLATILITY_MIN;
extern double GLOBAL_VOLATILITY_MAX ;

extern int GLOBAL_VOL_FORCE_FLAG;

#endif // GLOBAL_DECLARATIONS_HPP