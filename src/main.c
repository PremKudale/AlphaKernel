/*
 * ============================================================================
 *
 *     ALGORITHMIC TRADING ENGINE — Main Application
 *
 *     A low-level, high-performance trading system written entirely in C.
 *     Features: Order Book, Matching Engine, Risk Management, Backtesting,
 *     Portfolio Optimization, and Technical Analysis.
 *
 *     Author: Prem Kudale
 *
 * ============================================================================
 */

/* === Existing modules (root-level includes) ============================== */
#include "../data_structures.h"
#include "../market_data.h"
#include "../indicators.h"
#include "../strategies.h"
#include "../portfolio_optimizer.h"

/* === New engine modules =================================================== */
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
#include <time.h>

/* ========================================================================== */
/*  CONSTANTS                                                                  */
/* ========================================================================== */

#define INITIAL_CAPITAL  100000.0
#define NUM_STOCKS       5
#define ANALYSIS_PERIOD  252

static const char *STOCK_SYMBOLS[]  = {"AAPL", "GOOGL", "MSFT", "AMZN", "TSLA"};
static const char *STOCK_FILES[]    = {
    "data/AAPL.csv", "data/GOOGL.csv", "data/MSFT.csv",
    "data/AMZN.csv", "data/TSLA.csv"
};

/* ========================================================================== */
/*  BANNER & MENU                                                             */
/* ========================================================================== */

static void print_banner(void)
{
    printf("\n");
    printf("  ╔══════════════════════════════════════════════════════════════════╗\n");
    printf("  ║                                                                  ║\n");
    printf("  ║      █████╗ ██╗      ██████╗  ██████╗ ████████╗██████╗           ║\n");
    printf("  ║     ██╔══██╗██║     ██╔════╝ ██╔═══██╗╚══██╔══╝██╔══██╗          ║\n");
    printf("  ║     ███████║██║     ██║  ███╗██║   ██║   ██║   ██████╔╝          ║\n");
    printf("  ║     ██╔══██║██║     ██║   ██║██║   ██║   ██║   ██╔══██╗          ║\n");
    printf("  ║     ██║  ██║███████╗╚██████╔╝╚██████╔╝   ██║   ██║  ██║          ║\n");
    printf("  ║     ╚═╝  ╚═╝╚══════╝ ╚═════╝  ╚═════╝    ╚═╝   ╚═╝  ╚═╝         ║\n");
    printf("  ║                                                                  ║\n");
    printf("  ║          ALGORITHMIC TRADING ENGINE  v2.0                         ║\n");
    printf("  ║          Low-Latency C Implementation                            ║\n");
    printf("  ║                                                                  ║\n");
    printf("  ╚══════════════════════════════════════════════════════════════════╝\n");
    printf("\n");
}

static void print_menu(void)
{
    printf("\n");
    printf("  ┌──────────────────────────────────────────────────────────────────┐\n");
    printf("  │                          MAIN MENU                               │\n");
    printf("  ├──────────────────────────────────────────────────────────────────┤\n");
    printf("  │                                                                  │\n");
    printf("  │  DATA & ANALYSIS                                                 │\n");
    printf("  │    1.  Generate Sample Market Data                               │\n");
    printf("  │    2.  Load Stock Data & Technical Indicators                    │\n");
    printf("  │    3.  Compare All Stocks                                        │\n");
    printf("  │                                                                  │\n");
    printf("  │  TRADING ENGINE                                                  │\n");
    printf("  │    4.  Order Book & Matching Engine Demo                         │\n");
    printf("  │    5.  Risk Management Demo                                      │\n");
    printf("  │    6.  Memory Pool Performance Test                              │\n");
    printf("  │                                                                  │\n");
    printf("  │  STRATEGIES & BACKTESTING                                        │\n");
    printf("  │    7.  Execute Trading Strategies                                │\n");
    printf("  │    8.  Backtest with Full Analytics                              │\n");
    printf("  │                                                                  │\n");
    printf("  │  PORTFOLIO                                                       │\n");
    printf("  │    9.  Optimize Portfolio (Dynamic Programming)                  │\n");
    printf("  │   10.  Optimize Portfolio (Greedy / Sharpe)                      │\n");
    printf("  │                                                                  │\n");
    printf("  │  SYSTEM                                                          │\n");
    printf("  │   11.  Full System Demonstration                                 │\n");
    printf("  │    0.  Exit                                                      │\n");
    printf("  │                                                                  │\n");
    printf("  └──────────────────────────────────────────────────────────────────┘\n");
    printf("\n  Select option: ");
}

