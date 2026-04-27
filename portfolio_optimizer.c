/*
 * ============================================================================
 * File: portfolio_optimizer.c
 * Description: Complete portfolio optimization implementation
 * ============================================================================
 */

#include "portfolio_optimizer.h"

// ============================================================================
// RISK AND RETURN CALCULATIONS
// ============================================================================

/**
 * Calculate annualized return for a stock
 */
double calculate_stock_return(Stock *stock, int period) {
    if (!stock || stock->size < period + 1) return 0.0;
    
    int start_idx = stock->size - period - 1;
    double start_price = stock->prices[start_idx].close;
    double end_price = stock->prices[stock->size - 1].close;
    
    double total_return = (end_price - start_price) / start_price;
    
    // Annualize (assuming 252 trading days per year)
    double years = period / 252.0;
    double annualized_return = (pow(1 + total_return, 1.0 / years) - 1) * 100.0;
    
    return annualized_return;
}

/**
 * Calculate stock volatility (annualized standard deviation of returns)
 */
double calculate_stock_volatility(Stock *stock, int period) {
    if (!stock || stock->size < period + 1) return 0.0;
    
    int start = stock->size - period;
    double *returns = (double*)malloc(period * sizeof(double));
    
    for (int i = 0; i < period; i++) {
        double prev = stock->prices[start + i - 1].close;
        double curr = stock->prices[start + i].close;
        returns[i] = (curr - prev) / prev;
    }
    
    double std_dev = calculate_std_dev(returns, period);
    free(returns);
    
    // Annualize volatility
    return std_dev * sqrt(252.0) * 100.0;
}

/**
 * Calculate Sharpe Ratio (risk-adjusted return)
 */
double calculate_sharpe_ratio(double returns, double risk, double risk_free_rate) {
    if (risk == 0.0) return 0.0;
    return (returns - risk_free_rate) / risk;
}

// ============================================================================
// PORTFOLIO METRICS
// ============================================================================

/**
 * Calculate all metrics for a stock
 */
void calculate_stock_metrics(Stock *stock, StockMetrics *metrics, int period, double risk_free_rate) {
    strcpy(metrics->symbol, stock->symbol);
    metrics->expected_return = calculate_stock_return(stock, period);
    metrics->volatility = calculate_stock_volatility(stock, period);
    metrics->sharpe_ratio = calculate_sharpe_ratio(metrics->expected_return, 
                                                   metrics->volatility, 
                                                   risk_free_rate);
    metrics->weight = 0.0;
    metrics->allocation_amount = 0.0;
}

/**
 * Calculate portfolio expected return
 */
double calculate_portfolio_return(StockMetrics *stocks, int num_stocks) {
    double portfolio_return = 0.0;
    
    for (int i = 0; i < num_stocks; i++) {
        portfolio_return += stocks[i].weight * stocks[i].expected_return;
    }
    
    return portfolio_return;
}

/**
 * Create covariance matrix for stocks
 */
double** create_covariance_matrix(Stock **stocks, int num_stocks, int period) {
    // Allocate matrix
    double **cov_matrix = (double**)malloc(num_stocks * sizeof(double*));
    for (int i = 0; i < num_stocks; i++) {
        cov_matrix[i] = (double*)malloc(num_stocks * sizeof(double));
    }
    
    // Calculate returns for each stock
    double **returns = (double**)malloc(num_stocks * sizeof(double*));
    for (int i = 0; i < num_stocks; i++) {
        returns[i] = (double*)malloc(period * sizeof(double));
        int start = stocks[i]->size - period;
        
        for (int j = 0; j < period; j++) {
            double prev = stocks[i]->prices[start + j - 1].close;
            double curr = stocks[i]->prices[start + j].close;
            returns[i][j] = (curr - prev) / prev;
        }
    }
    
    // Calculate covariance matrix
    for (int i = 0; i < num_stocks; i++) {
        for (int j = 0; j < num_stocks; j++) {
            if (i == j) {
                cov_matrix[i][j] = calculate_variance(returns[i], period);
            } else {
                cov_matrix[i][j] = calculate_covariance(returns[i], returns[j], period);
            }
            // Annualize covariance
            cov_matrix[i][j] *= 252.0;
        }
    }
    
    // Free returns
    for (int i = 0; i < num_stocks; i++) {
        free(returns[i]);
    }
    free(returns);
    
    return cov_matrix;
}

