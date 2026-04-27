/*
 * ============================================================================
 * File: backtest_engine.h
 * Description: Comprehensive event-driven backtesting framework.
 *
 *   Produces full performance analytics:
 *     - Total return, annualized return
 *     - Sharpe ratio, Sortino ratio, Calmar ratio
 *     - Max drawdown (depth, duration, recovery)
 *     - Win rate, profit factor, expectancy
 *     - Trade journal with entry/exit details
 *     - Equity curve
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#ifndef BACKTEST_ENGINE_H
#define BACKTEST_ENGINE_H

#include "../engine/order.h"
#include "../execution/execution_engine.h"
#include <stdbool.h>

/* ========================================================================== */
/*  CONSTANTS                                                                  */
/* ========================================================================== */

#define MAX_BACKTEST_TRADES  10000
#define MAX_EQUITY_POINTS    5000

/* ========================================================================== */
/*  TRADE RECORD (for trade journal)                                           */
/* ========================================================================== */

typedef struct {
    int         trade_num;
    OrderSide   side;               /* Entry side                           */
    double      entry_price;
    double      exit_price;
    int         quantity;
    double      pnl;                /* Profit/loss for this trade           */
    double      pnl_pct;            /* P&L as percentage                    */
    double      commission;
    int         holding_period;     /* Bars held                            */
    int         entry_bar;          /* Bar index of entry                   */
    int         exit_bar;           /* Bar index of exit                    */
} BacktestTrade;

/* ========================================================================== */
/*  PERFORMANCE METRICS                                                        */
/* ========================================================================== */

typedef struct {
    /* Returns */
    double  total_return;
    double  total_return_pct;
    double  annualized_return;
    double  cagr;

    /* Risk-adjusted metrics */
    double  sharpe_ratio;
    double  sortino_ratio;
    double  calmar_ratio;

    /* Drawdown */
    double  max_drawdown;
    double  max_drawdown_pct;
    int     max_drawdown_duration;      /* Bars in drawdown                 */
    double  avg_drawdown_pct;

    /* Trade statistics */
    int     total_trades;
    int     winning_trades;
    int     losing_trades;
    double  win_rate;
    double  avg_win;
    double  avg_loss;
    double  avg_win_pct;
    double  avg_loss_pct;
    double  largest_win;
    double  largest_loss;
    double  profit_factor;
    double  payoff_ratio;               /* avg_win / avg_loss               */
    double  expectancy;                 /* Expected $ per trade             */

    /* Volume and costs */
    double  total_commission;
    double  total_slippage;
    int     total_volume;
    int     avg_holding_period;

    /* Exposure */
    double  time_in_market_pct;
} PerformanceMetrics;

/* ========================================================================== */
/*  EQUITY CURVE                                                               */
/* ========================================================================== */

typedef struct {
    double  values[MAX_EQUITY_POINTS];
    double  drawdowns[MAX_EQUITY_POINTS];
    int     size;
} EquityCurve;

/* ========================================================================== */
/*  BACKTEST ENGINE                                                            */
/* ========================================================================== */

typedef struct {
    /* Configuration */
    double          initial_capital;
    ExecutionParams exec_params;

    /* State */
    double          cash;
    double          portfolio_value;
    int             current_position;       /* Net shares held              */
    double          avg_entry_price;

    /* Results */
    BacktestTrade   trades[MAX_BACKTEST_TRADES];
    int             num_trades;
    EquityCurve     equity;
    PerformanceMetrics  metrics;

    /* Internal */
    double          peak_equity;
    int             bars_in_drawdown;
    int             total_bars;
    int             bars_in_market;
} BacktestEngine;

/* ========================================================================== */
/*  SIGNAL (input to backtest)                                                 */
/* ========================================================================== */

typedef enum {
    BT_SIGNAL_NONE = 0,
    BT_SIGNAL_BUY  = 1,
    BT_SIGNAL_SELL = 2,
} BacktestSignal;

/* ========================================================================== */
/*  API                                                                        */
/* ========================================================================== */

/**
 * Create a backtest engine.
 */
BacktestEngine *backtest_create(double initial_capital, ExecutionParams params);

/**
 * Create with default execution parameters.
 */
BacktestEngine *backtest_create_default(double initial_capital);

/**
 * Destroy backtest engine.
 */
void backtest_destroy(BacktestEngine *bt);

/**
 * Reset backtest engine for a new run.
 */
void backtest_reset(BacktestEngine *bt);

/**
 * Process one bar of data.
 * @param bt          Backtest engine
 * @param bar_index   Index of the current bar
 * @param price       Close price for this bar
 * @param signal      Trading signal for this bar
 * @param quantity    Number of shares to trade (if signal != NONE)
 */
void backtest_process_bar(BacktestEngine *bt, int bar_index,
                          double price, BacktestSignal signal, int quantity);

/**
 * Finalise the backtest: close any open position, calculate all metrics.
 * @param close_price  Final closing price
 * @param trading_days Number of trading days per year (typically 252)
 */
void backtest_finalise(BacktestEngine *bt, double close_price,
                       int trading_days);

/**
 * Get performance metrics (only valid after finalise).
 */
PerformanceMetrics backtest_get_metrics(const BacktestEngine *bt);

/**
 * Print comprehensive performance report.
 */
void backtest_print_report(const BacktestEngine *bt);

/**
 * Print trade journal.
 */
void backtest_print_trades(const BacktestEngine *bt);

/**
 * Print equity curve (ASCII).
 */
void backtest_print_equity_curve(const BacktestEngine *bt);

#endif /* BACKTEST_ENGINE_H */
