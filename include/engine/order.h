/*
 * ============================================================================
 * File: order.h
 * Description: Order types, lifecycle, and management for the trading engine.
 *              Supports Market, Limit, Stop, Stop-Limit orders with full
 *              time-in-force semantics (GTC, IOC, FOK, DAY).
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#ifndef ORDER_H
#define ORDER_H

#include <stdint.h>
#include <stdbool.h>

/* ========================================================================== */
/*  CONSTANTS                                                                  */
/* ========================================================================== */

#define MAX_SYMBOL_LEN  16
#define MAX_REASON_LEN  128

/* ========================================================================== */
/*  ENUMERATIONS                                                               */
/* ========================================================================== */

typedef enum {
    ORDER_MARKET,           /* Execute immediately at best available price   */
    ORDER_LIMIT,            /* Execute at limit price or better              */
    ORDER_STOP,             /* Triggers a market order when stop price hit   */
    ORDER_STOP_LIMIT,       /* Triggers a limit order when stop price hit    */
} OrderType;

typedef enum {
    ORDER_BUY,
    ORDER_SELL,
} OrderSide;

typedef enum {
    TIF_DAY,                /* Expires at end of session                     */
    TIF_GTC,                /* Good Till Cancel                              */
    TIF_IOC,                /* Immediate Or Cancel — fill what you can       */
    TIF_FOK,                /* Fill Or Kill — all or nothing                 */
} TimeInForce;

typedef enum {
    ORDER_STATUS_NEW,       /* Created but not yet submitted                 */
    ORDER_STATUS_ACCEPTED,  /* Accepted by matching engine                   */
    ORDER_STATUS_PARTIAL,   /* Partially filled                              */
    ORDER_STATUS_FILLED,    /* Completely filled                             */
    ORDER_STATUS_CANCELLED, /* Cancelled by user or system                   */
    ORDER_STATUS_REJECTED,  /* Rejected by risk checks                       */
    ORDER_STATUS_EXPIRED,   /* Expired (e.g. DAY order at session end)       */
} OrderStatus;

/* ========================================================================== */
/*  ORDER STRUCTURE                                                            */
/* ========================================================================== */

/**
 * Core order structure.
 *
 * Uses intrusive linked-list pointers (prev/next) so orders can live
 * in price-level queues without extra allocation.
 */
typedef struct Order {
    /* --- Identity ------------------------------------------------------- */
    uint64_t        order_id;
    char            symbol[MAX_SYMBOL_LEN];

    /* --- Parameters ----------------------------------------------------- */
    OrderType       type;
    OrderSide       side;
    TimeInForce     tif;
    double          price;              /* Limit price (0 for market)       */
    double          stop_price;         /* Stop trigger price               */
    int             quantity;           /* Original quantity                 */

    /* --- Fill tracking -------------------------------------------------- */
    int             filled_qty;         /* Cumulative filled quantity        */
    int             remaining_qty;      /* Remaining to fill                */
    double          avg_fill_price;     /* Volume-weighted average fill     */

    /* --- State ---------------------------------------------------------- */
    OrderStatus     status;
    uint64_t        create_time_ns;     /* Creation timestamp (ns)          */
    uint64_t        update_time_ns;     /* Last update timestamp (ns)       */
    char            reject_reason[MAX_REASON_LEN];

    /* --- Intrusive list pointers (for price-level queue) ----------------- */
    struct Order   *next;
    struct Order   *prev;
} Order;

/* ========================================================================== */
/*  TRADE EXECUTION REPORT                                                     */
/* ========================================================================== */

typedef struct {
    uint64_t    trade_id;
    uint64_t    buy_order_id;
    uint64_t    sell_order_id;
    char        symbol[MAX_SYMBOL_LEN];
    double      price;
    int         quantity;
    uint64_t    timestamp_ns;
} TradeExecution;

/* ========================================================================== */
/*  API                                                                        */
/* ========================================================================== */

/**
 * Create a new order with the given parameters.
 * Allocates from the heap (use pool_alloc in hot path).
 */
Order *order_create(const char *symbol, OrderType type, OrderSide side,
                    TimeInForce tif, double price, double stop_price,
                    int quantity);

/**
 * Apply a fill to an order, updating quantities and average price.
 */
void order_apply_fill(Order *order, int fill_qty, double fill_price);

/**
 * Cancel an order.
 */
void order_cancel(Order *order);

/**
 * Check if order is fully filled.
 */
bool order_is_filled(const Order *order);

/**
 * Check if order is still active (can receive fills).
 */
bool order_is_active(const Order *order);

/**
 * Get string representation of order type.
 */
const char *order_type_str(OrderType type);

/**
 * Get string representation of order side.
 */
const char *order_side_str(OrderSide side);

/**
 * Get string representation of time in force.
 */
const char *order_tif_str(TimeInForce tif);

/**
 * Get string representation of order status.
 */
const char *order_status_str(OrderStatus status);

/**
 * Print order details to stdout.
 */
void order_print(const Order *order);

/**
 * Free an order.
 */
void order_destroy(Order *order);

/**
 * Generate next unique order ID (thread-safe monotonic counter).
 */
uint64_t order_next_id(void);

/**
 * Generate next unique trade ID.
 */
uint64_t trade_next_id(void);

#endif /* ORDER_H */
