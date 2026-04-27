/*
 * ============================================================================
 * File: backtest_engine.c
 * Description: Comprehensive backtesting framework with full analytics.
 * ============================================================================
 */

#include "../../include/backtest/backtest_engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* ========================================================================== */
/*  CREATION / DESTRUCTION                                                     */
/* ========================================================================== */

BacktestEngine *backtest_create(double initial_capital, ExecutionParams params)
{
    BacktestEngine *bt = (BacktestEngine *)calloc(1, sizeof(BacktestEngine));
    if (!bt) return NULL;

    bt->initial_capital = initial_capital;
    bt->exec_params     = params;
    bt->cash            = initial_capital;
    bt->portfolio_value = initial_capital;
    bt->peak_equity     = initial_capital;

    /* Record initial equity point */
    bt->equity.values[0] = initial_capital;
    bt->equity.drawdowns[0] = 0.0;
    bt->equity.size = 1;

    return bt;
}

BacktestEngine *backtest_create_default(double initial_capital)
{
    return backtest_create(initial_capital, execution_default_params());
}

void backtest_destroy(BacktestEngine *bt)
{
    if (bt) free(bt);
}

void backtest_reset(BacktestEngine *bt)
{
    if (!bt) return;
    double cap = bt->initial_capital;
    ExecutionParams p = bt->exec_params;
    memset(bt, 0, sizeof(BacktestEngine));
    bt->initial_capital = cap;
    bt->exec_params = p;
    bt->cash = cap;
    bt->portfolio_value = cap;
    bt->peak_equity = cap;
    bt->equity.values[0] = cap;
    bt->equity.size = 1;
}

/* ========================================================================== */
/*  BAR-BY-BAR PROCESSING                                                      */
/* ========================================================================== */

void backtest_process_bar(BacktestEngine *bt, int bar_index,
                          double price, BacktestSignal signal, int quantity)
{
    if (!bt) return;

    bt->total_bars++;

    /* Track time in market */
    if (bt->current_position != 0) {
        bt->bars_in_market++;
    }

    /* Process signal */
    if (signal == BT_SIGNAL_BUY && bt->current_position <= 0) {
        /* Close short if any, then go long */
        if (bt->current_position < 0) {
            /* Close short */
            double pnl = (bt->avg_entry_price - price) * abs(bt->current_position);
            double commission = abs(bt->current_position) * bt->exec_params.commission_per_share;
            if (commission < bt->exec_params.min_commission) commission = bt->exec_params.min_commission;
            pnl -= commission;

            if (bt->num_trades < MAX_BACKTEST_TRADES) {
                BacktestTrade *t = &bt->trades[bt->num_trades];
                t->trade_num = bt->num_trades + 1;
                t->side = ORDER_SELL;
                t->entry_price = bt->avg_entry_price;
                t->exit_price = price;
                t->quantity = abs(bt->current_position);
                t->pnl = pnl;
                t->pnl_pct = (bt->avg_entry_price > 0) ? (pnl / (bt->avg_entry_price * t->quantity)) * 100.0 : 0.0;
                t->commission = commission;
                t->holding_period = bar_index - t->entry_bar;
                t->exit_bar = bar_index;
                bt->num_trades++;
            }

            bt->cash += pnl + bt->avg_entry_price * abs(bt->current_position);
            bt->current_position = 0;
        }

        /* Open long */
        double cost = price * quantity;
        double commission = quantity * bt->exec_params.commission_per_share;
        if (commission < bt->exec_params.min_commission) commission = bt->exec_params.min_commission;

        if (bt->cash >= cost + commission) {
            bt->current_position = quantity;
            bt->avg_entry_price = price;
            bt->cash -= cost + commission;

            if (bt->num_trades < MAX_BACKTEST_TRADES) {
                bt->trades[bt->num_trades].entry_bar = bar_index;
                bt->trades[bt->num_trades].entry_price = price;
            }
        }
    }
    else if (signal == BT_SIGNAL_SELL && bt->current_position > 0) {
        /* Close long */
        double pnl = (price - bt->avg_entry_price) * bt->current_position;
        double commission = bt->current_position * bt->exec_params.commission_per_share;
        if (commission < bt->exec_params.min_commission) commission = bt->exec_params.min_commission;
        pnl -= commission;

        if (bt->num_trades < MAX_BACKTEST_TRADES) {
            BacktestTrade *t = &bt->trades[bt->num_trades];
            t->trade_num = bt->num_trades + 1;
            t->side = ORDER_BUY;
            t->entry_price = bt->avg_entry_price;
            t->exit_price = price;
            t->quantity = bt->current_position;
            t->pnl = pnl;
            t->pnl_pct = (bt->avg_entry_price > 0) ? (pnl / (bt->avg_entry_price * t->quantity)) * 100.0 : 0.0;
            t->commission = commission;
            t->holding_period = bar_index - t->entry_bar;
            t->entry_bar = bt->trades[bt->num_trades].entry_bar;
            t->exit_bar = bar_index;
            bt->num_trades++;
        }

        bt->cash += price * bt->current_position - commission;
        bt->current_position = 0;
        bt->avg_entry_price = 0.0;
    }

    /* Update portfolio value */
    bt->portfolio_value = bt->cash + bt->current_position * price;

    /* Update equity curve */
    if (bt->equity.size < MAX_EQUITY_POINTS) {
        bt->equity.values[bt->equity.size] = bt->portfolio_value;

        if (bt->portfolio_value > bt->peak_equity) {
            bt->peak_equity = bt->portfolio_value;
        }
        double dd = (bt->peak_equity > 0)
            ? (bt->peak_equity - bt->portfolio_value) / bt->peak_equity * 100.0
            : 0.0;
        bt->equity.drawdowns[bt->equity.size] = dd;
        bt->equity.size++;
    }
}