/**
 * Calculate portfolio volatility using covariance matrix
 */
double calculate_portfolio_volatility(StockMetrics *stocks, int num_stocks, double **covariance_matrix) {
    double variance = 0.0;
    
    for (int i = 0; i < num_stocks; i++) {
        for (int j = 0; j < num_stocks; j++) {
            variance += stocks[i].weight * stocks[j].weight * covariance_matrix[i][j];
        }
    }
    
    return sqrt(variance) * 100.0;  // Return as percentage
}

/**
 * Free covariance matrix
 */
void free_covariance_matrix(double **matrix, int size) {
    if (matrix) {
        for (int i = 0; i < size; i++) {
            free(matrix[i]);
        }
        free(matrix);
    }
}

// ============================================================================
// DYNAMIC PROGRAMMING OPTIMIZATION
// ============================================================================

/**
 * Portfolio optimization using Dynamic Programming
 * Similar to 0/1 Knapsack but optimized for risk-return tradeoff
 */
OptimizationResult* optimize_portfolio_dp(Stock **stocks, int num_stocks, 
                                         double capital, OptimizationConstraints constraints) {
    if (!stocks || num_stocks == 0) return NULL;
    
    printf("\n=== DYNAMIC PROGRAMMING PORTFOLIO OPTIMIZATION ===\n\n");
    
    // Calculate metrics for all stocks
    StockMetrics *metrics = (StockMetrics*)malloc(num_stocks * sizeof(StockMetrics));
    double risk_free_rate = 3.0;  // 3% risk-free rate
    
    for (int i = 0; i < num_stocks; i++) {
        calculate_stock_metrics(stocks[i], &metrics[i], 252, risk_free_rate);
    }
    
    // Create DP table
    // dp[i][w] = maximum sharpe ratio using first i stocks with weight budget w
    int weight_levels = 101;  // 0% to 100% in 1% increments
    double **dp = (double**)malloc((num_stocks + 1) * sizeof(double*));
    int **selected = (int**)malloc((num_stocks + 1) * sizeof(int*));
    
    for (int i = 0; i <= num_stocks; i++) {
        dp[i] = (double*)calloc(weight_levels, sizeof(double));
        selected[i] = (int*)calloc(weight_levels, sizeof(int));
    }
    
    // Fill DP table
    for (int i = 1; i <= num_stocks; i++) {
        for (int w = 0; w < weight_levels; w++) {
            // Don't include current stock
            dp[i][w] = dp[i-1][w];
            selected[i][w] = selected[i-1][w];
            
            // Try including current stock with different weights
            int min_w = (int)(constraints.min_weight * 100);
            int max_w = (int)(constraints.max_weight * 100);
            
            for (int stock_w = min_w; stock_w <= max_w && stock_w <= w; stock_w++) {
                double stock_contribution = (stock_w / 100.0) * metrics[i-1].sharpe_ratio;
                double total_value = dp[i-1][w - stock_w] + stock_contribution;
                
                if (total_value > dp[i][w]) {
                    dp[i][w] = total_value;
                    selected[i][w] = stock_w;
                }
            }
        }
    }
    
    // Backtrack to find optimal weights
    int remaining_weight = 100;  // 100%
    for (int i = num_stocks; i > 0; i--) {
        int weight = selected[i][remaining_weight];
        metrics[i-1].weight = weight / 100.0;
        metrics[i-1].allocation_amount = metrics[i-1].weight * capital;
        remaining_weight -= weight;
    }
    
    // Create result
    OptimizationResult *result = (OptimizationResult*)malloc(sizeof(OptimizationResult));
    result->stocks = metrics;
    result->num_stocks = num_stocks;
    result->total_capital = capital;
    result->risk_free_rate = risk_free_rate;
    
    // Calculate portfolio metrics
    double **cov_matrix = create_covariance_matrix(stocks, num_stocks, 252);
    result->expected_portfolio_return = calculate_portfolio_return(metrics, num_stocks);
    result->portfolio_volatility = calculate_portfolio_volatility(metrics, num_stocks, cov_matrix);
    result->portfolio_sharpe_ratio = calculate_sharpe_ratio(result->expected_portfolio_return,
                                                           result->portfolio_volatility,
                                                           risk_free_rate);
    
    // Cleanup
    for (int i = 0; i <= num_stocks; i++) {
        free(dp[i]);
        free(selected[i]);
    }
    free(dp);
    free(selected);
    free_covariance_matrix(cov_matrix, num_stocks);
    
    return result;
}

