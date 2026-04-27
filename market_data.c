/*
 * ============================================================================
 * File: market_data.c
 * Description: Complete market data system implementation
 * ============================================================================
 */

#include "market_data.h"
#include <ctype.h>

// ============================================================================
// MARKET DATA MANAGEMENT
// ============================================================================

/**
 * Create new market data manager
 */
MarketData* create_market_data() {
    MarketData *market = (MarketData*)malloc(sizeof(MarketData));
    if (!market) return NULL;
    
    market->stocks = create_hash_table(HASH_TABLE_SIZE);
    if (!market->stocks) {
        free(market);
        return NULL;
    }
    
    market->symbols = (char**)malloc(MAX_STOCKS * sizeof(char*));
    if (!market->symbols) {
        free_hash_table(market->stocks);
        free(market);
        return NULL;
    }
    
    market->num_stocks = 0;
    market->capacity = MAX_STOCKS;
    
    return market;
}

/**
 * Load stock data from CSV file
 * CSV Format: Date,Open,High,Low,Close,Volume
 */
int load_stock_from_csv(MarketData *market, const char *symbol, const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        printf("Error: Cannot open file %s\n", filename);
        return 0;
    }
    
    Stock *stock = create_stock(symbol);
    if (!stock) {
        fclose(file);
        return 0;
    }
    
    char line[256];
    int line_count = 0;
    int data_count = 0;
    
    // Read file line by line
    while (fgets(line, sizeof(line), file)) {
        line_count++;
        
        // Skip header line
        if (line_count == 1) continue;
        
        PriceData data;
        if (parse_csv_line(line, &data)) {
            if (validate_price_data(&data)) {
                add_price_data(stock, data);
                data_count++;
            }
        }
    }
    
    fclose(file);
    
    if (data_count > 0) {
        insert_stock(market->stocks, stock);
        market->symbols[market->num_stocks] = strdup(symbol);
        market->num_stocks++;
        
        printf("✓ Loaded %s: %d price records from %s\n", symbol, data_count, filename);
        return 1;
    } else {
        printf("✗ Failed to load data for %s\n", symbol);
        free_stock(stock);
        return 0;
    }
}

/**
 * Get stock data by symbol
 */
Stock* get_stock_data(MarketData *market, const char *symbol) {
    return lookup_stock(market->stocks, symbol);
}

/**
 * Free market data memory
 */
void free_market_data(MarketData *market) {
    if (!market) return;
    
    // Free all stocks
    for (int i = 0; i < market->num_stocks; i++) {
        Stock *stock = lookup_stock(market->stocks, market->symbols[i]);
        if (stock) {
            free_stock(stock);
        }
        free(market->symbols[i]);
    }
    
    free(market->symbols);
    free_hash_table(market->stocks);
    free(market);
}

// ============================================================================
// CSV PARSING
// ============================================================================

/**
 * Remove leading and trailing whitespace
 */
void trim_whitespace(char *str) {
    if (!str) return;
    
    // Trim leading whitespace
    int start = 0;
    while (str[start] && (str[start] == ' ' || str[start] == '\t' || 
           str[start] == '\n' || str[start] == '\r')) {
        start++;
    }
    
    // Trim trailing whitespace
    int end = strlen(str) - 1;
    while (end >= start && (str[end] == ' ' || str[end] == '\t' || 
           str[end] == '\n' || str[end] == '\r')) {
        end--;
    }
    
    // Move string
    int i;
    for (i = 0; i <= end - start; i++) {
        str[i] = str[start + i];
    }
    str[i] = '\0';
}

/**
 * Parse CSV line into PriceData
 * Format: Date,Open,High,Low,Close,Volume
 * or: YYYY-MM-DD,Open,High,Low,Close,Volume
 */
