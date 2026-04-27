/*
 * ============================================================================
 * File: strategies.c
 * Description: Trading strategies implementation
 * ============================================================================
 */

#include "strategies.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

// ============================================================================
// STRATEGY CONFIGURATION
// ============================================================================

StrategyConfig* create_strategy_config(StrategyType type) {
    StrategyConfig *config = (StrategyConfig*)malloc(sizeof(StrategyConfig));
    if (!config) return NULL;

    config->type = type;
    set_default_parameters(config);
    return config;
}

void set_default_parameters(StrategyConfig *config) {
    config->short_period = 10;
    config->long_period  = 50;

    config->rsi_period     = 14;
    config->rsi_oversold   = 45.0;   // RELAXED
    config->rsi_overbought = 55.0;   // RELAXED

    config->bb_period         = 20;
    config->bb_std_multiplier = 2.0;

    config->macd_fast   = 12;
    config->macd_slow   = 26;
    config->macd_signal = 9;

    config->ma_weight   = 0.25;
    config->rsi_weight  = 0.25;
    config->bb_weight   = 0.25;
    config->macd_weight = 0.25;
}

void free_strategy_config(StrategyConfig *config) {
    if (config) free(config);
}

// ============================================================================
// STRATEGY EXECUTION
// ============================================================================

StrategyResult* execute_strategy(Stock *stock, StrategyConfig *config) {
    if (!stock || !config || stock->size <= 0) return NULL;

    StrategyResult *result = (StrategyResult*)malloc(sizeof(StrategyResult));
    if (!result) return NULL;

    result->capacity     = stock->size;
    result->signals      = (TradingSignal*)malloc(result->capacity * sizeof(TradingSignal));
    result->num_signals  = 0;
    result->total_return = 0.0;
    result->win_rate     = 0.0;
    result->num_trades   = 0;

    int start_index = 0;

    if (config->type == STRATEGY_MA_CROSSOVER)
        start_index = config->long_period;
    else if (config->type == STRATEGY_RSI)
        start_index = config->rsi_period + 1;
    else if (config->type == STRATEGY_BOLLINGER)
        start_index = config->bb_period;
    else if (config->type == STRATEGY_MACD)
        start_index = config->macd_slow;
    else if (config->type == STRATEGY_COMBINED)
        start_index = fmax(config->long_period,
                      fmax(config->bb_period, config->macd_slow));

    /* OPTION 2: Defensive clamp */
    if (start_index >= stock->size)
        start_index = stock->size / 2;

    for (int i = start_index; i < stock->size; i++) {
        TradingSignal signal;

        switch (config->type) {
            case STRATEGY_MA_CROSSOVER:
                signal = generate_ma_crossover_signal(stock, i, config);
                break;
            case STRATEGY_RSI:
                signal = generate_rsi_signal(stock, i, config);
                break;
            case STRATEGY_BOLLINGER:
                signal = generate_bollinger_signal(stock, i, config);
                break;
            case STRATEGY_MACD:
                signal = generate_macd_signal(stock, i, config);
                break;
            case STRATEGY_COMBINED:
                signal = generate_combined_signal(stock, i, config);
                break;
            default:
                signal.type = SIGNAL_NONE;
        }

        if (signal.type != SIGNAL_NONE)
            result->signals[result->num_signals++] = signal;
    }

    return result;
}

void free_strategy_result(StrategyResult *result) {
    if (result) {
        free(result->signals);
        free(result);
    }
}

// ============================================================================
// MOVING AVERAGE CROSSOVER
// ============================================================================

TradingSignal generate_ma_crossover_signal(Stock *stock, int index, StrategyConfig *config) {
    TradingSignal s = {SIGNAL_NONE, STRENGTH_WEAK, 0.0, "", {0}, 0.0};
    if (index < config->long_period) return s;

    double sc = 0, sp = 0, lc = 0, lp = 0;

    for (int i = 0; i < config->short_period; i++) {
        sc += stock->prices[index - i].close;
        sp += stock->prices[index - 1 - i].close;
    }
    for (int i = 0; i < config->long_period; i++) {
        lc += stock->prices[index - i].close;
        lp += stock->prices[index - 1 - i].close;
    }

    sc /= config->short_period;
    sp /= config->short_period;
    lc /= config->long_period;
    lp /= config->long_period;

    s.date  = stock->prices[index].date;
    s.price = stock->prices[index].close;

    if (sc > lc && fabs(sc - lc) / lc > 0.002) {
        s.type = SIGNAL_BUY;
        s.confidence = 0.6;
        s.strength = STRENGTH_MEDIUM;
        snprintf(s.reason, sizeof(s.reason), "MA Bullish Bias");
    } else if (sc < lc && fabs(sc - lc) / lc > 0.002) {
        s.type = SIGNAL_SELL;
        s.confidence = 0.6;
        s.strength = STRENGTH_MEDIUM;
        snprintf(s.reason, sizeof(s.reason), "MA Bearish Bias");
    }

    return s;
}

