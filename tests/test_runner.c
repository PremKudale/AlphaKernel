/*
 * ============================================================================
 * File: test_runner.c
 * Description: Unit test suite for the algorithmic trading engine.
 *              Minimal framework — no external dependencies.
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#include "../data_structures.h"
#include "../include/core/memory_pool.h"
#include "../include/engine/order.h"
#include "../include/engine/order_book.h"
#include "../include/engine/matching_engine.h"
#include "../include/risk/risk_manager.h"
#include "../include/execution/execution_engine.h"
#include "../include/backtest/backtest_engine.h"
#include "../include/utils/logger.h"
#include "../include/utils/timing.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ========================================================================== */
/*  TEST FRAMEWORK                                                             */
/* ========================================================================== */

static int g_tests_run    = 0;
static int g_tests_passed = 0;
static int g_tests_failed = 0;

#define ASSERT(cond, msg) do { \
    g_tests_run++; \
    if (cond) { g_tests_passed++; } \
    else { g_tests_failed++; printf("    FAIL: %s (line %d)\n", msg, __LINE__); } \
} while(0)

#define ASSERT_EQ_INT(a, b, msg)    ASSERT((a) == (b), msg)
#define ASSERT_EQ_DBL(a, b, msg)    ASSERT(fabs((a) - (b)) < 0.001, msg)
#define ASSERT_NOT_NULL(p, msg)     ASSERT((p) != NULL, msg)
#define ASSERT_NULL(p, msg)         ASSERT((p) == NULL, msg)
#define ASSERT_TRUE(c, msg)         ASSERT((c), msg)
#define ASSERT_FALSE(c, msg)        ASSERT(!(c), msg)

#define TEST_SECTION(name) printf("\n  ── %s ──\n", name)

/* ========================================================================== */
/*  TEST: Memory Pool                                                          */
/* ========================================================================== */

static void test_memory_pool(void)
{
    TEST_SECTION("Memory Pool");

    MemoryPool *pool = pool_create(64, 100);
    ASSERT_NOT_NULL(pool, "pool_create returns non-NULL");

    void *p1 = pool_alloc(pool);
    ASSERT_NOT_NULL(p1, "First allocation succeeds");

    void *p2 = pool_alloc(pool);
    ASSERT_NOT_NULL(p2, "Second allocation succeeds");
    ASSERT_TRUE(p1 != p2, "Two allocations return different pointers");

    PoolStats s = pool_get_stats(pool);
    ASSERT_EQ_INT((int)s.used_blocks, 2, "2 blocks used after 2 allocs");

    pool_free(pool, p1);
    s = pool_get_stats(pool);
    ASSERT_EQ_INT((int)s.used_blocks, 1, "1 block used after 1 free");

    /* Exhaust pool: p2 is already allocated = 1 used, need 99 more */
    void *ptrs[100];
    for (int i = 0; i < 99; i++) {
        ptrs[i] = pool_alloc(pool);
    }
    void *overflow = pool_alloc(pool);
    ASSERT_NULL(overflow, "Pool returns NULL when exhausted");

    pool_reset(pool);
    s = pool_get_stats(pool);
    ASSERT_EQ_INT((int)s.used_blocks, 0, "Reset clears all blocks");

    pool_destroy(pool);
    printf("    Pool tests complete.\n");
}

/* ========================================================================== */
/*  TEST: Order                                                                */
/* ========================================================================== */

static void test_order(void)
{
    TEST_SECTION("Order");

    Order *o = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 150.0, 0, 100);
    ASSERT_NOT_NULL(o, "order_create returns non-NULL");
    ASSERT_EQ_INT(o->quantity, 100, "Quantity is 100");
    ASSERT_EQ_INT(o->remaining_qty, 100, "Remaining is 100");
    ASSERT_TRUE(o->status == ORDER_STATUS_NEW, "Status is NEW");
    ASSERT_TRUE(order_is_active(o), "New order is active");

    order_apply_fill(o, 30, 149.50);
    ASSERT_EQ_INT(o->filled_qty, 30, "Filled 30");
    ASSERT_EQ_INT(o->remaining_qty, 70, "Remaining 70");
    ASSERT_TRUE(o->status == ORDER_STATUS_PARTIAL, "Status is PARTIAL");
    ASSERT_EQ_DBL(o->avg_fill_price, 149.50, "Avg fill = 149.50");

    order_apply_fill(o, 70, 150.50);
    ASSERT_EQ_INT(o->filled_qty, 100, "Filled 100");
    ASSERT_EQ_INT(o->remaining_qty, 0, "Remaining 0");
    ASSERT_TRUE(o->status == ORDER_STATUS_FILLED, "Status is FILLED");
    ASSERT_TRUE(order_is_filled(o), "Order is filled");
    ASSERT_FALSE(order_is_active(o), "Filled order is not active");

    /* VWAP: (149.50*30 + 150.50*70) / 100 = 150.20 */
    ASSERT_EQ_DBL(o->avg_fill_price, 150.20, "VWAP fill price correct");

    order_destroy(o);
    printf("    Order tests complete.\n");
}

