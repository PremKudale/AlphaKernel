/*
 * ============================================================================
 * File: execution_engine.c
 * Description: Simulated trade execution with market microstructure modeling.
 * ============================================================================
 */

#include "../../include/execution/execution_engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

/* ========================================================================== */
/*  HELPERS                                                                    */
/* ========================================================================== */

static double rand_uniform(void)
{
    return (double)rand() / (double)RAND_MAX;
}

static double rand_normal(void)
{
    /* Box-Muller transform */
    double u1 = rand_uniform();
    double u2 = rand_uniform();
    if (u1 < 1e-10) u1 = 1e-10;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * 3.14159265358979323846 * u2);
}

/* ========================================================================== */
/*  CREATION / DESTRUCTION                                                     */
/* ========================================================================== */

ExecutionParams execution_default_params(void)
{
    ExecutionParams p;
    p.commission_per_share = 0.005;  /* $0.005 per share                    */
    p.min_commission       = 1.00;   /* $1.00 minimum                       */
    p.spread_bps           = 2.0;    /* 2 bps half-spread                   */
    p.market_impact_coeff  = 0.1;    /* Impact coefficient                  */
    p.slippage_bps         = 1.0;    /* 1 bps random slippage               */
    p.fill_probability     = 0.85;   /* 85% fill probability for limits     */
    p.latency_us           = 50;     /* 50 microsecond simulated latency    */
    return p;
}

ExecutionEngine *execution_engine_create(ExecutionParams params)
{
    ExecutionEngine *engine = (ExecutionEngine *)calloc(1, sizeof(ExecutionEngine));
    if (!engine) return NULL;
    engine->params = params;
    srand((unsigned int)time(NULL));
    return engine;
}

ExecutionEngine *execution_engine_create_default(void)
{
    return execution_engine_create(execution_default_params());
}

void execution_engine_destroy(ExecutionEngine *engine)
{
    if (engine) free(engine);
}

/* ========================================================================== */
/*  MARKET IMPACT MODEL                                                        */
/* ========================================================================== */

/**
 * Square-root market impact model:
 *   Impact (bps) = coeff * sqrt(order_size / ADV) * 10000
 *
 * This is the industry-standard model (Almgren-Chriss).
 */
static double calculate_market_impact(double coeff, int quantity, double adv)
{
    if (adv <= 0) return 0.0;
    double participation = (double)quantity / adv;
    return coeff * sqrt(participation) * 10000.0;  /* in bps */
}

/* ========================================================================== */
/*  EXECUTION SIMULATION                                                       */
/* ========================================================================== */

ExecutionResult execution_simulate_market(ExecutionEngine *engine,
                                          OrderSide side, int quantity,
                                          double market_price, double adv)
{
    ExecutionResult result = {0};
    if (!engine || quantity <= 0 || market_price <= 0) return result;

    /* Calculate market impact (bps) */
    double impact_bps = calculate_market_impact(
        engine->params.market_impact_coeff, quantity, adv);

    /* Add spread cost (bps) */
    double spread_cost_bps = engine->params.spread_bps;

    /* Random slippage (bps) */
    double slippage_bps = engine->params.slippage_bps * fabs(rand_normal());

    /* Total price adjustment (bps) */
    double total_bps = impact_bps + spread_cost_bps + slippage_bps;

    /* Apply direction: buy pays more, sell receives less */
    double adjustment = market_price * total_bps / 10000.0;
    if (side == ORDER_BUY) {
        result.fill_price = market_price + adjustment;
    } else {
        result.fill_price = market_price - adjustment;
    }

    result.filled        = true;
    result.fill_quantity  = quantity;
    result.market_impact  = impact_bps;
    result.slippage       = fabs(result.fill_price - market_price);

    /* Commission */
    result.commission = quantity * engine->params.commission_per_share;
    if (result.commission < engine->params.min_commission) {
        result.commission = engine->params.min_commission;
    }

    result.total_cost = result.fill_price * quantity + result.commission;

    /* Update engine stats */
    engine->total_executions++;
    engine->total_commission += result.commission;
    engine->total_slippage_cost += result.slippage * quantity;
    engine->total_volume_executed += quantity;

    return result;
}

ExecutionResult execution_simulate_limit(ExecutionEngine *engine,
                                         OrderSide side, int quantity,
                                         double limit_price,
                                         double market_price, double adv)
{
    ExecutionResult result = {0};
    if (!engine || quantity <= 0) return result;

    /* Check if limit order would fill */
    bool would_fill = false;
    if (side == ORDER_BUY && limit_price >= market_price) would_fill = true;
    if (side == ORDER_SELL && limit_price <= market_price) would_fill = true;

    /* Apply fill probability */
    if (would_fill && rand_uniform() > engine->params.fill_probability) {
        would_fill = false;
    }

    if (!would_fill) {
        result.filled = false;
        return result;
    }

    /* Fill at limit price (limit orders get their price or better) */
    result.fill_price    = limit_price;
    result.filled        = true;
    result.fill_quantity = quantity;
    result.market_impact = 0.0;
    result.slippage      = fabs(limit_price - market_price);

    /* Commission */
    result.commission = quantity * engine->params.commission_per_share;
    if (result.commission < engine->params.min_commission) {
        result.commission = engine->params.min_commission;
    }

    result.total_cost = result.fill_price * quantity + result.commission;

    engine->total_executions++;
    engine->total_commission += result.commission;
    engine->total_volume_executed += quantity;

    return result;
}

double execution_estimate_cost(const ExecutionEngine *engine,
                               int quantity, double price)
{
    if (!engine) return 0.0;
    double commission = quantity * engine->params.commission_per_share;
    if (commission < engine->params.min_commission) {
        commission = engine->params.min_commission;
    }
    double spread_cost = price * engine->params.spread_bps / 10000.0 * quantity;
    return commission + spread_cost;
}

void execution_engine_print_stats(const ExecutionEngine *engine)
{
    if (!engine) return;

    printf("\n");
    printf("  Execution Engine Statistics\n");
    printf("  ──────────────────────────────────────\n");
    printf("  Total Executions:    %llu\n",
           (unsigned long long)engine->total_executions);
    printf("  Total Volume:        %.0f shares\n",
           engine->total_volume_executed);
    printf("  Total Commission:    $%.2f\n", engine->total_commission);
    printf("  Total Slippage Cost: $%.2f\n", engine->total_slippage_cost);
    printf("  Avg Commission/Trade:$%.4f\n",
           engine->total_executions > 0
           ? engine->total_commission / engine->total_executions : 0.0);
    printf("\n");
}
