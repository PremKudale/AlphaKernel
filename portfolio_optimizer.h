/*
 * ============================================================================
 * File: portfolio_optimizer.h
 * Description: Portfolio optimization using Dynamic Programming and other algorithms
 * ============================================================================
 */

#ifndef PORTFOLIO_OPTIMIZER_H
#define PORTFOLIO_OPTIMIZER_H

#include "data_structures.h"
#include "market_data.h"

// ============================================================================
// STRUCTURES
// ============================================================================

/**
 * Stock metrics for optimization
 */
typedef struct {
    char symbol[MAX_SYMBOL_LENGTH];
    double expected_return;     // Expected annual return (%)
    double volatility;           // Standard deviation of returns (risk)
    double sharpe_ratio;        // Risk-adjusted return
    double weight;              // Allocation weight (0-1)
    double allocation_amount;   // Dollar amount to allocate
} StockMetrics;

/**
 * Portfolio optimization result
 */
typedef struct {
    StockMetrics *stocks;
    int num_stocks;
    double total_capital;
    double expected_portfolio_return;
    double portfolio_volatility;
    double portfolio_sharpe_ratio;
    double risk_free_rate;
} OptimizationResult;

/**
 * Optimization constraints
 */
typedef struct {
    double min_weight;          // Minimum weight per stock (e.g., 0.05 = 5%)
    double max_weight;          // Maximum weight per stock (e.g., 0.40 = 40%)
    double max_risk;            // Maximum portfolio volatility
    double target_return;       // Target return (optional)
    int max_stocks;             // Maximum number of stocks in portfolio
} OptimizationConstraints;

// ============================================================================
// FUNCTION PROTOTYPES
// ============================================================================

// Risk calculations
double calculate_stock_return(Stock *stock, int period);
double calculate_stock_volatility(Stock *stock, int period);
double calculate_sharpe_ratio(double returns, double risk, double risk_free_rate);

// Portfolio metrics
void calculate_stock_metrics(Stock *stock, StockMetrics *metrics, int period, double risk_free_rate);
double calculate_portfolio_return(StockMetrics *stocks, int num_stocks);
double calculate_portfolio_volatility(StockMetrics *stocks, int num_stocks, double **covariance_matrix);
double** create_covariance_matrix(Stock **stocks, int num_stocks, int period);
void free_covariance_matrix(double **matrix, int size);

// Optimization algorithms
OptimizationResult* optimize_portfolio_dp(Stock **stocks, int num_stocks, 
                                         double capital, OptimizationConstraints constraints);
OptimizationResult* optimize_portfolio_greedy(Stock **stocks, int num_stocks, 
                                              double capital, OptimizationConstraints constraints);
OptimizationResult* optimize_max_sharpe(Stock **stocks, int num_stocks, 
                                       double capital, double risk_free_rate);

// Utility functions
OptimizationConstraints create_default_constraints();
void print_optimization_result(OptimizationResult *result);
void free_optimization_result(OptimizationResult *result);

// Risk-Return analysis
void plot_efficient_frontier(Stock **stocks, int num_stocks, double capital);
void print_stock_comparison(Stock **stocks, int num_stocks);

#endif // PORTFOLIO_OPTIMIZER_H