/* ========================================================================== */
/*  DEMO 1 — Generate Data                                                     */
/* ========================================================================== */

static void demo_generate_data(void)
{
    printf("\n  === GENERATING SAMPLE MARKET DATA ===\n\n");
    for (int i = 0; i < NUM_STOCKS; i++) {
        generate_sample_data(STOCK_SYMBOLS[i], STOCK_FILES[i], 500);
    }
    printf("\n  >> Sample data generated for %d stocks.\n", NUM_STOCKS);
}

/* ========================================================================== */
/*  DEMO 2 — Load Data & Indicators                                            */
/* ========================================================================== */

static MarketData *demo_load_data(void)
{
    printf("\n  === LOADING STOCK DATA ===\n\n");

    MarketData *market = create_market_data();
    if (!market) { printf("  Error: create_market_data failed\n"); return NULL; }

    for (int i = 0; i < NUM_STOCKS; i++) {
        if (!load_stock_from_csv(market, STOCK_SYMBOLS[i], STOCK_FILES[i])) {
            printf("  Warning: Failed to load %s\n", STOCK_SYMBOLS[i]);
        }
    }

    Stock *stock = get_stock_data(market, "AAPL");
    if (stock) {
        print_stock_statistics(stock);
        print_indicator_summary(stock);
    }

    return market;
}

/* ========================================================================== */
/*  DEMO 3 — Compare Stocks                                                    */
/* ========================================================================== */

static void demo_compare(MarketData *market)
{
    if (!market) { printf("  Error: Load data first (option 2)\n"); return; }

    Stock *stocks[NUM_STOCKS];
    for (int i = 0; i < NUM_STOCKS; i++)
        stocks[i] = get_stock_data(market, STOCK_SYMBOLS[i]);

    print_stock_comparison(stocks, NUM_STOCKS);
}

/* ========================================================================== */
/*  DEMO 4 — Order Book & Matching Engine                                      */
/* ========================================================================== */

static void demo_order_book(void)
{
    printf("\n  === ORDER BOOK & MATCHING ENGINE DEMO ===\n");

    MatchingEngine *engine = matching_engine_create();
    matching_engine_add_symbol(engine, "AAPL");

    printf("\n  Submitting resting limit orders to build the book...\n");

    /* Build a realistic order book */
    double mid = 175.00;
    TradeExecution fills[MAX_FILLS_PER_ORDER];
    int nf;

    /* Ask side (sell orders) */
    for (int i = 0; i < 8; i++) {
        double px = mid + 0.05 + i * 0.10;
        int qty = 100 + (rand() % 400);
        Order *o = order_create("AAPL", ORDER_LIMIT, ORDER_SELL, TIF_GTC, px, 0, qty);
        matching_engine_submit(engine, o, fills, &nf);
    }

    /* Bid side (buy orders) */
    for (int i = 0; i < 8; i++) {
        double px = mid - 0.05 - i * 0.10;
        int qty = 100 + (rand() % 400);
        Order *o = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, px, 0, qty);
        matching_engine_submit(engine, o, fills, &nf);
    }

    OrderBook *book = matching_engine_get_book(engine, "AAPL");
    order_book_print(book, 8);

    /* Submit a marketable limit order that crosses the spread */
    printf("  Submitting aggressive BUY LIMIT @ $175.25 for 250 shares...\n");
    Order *aggressive = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC,
                                     175.25, 0, 250);
    matching_engine_submit(engine, aggressive, fills, &nf);

    printf("  >> %d fills generated:\n", nf);
    for (int i = 0; i < nf; i++) {
        printf("     Trade #%llu: %d shares @ $%.2f\n",
               (unsigned long long)fills[i].trade_id,
               fills[i].quantity, fills[i].price);
    }

    printf("\n  Book after aggressive order:\n");
    order_book_print(book, 8);

    /* IOC order */
    printf("  Submitting IOC BUY for 1000 shares @ $175.50...\n");
    Order *ioc = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_IOC,
                              175.50, 0, 1000);
    matching_engine_submit(engine, ioc, fills, &nf);
    printf("  >> IOC result: %d fills, status=%s, filled=%d/%d\n",
           nf, order_status_str(ioc->status), ioc->filled_qty, ioc->quantity);

    printf("\n  Final book state:\n");
    order_book_print(book, 8);
    order_book_print_stats(book);

    matching_engine_print_stats(engine);
    matching_engine_destroy(engine);
}