// ============================================================================
// GREEDY OPTIMIZATION
// ============================================================================

/**
 * Greedy portfolio optimization based on Sharpe Ratio
 */
OptimizationResult* optimize_portfolio_greedy(Stock **stocks, int num_stocks, 
                                              double capital, OptimizationConstraints constraints) {
    if (!stocks || num_stocks == 0) return NULL;
    
    printf("\n=== GREEDY PORTFOLIO OPTIMIZATION (Sharpe Ratio) ===\n\n");
    
    // Calculate metrics
    StockMetrics *metrics = (StockMetrics*)malloc(num_stocks * sizeof(StockMetrics));
    double risk_free_rate = 3.0;
    
    for (int i = 0; i < num_stocks; i++) {
        calculate_stock_metrics(stocks[i], &metrics[i], 252, risk_free_rate);
    }
    
    // Sort by Sharpe Ratio (descending)
    for (int i = 0; i < num_stocks - 1; i++) {
        for (int j = i + 1; j < num_stocks; j++) {
            if (metrics[j].sharpe_ratio > metrics[i].sharpe_ratio) {
                StockMetrics temp = metrics[i];
                metrics[i] = metrics[j];
                metrics[j] = temp;
                
                // Also swap stock pointers
                Stock *temp_stock = stocks[i];
                stocks[i] = stocks[j];
                stocks[j] = temp_stock;
            }
        }
    }
    
    // Allocate weights greedily
    double remaining_weight = 1.0;
    int stocks_selected = 0;
    
    for (int i = 0; i < num_stocks && stocks_selected < constraints.max_stocks; i++) {
        if (metrics[i].sharpe_ratio > 0) {
            double weight = fmin(constraints.max_weight, remaining_weight);
            weight = fmax(constraints.min_weight, weight);
            
            if (weight >= constraints.min_weight) {
                metrics[i].weight = weight;
                metrics[i].allocation_amount = weight * capital;
                remaining_weight -= weight;
                stocks_selected++;
            }
        }
        
        if (remaining_weight < constraints.min_weight) break;
    }
    
    // Create result
    OptimizationResult *result = (OptimizationResult*)malloc(sizeof(OptimizationResult));
    result->stocks = metrics;
    result->num_stocks = num_stocks;
    result->total_capital = capital;
    result->risk_free_rate = risk_free_rate;
    
    // Calculate portfolio metrics
    double **cov_matrix = create_covariance_matrix(stocks, num_stocks, 252);
    result->expected_portfolio_return = calculate_portfolio_return(metrics, num_stocks);
    result->portfolio_volatility = calculate_portfolio_volatility(metrics, num_stocks, cov_matrix);
    result->portfolio_sharpe_ratio = calculate_sharpe_ratio(result->expected_portfolio_return,
                                                           result->portfolio_volatility,
                                                           risk_free_rate);
    
    free_covariance_matrix(cov_matrix, num_stocks);
    
    return result;
}

// ============================================================================
// UTILITY FUNCTIONS
// ============================================================================

/**
 * Create default optimization constraints
 */
OptimizationConstraints create_default_constraints() {
    OptimizationConstraints constraints;
    constraints.min_weight = 0.05;    // 5% minimum
    constraints.max_weight = 0.40;    // 40% maximum
    constraints.max_risk = 25.0;      // 25% max volatility
    constraints.target_return = 15.0; // 15% target return
    constraints.max_stocks = 10;      // Max 10 stocks
    return constraints;
}

/**
 * Print optimization result
 */