// ============================================================================
// RSI STRATEGY
// ============================================================================

TradingSignal generate_rsi_signal(Stock *stock, int index, StrategyConfig *config) {
    TradingSignal s = {SIGNAL_NONE, STRENGTH_WEAK, 0.0, "", {0}, 0.0};

    RSI *rsi = calculate_rsi(stock, config->rsi_period);
    if (!rsi) return s;

    int i = index - config->rsi_period;
    if (i < 0 || i >= rsi->size) {
        free_rsi(rsi);
        return s;
    }

    double v = rsi->values[i];
    s.date = stock->prices[index].date;
    s.price = stock->prices[index].close;

    if (v < config->rsi_oversold) {
        s.type = SIGNAL_BUY;
        s.confidence = 0.6;
        s.strength = STRENGTH_MEDIUM;
        snprintf(s.reason, sizeof(s.reason), "RSI Low Momentum");
    } else if (v > config->rsi_overbought) {
        s.type = SIGNAL_SELL;
        s.confidence = 0.6;
        s.strength = STRENGTH_MEDIUM;
        snprintf(s.reason, sizeof(s.reason), "RSI High Momentum");
    }

    free_rsi(rsi);
    return s;
}

// ============================================================================
// BOLLINGER BANDS
// ============================================================================

TradingSignal generate_bollinger_signal(Stock *stock, int index, StrategyConfig *config) {
    TradingSignal s = {SIGNAL_NONE, STRENGTH_WEAK, 0.0, "", {0}, 0.0};

    BollingerBands *bb = calculate_bollinger_bands(stock, config->bb_period,
                                                   config->bb_std_multiplier);
    if (!bb) return s;

    int i = index - config->bb_period + 1;
    if (i < 0 || i >= bb->size) {
        free_bollinger_bands(bb);
        return s;
    }

    double price = stock->prices[index].close;
    s.date = stock->prices[index].date;
    s.price = price;

    if (price <= bb->middle[i]) {
        s.type = SIGNAL_BUY;
        s.confidence = 0.5;
        s.strength = STRENGTH_WEAK;
        snprintf(s.reason, sizeof(s.reason), "BB Mean Reversion Buy");
    } else if (price >= bb->middle[i]) {
        s.type = SIGNAL_SELL;
        s.confidence = 0.5;
        s.strength = STRENGTH_WEAK;
        snprintf(s.reason, sizeof(s.reason), "BB Mean Reversion Sell");
    }

    free_bollinger_bands(bb);
    return s;
}

// ============================================================================
// MACD STRATEGY
// ============================================================================

TradingSignal generate_macd_signal(Stock *stock, int index, StrategyConfig *config) {
    TradingSignal s = {SIGNAL_NONE, STRENGTH_WEAK, 0.0, "", {0}, 0.0};

    MACD *m = calculate_macd(stock, config->macd_fast,
                             config->macd_slow, config->macd_signal);
    if (!m) return s;

    int i = index - config->macd_slow + 1;
    if (i <= 0 || i >= m->size) {
        free_macd(m);
        return s;
    }

    s.date = stock->prices[index].date;
    s.price = stock->prices[index].close;

    if (m->histogram[i] > 0) {
        s.type = SIGNAL_BUY;
        s.confidence = 0.6;
        s.strength = STRENGTH_MEDIUM;
        snprintf(s.reason, sizeof(s.reason), "MACD Positive Momentum");
    } else if (m->histogram[i] < 0) {
        s.type = SIGNAL_SELL;
        s.confidence = 0.6;
        s.strength = STRENGTH_MEDIUM;
        snprintf(s.reason, sizeof(s.reason), "MACD Negative Momentum");
    }

    free_macd(m);
    return s;
}

// ============================================================================
// COMBINED STRATEGY
// ============================================================================

