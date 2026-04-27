/*
 * ============================================================================
 * File: order.c
 * Description: Order lifecycle management implementation.
 * ============================================================================
 */

#include "../../include/engine/order.h"
#include "../../include/utils/timing.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ========================================================================== */
/*  ID GENERATORS                                                              */
/* ========================================================================== */

static uint64_t g_next_order_id = 1;
static uint64_t g_next_trade_id = 1;

uint64_t order_next_id(void)
{
    return g_next_order_id++;
}

uint64_t trade_next_id(void)
{
    return g_next_trade_id++;
}

/* ========================================================================== */
/*  ORDER CREATION / DESTRUCTION                                               */
/* ========================================================================== */

Order *order_create(const char *symbol, OrderType type, OrderSide side,
                    TimeInForce tif, double price, double stop_price,
                    int quantity)
{
    Order *order = (Order *)calloc(1, sizeof(Order));
    if (!order) return NULL;

    order->order_id      = order_next_id();
    strncpy(order->symbol, symbol, MAX_SYMBOL_LEN - 1);
    order->type          = type;
    order->side          = side;
    order->tif           = tif;
    order->price         = price;
    order->stop_price    = stop_price;
    order->quantity      = quantity;
    order->filled_qty    = 0;
    order->remaining_qty = quantity;
    order->avg_fill_price = 0.0;
    order->status        = ORDER_STATUS_NEW;
    order->create_time_ns = timing_now_ns();
    order->update_time_ns = order->create_time_ns;
    order->next          = NULL;
    order->prev          = NULL;

    return order;
}

void order_destroy(Order *order)
{
    if (order) free(order);
}

/* ========================================================================== */
/*  ORDER OPERATIONS                                                           */
/* ========================================================================== */

void order_apply_fill(Order *order, int fill_qty, double fill_price)
{
    if (!order || fill_qty <= 0) return;

    /* Update VWAP fill price */
    double total_filled_value = order->avg_fill_price * order->filled_qty
                              + fill_price * fill_qty;
    order->filled_qty += fill_qty;
    order->remaining_qty -= fill_qty;
    order->avg_fill_price = total_filled_value / order->filled_qty;

    /* Update status */
    if (order->remaining_qty <= 0) {
        order->remaining_qty = 0;
        order->status = ORDER_STATUS_FILLED;
    } else {
        order->status = ORDER_STATUS_PARTIAL;
    }

    order->update_time_ns = timing_now_ns();
}

void order_cancel(Order *order)
{
    if (!order) return;
    if (order->status == ORDER_STATUS_FILLED) return;  /* Can't cancel filled */
    order->status = ORDER_STATUS_CANCELLED;
    order->update_time_ns = timing_now_ns();
}

bool order_is_filled(const Order *order)
{
    return order && order->status == ORDER_STATUS_FILLED;
}

bool order_is_active(const Order *order)
{
    if (!order) return false;
    return order->status == ORDER_STATUS_NEW
        || order->status == ORDER_STATUS_ACCEPTED
        || order->status == ORDER_STATUS_PARTIAL;
}

/* ========================================================================== */
/*  STRING REPRESENTATIONS                                                     */
/* ========================================================================== */

const char *order_type_str(OrderType type)
{
    switch (type) {
        case ORDER_MARKET:     return "MARKET";
        case ORDER_LIMIT:      return "LIMIT";
        case ORDER_STOP:       return "STOP";
        case ORDER_STOP_LIMIT: return "STOP_LIMIT";
        default:               return "UNKNOWN";
    }
}

const char *order_side_str(OrderSide side)
{
    switch (side) {
        case ORDER_BUY:  return "BUY";
        case ORDER_SELL: return "SELL";
        default:         return "???";
    }
}

const char *order_tif_str(TimeInForce tif)
{
    switch (tif) {
        case TIF_DAY: return "DAY";
        case TIF_GTC: return "GTC";
        case TIF_IOC: return "IOC";
        case TIF_FOK: return "FOK";
        default:      return "???";
    }
}

const char *order_status_str(OrderStatus status)
{
    switch (status) {
        case ORDER_STATUS_NEW:       return "NEW";
        case ORDER_STATUS_ACCEPTED:  return "ACCEPTED";
        case ORDER_STATUS_PARTIAL:   return "PARTIAL";
        case ORDER_STATUS_FILLED:    return "FILLED";
        case ORDER_STATUS_CANCELLED: return "CANCELLED";
        case ORDER_STATUS_REJECTED:  return "REJECTED";
        case ORDER_STATUS_EXPIRED:   return "EXPIRED";
        default:                     return "UNKNOWN";
    }
}

void order_print(const Order *order)
{
    if (!order) return;

    printf("  Order #%-8llu | %-4s %-6s %-10s | "
           "Qty: %d/%d | Price: $%.2f | Status: %s",
           (unsigned long long)order->order_id,
           order_side_str(order->side),
           order_type_str(order->type),
           order->symbol,
           order->filled_qty, order->quantity,
           order->price,
           order_status_str(order->status));

    if (order->filled_qty > 0) {
        printf(" | AvgFill: $%.2f", order->avg_fill_price);
    }
    printf("\n");
}
