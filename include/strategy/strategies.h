/*
 * ============================================================================
 * File: strategies.h
 * Description: Trading strategies and signal generation
 * ============================================================================
 */

#ifndef STRATEGIES_H
#define STRATEGIES_H

#include "data_structures.h"
#include "market_data.h"
#include "indicators.h"

// ============================================================================
// SIGNAL TYPES
// ============================================================================

typedef enum {
    SIGNAL_NONE = 0,
    SIGNAL_BUY = 1,
    SIGNAL_SELL = 2,
    SIGNAL_HOLD = 3
} SignalType;

typedef enum {
    STRENGTH_WEAK = 1,
    STRENGTH_MEDIUM = 2,
    STRENGTH_STRONG = 3
} SignalStrength;

/**
 * Trading signal structure
 */
typedef struct {
    SignalType type;
    SignalStrength strength;
    double confidence;  // 0.0 to 1.0
    char reason[256];
    Date date;
    double price;
} TradingSignal;

// ============================================================================
// STRATEGY TYPES
// ============================================================================

typedef enum {
    STRATEGY_MA_CROSSOVER,
    STRATEGY_RSI,
    STRATEGY_BOLLINGER,
    STRATEGY_MACD,
    STRATEGY_COMBINED
} StrategyType;

/**
 * Strategy configuration
 */
typedef struct {
    StrategyType type;
    
    // MA Crossover parameters
    int short_period;
    int long_period;
    
    // RSI parameters
    int rsi_period;
    double rsi_oversold;
    double rsi_overbought;
    
    // Bollinger Bands parameters
    int bb_period;
    double bb_std_multiplier;
    
    // MACD parameters
    int macd_fast;
    int macd_slow;
    int macd_signal;
    
    // Combined strategy weights
    double ma_weight;
    double rsi_weight;
    double bb_weight;
    double macd_weight;
} StrategyConfig;

/**
 * Strategy results
 */
typedef struct {
    TradingSignal *signals;
    int num_signals;
    int capacity;
    double total_return;
    double win_rate;
    int num_trades;
} StrategyResult;

// ============================================================================
// FUNCTION PROTOTYPES
// ============================================================================

// Strategy creation and configuration
StrategyConfig* create_strategy_config(StrategyType type);
void set_default_parameters(StrategyConfig *config);
void free_strategy_config(StrategyConfig *config);

// Strategy execution
StrategyResult* execute_strategy(Stock *stock, StrategyConfig *config);
void free_strategy_result(StrategyResult *result);

// Individual strategies
TradingSignal generate_ma_crossover_signal(Stock *stock, int index, StrategyConfig *config);
TradingSignal generate_rsi_signal(Stock *stock, int index, StrategyConfig *config);
TradingSignal generate_bollinger_signal(Stock *stock, int index, StrategyConfig *config);
TradingSignal generate_macd_signal(Stock *stock, int index, StrategyConfig *config);
TradingSignal generate_combined_signal(Stock *stock, int index, StrategyConfig *config);

// Signal utilities
const char* signal_type_to_string(SignalType type);
const char* signal_strength_to_string(SignalStrength strength);
void print_signal(TradingSignal signal);
void print_strategy_results(StrategyResult *result, const char *strategy_name);

// Backtesting
double backtest_strategy(Stock *stock, StrategyResult *result, double initial_capital);

#endif // STRATEGIES_H