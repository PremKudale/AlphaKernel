/*
 * ============================================================================
 * File: order_book.c
 * Description: Level-3 Limit Order Book implementation.
 *
 *   Price levels stored in sorted arrays for cache-friendly access.
 *   Binary search for level lookup: O(log n).
 *   Best price access: O(1) (index 0).
 *   Order queue at each level: doubly-linked list, O(1) add/remove.
 * ============================================================================
 */

#include "../../include/engine/order_book.h"
#include "../../include/utils/logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ========================================================================== */
/*  ORDER BOOK CREATION / DESTRUCTION                                          */
/* ========================================================================== */

OrderBook *order_book_create(const char *symbol)
{
    OrderBook *book = (OrderBook *)calloc(1, sizeof(OrderBook));
    if (!book) return NULL;

    strncpy(book->symbol, symbol, MAX_SYMBOL_LEN - 1);
    book->bids.is_bid = true;
    book->bids.num_levels = 0;
    book->asks.is_bid = false;
    book->asks.num_levels = 0;
    book->total_order_count = 0;

    return book;
}

void order_book_destroy(OrderBook *book)
{
    if (!book) return;

    /* Free all orders on bid side */
    for (int i = 0; i < book->bids.num_levels; i++) {
        Order *o = book->bids.levels[i].head;
        while (o) {
            Order *next = o->next;
            order_destroy(o);
            o = next;
        }
    }
    /* Free all orders on ask side */
    for (int i = 0; i < book->asks.num_levels; i++) {
        Order *o = book->asks.levels[i].head;
        while (o) {
            Order *next = o->next;
            order_destroy(o);
            o = next;
        }
    }
    free(book);
}

/* ========================================================================== */
/*  PRICE LEVEL OPERATIONS                                                     */
/* ========================================================================== */

/**
 * Binary search for a price level in a book side.
 * Bids: sorted descending.  Asks: sorted ascending.
 */
PriceLevel *book_side_find_level(BookSide *side, double price)
{
    int lo = 0, hi = side->num_levels - 1;

    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        double diff = side->levels[mid].price - price;

        if (fabs(diff) < 1e-9) {
            return &side->levels[mid];
        }

        if (side->is_bid) {
            /* Descending order */
            if (side->levels[mid].price > price) lo = mid + 1;
            else hi = mid - 1;
        } else {
            /* Ascending order */
            if (side->levels[mid].price < price) lo = mid + 1;
            else hi = mid - 1;
        }
    }

    return NULL;
}

/**
 * Insert a new price level at the correct sorted position.
 * Returns pointer to the new level.
 */
PriceLevel *book_side_add_level(BookSide *side, double price)
{
    if (side->num_levels >= MAX_PRICE_LEVELS) return NULL;

    /* Find insertion point */
    int insert_pos = side->num_levels;
    for (int i = 0; i < side->num_levels; i++) {
        if (side->is_bid) {
            if (price > side->levels[i].price) { insert_pos = i; break; }
        } else {
            if (price < side->levels[i].price) { insert_pos = i; break; }
        }
    }

    /* Shift elements to make room */
    for (int i = side->num_levels; i > insert_pos; i--) {
        side->levels[i] = side->levels[i - 1];
    }

    /* Initialize new level */
    PriceLevel *level = &side->levels[insert_pos];
    level->price = price;
    level->order_count = 0;
    level->total_quantity = 0;
    level->head = NULL;
    level->tail = NULL;
    side->num_levels++;

    return level;
}

void book_side_remove_level(BookSide *side, int index)
{
    if (index < 0 || index >= side->num_levels) return;

    for (int i = index; i < side->num_levels - 1; i++) {
        side->levels[i] = side->levels[i + 1];
    }
    side->num_levels--;
}

/**
 * Add an order to the tail of a price level's FIFO queue.
 */
void price_level_add_order(PriceLevel *level, Order *order)
{
    order->prev = level->tail;
    order->next = NULL;

    if (level->tail) {
        level->tail->next = order;
    } else {
        level->head = order;
    }
    level->tail = order;
    level->order_count++;
    level->total_quantity += order->remaining_qty;
}