int parse_csv_line(char *line, PriceData *data) {
    if (!line || !data) return 0;
    
    char line_copy[256];
    strncpy(line_copy, line, sizeof(line_copy) - 1);
    line_copy[sizeof(line_copy) - 1] = '\0';
    
    char *token;
    
    // Parse date
    token = strtok(line_copy, ",");
    if (!token) return 0;
    trim_whitespace(token);
    data->date = string_to_date(token);
    
    // Parse open
    token = strtok(NULL, ",");
    if (!token) return 0;
    data->open = atof(token);
    
    // Parse high
    token = strtok(NULL, ",");
    if (!token) return 0;
    data->high = atof(token);
    
    // Parse low
    token = strtok(NULL, ",");
    if (!token) return 0;
    data->low = atof(token);
    
    // Parse close
    token = strtok(NULL, ",");
    if (!token) return 0;
    data->close = atof(token);
    
    // Parse volume
    token = strtok(NULL, ",\n\r");
    if (!token) return 0;
    data->volume = atol(token);
    
    return 1;
}

/**
 * Count lines in CSV file
 */
int count_csv_lines(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) return 0;
    
    int count = 0;
    char ch;
    
    while ((ch = fgetc(file)) != EOF) {
        if (ch == '\n') count++;
    }
    
    fclose(file);
    return count;
}

// ============================================================================
// DATA VALIDATION
// ============================================================================

/**
 * Validate price data
 */
int validate_price_data(PriceData *data) {
    if (!data) return 0;
    
    // Check date
    if (!validate_date(data->date)) return 0;
    
    // Check prices are positive
    if (data->open <= 0 || data->high <= 0 || 
        data->low <= 0 || data->close <= 0) return 0;
    
    // Check high is highest and low is lowest
    if (data->high < data->low) return 0;
    if (data->high < data->open || data->high < data->close) return 0;
    if (data->low > data->open || data->low > data->close) return 0;
    
    // Check volume is non-negative
    if (data->volume < 0) return 0;
    
    return 1;
}

/**
 * Validate date
 */
int validate_date(Date date) {
    if (date.year < 1900 || date.year > 2100) return 0;
    if (date.month < 1 || date.month > 12) return 0;
    if (date.day < 1 || date.day > 31) return 0;
    
    // Check days in month
    int days_in_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    
    // Leap year check
    if ((date.year % 4 == 0 && date.year % 100 != 0) || (date.year % 400 == 0)) {
        days_in_month[1] = 29;
    }
    
    if (date.day > days_in_month[date.month - 1]) return 0;
    
    return 1;
}

// ============================================================================
// SAMPLE DATA GENERATION
// ============================================================================

/**
 * Generate random walk prices (Geometric Brownian Motion simulation)
 */
void generate_random_walk_prices(double *prices, int size, double initial_price) {
    srand((unsigned int)time(NULL) + rand());
    
    prices[0] = initial_price;
    double mu = 0.0005;      // Daily drift (0.05%)
    double sigma = 0.02;     // Daily volatility (2%)
    
    for (int i = 1; i < size; i++) {
        // Generate random number from normal distribution (Box-Muller transform)
        double u1 = ((double)rand() + 1.0) / ((double)RAND_MAX + 1.0);
        double u2 = ((double)rand() + 1.0) / ((double)RAND_MAX + 1.0);
        double z = sqrt(-2.0 * log(u1)) * cos(2.0 * 3.14159265358979323846 * u2);
        
        // Apply geometric Brownian motion
        double return_pct = mu + sigma * z;
        prices[i] = prices[i-1] * (1.0 + return_pct);
        
        // Ensure price stays positive
        if (prices[i] <= 0) prices[i] = prices[i-1] * 0.99;
    }
}

/**
 * Generate sample CSV data for testing
 */