TradingSignal generate_combined_signal(Stock *stock, int index, StrategyConfig *config) {
    TradingSignal s = {SIGNAL_NONE, STRENGTH_WEAK, 0.0, "", {0}, 0.0};

    TradingSignal a = generate_ma_crossover_signal(stock, index, config);
    TradingSignal b = generate_rsi_signal(stock, index, config);
    TradingSignal c = generate_bollinger_signal(stock, index, config);
    TradingSignal d = generate_macd_signal(stock, index, config);

    double buy = 0.0, sell = 0.0;

    if (a.type == SIGNAL_BUY) buy += config->ma_weight;
    if (b.type == SIGNAL_BUY) buy += config->rsi_weight;
    if (c.type == SIGNAL_BUY) buy += config->bb_weight;
    if (d.type == SIGNAL_BUY) buy += config->macd_weight;

    if (a.type == SIGNAL_SELL) sell += config->ma_weight;
    if (b.type == SIGNAL_SELL) sell += config->rsi_weight;
    if (c.type == SIGNAL_SELL) sell += config->bb_weight;
    if (d.type == SIGNAL_SELL) sell += config->macd_weight;

    s.date = stock->prices[index].date;
    s.price = stock->prices[index].close;

    if (buy >= 0.25 && buy > sell) {
        s.type = SIGNAL_BUY;
        s.confidence = buy;
        s.strength = STRENGTH_MEDIUM;
        snprintf(s.reason, sizeof(s.reason), "Combined Buy Signal");
    } else if (sell >= 0.25 && sell > buy) {
        s.type = SIGNAL_SELL;
        s.confidence = sell;
        s.strength = STRENGTH_MEDIUM;
        snprintf(s.reason, sizeof(s.reason), "Combined Sell Signal");
    }

    return s;
}

// ============================================================================
// SIGNAL DISPLAY UTILITIES
// ============================================================================

const char* signal_type_to_string(SignalType type)
{
    switch (type) {
        case SIGNAL_BUY:  return "BUY";
        case SIGNAL_SELL: return "SELL";
        case SIGNAL_HOLD: return "HOLD";
        default:          return "NONE";
    }
}

const char* signal_strength_to_string(SignalStrength strength)
{
    switch (strength) {
        case STRENGTH_WEAK:   return "WEAK";
        case STRENGTH_MEDIUM: return "MEDIUM";
        case STRENGTH_STRONG: return "STRONG";
        default:              return "?";
    }
}

void print_signal(TradingSignal signal)
{
    printf("    %04d-%02d-%02d | %-6s | %-8s | Conf: %.2f | $%.2f | %s\n",
           signal.date.year, signal.date.month, signal.date.day,
           signal_type_to_string(signal.type),
           signal_strength_to_string(signal.strength),
           signal.confidence,
           signal.price,
           signal.reason);
}

void print_strategy_results(StrategyResult *result, const char *strategy_name)
{
    if (!result) return;

    printf("\n  Strategy: %s\n", strategy_name);
    printf("  ──────────────────────────────────────\n");
    printf("  Total Signals:   %d\n", result->num_signals);

    int buys = 0, sells = 0;
    for (int i = 0; i < result->num_signals; i++) {
        if (result->signals[i].type == SIGNAL_BUY)  buys++;
        if (result->signals[i].type == SIGNAL_SELL) sells++;
    }
    printf("  Buy Signals:     %d\n", buys);
    printf("  Sell Signals:    %d\n", sells);
}

double backtest_strategy(Stock *stock, StrategyResult *result, double initial_capital)
{
    if (!stock || !result || result->num_signals == 0) return 0.0;

    double cash = initial_capital;
    int position = 0;
    double avg_entry = 0.0;
    int wins = 0, losses = 0;
    double total_pnl = 0.0;

    printf("\n  Backtesting with $%.2f initial capital...\n", initial_capital);

    int qty = 100;

    for (int i = 0; i < result->num_signals; i++) {
        TradingSignal *sig = &result->signals[i];

        if (sig->type == SIGNAL_BUY && position == 0) {
            double cost = sig->price * qty;
            if (cash >= cost) {
                position = qty;
                avg_entry = sig->price;
                cash -= cost;
            }
        } else if (sig->type == SIGNAL_SELL && position > 0) {
            double pnl = (sig->price - avg_entry) * position;
            cash += sig->price * position;
            position = 0;
            total_pnl += pnl;
            if (pnl > 0) wins++; else losses++;
        }
    }

    /* Close any open position at last price */
    if (position > 0) {
        double last_px = stock->prices[stock->size - 1].close;
        double pnl = (last_px - avg_entry) * position;
        cash += last_px * position;
        total_pnl += pnl;
        if (pnl > 0) wins++; else losses++;
    }

    double total_return = cash - initial_capital;
    double return_pct = (total_return / initial_capital) * 100.0;

    printf("  ──────────────────────────────────────\n");
    printf("  Final Capital:   $%.2f\n", cash);
    printf("  Total Return:    $%.2f (%.2f%%)\n", total_return, return_pct);
    printf("  Winning Trades:  %d\n", wins);
    printf("  Losing Trades:   %d\n", losses);
    printf("  Win Rate:        %.1f%%\n",
           (wins + losses > 0) ? (double)wins / (wins + losses) * 100.0 : 0.0);

    return cash;
}
