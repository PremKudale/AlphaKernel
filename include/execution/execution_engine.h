/*
 * ============================================================================
 * File: execution_engine.h
 * Description: Simulated trade execution with realistic market microstructure.
 *
 *   Models:
 *     - Market impact (square-root model)
 *     - Slippage proportional to order size vs ADV
 *     - Transaction costs (commission + spread)
 *     - Fill probability for limit orders
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#ifndef EXECUTION_ENGINE_H
#define EXECUTION_ENGINE_H

#include "../engine/order.h"
#include <stdbool.h>

/* ========================================================================== */
/*  EXECUTION PARAMETERS                                                       */
/* ========================================================================== */

typedef struct {
    double  commission_per_share;    /* e.g. $0.005                         */
    double  min_commission;          /* e.g. $1.00                          */
    double  spread_bps;             /* Half-spread in basis points          */
    double  market_impact_coeff;    /* Square-root impact coefficient       */
    double  slippage_bps;           /* Additional random slippage (bps)     */
    double  fill_probability;       /* Limit order fill probability (0-1)   */
    int     latency_us;             /* Simulated latency (microseconds)     */
} ExecutionParams;

/* ========================================================================== */
/*  EXECUTION RESULT                                                           */
/* ========================================================================== */

typedef struct {
    bool    filled;
    double  fill_price;         /* Actual execution price (with impact)     */
    int     fill_quantity;
    double  commission;         /* Commission charged                       */
    double  slippage;           /* Price impact cost                        */
    double  total_cost;         /* fill_price * qty + commission            */
    double  market_impact;      /* Estimated market impact (bps)            */
} ExecutionResult;

/* ========================================================================== */
/*  EXECUTION ENGINE                                                           */
/* ========================================================================== */

typedef struct {
    ExecutionParams params;

    /* Statistics */
    uint64_t    total_executions;
    double      total_commission;
    double      total_slippage_cost;
    double      total_volume_executed;
} ExecutionEngine;

/* ========================================================================== */
/*  API                                                                        */
/* ========================================================================== */

/**
 * Create execution engine with the given parameters.
 */
ExecutionEngine *execution_engine_create(ExecutionParams params);

/**
 * Create execution engine with default (realistic) parameters.
 */
ExecutionEngine *execution_engine_create_default(void);

/**
 * Destroy execution engine.
 */
void execution_engine_destroy(ExecutionEngine *engine);

/**
 * Simulate execution of a market order.
 * @param engine      Execution engine
 * @param side        BUY or SELL
 * @param quantity    Number of shares
 * @param market_price  Current market price
 * @param adv         Average daily volume (for impact calculation)
 * @return            Execution result with fill details
 */
ExecutionResult execution_simulate_market(ExecutionEngine *engine,
                                          OrderSide side, int quantity,
                                          double market_price, double adv);

/**
 * Simulate execution of a limit order.
 * @param limit_price  Limit price
 * @param market_price Current market price
 */
ExecutionResult execution_simulate_limit(ExecutionEngine *engine,
                                         OrderSide side, int quantity,
                                         double limit_price,
                                         double market_price, double adv);

/**
 * Calculate transaction cost estimate (without executing).
 */
double execution_estimate_cost(const ExecutionEngine *engine,
                               int quantity, double price);

/**
 * Get default execution parameters.
 */
ExecutionParams execution_default_params(void);

/**
 * Print execution engine statistics.
 */
void execution_engine_print_stats(const ExecutionEngine *engine);

#endif /* EXECUTION_ENGINE_H */
