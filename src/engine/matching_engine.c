/*
 * ============================================================================
 * File: matching_engine.c
 * Description: Price-Time Priority (FIFO) matching engine implementation.
 *
 *   Algorithm:
 *     Incoming BUY  → match against resting asks (lowest price first)
 *     Incoming SELL → match against resting bids (highest price first)
 *     At same price, oldest order fills first (time priority).
 *
 *   Supports: MARKET, LIMIT, STOP, STOP_LIMIT
 *   Time-in-Force: GTC, DAY, IOC, FOK
 * ============================================================================
 */

#include "../../include/engine/matching_engine.h"
#include "../../include/utils/logger.h"
#include "../../include/utils/timing.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ========================================================================== */
/*  CREATION / DESTRUCTION                                                     */
/* ========================================================================== */

MatchingEngine *matching_engine_create(void)
{
    MatchingEngine *engine = (MatchingEngine *)calloc(1, sizeof(MatchingEngine));
    if (!engine) return NULL;

    engine->order_pool = pool_create(sizeof(Order), POOL_DEFAULT_BLOCK_COUNT);
    engine->running = true;
    engine->num_symbols = 0;
    engine->stats.min_match_latency_ns = UINT64_MAX;

    return engine;
}

void matching_engine_destroy(MatchingEngine *engine)
{
    if (!engine) return;

    for (int i = 0; i < engine->num_symbols; i++) {
        if (engine->books[i]) {
            order_book_destroy(engine->books[i]);
        }
    }

    if (engine->order_pool) {
        pool_destroy(engine->order_pool);
    }

    free(engine);
}

bool matching_engine_add_symbol(MatchingEngine *engine, const char *symbol)
{
    if (!engine || engine->num_symbols >= MAX_SYMBOLS) return false;

    /* Check for duplicate */
    for (int i = 0; i < engine->num_symbols; i++) {
        if (strcmp(engine->symbols[i], symbol) == 0) return true;
    }

    engine->books[engine->num_symbols] = order_book_create(symbol);
    if (!engine->books[engine->num_symbols]) return false;

    strncpy(engine->symbols[engine->num_symbols], symbol, MAX_SYMBOL_LEN - 1);
    engine->num_symbols++;

    return true;
}

OrderBook *matching_engine_get_book(MatchingEngine *engine, const char *symbol)
{
    if (!engine) return NULL;

    for (int i = 0; i < engine->num_symbols; i++) {
        if (strcmp(engine->symbols[i], symbol) == 0) {
            return engine->books[i];
        }
    }
    return NULL;
}

/* ========================================================================== */
/*  CORE MATCHING LOGIC                                                        */
/* ========================================================================== */

/**
 * Match an incoming order against the opposite side of the book.
 * Returns number of fills generated.
 */
