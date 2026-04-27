/*
 * ============================================================================
 * File: risk_manager.c
 * Description: Pre-trade and post-trade risk management implementation.
 * ============================================================================
 */

#include "../../include/risk/risk_manager.h"
#include "../../include/utils/timing.h"
#include "../../include/utils/logger.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ========================================================================== */
/*  CREATION / DESTRUCTION                                                     */
/* ========================================================================== */

RiskManager *risk_manager_create(RiskLimits limits, double initial_capital)
{
    RiskManager *rm = (RiskManager *)calloc(1, sizeof(RiskManager));
    if (!rm) return NULL;

    rm->limits           = limits;
    rm->initial_capital  = initial_capital;
    rm->portfolio_value  = initial_capital;
    rm->peak_value       = initial_capital;
    rm->kill_switch_active = false;

    return rm;
}

void risk_manager_destroy(RiskManager *rm)
{
    if (rm) free(rm);
}

RiskLimits risk_default_limits(void)
{
    RiskLimits lim;
    lim.max_order_quantity    = 10000;
    lim.max_order_notional    = 1000000.0;
    lim.price_collar_pct      = 5.0;
    lim.max_position_quantity = 50000;
    lim.max_position_notional = 5000000.0;
    lim.max_portfolio_notional = 10000000.0;
    lim.max_drawdown_pct      = 10.0;
    lim.max_orders_per_second = 100;
    return lim;
}

/* ========================================================================== */
/*  POSITION MANAGEMENT                                                        */
/* ========================================================================== */

Position *risk_get_position(RiskManager *rm, const char *symbol)
{
    if (!rm) return NULL;
    for (int i = 0; i < rm->num_positions; i++) {
        if (strcmp(rm->positions[i].symbol, symbol) == 0) {
            return &rm->positions[i];
        }
    }
    return NULL;
}

static Position *risk_get_or_create_position(RiskManager *rm, const char *symbol)
{
    Position *pos = risk_get_position(rm, symbol);
    if (pos) return pos;

    if (rm->num_positions >= MAX_TRACKED_SYMBOLS) return NULL;

    pos = &rm->positions[rm->num_positions++];
    memset(pos, 0, sizeof(Position));
    strncpy(pos->symbol, symbol, MAX_SYMBOL_LEN - 1);
    return pos;
}

void risk_update_position(RiskManager *rm, const TradeExecution *trade,
                          OrderSide side)
{
    if (!rm || !trade) return;

    Position *pos = risk_get_or_create_position(rm, trade->symbol);
    if (!pos) return;

    int signed_qty = (side == ORDER_BUY) ? trade->quantity : -trade->quantity;
    double trade_value = trade->price * trade->quantity;

    /* Check if closing or reducing position */
    if ((pos->quantity > 0 && side == ORDER_SELL) ||
        (pos->quantity < 0 && side == ORDER_BUY))
    {
        /* Closing: realize P&L */
        int close_qty = (abs(signed_qty) < abs(pos->quantity))
                      ? abs(signed_qty) : abs(pos->quantity);
        double pnl = (trade->price - pos->avg_price) * close_qty;
        if (pos->quantity < 0) pnl = -pnl;  /* Short position */
        pos->realized_pnl += pnl;
        rm->total_realized_pnl += pnl;
    }

    /* Update position */
    if (pos->quantity == 0 || (pos->quantity > 0 && side == ORDER_BUY) ||
        (pos->quantity < 0 && side == ORDER_SELL))
    {
        /* Adding to position: update average price */
        double old_value = fabs(pos->quantity) * pos->avg_price;
        pos->quantity += signed_qty;
        if (pos->quantity != 0) {
            pos->avg_price = (old_value + trade_value) / fabs(pos->quantity);
        }
    } else {
        pos->quantity += signed_qty;
        if (pos->quantity == 0) pos->avg_price = 0.0;
    }

    pos->market_price = trade->price;
    pos->notional = fabs(pos->quantity) * pos->market_price;
    pos->unrealized_pnl = (pos->market_price - pos->avg_price) * pos->quantity;

    risk_recalculate(rm);
}

void risk_update_market_price(RiskManager *rm, const char *symbol, double price)
{
    if (!rm) return;
    Position *pos = risk_get_position(rm, symbol);
    if (!pos) return;

    pos->market_price = price;
    pos->notional = fabs(pos->quantity) * price;
    pos->unrealized_pnl = (price - pos->avg_price) * pos->quantity;

    risk_recalculate(rm);
}