/**
 * Remove an order from a price level's queue.
 */
bool price_level_remove_order(PriceLevel *level, uint64_t order_id)
{
    Order *o = level->head;
    while (o) {
        if (o->order_id == order_id) {
            /* Unlink from doubly-linked list */
            if (o->prev) o->prev->next = o->next;
            else level->head = o->next;

            if (o->next) o->next->prev = o->prev;
            else level->tail = o->prev;

            level->order_count--;
            level->total_quantity -= o->remaining_qty;
            return true;
        }
        o = o->next;
    }
    return false;
}

/* ========================================================================== */
/*  ORDER BOOK OPERATIONS                                                      */
/* ========================================================================== */

bool order_book_add(OrderBook *book, Order *order)
{
    if (!book || !order) return false;

    BookSide *side = (order->side == ORDER_BUY) ? &book->bids : &book->asks;

    /* Find or create price level */
    PriceLevel *level = book_side_find_level(side, order->price);
    if (!level) {
        level = book_side_add_level(side, order->price);
        if (!level) return false;
    }

    /* Add order to level's FIFO queue */
    price_level_add_order(level, order);
    order->status = ORDER_STATUS_ACCEPTED;
    book->total_order_count++;
    book->stats.total_orders++;

    return true;
}

bool order_book_cancel(OrderBook *book, uint64_t order_id)
{
    if (!book) return false;

    /* Search both sides */
    for (int s = 0; s < 2; s++) {
        BookSide *side = (s == 0) ? &book->bids : &book->asks;
        for (int i = 0; i < side->num_levels; i++) {
            if (price_level_remove_order(&side->levels[i], order_id)) {
                /* Remove empty level */
                if (side->levels[i].order_count == 0) {
                    book_side_remove_level(side, i);
                }
                book->total_order_count--;
                book->stats.total_cancels++;
                return true;
            }
        }
    }

    return false;
}

/* ========================================================================== */
/*  MARKET DATA QUERIES                                                        */
/* ========================================================================== */

double order_book_best_bid(const OrderBook *book)
{
    if (!book || book->bids.num_levels == 0) return 0.0;
    return book->bids.levels[0].price;
}

double order_book_best_ask(const OrderBook *book)
{
    if (!book || book->asks.num_levels == 0) return 0.0;
    return book->asks.levels[0].price;
}

double order_book_spread(const OrderBook *book)
{
    double bid = order_book_best_bid(book);
    double ask = order_book_best_ask(book);
    if (bid == 0.0 || ask == 0.0) return 0.0;
    return ask - bid;
}

double order_book_midpoint(const OrderBook *book)
{
    double bid = order_book_best_bid(book);
    double ask = order_book_best_ask(book);
    if (bid == 0.0 || ask == 0.0) return 0.0;
    return (bid + ask) / 2.0;
}

int order_book_best_bid_qty(const OrderBook *book)
{
    if (!book || book->bids.num_levels == 0) return 0;
    return book->bids.levels[0].total_quantity;
}

int order_book_best_ask_qty(const OrderBook *book)
{
    if (!book || book->asks.num_levels == 0) return 0;
    return book->asks.levels[0].total_quantity;
}

int order_book_order_count(const OrderBook *book)
{
    return book ? book->total_order_count : 0;
}

DepthSnapshot order_book_snapshot(const OrderBook *book, int depth)
{
    DepthSnapshot snap = {0};
    if (!book) return snap;
    if (depth > MAX_BOOK_DEPTH) depth = MAX_BOOK_DEPTH;

    int bid_levels = (book->bids.num_levels < depth) ? book->bids.num_levels : depth;
    int ask_levels = (book->asks.num_levels < depth) ? book->asks.num_levels : depth;

    for (int i = 0; i < bid_levels; i++) {
        snap.bid_prices[i]       = book->bids.levels[i].price;
        snap.bid_quantities[i]   = book->bids.levels[i].total_quantity;
        snap.bid_order_counts[i] = book->bids.levels[i].order_count;
    }
    for (int i = 0; i < ask_levels; i++) {
        snap.ask_prices[i]       = book->asks.levels[i].price;
        snap.ask_quantities[i]   = book->asks.levels[i].total_quantity;
        snap.ask_order_counts[i] = book->asks.levels[i].order_count;
    }

    snap.depth    = (bid_levels > ask_levels) ? bid_levels : ask_levels;
    snap.spread   = order_book_spread(book);
    snap.midpoint = order_book_midpoint(book);

    return snap;
}

