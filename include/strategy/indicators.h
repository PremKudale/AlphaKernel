/*
 * ============================================================================
 * File: indicators.h
 * Description: Technical indicators for trading strategies
 * ============================================================================
 */

#ifndef INDICATORS_H
#define INDICATORS_H

#include "data_structures.h"
#include "market_data.h"

// ============================================================================
// INDICATOR RESULT STRUCTURES
// ============================================================================

/**
 * Moving Average result
 */
typedef struct {
    double *values;
    int size;
    int period;
} MovingAverage;

/**
 * RSI (Relative Strength Index) result
 */
typedef struct {
    double *values;
    int size;
    int period;
} RSI;

/**
 * Bollinger Bands result
 */
typedef struct {
    double *upper;
    double *middle;
    double *lower;
    int size;
    int period;
    double std_dev_multiplier;
} BollingerBands;

/**
 * MACD (Moving Average Convergence Divergence) result
 */
typedef struct {
    double *macd_line;
    double *signal_line;
    double *histogram;
    int size;
    int fast_period;
    int slow_period;
    int signal_period;
} MACD;

// ============================================================================
// FUNCTION PROTOTYPES
// ============================================================================

// Moving Averages
MovingAverage* calculate_sma(Stock *stock, int period);
MovingAverage* calculate_ema(Stock *stock, int period);
void free_moving_average(MovingAverage *ma);

// RSI
RSI* calculate_rsi(Stock *stock, int period);
void free_rsi(RSI *rsi);

// Bollinger Bands
BollingerBands* calculate_bollinger_bands(Stock *stock, int period, double std_multiplier);
void free_bollinger_bands(BollingerBands *bb);

// MACD
MACD* calculate_macd(Stock *stock, int fast_period, int slow_period, int signal_period);
void free_macd(MACD *macd);

// Helper functions
double get_latest_sma(MovingAverage *ma);
double get_latest_ema(MovingAverage *ma);
double get_latest_rsi(RSI *rsi);
void get_latest_bollinger(BollingerBands *bb, double *upper, double *middle, double *lower);
void get_latest_macd(MACD *macd, double *macd_val, double *signal_val, double *hist_val);

// Print functions for debugging
void print_indicator_summary(Stock *stock);

#endif // INDICATORS_H