void risk_recalculate(RiskManager *rm)
{
    if (!rm) return;

    rm->total_exposure = 0.0;
    rm->total_unrealized_pnl = 0.0;

    for (int i = 0; i < rm->num_positions; i++) {
        rm->total_exposure += rm->positions[i].notional;
        rm->total_unrealized_pnl += rm->positions[i].unrealized_pnl;
    }

    rm->portfolio_value = rm->initial_capital + rm->total_realized_pnl
                        + rm->total_unrealized_pnl;

    if (rm->portfolio_value > rm->peak_value) {
        rm->peak_value = rm->portfolio_value;
    }

    rm->current_drawdown_pct = (rm->peak_value > 0.0)
        ? ((rm->peak_value - rm->portfolio_value) / rm->peak_value) * 100.0
        : 0.0;

    /* Auto kill-switch on max drawdown breach */
    if (rm->current_drawdown_pct >= rm->limits.max_drawdown_pct
        && !rm->kill_switch_active)
    {
        risk_activate_kill_switch(rm, "Max drawdown threshold breached");
    }
}

/* ========================================================================== */
/*  PRE-TRADE RISK CHECKS                                                      */
/* ========================================================================== */

RiskCheckResult risk_check_order(RiskManager *rm, const Order *order,
                                 double reference_price)
{
    if (!rm || !order) return RISK_REJECT_SIZE;

    /* Kill switch */
    if (rm->kill_switch_active) {
        rm->checks_rejected++;
        return RISK_REJECT_KILL_SWITCH;
    }

    /* Order quantity limit */
    if (order->quantity > rm->limits.max_order_quantity) {
        rm->checks_rejected++;
        return RISK_REJECT_SIZE;
    }

    /* Order notional limit */
    double order_price = (order->price > 0) ? order->price : reference_price;
    double notional = order_price * order->quantity;
    if (notional > rm->limits.max_order_notional) {
        rm->checks_rejected++;
        return RISK_REJECT_NOTIONAL;
    }

    /* Price collar check */
    if (order->type == ORDER_LIMIT && reference_price > 0.0) {
        double deviation = fabs(order->price - reference_price) / reference_price * 100.0;
        if (deviation > rm->limits.price_collar_pct) {
            rm->checks_rejected++;
            return RISK_REJECT_PRICE_COLLAR;
        }
    }

    /* Position limit check */
    Position *pos = risk_get_position(rm, order->symbol);
    if (pos) {
        int projected_qty = pos->quantity;
        if (order->side == ORDER_BUY) projected_qty += order->quantity;
        else projected_qty -= order->quantity;

        if (abs(projected_qty) > rm->limits.max_position_quantity) {
            rm->checks_rejected++;
            return RISK_REJECT_POSITION;
        }

        double projected_notional = fabs(projected_qty) * order_price;
        if (projected_notional > rm->limits.max_position_notional) {
            rm->checks_rejected++;
            return RISK_REJECT_POSITION;
        }
    }

    /* Portfolio exposure limit */
    double projected_exposure = rm->total_exposure + notional;
    if (projected_exposure > rm->limits.max_portfolio_notional) {
        rm->checks_rejected++;
        return RISK_REJECT_EXPOSURE;
    }

    /* Drawdown check */
    if (rm->current_drawdown_pct >= rm->limits.max_drawdown_pct) {
        rm->checks_rejected++;
        return RISK_REJECT_DRAWDOWN;
    }

    /* Rate limiting */
    uint64_t now = timing_now_ns();
    uint64_t one_second_ns = 1000000000ULL;
    if (now - rm->rate_window_start_ns > one_second_ns) {
        rm->rate_window_start_ns = now;
        rm->orders_this_second = 0;
    }
    rm->orders_this_second++;
    if (rm->orders_this_second > rm->limits.max_orders_per_second) {
        rm->checks_rejected++;
        return RISK_REJECT_RATE_LIMIT;
    }

    rm->checks_passed++;
    return RISK_PASS;
}

/* ========================================================================== */
/*  KILL SWITCH                                                                */
/* ========================================================================== */

void risk_activate_kill_switch(RiskManager *rm, const char *reason)
{
    if (!rm) return;
    rm->kill_switch_active = true;
    strncpy(rm->kill_reason, reason ? reason : "Manual activation",
            MAX_REASON_LEN - 1);
}