void generate_sample_data(const char *symbol, const char *filename, int num_days) {
    FILE *file = fopen(filename, "w");
    if (!file) {
        printf("Error: Cannot create file %s\n", filename);
        return;
    }
    
    // Write header
    fprintf(file, "Date,Open,High,Low,Close,Volume\n");
    
    // Generate prices
    double *closes = (double*)malloc(num_days * sizeof(double));
    generate_random_walk_prices(closes, num_days, 100.0);
    
    // Write data
    Date start_date = create_date(2021, 1, 1);
    
    for (int i = 0; i < num_days; i++) {
        // Calculate date (simple increment, ignoring weekends)
        Date current = start_date;
        int days_to_add = i;
        
        // Add days
        current.day += days_to_add;
        
        // Normalize date
        while (current.day > 31) {
            current.day -= 31;
            current.month++;
            if (current.month > 12) {
                current.month = 1;
                current.year++;
            }
        }
        
        // Generate OHLC from close
        double close = closes[i];
        
        double open = close + ((rand() % 100 - 50) / 10000.0 * close);
        double high = close + (fabs((rand() % 100) / 10000.0 * close));
        double low = close - (fabs((rand() % 100) / 10000.0 * close));
        
        // Ensure high is highest and low is lowest
        if (high < open) high = open;
        if (high < close) high = close;
        if (low > open) low = open;
        if (low > close) low = close;
        
        long volume = 1000000 + (rand() % 5000000);
        
        fprintf(file, "%04d-%02d-%02d,%.2f,%.2f,%.2f,%.2f,%ld\n",
                current.year, current.month, current.day,
                open, high, low, close, volume);
    }
    
    free(closes);
    fclose(file);
    
    printf("✓ Generated sample data for %s: %d days in %s\n", 
           symbol, num_days, filename);
}

// ============================================================================
// STATISTICS
// ============================================================================

/**
 * Print stock statistics
 */
void print_stock_statistics(Stock *stock) {
    if (!stock || stock->size == 0) return;
    
    printf("\n=== STOCK STATISTICS: %s ===\n", stock->symbol);
    printf("Total Trading Days: %d\n", stock->size);
    
    // Extract close prices
    double *closes = (double*)malloc(stock->size * sizeof(double));
    double min_price = stock->prices[0].close;
    double max_price = stock->prices[0].close;
    
    for (int i = 0; i < stock->size; i++) {
        closes[i] = stock->prices[i].close;
        if (closes[i] < min_price) min_price = closes[i];
        if (closes[i] > max_price) max_price = closes[i];
    }
    
    double mean_price = calculate_mean(closes, stock->size);
    double std_dev = calculate_std_dev(closes, stock->size);
    
    printf("Price Range: $%.2f - $%.2f\n", min_price, max_price);
    printf("Average Price: $%.2f\n", mean_price);
    printf("Std Deviation: $%.2f (%.2f%%)\n", std_dev, (std_dev/mean_price)*100);
    printf("Latest Price: $%.2f\n", stock->prices[stock->size-1].close);
    printf("Price Change: $%.2f (%.2f%%)\n", 
           stock->prices[stock->size-1].close - stock->prices[0].close,
           ((stock->prices[stock->size-1].close - stock->prices[0].close) / 
            stock->prices[0].close) * 100);
    
    free(closes);
    printf("\n");
}

/**
 * Get stock volatility (standard deviation of returns)
 */
double get_stock_volatility(Stock *stock, int period) {
    if (!stock || stock->size < period + 1) return 0.0;
    
    int start = stock->size - period - 1;
    double *returns = (double*)malloc(period * sizeof(double));
    
    for (int i = 0; i < period; i++) {
        double prev = stock->prices[start + i].close;
        double curr = stock->prices[start + i + 1].close;
        returns[i] = (curr - prev) / prev;
    }
    
    double volatility = calculate_std_dev(returns, period);
    free(returns);
    
    return volatility * 100.0;  // Return as percentage
}

/**
 * Get average trading volume
 */
double get_average_volume(Stock *stock, int period) {
    if (!stock || stock->size < period) return 0.0;
    
    int start = stock->size - period;
    double sum = 0.0;
    
    for (int i = start; i < stock->size; i++) {
        sum += stock->prices[i].volume;
    }
    
    return sum / period;
}