/* ========================================================================== */
/*  FINALISATION & METRICS                                                     */
/* ========================================================================== */

void backtest_finalise(BacktestEngine *bt, double close_price, int trading_days)
{
    if (!bt) return;

    /* Close any open position */
    if (bt->current_position != 0) {
        backtest_process_bar(bt, bt->total_bars, close_price,
                            (bt->current_position > 0) ? BT_SIGNAL_SELL : BT_SIGNAL_BUY,
                            abs(bt->current_position));
    }

    PerformanceMetrics *m = &bt->metrics;
    memset(m, 0, sizeof(PerformanceMetrics));

    /* Returns */
    m->total_return     = bt->portfolio_value - bt->initial_capital;
    m->total_return_pct = (m->total_return / bt->initial_capital) * 100.0;

    double years = (double)bt->total_bars / trading_days;
    if (years > 0) {
        m->annualized_return = (pow(bt->portfolio_value / bt->initial_capital,
                                    1.0 / years) - 1.0) * 100.0;
        m->cagr = m->annualized_return;
    }

    /* Trade statistics */
    m->total_trades = bt->num_trades;
    double total_wins = 0, total_losses = 0;
    double sum_win_pct = 0, sum_loss_pct = 0;
    m->largest_win = 0;
    m->largest_loss = 0;
    int total_holding = 0;

    for (int i = 0; i < bt->num_trades; i++) {
        BacktestTrade *t = &bt->trades[i];
        m->total_commission += t->commission;
        total_holding += t->holding_period;

        if (t->pnl > 0) {
            m->winning_trades++;
            total_wins += t->pnl;
            sum_win_pct += t->pnl_pct;
            if (t->pnl > m->largest_win) m->largest_win = t->pnl;
        } else {
            m->losing_trades++;
            total_losses += fabs(t->pnl);
            sum_loss_pct += fabs(t->pnl_pct);
            if (t->pnl < m->largest_loss) m->largest_loss = t->pnl;
        }
        m->total_volume += t->quantity;
    }

    m->win_rate = (m->total_trades > 0)
        ? (double)m->winning_trades / m->total_trades * 100.0 : 0.0;
    m->avg_win = (m->winning_trades > 0) ? total_wins / m->winning_trades : 0.0;
    m->avg_loss = (m->losing_trades > 0) ? total_losses / m->losing_trades : 0.0;
    m->avg_win_pct = (m->winning_trades > 0) ? sum_win_pct / m->winning_trades : 0.0;
    m->avg_loss_pct = (m->losing_trades > 0) ? sum_loss_pct / m->losing_trades : 0.0;
    m->profit_factor = (total_losses > 0) ? total_wins / total_losses : 0.0;
    m->payoff_ratio = (m->avg_loss > 0) ? m->avg_win / m->avg_loss : 0.0;
    m->expectancy = (m->total_trades > 0) ? m->total_return / m->total_trades : 0.0;
    m->avg_holding_period = (m->total_trades > 0) ? total_holding / m->total_trades : 0;
    m->time_in_market_pct = (bt->total_bars > 0)
        ? (double)bt->bars_in_market / bt->total_bars * 100.0 : 0.0;

    /* Drawdown analysis */
    m->max_drawdown = 0;
    m->max_drawdown_pct = 0;
    double sum_dd = 0;
    int dd_count = 0;
    int current_dd_duration = 0;
    m->max_drawdown_duration = 0;

    for (int i = 0; i < bt->equity.size; i++) {
        double dd = bt->equity.drawdowns[i];
        if (dd > m->max_drawdown_pct) m->max_drawdown_pct = dd;
        if (dd > 0) {
            sum_dd += dd;
            dd_count++;
            current_dd_duration++;
            if (current_dd_duration > m->max_drawdown_duration) {
                m->max_drawdown_duration = current_dd_duration;
            }
        } else {
            current_dd_duration = 0;
        }
    }
    m->max_drawdown = bt->peak_equity * m->max_drawdown_pct / 100.0;
    m->avg_drawdown_pct = (dd_count > 0) ? sum_dd / dd_count : 0.0;

    /* Risk-adjusted ratios */
    /* Calculate daily returns for Sharpe/Sortino */
    if (bt->equity.size > 1) {
        int n = bt->equity.size - 1;
        double *daily_returns = (double *)malloc(n * sizeof(double));
        double sum_ret = 0, sum_neg_sq = 0;

        for (int i = 0; i < n; i++) {
            daily_returns[i] = (bt->equity.values[i + 1] - bt->equity.values[i])
                             / bt->equity.values[i];
            sum_ret += daily_returns[i];
        }

        double avg_ret = sum_ret / n;
        double sum_sq = 0;

        for (int i = 0; i < n; i++) {
            double diff = daily_returns[i] - avg_ret;
            sum_sq += diff * diff;
            if (daily_returns[i] < 0) {
                sum_neg_sq += daily_returns[i] * daily_returns[i];
            }
        }

        double daily_std = sqrt(sum_sq / (n - 1));
        double downside_std = sqrt(sum_neg_sq / n);

        double risk_free_daily = 0.03 / trading_days;  /* 3% annual */

        if (daily_std > 0) {
            m->sharpe_ratio = (avg_ret - risk_free_daily) / daily_std
                            * sqrt((double)trading_days);
        }
        if (downside_std > 0) {
            m->sortino_ratio = (avg_ret - risk_free_daily) / downside_std
                             * sqrt((double)trading_days);
        }
        if (m->max_drawdown_pct > 0) {
            m->calmar_ratio = m->annualized_return / m->max_drawdown_pct;
        }

        free(daily_returns);
    }
}