static int match_order(OrderBook *book, Order *incoming,
                       TradeExecution fills[], int max_fills)
{
    int num_fills = 0;

    /* Determine which side to match against */
    BookSide *opposite = (incoming->side == ORDER_BUY)
                       ? &book->asks : &book->bids;

    while (incoming->remaining_qty > 0
           && opposite->num_levels > 0
           && num_fills < max_fills)
    {
        PriceLevel *best_level = &opposite->levels[0];

        /* Check price compatibility */
        if (incoming->type == ORDER_LIMIT) {
            if (incoming->side == ORDER_BUY && incoming->price < best_level->price)
                break;  /* Buy limit below best ask — no match */
            if (incoming->side == ORDER_SELL && incoming->price > best_level->price)
                break;  /* Sell limit above best bid — no match */
        }

        /* Match against orders at this level (FIFO — head first) */
        while (incoming->remaining_qty > 0 && best_level->head != NULL) {
            Order *resting = best_level->head;

            /* Determine fill quantity */
            int fill_qty = (incoming->remaining_qty < resting->remaining_qty)
                         ? incoming->remaining_qty : resting->remaining_qty;
            double fill_price = resting->price;  /* Resting order's price */

            /* Apply fills */
            order_apply_fill(incoming, fill_qty, fill_price);
            order_apply_fill(resting, fill_qty, fill_price);

            /* Generate execution report */
            if (num_fills < max_fills) {
                TradeExecution *fill = &fills[num_fills++];
                fill->trade_id = trade_next_id();
                fill->price    = fill_price;
                fill->quantity = fill_qty;
                fill->timestamp_ns = timing_now_ns();
                strncpy(fill->symbol, book->symbol, MAX_SYMBOL_LEN - 1);

                if (incoming->side == ORDER_BUY) {
                    fill->buy_order_id  = incoming->order_id;
                    fill->sell_order_id = resting->order_id;
                } else {
                    fill->buy_order_id  = resting->order_id;
                    fill->sell_order_id = incoming->order_id;
                }
            }

            /* Remove filled resting order from queue */
            if (order_is_filled(resting)) {
                best_level->head = resting->next;
                if (best_level->head) {
                    best_level->head->prev = NULL;
                } else {
                    best_level->tail = NULL;
                }
                best_level->order_count--;
                best_level->total_quantity -= fill_qty;
                book->total_order_count--;
                book->stats.total_fills++;

                /* Don't free — caller may inspect */
            } else {
                /* Partially filled — update level quantity */
                best_level->total_quantity -= fill_qty;
            }
        }

        /* Remove empty price level */
        if (best_level->order_count == 0) {
            book_side_remove_level(opposite, 0);
        }
    }

    return num_fills;
}

/* ========================================================================== */
/*  ORDER SUBMISSION                                                           */
/* ========================================================================== */

bool matching_engine_submit(MatchingEngine *engine, Order *order,
                            TradeExecution fills[], int *num_fills)
{
    *num_fills = 0;

    if (!engine || !order) return false;

    /* Engine halted? */
    if (!engine->running) {
        order->status = ORDER_STATUS_REJECTED;
        strncpy(order->reject_reason, "Engine halted", MAX_REASON_LEN - 1);
        engine->stats.orders_rejected++;
        return false;
    }

    /* Find order book for symbol */
    OrderBook *book = matching_engine_get_book(engine, order->symbol);
    if (!book) {
        order->status = ORDER_STATUS_REJECTED;
        strncpy(order->reject_reason, "Unknown symbol", MAX_REASON_LEN - 1);
        engine->stats.orders_rejected++;
        return false;
    }

    uint64_t start_ns = timing_now_ns();
    engine->stats.orders_submitted++;

    /* FOK: check if entire quantity can be filled */
    if (order->tif == TIF_FOK) {
        BookSide *opposite = (order->side == ORDER_BUY) ? &book->asks : &book->bids;
        int available = 0;
        for (int i = 0; i < opposite->num_levels; i++) {
            /* Check price compatibility */
            if (order->type == ORDER_LIMIT) {
                if (order->side == ORDER_BUY && order->price < opposite->levels[i].price) break;
                if (order->side == ORDER_SELL && order->price > opposite->levels[i].price) break;
            }
            available += opposite->levels[i].total_quantity;
            if (available >= order->quantity) break;
        }
        if (available < order->quantity) {
            order->status = ORDER_STATUS_CANCELLED;
            strncpy(order->reject_reason, "FOK: insufficient liquidity", MAX_REASON_LEN - 1);
            return true;  /* Accepted but cancelled — normal FOK behavior */
        }
    }

    /* Attempt matching */
    if (order->type == ORDER_MARKET || order->type == ORDER_LIMIT) {
        *num_fills = match_order(book, order, fills, MAX_FILLS_PER_ORDER);
    }

    /* Post-match: handle unfilled remainder */
    if (order->remaining_qty > 0) {
        if (order->type == ORDER_MARKET || order->tif == TIF_IOC) {
            /* Market/IOC: cancel unfilled remainder */
            if (order->filled_qty > 0) {
                order->status = ORDER_STATUS_PARTIAL;
            } else {
                order->status = ORDER_STATUS_CANCELLED;
            }
        } else if (order->type == ORDER_LIMIT) {
            /* Limit GTC/DAY: rest in the book */
            order_book_add(book, order);
        }
    }

    /* Update statistics */
    if (*num_fills > 0) {
        engine->stats.orders_matched++;
        engine->stats.total_trades += *num_fills;

        for (int i = 0; i < *num_fills; i++) {
            engine->stats.total_volume += fills[i].quantity;
            engine->stats.total_notional += fills[i].price * fills[i].quantity;
        }
    }

    uint64_t latency = timing_elapsed_ns(start_ns);
    if (latency < engine->stats.min_match_latency_ns)
        engine->stats.min_match_latency_ns = latency;
    if (latency > engine->stats.max_match_latency_ns)
        engine->stats.max_match_latency_ns = latency;

    /* Running average */
    uint64_t n = engine->stats.orders_submitted;
    engine->stats.avg_match_latency_ns =
        ((n - 1) * engine->stats.avg_match_latency_ns + latency) / n;

    return true;
}