/* ========================================================================== */
/*  DEMO 5 — Risk Management                                                   */
/* ========================================================================== */

static void demo_risk(void)
{
    printf("\n  === RISK MANAGEMENT DEMO ===\n");

    RiskLimits limits = risk_default_limits();
    limits.max_order_quantity = 5000;
    limits.max_drawdown_pct = 5.0;
    limits.price_collar_pct = 3.0;

    RiskManager *rm = risk_manager_create(limits, INITIAL_CAPITAL);

    printf("\n  Testing pre-trade risk checks:\n\n");

    /* Test 1: Normal order — should pass */
    Order *o1 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 175.0, 0, 100);
    RiskCheckResult r1 = risk_check_order(rm, o1, 175.0);
    printf("  [%s] BUY 100 AAPL @ $175.00\n", risk_result_str(r1));

    /* Test 2: Size too large */
    Order *o2 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 175.0, 0, 10000);
    RiskCheckResult r2 = risk_check_order(rm, o2, 175.0);
    printf("  [%s] BUY 10000 AAPL @ $175.00\n", risk_result_str(r2));

    /* Test 3: Price collar breach */
    Order *o3 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 200.0, 0, 100);
    RiskCheckResult r3 = risk_check_order(rm, o3, 175.0);
    printf("  [%s] BUY 100 AAPL @ $200.00 (ref=$175)\n", risk_result_str(r3));

    /* Simulate a position and P&L */
    printf("\n  Simulating position tracking...\n");
    TradeExecution fill1 = {1, 0, 0, "AAPL", 175.00, 500, 0};
    risk_update_position(rm, &fill1, ORDER_BUY);

    TradeExecution fill2 = {2, 0, 0, "MSFT", 420.00, 200, 0};
    risk_update_position(rm, &fill2, ORDER_BUY);

    risk_update_market_price(rm, "AAPL", 172.00);
    risk_update_market_price(rm, "MSFT", 425.00);

    risk_print_positions(rm);
    risk_print_summary(rm);

    /* Test kill switch */
    printf("  Activating kill switch...\n");
    risk_activate_kill_switch(rm, "Manual test activation");
    Order *o4 = order_create("AAPL", ORDER_LIMIT, ORDER_BUY, TIF_GTC, 172.0, 0, 50);
    RiskCheckResult r4 = risk_check_order(rm, o4, 172.0);
    printf("  [%s] After kill switch\n", risk_result_str(r4));
    risk_deactivate_kill_switch(rm);

    order_destroy(o1); order_destroy(o2);
    order_destroy(o3); order_destroy(o4);
    risk_manager_destroy(rm);
}

/* ========================================================================== */
/*  DEMO 6 — Memory Pool Performance                                           */
/* ========================================================================== */

static void demo_memory_pool(void)
{
    printf("\n  === MEMORY POOL PERFORMANCE TEST ===\n");

    int N = 10000;

    /* Benchmark: pool vs malloc */
    printf("\n  Allocating/freeing %d Order objects...\n", N);

    /* Pool allocation */
    MemoryPool *pool = pool_create(sizeof(Order), N);
    uint64_t start = timing_now_ns();

    Order **pool_ptrs = (Order **)malloc(N * sizeof(Order *));
    for (int i = 0; i < N; i++) {
        pool_ptrs[i] = (Order *)pool_alloc(pool);
    }
    for (int i = 0; i < N; i++) {
        pool_free(pool, pool_ptrs[i]);
    }

    double pool_us = timing_elapsed_us(start);

    /* malloc/free */
    start = timing_now_ns();
    for (int i = 0; i < N; i++) {
        pool_ptrs[i] = (Order *)malloc(sizeof(Order));
    }
    for (int i = 0; i < N; i++) {
        free(pool_ptrs[i]);
    }
    double malloc_us = timing_elapsed_us(start);

    printf("\n  Results:\n");
    printf("  ──────────────────────────────────────\n");
    printf("  Pool alloc/free:     %.2f us (%.2f ns/op)\n",
           pool_us, pool_us * 1000.0 / (2 * N));
    printf("  malloc/free:         %.2f us (%.2f ns/op)\n",
           malloc_us, malloc_us * 1000.0 / (2 * N));
    printf("  Speedup:             %.1fx\n",
           (malloc_us > 0) ? malloc_us / pool_us : 0);

    pool_print_stats(pool);
    pool_destroy(pool);
    free(pool_ptrs);
}