PerformanceMetrics backtest_get_metrics(const BacktestEngine *bt)
{
    PerformanceMetrics empty = {0};
    return bt ? bt->metrics : empty;
}

/* ========================================================================== */
/*  REPORTING                                                                  */
/* ========================================================================== */

void backtest_print_report(const BacktestEngine *bt)
{
    if (!bt) return;
    const PerformanceMetrics *m = &bt->metrics;

    printf("\n");
    printf("  ╔══════════════════════════════════════════════════════════════╗\n");
    printf("  ║            BACKTEST PERFORMANCE REPORT                       ║\n");
    printf("  ╠══════════════════════════════════════════════════════════════╣\n");
    printf("  ║                                                              ║\n");
    printf("  ║  RETURNS                                                     ║\n");
    printf("  ║  ────────────────────────────────────                        ║\n");
    printf("  ║  Initial Capital:      $%-12.2f                         ║\n", bt->initial_capital);
    printf("  ║  Final Value:          $%-12.2f                         ║\n", bt->portfolio_value);
    printf("  ║  Total Return:         $%-+12.2f (%-+.2f%%)              ║\n",
           m->total_return, m->total_return_pct);
    printf("  ║  Annualized Return:    %-+8.2f%%                           ║\n", m->annualized_return);
    printf("  ║  CAGR:                 %-+8.2f%%                           ║\n", m->cagr);
    printf("  ║                                                              ║\n");
    printf("  ║  RISK-ADJUSTED METRICS                                       ║\n");
    printf("  ║  ────────────────────────────────────                        ║\n");
    printf("  ║  Sharpe Ratio:         %-8.3f                              ║\n", m->sharpe_ratio);
    printf("  ║  Sortino Ratio:        %-8.3f                              ║\n", m->sortino_ratio);
    printf("  ║  Calmar Ratio:         %-8.3f                              ║\n", m->calmar_ratio);
    printf("  ║                                                              ║\n");
    printf("  ║  DRAWDOWN                                                    ║\n");
    printf("  ║  ────────────────────────────────────                        ║\n");
    printf("  ║  Max Drawdown:         $%-12.2f (%-6.2f%%)               ║\n",
           m->max_drawdown, m->max_drawdown_pct);
    printf("  ║  Max DD Duration:      %-6d bars                          ║\n", m->max_drawdown_duration);
    printf("  ║  Avg Drawdown:         %-6.2f%%                             ║\n", m->avg_drawdown_pct);
    printf("  ║                                                              ║\n");
    printf("  ║  TRADE STATISTICS                                            ║\n");
    printf("  ║  ────────────────────────────────────                        ║\n");
    printf("  ║  Total Trades:         %-6d                                ║\n", m->total_trades);
    printf("  ║  Winning Trades:       %-6d (%-5.1f%%)                     ║\n",
           m->winning_trades, m->win_rate);
    printf("  ║  Losing Trades:        %-6d                                ║\n", m->losing_trades);
    printf("  ║  Avg Win:              $%-+10.2f (%-+.2f%%)                ║\n",
           m->avg_win, m->avg_win_pct);
    printf("  ║  Avg Loss:             $%-10.2f (%-+.2f%%)                 ║\n",
           m->avg_loss, -m->avg_loss_pct);
    printf("  ║  Largest Win:          $%-+10.2f                           ║\n", m->largest_win);
    printf("  ║  Largest Loss:         $%-+10.2f                           ║\n", m->largest_loss);
    printf("  ║  Profit Factor:        %-8.2f                              ║\n", m->profit_factor);
    printf("  ║  Payoff Ratio:         %-8.2f                              ║\n", m->payoff_ratio);
    printf("  ║  Expectancy:           $%-+10.2f per trade                 ║\n", m->expectancy);
    printf("  ║  Avg Holding Period:   %-6d bars                          ║\n", m->avg_holding_period);
    printf("  ║                                                              ║\n");
    printf("  ║  COSTS & EXPOSURE                                            ║\n");
    printf("  ║  ────────────────────────────────────                        ║\n");
    printf("  ║  Total Commission:     $%-10.2f                            ║\n", m->total_commission);
    printf("  ║  Time in Market:       %-6.1f%%                             ║\n", m->time_in_market_pct);
    printf("  ║                                                              ║\n");
    printf("  ╚══════════════════════════════════════════════════════════════╝\n");
    printf("\n");
}

