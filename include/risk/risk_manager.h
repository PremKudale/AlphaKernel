/*
 * ============================================================================
 * File: risk_manager.h
 * Description: Pre-trade and post-trade risk management engine.
 *
 *   Every order passes through risk checks BEFORE reaching the matching
 *   engine.  This module enforces:
 *     - Maximum order size and notional limits
 *     - Price collar checks (reject orders far from market)
 *     - Position limits per symbol and portfolio-wide
 *     - Maximum drawdown threshold
 *     - Order rate limiting
 *     - Emergency kill switch
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#ifndef RISK_MANAGER_H
#define RISK_MANAGER_H

#include "../engine/order.h"
#include <stdbool.h>

/* ========================================================================== */
/*  CONSTANTS                                                                  */
/* ========================================================================== */

#define MAX_TRACKED_SYMBOLS  64
#define RISK_RATE_WINDOW_SEC 1   /* Rate limit window in seconds            */

/* ========================================================================== */
/*  RISK CHECK RESULT                                                          */
/* ========================================================================== */

typedef enum {
    RISK_PASS,
    RISK_REJECT_SIZE,           /* Order quantity too large                  */
    RISK_REJECT_NOTIONAL,       /* Order notional value too large            */
    RISK_REJECT_PRICE_COLLAR,   /* Price too far from reference              */
    RISK_REJECT_POSITION,       /* Would exceed position limit               */
    RISK_REJECT_EXPOSURE,       /* Would exceed total portfolio exposure      */
    RISK_REJECT_DRAWDOWN,       /* Portfolio drawdown exceeded               */
    RISK_REJECT_RATE_LIMIT,     /* Too many orders per second                */
    RISK_REJECT_KILL_SWITCH,    /* Kill switch is active                     */
} RiskCheckResult;

/* ========================================================================== */
/*  RISK LIMITS CONFIGURATION                                                  */
/* ========================================================================== */

typedef struct {
    /* Per-order limits */
    int         max_order_quantity;      /* Max shares per order             */
    double      max_order_notional;     /* Max dollar value per order        */
    double      price_collar_pct;       /* Max deviation from ref price (%)  */

    /* Per-symbol position limits */
    int         max_position_quantity;  /* Max shares per symbol             */
    double      max_position_notional;  /* Max dollar exposure per symbol    */

    /* Portfolio-wide limits */
    double      max_portfolio_notional; /* Total exposure limit              */
    double      max_drawdown_pct;       /* Max drawdown before kill switch   */

    /* Rate limiting */
    int         max_orders_per_second;  /* Order rate limit                  */
} RiskLimits;

/* ========================================================================== */
/*  POSITION TRACKER                                                           */
/* ========================================================================== */

typedef struct {
    char    symbol[MAX_SYMBOL_LEN];
    int     quantity;           /* Net position (+ = long, - = short)        */
    double  avg_price;          /* Average entry price                       */
    double  market_price;       /* Last known market price                   */
    double  notional;           /* abs(quantity) * market_price              */
    double  unrealized_pnl;     /* (market_price - avg_price) * quantity     */
    double  realized_pnl;       /* Accumulated realized P&L                 */
} Position;

/* ========================================================================== */
/*  RISK MANAGER                                                               */
/* ========================================================================== */

typedef struct {
    RiskLimits      limits;
    Position        positions[MAX_TRACKED_SYMBOLS];
    int             num_positions;

    /* Portfolio-level metrics */
    double          initial_capital;
    double          portfolio_value;
    double          peak_value;
    double          current_drawdown_pct;
    double          total_realized_pnl;
    double          total_unrealized_pnl;
    double          total_exposure;

    /* Rate limiting state */
    int             orders_this_second;
    uint64_t        rate_window_start_ns;

    /* Kill switch */
    bool            kill_switch_active;
    char            kill_reason[MAX_REASON_LEN];

    /* Statistics */
    uint64_t        checks_passed;
    uint64_t        checks_rejected;
} RiskManager;

/* ========================================================================== */
/*  API                                                                        */
/* ========================================================================== */

/**
 * Create a risk manager with the given limits and initial capital.
 */
RiskManager *risk_manager_create(RiskLimits limits, double initial_capital);

/**
 * Destroy the risk manager.
 */
void risk_manager_destroy(RiskManager *rm);

/**
 * Run all pre-trade risk checks on an order.
 * @param rm             Risk manager
 * @param order          Order to check
 * @param reference_price  Current market price for the symbol
 * @return               RISK_PASS if OK, otherwise rejection reason
 */
RiskCheckResult risk_check_order(RiskManager *rm, const Order *order,
                                 double reference_price);

/**
 * Update position after a trade execution.
 */
void risk_update_position(RiskManager *rm, const TradeExecution *trade,
                          OrderSide side);

/**
 * Update market price for a symbol (for P&L and exposure calc).
 */
void risk_update_market_price(RiskManager *rm, const char *symbol,
                              double price);

/**
 * Recalculate portfolio-level metrics (exposure, drawdown, etc.).
 */
void risk_recalculate(RiskManager *rm);

/**
 * Activate the kill switch — reject all new orders.
 */
void risk_activate_kill_switch(RiskManager *rm, const char *reason);

/**
 * Deactivate the kill switch.
 */
void risk_deactivate_kill_switch(RiskManager *rm);

/**
 * Get position for a symbol (NULL if not found).
 */
Position *risk_get_position(RiskManager *rm, const char *symbol);

/**
 * Create default (reasonable) risk limits.
 */
RiskLimits risk_default_limits(void);

/**
 * Get string name for a risk check result.
 */
const char *risk_result_str(RiskCheckResult result);

/**
 * Print all current positions and P&L.
 */
void risk_print_positions(const RiskManager *rm);

/**
 * Print risk manager summary (limits, exposure, drawdown).
 */
void risk_print_summary(const RiskManager *rm);

#endif /* RISK_MANAGER_H */