bool matching_engine_cancel(MatchingEngine *engine, const char *symbol,
                            uint64_t order_id)
{
    if (!engine) return false;

    OrderBook *book = matching_engine_get_book(engine, symbol);
    if (!book) return false;

    bool result = order_book_cancel(book, order_id);
    if (result) engine->stats.orders_cancelled++;
    return result;
}

/* ========================================================================== */
/*  ENGINE CONTROL                                                             */
/* ========================================================================== */

void matching_engine_halt(MatchingEngine *engine)
{
    if (engine) engine->running = false;
}

void matching_engine_resume(MatchingEngine *engine)
{
    if (engine) engine->running = true;
}

MatchingEngineStats matching_engine_get_stats(const MatchingEngine *engine)
{
    MatchingEngineStats empty = {0};
    return engine ? engine->stats : empty;
}

void matching_engine_print_stats(const MatchingEngine *engine)
{
    if (!engine) return;

    const MatchingEngineStats *s = &engine->stats;

    printf("\n");
    printf("  ╔══════════════════════════════════════════════════════════════╗\n");
    printf("  ║              MATCHING ENGINE STATISTICS                      ║\n");
    printf("  ╠══════════════════════════════════════════════════════════════╣\n");
    printf("  ║  Status:              %-10s                             ║\n",
           engine->running ? "RUNNING" : "HALTED");
    printf("  ║  Symbols:             %-10d                             ║\n",
           engine->num_symbols);
    printf("  ║  Orders Submitted:    %-10llu                             ║\n",
           (unsigned long long)s->orders_submitted);
    printf("  ║  Orders Matched:      %-10llu                             ║\n",
           (unsigned long long)s->orders_matched);
    printf("  ║  Orders Cancelled:    %-10llu                             ║\n",
           (unsigned long long)s->orders_cancelled);
    printf("  ║  Orders Rejected:     %-10llu                             ║\n",
           (unsigned long long)s->orders_rejected);
    printf("  ║  Total Trades:        %-10llu                             ║\n",
           (unsigned long long)s->total_trades);
    printf("  ║  Total Volume:        %-10llu shares                      ║\n",
           (unsigned long long)s->total_volume);
    printf("  ║  Total Notional:      $%-12.2f                           ║\n",
           s->total_notional);
    printf("  ╠══════════════════════════════════════════════════════════════╣\n");
    printf("  ║  Avg Latency:         %-8.2f us                           ║\n",
           s->avg_match_latency_ns / 1000.0);
    printf("  ║  Min Latency:         %-8.2f us                           ║\n",
           (s->min_match_latency_ns == UINT64_MAX ? 0 : s->min_match_latency_ns) / 1000.0);
    printf("  ║  Max Latency:         %-8.2f us                           ║\n",
           s->max_match_latency_ns / 1000.0);
    printf("  ╚══════════════════════════════════════════════════════════════╝\n");
    printf("\n");
}