void risk_deactivate_kill_switch(RiskManager *rm)
{
    if (!rm) return;
    rm->kill_switch_active = false;
    rm->kill_reason[0] = '\0';
}

/* ========================================================================== */
/*  STRING HELPERS                                                             */
/* ========================================================================== */

const char *risk_result_str(RiskCheckResult result)
{
    switch (result) {
        case RISK_PASS:                 return "PASS";
        case RISK_REJECT_SIZE:          return "REJECT: Order size exceeded";
        case RISK_REJECT_NOTIONAL:      return "REJECT: Notional limit exceeded";
        case RISK_REJECT_PRICE_COLLAR:  return "REJECT: Price collar breached";
        case RISK_REJECT_POSITION:      return "REJECT: Position limit exceeded";
        case RISK_REJECT_EXPOSURE:      return "REJECT: Portfolio exposure limit";
        case RISK_REJECT_DRAWDOWN:      return "REJECT: Max drawdown breached";
        case RISK_REJECT_RATE_LIMIT:    return "REJECT: Order rate limit";
        case RISK_REJECT_KILL_SWITCH:   return "REJECT: Kill switch active";
        default:                        return "UNKNOWN";
    }
}

/* ========================================================================== */
/*  DISPLAY                                                                    */
/* ========================================================================== */

void risk_print_positions(const RiskManager *rm)
{
    if (!rm) return;

    printf("\n");
    printf("  ╔══════════════════════════════════════════════════════════════════════╗\n");
    printf("  ║                         POSITION REPORT                              ║\n");
    printf("  ╠══════════════════════════════════════════════════════════════════════╣\n");
    printf("  ║  %-8s %8s %10s %10s %12s %12s %12s  ║\n",
           "Symbol", "Qty", "AvgPx", "MktPx", "Notional", "Unreal P&L", "Real P&L");
    printf("  ╠══════════════════════════════════════════════════════════════════════╣\n");

    for (int i = 0; i < rm->num_positions; i++) {
        const Position *p = &rm->positions[i];
        if (p->quantity == 0 && fabs(p->realized_pnl) < 0.01) continue;

        printf("  ║  %-8s %+8d %10.2f %10.2f %12.2f %+12.2f %+12.2f  ║\n",
               p->symbol, p->quantity, p->avg_price, p->market_price,
               p->notional, p->unrealized_pnl, p->realized_pnl);
    }

    printf("  ╚══════════════════════════════════════════════════════════════════════╝\n");
    printf("\n");
}

void risk_print_summary(const RiskManager *rm)
{
    if (!rm) return;

    printf("\n");
    printf("  ╔══════════════════════════════════════════════════════════════╗\n");
    printf("  ║              RISK MANAGEMENT SUMMARY                        ║\n");
    printf("  ╠══════════════════════════════════════════════════════════════╣\n");
    printf("  ║  Kill Switch:          %-8s                              ║\n",
           rm->kill_switch_active ? "ACTIVE" : "OFF");
    if (rm->kill_switch_active) {
        printf("  ║  Kill Reason:          %-36s  ║\n", rm->kill_reason);
    }
    printf("  ║  Portfolio Value:      $%-12.2f                         ║\n",
           rm->portfolio_value);
    printf("  ║  Peak Value:           $%-12.2f                         ║\n",
           rm->peak_value);
    printf("  ║  Current Drawdown:     %-6.2f%%                            ║\n",
           rm->current_drawdown_pct);
    printf("  ║  Max Drawdown Limit:   %-6.2f%%                            ║\n",
           rm->limits.max_drawdown_pct);
    printf("  ║  Total Exposure:       $%-12.2f                         ║\n",
           rm->total_exposure);
    printf("  ║  Realized P&L:         $%-+12.2f                        ║\n",
           rm->total_realized_pnl);
    printf("  ║  Unrealized P&L:       $%-+12.2f                        ║\n",
           rm->total_unrealized_pnl);
    printf("  ║  Checks Passed:        %-10llu                           ║\n",
           (unsigned long long)rm->checks_passed);
    printf("  ║  Checks Rejected:      %-10llu                           ║\n",
           (unsigned long long)rm->checks_rejected);
    printf("  ╚══════════════════════════════════════════════════════════════╝\n");
    printf("\n");
}