/* ========================================================================== */
/*  DEMO 7 — Strategies                                                        */
/* ========================================================================== */

static void demo_strategies(MarketData *market)
{
    if (!market) { printf("  Error: Load data first\n"); return; }

    Stock *stock = get_stock_data(market, "AAPL");
    if (!stock) { printf("  Error: AAPL not found\n"); return; }

    printf("\n  === EXECUTING TRADING STRATEGIES ON AAPL ===\n");

    StrategyType strats[] = {
        STRATEGY_MA_CROSSOVER, STRATEGY_RSI, STRATEGY_BOLLINGER,
        STRATEGY_MACD, STRATEGY_COMBINED
    };
    const char *names[] = {
        "MA Crossover", "RSI", "Bollinger Bands", "MACD", "Combined"
    };

    for (int i = 0; i < 5; i++) {
        StrategyConfig *cfg = create_strategy_config(strats[i]);
        StrategyResult *res = execute_strategy(stock, cfg);
        if (res) {
            print_strategy_results(res, names[i]);
            free_strategy_result(res);
        }
        free_strategy_config(cfg);
    }
}

/* ========================================================================== */
/*  DEMO 8 — Backtesting with Full Analytics                                   */
/* ========================================================================== */

static void demo_backtest(MarketData *market)
{
    if (!market) { printf("  Error: Load data first\n"); return; }

    Stock *stock = get_stock_data(market, "AAPL");
    if (!stock) { printf("  Error: AAPL not found\n"); return; }

    printf("\n  === BACKTESTING COMBINED STRATEGY WITH FULL ANALYTICS ===\n");

    /* Generate signals */
    StrategyConfig *cfg = create_strategy_config(STRATEGY_COMBINED);
    StrategyResult *signals = execute_strategy(stock, cfg);

    if (!signals || signals->num_signals == 0) {
        printf("  No signals generated.\n");
        free_strategy_result(signals);
        free_strategy_config(cfg);
        return;
    }

    /* Run backtest */
    BacktestEngine *bt = backtest_create_default(INITIAL_CAPITAL);

    int sig_idx = 0;
    int trade_qty = 200;

    for (int i = 0; i < stock->size; i++) {
        BacktestSignal bs = BT_SIGNAL_NONE;

        /* Check if there's a signal for this bar */
        while (sig_idx < signals->num_signals) {
            TradingSignal *ts = &signals->signals[sig_idx];
            int cmp = compare_dates(ts->date, stock->prices[i].date);
            if (cmp < 0) { sig_idx++; continue; }
            if (cmp == 0) {
                if (ts->type == SIGNAL_BUY)  bs = BT_SIGNAL_BUY;
                if (ts->type == SIGNAL_SELL) bs = BT_SIGNAL_SELL;
                sig_idx++;
                break;
            }
            break;
        }

        backtest_process_bar(bt, i, stock->prices[i].close, bs, trade_qty);
    }

    backtest_finalise(bt, stock->prices[stock->size - 1].close, 252);

    backtest_print_report(bt);
    backtest_print_trades(bt);
    backtest_print_equity_curve(bt);

    backtest_destroy(bt);
    free_strategy_result(signals);
    free_strategy_config(cfg);
}

/* ========================================================================== */
/*  DEMO 9/10 — Portfolio Optimization (reusing existing code)                 */
/* ========================================================================== */

static void demo_optimize_dp(MarketData *market)
{
    if (!market) { printf("  Error: Load data first\n"); return; }
    Stock *stocks[NUM_STOCKS];
    for (int i = 0; i < NUM_STOCKS; i++)
        stocks[i] = get_stock_data(market, STOCK_SYMBOLS[i]);

    OptimizationConstraints c = create_default_constraints();
    OptimizationResult *r = optimize_portfolio_dp(stocks, NUM_STOCKS, INITIAL_CAPITAL, c);
    if (r) { print_optimization_result(r); free_optimization_result(r); }
}

