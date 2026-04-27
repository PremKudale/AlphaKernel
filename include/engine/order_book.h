/*
 * ============================================================================
 * File: order_book.h
 * Description: Level-3 Limit Order Book (LOB) implementation.
 *
 *   Bid side: price levels sorted descending (best bid = highest price)
 *   Ask side: price levels sorted ascending  (best ask = lowest price)
 *
 *   Each price level maintains a FIFO queue of orders (time priority).
 *   Price levels are stored in a sorted array for cache-friendly traversal,
 *   with O(log n) binary-search insertion and O(1) best-price access.
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#ifndef ORDER_BOOK_H
#define ORDER_BOOK_H

#include "order.h"
#include <stdbool.h>

/* ========================================================================== */
/*  CONSTANTS                                                                  */
/* ========================================================================== */

#define MAX_PRICE_LEVELS    2048    /* Max distinct price levels per side    */
#define MAX_BOOK_DEPTH      20      /* Default depth for display            */

/* ========================================================================== */
/*  PRICE LEVEL                                                                */
/* ========================================================================== */

/**
 * A single price level in the order book.
 * Contains a doubly-linked FIFO queue of orders at this price.
 */
typedef struct {
    double   price;
    int      order_count;       /* Number of orders at this level           */
    int      total_quantity;    /* Sum of remaining_qty across all orders   */
    Order   *head;              /* Front of FIFO queue (oldest order)       */
    Order   *tail;              /* Back of FIFO queue (newest order)        */
} PriceLevel;

/* ========================================================================== */
/*  BOOK SIDE                                                                  */
/* ========================================================================== */

/**
 * One side of the order book (bids or asks).
 * Price levels are kept in a sorted array.
 *   - Bids: sorted descending (index 0 = best bid = highest price)
 *   - Asks: sorted ascending  (index 0 = best ask = lowest price)
 */
typedef struct {
    PriceLevel  levels[MAX_PRICE_LEVELS];
    int         num_levels;
    bool        is_bid;         /* true = bid side, false = ask side        */
} BookSide;

/* ========================================================================== */
/*  ORDER BOOK                                                                 */
/* ========================================================================== */

typedef struct {
    uint64_t        total_orders;
    uint64_t        total_cancels;
    uint64_t        total_fills;
    uint64_t        total_trades;
} BookStats;

typedef struct {
    char        symbol[MAX_SYMBOL_LEN];
    BookSide    bids;
    BookSide    asks;
    int         total_order_count;
    BookStats   stats;
} OrderBook;

/* ========================================================================== */
/*  DEPTH SNAPSHOT (for display / market data)                                 */
/* ========================================================================== */

typedef struct {
    double  bid_prices[MAX_BOOK_DEPTH];
    int     bid_quantities[MAX_BOOK_DEPTH];
    int     bid_order_counts[MAX_BOOK_DEPTH];
    double  ask_prices[MAX_BOOK_DEPTH];
    int     ask_quantities[MAX_BOOK_DEPTH];
    int     ask_order_counts[MAX_BOOK_DEPTH];
    int     depth;
    double  spread;
    double  midpoint;
} DepthSnapshot;

/* ========================================================================== */
/*  API                                                                        */
/* ========================================================================== */

/**
 * Create a new order book for the given symbol.
 */
OrderBook *order_book_create(const char *symbol);

/**
 * Destroy an order book and all orders within it.
 */
void order_book_destroy(OrderBook *book);

/**
 * Add a limit order to the book (resting order).
 * @return true on success
 */
bool order_book_add(OrderBook *book, Order *order);

/**
 * Cancel an order by ID.  Removes it from its price level queue.
 * @return true if found and cancelled
 */
bool order_book_cancel(OrderBook *book, uint64_t order_id);

/**
 * Get best bid price.  Returns 0.0 if no bids.
 */
double order_book_best_bid(const OrderBook *book);

/**
 * Get best ask price.  Returns 0.0 if no asks.
 */
double order_book_best_ask(const OrderBook *book);

/**
 * Get bid-ask spread.
 */
double order_book_spread(const OrderBook *book);

/**
 * Get midpoint price.
 */
double order_book_midpoint(const OrderBook *book);

/**
 * Get best bid quantity (total shares at best bid).
 */
int order_book_best_bid_qty(const OrderBook *book);

/**
 * Get best ask quantity.
 */
int order_book_best_ask_qty(const OrderBook *book);

/**
 * Get a depth snapshot of the book.
 */
DepthSnapshot order_book_snapshot(const OrderBook *book, int depth);

/**
 * Print the order book to stdout (top N levels).
 */
void order_book_print(const OrderBook *book, int levels);

/**
 * Print detailed book statistics.
 */
void order_book_print_stats(const OrderBook *book);

/**
 * Get total number of active orders in the book.
 */
int order_book_order_count(const OrderBook *book);

/**
 * Remove all empty price levels (housekeeping).
 */
void order_book_compact(OrderBook *book);

/* ---- Internal helpers (exposed for testing) ----------------------------- */

PriceLevel *book_side_find_level(BookSide *side, double price);
PriceLevel *book_side_add_level(BookSide *side, double price);
void        book_side_remove_level(BookSide *side, int index);
void        price_level_add_order(PriceLevel *level, Order *order);
bool        price_level_remove_order(PriceLevel *level, uint64_t order_id);

#endif /* ORDER_BOOK_H */