void backtest_print_trades(const BacktestEngine *bt)
{
    if (!bt || bt->num_trades == 0) {
        printf("  No trades to display.\n");
        return;
    }

    printf("\n  TRADE JOURNAL\n");
    printf("  ──────────────────────────────────────────────────────────────────────\n");
    printf("  %-5s %-6s %10s %10s %8s %+12s %+8s %6s\n",
           "#", "Side", "Entry", "Exit", "Qty", "P&L ($)", "P&L %", "Bars");
    printf("  ──────────────────────────────────────────────────────────────────────\n");

    int show = (bt->num_trades > 50) ? 50 : bt->num_trades;
    for (int i = 0; i < show; i++) {
        const BacktestTrade *t = &bt->trades[i];
        printf("  %-5d %-6s %10.2f %10.2f %8d %+12.2f %+7.2f%% %6d\n",
               t->trade_num,
               (t->side == ORDER_BUY) ? "LONG" : "SHORT",
               t->entry_price, t->exit_price, t->quantity,
               t->pnl, t->pnl_pct, t->holding_period);
    }

    if (bt->num_trades > 50) {
        printf("  ... (%d more trades)\n", bt->num_trades - 50);
    }
    printf("  ──────────────────────────────────────────────────────────────────────\n\n");
}

void backtest_print_equity_curve(const BacktestEngine *bt)
{
    if (!bt || bt->equity.size < 2) return;

    printf("\n  EQUITY CURVE (ASCII)\n");
    printf("  ──────────────────────────────────────────────────────────────────────\n");

    int width = 60;
    int height = 15;

    /* Find min/max for scaling */
    double min_val = bt->equity.values[0];
    double max_val = bt->equity.values[0];
    for (int i = 1; i < bt->equity.size; i++) {
        if (bt->equity.values[i] < min_val) min_val = bt->equity.values[i];
        if (bt->equity.values[i] > max_val) max_val = bt->equity.values[i];
    }

    double range = max_val - min_val;
    if (range < 1.0) range = 1.0;

    /* Draw chart */
    for (int row = height - 1; row >= 0; row--) {
        double level = min_val + range * row / (height - 1);
        printf("  %10.0f │", level);

        int step = bt->equity.size / width;
        if (step < 1) step = 1;

        for (int col = 0; col < width && col * step < bt->equity.size; col++) {
            double val = bt->equity.values[col * step];
            int y = (int)((val - min_val) / range * (height - 1));
            if (y == row) {
                printf("*");
            } else {
                printf(" ");
            }
        }
        printf("\n");
    }
    printf("  %10s └", "");
    for (int i = 0; i < width; i++) printf("─");
    printf("\n\n");
}