static void demo_optimize_greedy(MarketData *market)
{
    if (!market) { printf("  Error: Load data first\n"); return; }
    Stock *stocks[NUM_STOCKS];
    for (int i = 0; i < NUM_STOCKS; i++)
        stocks[i] = get_stock_data(market, STOCK_SYMBOLS[i]);

    OptimizationConstraints c = create_default_constraints();
    OptimizationResult *r = optimize_portfolio_greedy(stocks, NUM_STOCKS, INITIAL_CAPITAL, c);
    if (r) { print_optimization_result(r); free_optimization_result(r); }
}

/* ========================================================================== */
/*  DEMO 11 — Full System Demo                                                 */
/* ========================================================================== */

static void demo_full_system(void)
{
    print_banner();
    printf("  Starting full system demonstration...\n");
    printf("  This showcases every component of the trading engine.\n\n");

    printf("  ──── STEP 1/7: Generating Market Data ────\n");
    demo_generate_data();

    printf("\n  ──── STEP 2/7: Loading Data & Indicators ────\n");
    MarketData *market = demo_load_data();

    printf("\n  ──── STEP 3/7: Stock Comparison ────\n");
    demo_compare(market);

    printf("\n  ──── STEP 4/7: Order Book & Matching Engine ────\n");
    demo_order_book();

    printf("\n  ──── STEP 5/7: Risk Management ────\n");
    demo_risk();

    printf("\n  ──── STEP 6/7: Backtesting with Analytics ────\n");
    demo_backtest(market);

    printf("\n  ──── STEP 7/7: Portfolio Optimization ────\n");
    demo_optimize_dp(market);

    printf("\n");
    printf("  ╔══════════════════════════════════════════════════════════════╗\n");
    printf("  ║         FULL SYSTEM DEMONSTRATION COMPLETE!                  ║\n");
    printf("  ║                                                              ║\n");
    printf("  ║  Components demonstrated:                                    ║\n");
    printf("  ║    - Market Data Feed & CSV Parser                           ║\n");
    printf("  ║    - Technical Indicators (SMA, EMA, RSI, MACD, BB)          ║\n");
    printf("  ║    - Level-3 Limit Order Book                                ║\n");
    printf("  ║    - Price-Time Priority Matching Engine                     ║\n");
    printf("  ║    - Pre-Trade Risk Management & Kill Switch                 ║\n");
    printf("  ║    - Memory Pool Allocator                                   ║\n");
    printf("  ║    - Trading Strategies (5 algorithms)                       ║\n");
    printf("  ║    - Backtesting Framework (Sharpe/Sortino/Calmar)           ║\n");
    printf("  ║    - Portfolio Optimization (DP + Greedy)                     ║\n");
    printf("  ╚══════════════════════════════════════════════════════════════╝\n\n");

    if (market) free_market_data(market);
}

/* ========================================================================== */
/*  MAIN                                                                       */
/* ========================================================================== */

int main(void)
{
    srand((unsigned int)time(NULL));
    log_init(NULL, LOG_INFO, false);

    print_banner();

    MarketData *market = NULL;
    int choice;

    while (1) {
        print_menu();

        if (scanf("%d", &choice) != 1) {
            while (getchar() != '\n');
            printf("  Invalid input.\n");
            continue;
        }

        switch (choice) {
            case 1:  demo_generate_data(); break;
            case 2:
                if (market) free_market_data(market);
                market = demo_load_data();
                break;
            case 3:  demo_compare(market); break;
            case 4:  demo_order_book(); break;
            case 5:  demo_risk(); break;
            case 6:  demo_memory_pool(); break;
            case 7:  demo_strategies(market); break;
            case 8:  demo_backtest(market); break;
            case 9:  demo_optimize_dp(market); break;
            case 10: demo_optimize_greedy(market); break;
            case 11:
                if (market) { free_market_data(market); market = NULL; }
                demo_full_system();
                break;
            case 0:
                printf("\n  Shutting down trading engine...\n");
                if (market) free_market_data(market);
                log_shutdown();
                printf("  Goodbye.\n\n");
                return 0;
            default:
                printf("  Invalid option.\n");
        }

        printf("\n  Press Enter to continue...");
        while (getchar() != '\n');
        getchar();
    }

    return 0;
}