/* ========================================================================== */
/*  TEST: Order Book                                                           */
/* ========================================================================== */

static void test_order_book(void)
{
    TEST_SECTION("Order Book");

    OrderBook *book = order_book_create("AAPL");
    ASSERT_NOT_NULL(book, "order_book_create returns non-NULL");

    /* Add bid orders */
    Order *b1 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 100.0, 0, 50);
    Order *b2 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 99.50, 0, 30);
    Order *b3 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 100.0, 0, 20);
    order_book_add(book, b1);
    order_book_add(book, b2);
    order_book_add(book, b3);

    /* Add ask orders */
    Order *a1 = order_create("AAPL", ORDER_LIMIT, ORDER_SELL, TIF_GTC, 101.0, 0, 40);
    Order *a2 = order_create("AAPL", ORDER_LIMIT, ORDER_SELL, TIF_GTC, 101.50, 0, 60);
    order_book_add(book, a1);
    order_book_add(book, a2);

    ASSERT_EQ_DBL(order_book_best_bid(book), 100.0, "Best bid = 100.0");
    ASSERT_EQ_DBL(order_book_best_ask(book), 101.0, "Best ask = 101.0");
    ASSERT_EQ_DBL(order_book_spread(book), 1.0, "Spread = 1.0");
    ASSERT_EQ_DBL(order_book_midpoint(book), 100.5, "Midpoint = 100.5");

    /* Best bid qty: b1(50) + b3(20) at price 100.0 = 70 */
    ASSERT_EQ_INT(order_book_best_bid_qty(book), 70, "Best bid qty = 70");
    ASSERT_EQ_INT(order_book_best_ask_qty(book), 40, "Best ask qty = 40");
    ASSERT_EQ_INT(order_book_order_count(book), 5, "5 orders in book");

    /* Cancel an order */
    bool cancelled = order_book_cancel(book, b2->order_id);
    ASSERT_TRUE(cancelled, "Cancel succeeds");
    ASSERT_EQ_INT(order_book_order_count(book), 4, "4 orders after cancel");

    order_book_destroy(book);
    printf("    Order Book tests complete.\n");
}

/* ========================================================================== */
/*  TEST: Matching Engine                                                      */
/* ========================================================================== */

static void test_matching_engine(void)
{
    TEST_SECTION("Matching Engine");

    MatchingEngine *engine = matching_engine_create();
    ASSERT_NOT_NULL(engine, "Engine created");

    bool added = matching_engine_add_symbol(engine, "AAPL");
    ASSERT_TRUE(added, "Symbol added");

    TradeExecution fills[MAX_FILLS_PER_ORDER];
    int nf;

    /* Place resting sell @ 100 for 100 shares */
    Order *sell = order_create("AAPL", ORDER_LIMIT, ORDER_SELL, TIF_GTC, 100.0, 0, 100);
    matching_engine_submit(engine, sell, fills, &nf);
    ASSERT_EQ_INT(nf, 0, "Resting sell generates 0 fills");

    /* Place matching buy @ 100 for 50 shares */
    Order *buy = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 100.0, 0, 50);
    matching_engine_submit(engine, buy, fills, &nf);
    ASSERT_EQ_INT(nf, 1, "Matching buy generates 1 fill");
    ASSERT_EQ_INT(fills[0].quantity, 50, "Fill qty = 50");
    ASSERT_EQ_DBL(fills[0].price, 100.0, "Fill price = 100.0");

    /* Sell should be partially filled */
    ASSERT_EQ_INT(sell->filled_qty, 50, "Sell filled 50");
    ASSERT_EQ_INT(sell->remaining_qty, 50, "Sell remaining 50");

    /* Buy should be fully filled */
    ASSERT_TRUE(order_is_filled(buy), "Buy is fully filled");

    /* IOC: place buy for 200 @ 100 — should fill 50 and cancel rest */
    Order *ioc = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_IOC, 100.0, 0, 200);
    matching_engine_submit(engine, ioc, fills, &nf);
    ASSERT_EQ_INT(nf, 1, "IOC generates 1 fill");
    ASSERT_EQ_INT(fills[0].quantity, 50, "IOC fills remaining 50");
    ASSERT_EQ_INT(ioc->remaining_qty, 150, "IOC has 150 unfilled");

    MatchingEngineStats stats = matching_engine_get_stats(engine);
    ASSERT_EQ_INT((int)stats.total_trades, 2, "2 total trades");

    matching_engine_destroy(engine);
    printf("    Matching Engine tests complete.\n");
}

