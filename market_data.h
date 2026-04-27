/*
 * ============================================================================
 * File: market_data.h
 * Description: Market data loading and management system
 * ============================================================================
 */

#ifndef MARKET_DATA_H
#define MARKET_DATA_H

#include "data_structures.h"

// ============================================================================
// MARKET DATA STRUCTURES
// ============================================================================

/**
 * Market data manager - holds all stocks
 */
typedef struct {
    HashTable *stocks;
    char **symbols;
    int num_stocks;
    int capacity;
} MarketData;

// ============================================================================
// FUNCTION PROTOTYPES
// ============================================================================

// Market data management
MarketData* create_market_data();
int load_stock_from_csv(MarketData *market, const char *symbol, const char *filename);
Stock* get_stock_data(MarketData *market, const char *symbol);
void free_market_data(MarketData *market);

// CSV parsing
int parse_csv_line(char *line, PriceData *data);
int count_csv_lines(const char *filename);
void trim_whitespace(char *str);

// Data validation
int validate_price_data(PriceData *data);
int validate_date(Date date);

// Data generation (for testing)
void generate_sample_data(const char *symbol, const char *filename, int num_days);
void generate_random_walk_prices(double *prices, int size, double initial_price);

// Statistics
void print_stock_statistics(Stock *stock);
double get_stock_volatility(Stock *stock, int period);
double get_average_volume(Stock *stock, int period);

#endif // MARKET_DATA_H