void print_optimization_result(OptimizationResult *result) {
    if (!result) return;
    
    printf("\n");
    printf("========================================================================\n");
    printf("                    PORTFOLIO OPTIMIZATION RESULT                       \n");
    printf("========================================================================\n\n");
    
    printf("Total Capital: $%.2f\n\n", result->total_capital);
    
    printf("%-10s %10s %10s %12s %10s %15s\n", 
           "Symbol", "Return%", "Risk%", "Sharpe", "Weight%", "Allocation $");
    printf("----------------------------------------------------------------------------\n");
    
    double total_allocated = 0.0;
    
    for (int i = 0; i < result->num_stocks; i++) {
        if (result->stocks[i].weight > 0.001) {  // Only show allocated stocks
            printf("%-10s %9.2f%% %9.2f%% %11.3f %9.1f%% $%13.2f\n",
                   result->stocks[i].symbol,
                   result->stocks[i].expected_return,
                   result->stocks[i].volatility,
                   result->stocks[i].sharpe_ratio,
                   result->stocks[i].weight * 100,
                   result->stocks[i].allocation_amount);
            total_allocated += result->stocks[i].allocation_amount;
        }
    }
    
    printf("----------------------------------------------------------------------------\n");
    printf("Total Allocated: $%.2f (%.1f%% of capital)\n\n", 
           total_allocated, (total_allocated / result->total_capital) * 100);
    
    printf("========================================================================\n");
    printf("                        PORTFOLIO STATISTICS                            \n");
    printf("========================================================================\n\n");
    
    printf("Expected Return:       %.2f%% per year\n", result->expected_portfolio_return);
    printf("Portfolio Volatility:  %.2f%% per year\n", result->portfolio_volatility);
    printf("Sharpe Ratio:          %.3f\n", result->portfolio_sharpe_ratio);
    printf("Risk-Free Rate:        %.2f%%\n", result->risk_free_rate);
    
    // Risk assessment
    printf("\nRisk Assessment:       ");
    if (result->portfolio_volatility < 10) printf("LOW RISK\n");
    else if (result->portfolio_volatility < 20) printf("MODERATE RISK\n");
    else printf("HIGH RISK\n");
    
    // Return assessment
    printf("Return Assessment:     ");
    if (result->expected_portfolio_return < 5) printf("CONSERVATIVE\n");
    else if (result->expected_portfolio_return < 15) printf("BALANCED\n");
    else printf("AGGRESSIVE\n");
    
    printf("\n");
}

/**
 * Print stock comparison table
 */
void print_stock_comparison(Stock **stocks, int num_stocks) {
    printf("\n========================================================================\n");
    printf("                          STOCK COMPARISON                              \n");
    printf("========================================================================\n\n");
    
    printf("%-10s %12s %12s %12s %12s\n", 
           "Symbol", "Return%", "Volatility%", "Sharpe", "Assessment");
    printf("----------------------------------------------------------------------------\n");
    
    for (int i = 0; i < num_stocks; i++) {
        StockMetrics metrics;
        calculate_stock_metrics(stocks[i], &metrics, 252, 3.0);
        
        const char *assessment;
        if (metrics.sharpe_ratio > 1.0) assessment = "EXCELLENT";
        else if (metrics.sharpe_ratio > 0.5) assessment = "GOOD";
        else if (metrics.sharpe_ratio > 0.0) assessment = "FAIR";
        else assessment = "POOR";
        
        printf("%-10s %11.2f%% %11.2f%% %11.3f  %s\n",
               metrics.symbol, metrics.expected_return, 
               metrics.volatility, metrics.sharpe_ratio, assessment);
    }
    
    printf("\n");
}

/**
 * Free optimization result
 */
void free_optimization_result(OptimizationResult *result) {
    if (result) {
        free(result->stocks);
        free(result);
    }
}

/**
 * Optimize portfolio for maximum Sharpe Ratio
 */
OptimizationResult* optimize_max_sharpe(Stock **stocks, int num_stocks, 
                                       double capital, double risk_free_rate) {
    OptimizationConstraints constraints = create_default_constraints();
    return optimize_portfolio_greedy(stocks, num_stocks, capital, constraints);
}