/* ========================================================================== */
/*  TEST: Risk Manager                                                         */
/* ========================================================================== */

static void test_risk_manager(void)
{
    TEST_SECTION("Risk Manager");

    RiskLimits limits = risk_default_limits();
    limits.max_order_quantity = 1000;
    limits.price_collar_pct = 5.0;
    RiskManager *rm = risk_manager_create(limits, 100000.0);
    ASSERT_NOT_NULL(rm, "Risk manager created");

    /* Normal order — pass */
    Order *o1 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 150.0, 0, 100);
    ASSERT_TRUE(risk_check_order(rm, o1, 150.0) == RISK_PASS, "Normal order passes");

    /* Size too large */
    Order *o2 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 150.0, 0, 5000);
    ASSERT_TRUE(risk_check_order(rm, o2, 150.0) == RISK_REJECT_SIZE, "Large order rejected");

    /* Price collar */
    Order *o3 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 200.0, 0, 100);
    ASSERT_TRUE(risk_check_order(rm, o3, 150.0) == RISK_REJECT_PRICE_COLLAR, "Price collar works");

    /* Kill switch */
    risk_activate_kill_switch(rm, "test");
    ASSERT_TRUE(risk_check_order(rm, o1, 150.0) == RISK_REJECT_KILL_SWITCH, "Kill switch blocks");
    risk_deactivate_kill_switch(rm);
    ASSERT_TRUE(risk_check_order(rm, o1, 150.0) == RISK_PASS, "Kill switch deactivated");

    order_destroy(o1);
    order_destroy(o2);
    order_destroy(o3);
    risk_manager_destroy(rm);
    printf("    Risk Manager tests complete.\n");
}

/* ========================================================================== */
/*  TEST: Statistics                                                           */
/* ========================================================================== */

static void test_statistics(void)
{
    TEST_SECTION("Statistics");

    double data[] = {10.0, 20.0, 30.0, 40.0, 50.0};
    ASSERT_EQ_DBL(calculate_mean(data, 5), 30.0, "Mean = 30.0");

    double var = calculate_variance(data, 5);
    ASSERT_EQ_DBL(var, 250.0, "Variance = 250.0");

    double std = calculate_std_dev(data, 5);
    ASSERT_TRUE(fabs(std - 15.811) < 0.01, "StdDev ~ 15.811");

    double d1[] = {1, 2, 3, 4, 5};
    double d2[] = {2, 4, 6, 8, 10};
    double corr = calculate_correlation(d1, d2, 5);
    ASSERT_EQ_DBL(corr, 1.0, "Perfect positive correlation = 1.0");

    printf("    Statistics tests complete.\n");
}

/* ========================================================================== */
/*  TEST: Timing                                                               */
/* ========================================================================== */

static void test_timing(void)
{
    TEST_SECTION("Timing");

    uint64_t t1 = timing_now_ns();
    ASSERT_TRUE(t1 > 0, "timing_now_ns returns > 0");

    uint64_t t2 = timing_now_ns();
    ASSERT_TRUE(t2 >= t1, "Monotonic: t2 >= t1");

    LatencyHistogram h;
    histogram_init(&h, 1000000); /* 1ms max */
    histogram_record(&h, 500);
    histogram_record(&h, 1000);
    histogram_record(&h, 1500);
    ASSERT_EQ_INT((int)h.count, 3, "Histogram count = 3");
    ASSERT_EQ_INT((int)h.min_ns, 500, "Histogram min = 500ns");
    ASSERT_EQ_INT((int)h.max_ns, 1500, "Histogram max = 1500ns");

    printf("    Timing tests complete.\n");
}

/* ========================================================================== */
/*  MAIN                                                                       */
/* ========================================================================== */

int main(void)
{
    printf("\n");
    printf("  ╔══════════════════════════════════════════════════════════════╗\n");
    printf("  ║          ALGORITHMIC TRADING ENGINE — TEST SUITE             ║\n");
    printf("  ╚══════════════════════════════════════════════════════════════╝\n");

    test_memory_pool();
    test_order();
    test_order_book();
    test_matching_engine();
    test_risk_manager();
    test_statistics();
    test_timing();

    printf("\n  ══════════════════════════════════════════════════════════════\n");
    printf("  Results: %d tests run, %d passed, %d failed\n",
           g_tests_run, g_tests_passed, g_tests_failed);
    printf("  ══════════════════════════════════════════════════════════════\n\n");

    return (g_tests_failed > 0) ? 1 : 0;
}