/* ========================================================================== */
/*  DISPLAY                                                                    */
/* ========================================================================== */

void order_book_print(const OrderBook *book, int levels)
{
    if (!book) return;
    if (levels <= 0) levels = 10;

    int bid_n = (book->bids.num_levels < levels) ? book->bids.num_levels : levels;
    int ask_n = (book->asks.num_levels < levels) ? book->asks.num_levels : levels;

    printf("\n");
    printf("  ╔══════════════════════════════════════════════════════════════╗\n");
    printf("  ║              ORDER BOOK: %-10s                          ║\n", book->symbol);
    printf("  ╠══════════════════════════════════════════════════════════════╣\n");
    printf("  ║  %-6s  %10s  %8s  ║  %-8s  %10s  %6s  ║\n",
           "BID #", "BID QTY", "BID PX", "ASK PX", "ASK QTY", "ASK #");
    printf("  ╠══════════════════════════════════════════════════════════════╣\n");

    int max_lines = (bid_n > ask_n) ? bid_n : ask_n;
    for (int i = 0; i < max_lines; i++) {
        printf("  ║  ");

        if (i < bid_n) {
            printf("%-6d  %10d  %8.2f",
                   book->bids.levels[i].order_count,
                   book->bids.levels[i].total_quantity,
                   book->bids.levels[i].price);
        } else {
            printf("%-6s  %10s  %8s", "", "", "");
        }

        printf("  ║  ");

        if (i < ask_n) {
            printf("%-8.2f  %10d  %6d",
                   book->asks.levels[i].price,
                   book->asks.levels[i].total_quantity,
                   book->asks.levels[i].order_count);
        } else {
            printf("%-8s  %10s  %6s", "", "", "");
        }

        printf("  ║\n");
    }

    printf("  ╠══════════════════════════════════════════════════════════════╣\n");
    printf("  ║  Spread: $%-8.4f    Midpoint: $%-10.2f  Orders: %-6d ║\n",
           order_book_spread(book), order_book_midpoint(book),
           book->total_order_count);
    printf("  ╚══════════════════════════════════════════════════════════════╝\n");
    printf("\n");
}

void order_book_print_stats(const OrderBook *book)
{
    if (!book) return;

    printf("\n  Order Book Statistics: %s\n", book->symbol);
    printf("  ──────────────────────────────────────\n");
    printf("  Total Orders Added:    %llu\n", (unsigned long long)book->stats.total_orders);
    printf("  Total Cancels:         %llu\n", (unsigned long long)book->stats.total_cancels);
    printf("  Active Orders:         %d\n", book->total_order_count);
    printf("  Bid Levels:            %d\n", book->bids.num_levels);
    printf("  Ask Levels:            %d\n", book->asks.num_levels);
    printf("  Best Bid:              $%.2f\n", order_book_best_bid(book));
    printf("  Best Ask:              $%.2f\n", order_book_best_ask(book));
    printf("  Spread:                $%.4f\n", order_book_spread(book));
    printf("\n");
}

void order_book_compact(OrderBook *book)
{
    if (!book) return;

    /* Remove empty levels from bids */
    for (int i = book->bids.num_levels - 1; i >= 0; i--) {
        if (book->bids.levels[i].order_count == 0) {
            book_side_remove_level(&book->bids, i);
        }
    }
    /* Remove empty levels from asks */
    for (int i = book->asks.num_levels - 1; i >= 0; i--) {
        if (book->asks.levels[i].order_count == 0) {
            book_side_remove_level(&book->asks, i);
        }
    }
}
