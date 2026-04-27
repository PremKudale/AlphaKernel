/*
 * ============================================================================
 * File: matching_engine.h
 * Description: Price-Time Priority (FIFO) order matching engine.
 *
 *   The matching engine is the heart of any electronic trading system.
 *   It receives incoming orders, attempts to match them against resting
 *   orders in the order book, and produces trade execution reports.
 *
 *   Matching algorithm:
 *     1. Incoming BUY:  match against asks, lowest price first (price priority)
 *        At same price, match against oldest order first (time priority)
 *     2. Incoming SELL: match against bids, highest price first
 *     3. If order is not fully filled, rest remainder in the book (LIMIT)
 *        or cancel remainder (IOC/Market)
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#ifndef MATCHING_ENGINE_H
#define MATCHING_ENGINE_H

#include "order.h"
#include "order_book.h"
#include "../core/memory_pool.h"

/* ========================================================================== */
/*  CONSTANTS                                                                  */
/* ========================================================================== */

#define MAX_FILLS_PER_ORDER   256  /* Max partial fills from one submission  */
#define MAX_SYMBOLS           64   /* Max tradable instruments               */

/* ========================================================================== */
/*  ENGINE STATISTICS                                                          */
/* ========================================================================== */

typedef struct {
    uint64_t    orders_submitted;
    uint64_t    orders_matched;
    uint64_t    orders_cancelled;
    uint64_t    orders_rejected;
    uint64_t    total_trades;
    uint64_t    total_volume;
    double      total_notional;
    uint64_t    avg_match_latency_ns;   /* Average matching latency         */
    uint64_t    min_match_latency_ns;
    uint64_t    max_match_latency_ns;
} MatchingEngineStats;

/* ========================================================================== */
/*  MATCHING ENGINE                                                            */
/* ========================================================================== */

typedef struct {
    OrderBook          *books[MAX_SYMBOLS];
    char                symbols[MAX_SYMBOLS][MAX_SYMBOL_LEN];
    int                 num_symbols;
    MemoryPool         *order_pool;         /* Pool for Order allocations    */
    MatchingEngineStats stats;
    bool                running;            /* Engine is accepting orders    */
} MatchingEngine;

/* ========================================================================== */
/*  API                                                                        */
/* ========================================================================== */

/**
 * Create a new matching engine.
 */
MatchingEngine *matching_engine_create(void);

/**
 * Destroy the matching engine and all its order books.
 */
void matching_engine_destroy(MatchingEngine *engine);

/**
 * Register a tradable symbol (creates its order book).
 * @return true on success
 */
bool matching_engine_add_symbol(MatchingEngine *engine, const char *symbol);

/**
 * Submit an order to the matching engine.
 *
 * The engine will:
 *   1. Validate the order
 *   2. Attempt to match against resting orders
 *   3. Return fills (trade executions)
 *   4. Rest any unfilled portion in the book (if LIMIT + GTC/DAY)
 *
 * @param engine     The matching engine
 * @param order      The order to submit (engine takes ownership)
 * @param fills      Output array of trade executions (caller provides buffer)
 * @param num_fills  Output: number of fills generated
 * @return           true if order was accepted (even if not filled)
 */
bool matching_engine_submit(MatchingEngine *engine, Order *order,
                            TradeExecution fills[], int *num_fills);

/**
 * Cancel an order by symbol and order ID.
 * @return true if order was found and cancelled
 */
bool matching_engine_cancel(MatchingEngine *engine, const char *symbol,
                            uint64_t order_id);

/**
 * Get the order book for a symbol.
 * @return Pointer to order book, or NULL if symbol not found
 */
OrderBook *matching_engine_get_book(MatchingEngine *engine, const char *symbol);

/**
 * Get engine statistics.
 */
MatchingEngineStats matching_engine_get_stats(const MatchingEngine *engine);

/**
 * Print engine statistics to stdout.
 */
void matching_engine_print_stats(const MatchingEngine *engine);

/**
 * Halt the engine (reject all new orders).
 */
void matching_engine_halt(MatchingEngine *engine);

/**
 * Resume the engine after a halt.
 */
void matching_engine_resume(MatchingEngine *engine);

#endif /* MATCHING_ENGINE_H */
