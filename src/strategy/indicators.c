/*
 * ============================================================================
 * File: indicators.c
 * Description: Complete technical indicators implementation
 * ============================================================================
 */

#include "indicators.h"

// ============================================================================
// SIMPLE MOVING AVERAGE (SMA)
// ============================================================================

/**
 * Calculate Simple Moving Average
 * Time Complexity: O(n) where n is number of price points
 */
MovingAverage* calculate_sma(Stock *stock, int period) {
    if (!stock || stock->size < period) return NULL;
    
    MovingAverage *ma = (MovingAverage*)malloc(sizeof(MovingAverage));
    if (!ma) return NULL;
    
    ma->size = stock->size - period + 1;
    ma->period = period;
    ma->values = (double*)malloc(ma->size * sizeof(double));
    
    if (!ma->values) {
        free(ma);
        return NULL;
    }
    
    // Calculate SMA using circular queue for efficiency
    CircularQueue *queue = create_circular_queue(period);
    int ma_index = 0;
    
    for (int i = 0; i < stock->size; i++) {
        enqueue(queue, stock->prices[i].close);
        
        if (i >= period - 1) {
            ma->values[ma_index++] = get_queue_average(queue);
        }
    }
    
    free_circular_queue(queue);
    return ma;
}

/**
 * Calculate Exponential Moving Average
 * EMA = Price(t) × k + EMA(y) × (1 − k)
 * where k = 2 / (N + 1)
 */
MovingAverage* calculate_ema(Stock *stock, int period) {
    if (!stock || stock->size < period) return NULL;
    
    MovingAverage *ma = (MovingAverage*)malloc(sizeof(MovingAverage));
    if (!ma) return NULL;
    
    ma->size = stock->size - period + 1;
    ma->period = period;
    ma->values = (double*)malloc(ma->size * sizeof(double));
    
    if (!ma->values) {
        free(ma);
        return NULL;
    }
    
    double multiplier = 2.0 / (period + 1.0);
    
    // Calculate initial SMA for first EMA value
    double sum = 0.0;
    for (int i = 0; i < period; i++) {
        sum += stock->prices[i].close;
    }
    ma->values[0] = sum / period;
    
    // Calculate subsequent EMA values
    for (int i = 1; i < ma->size; i++) {
        double price = stock->prices[period + i - 1].close;
        ma->values[i] = (price - ma->values[i-1]) * multiplier + ma->values[i-1];
    }
    
    return ma;
}

/**
 * Get latest SMA value
 */
double get_latest_sma(MovingAverage *ma) {
    if (!ma || ma->size == 0) return 0.0;
    return ma->values[ma->size - 1];
}

/**
 * Get latest EMA value
 */
double get_latest_ema(MovingAverage *ma) {
    return get_latest_sma(ma);  // Same implementation
}

/**
 * Free moving average memory
 */
void free_moving_average(MovingAverage *ma) {
    if (ma) {
        free(ma->values);
        free(ma);
    }
}

// ============================================================================
// RELATIVE STRENGTH INDEX (RSI)
// ============================================================================

/**
 * Calculate RSI
 * RSI = 100 - (100 / (1 + RS))
 * RS = Average Gain / Average Loss
 */
RSI* calculate_rsi(Stock *stock, int period) {
    if (!stock || stock->size < period + 1) return NULL;
    
    RSI *rsi = (RSI*)malloc(sizeof(RSI));
    if (!rsi) return NULL;
    
    rsi->size = stock->size - period;
    rsi->period = period;
    rsi->values = (double*)malloc(rsi->size * sizeof(double));
    
    if (!rsi->values) {
        free(rsi);
        return NULL;
    }
    
    // Calculate price changes
    double *changes = (double*)malloc((stock->size - 1) * sizeof(double));
    for (int i = 1; i < stock->size; i++) {
        changes[i-1] = stock->prices[i].close - stock->prices[i-1].close;
    }
    
    // Calculate initial average gain and loss
    double avg_gain = 0.0, avg_loss = 0.0;
    for (int i = 0; i < period; i++) {
        if (changes[i] > 0) {
            avg_gain += changes[i];
        } else {
            avg_loss += fabs(changes[i]);
        }
    }
    avg_gain /= period;
    avg_loss /= period;
    
    // Calculate RSI values
    for (int i = 0; i < rsi->size; i++) {
        if (avg_loss == 0.0) {
            rsi->values[i] = 100.0;
        } else {
            double rs = avg_gain / avg_loss;
            rsi->values[i] = 100.0 - (100.0 / (1.0 + rs));
        }
        
        // Update average gain/loss using smoothing
        if (i < rsi->size - 1) {
            double change = changes[period + i];
            double gain = (change > 0) ? change : 0.0;
            double loss = (change < 0) ? fabs(change) : 0.0;
            
            avg_gain = (avg_gain * (period - 1) + gain) / period;
            avg_loss = (avg_loss * (period - 1) + loss) / period;
        }
    }
    
    free(changes);
    return rsi;
}

/**
 * Get latest RSI value
 */
double get_latest_rsi(RSI *rsi) {
    if (!rsi || rsi->size == 0) return 50.0;
    return rsi->values[rsi->size - 1];
}

/**
 * Free RSI memory
 */
void free_rsi(RSI *rsi) {
    if (rsi) {
        free(rsi->values);
        free(rsi);
    }
}

// ============================================================================
// BOLLINGER BANDS
// ============================================================================

/**
 * Calculate Bollinger Bands
 * Middle Band = SMA(period)
 * Upper Band = Middle + (std_dev * multiplier)
 * Lower Band = Middle - (std_dev * multiplier)
 */
BollingerBands* calculate_bollinger_bands(Stock *stock, int period, double std_multiplier) {
    if (!stock || stock->size < period) return NULL;
    
    BollingerBands *bb = (BollingerBands*)malloc(sizeof(BollingerBands));
    if (!bb) return NULL;
    
    bb->size = stock->size - period + 1;
    bb->period = period;
    bb->std_dev_multiplier = std_multiplier;
    
    bb->upper = (double*)malloc(bb->size * sizeof(double));
    bb->middle = (double*)malloc(bb->size * sizeof(double));
    bb->lower = (double*)malloc(bb->size * sizeof(double));
    
    if (!bb->upper || !bb->middle || !bb->lower) {
        free(bb->upper);
        free(bb->middle);
        free(bb->lower);
        free(bb);
        return NULL;
    }
    
    // Calculate middle band (SMA)
    for (int i = 0; i < bb->size; i++) {
        double sum = 0.0;
        for (int j = 0; j < period; j++) {
            sum += stock->prices[i + j].close;
        }
        bb->middle[i] = sum / period;
        
        // Calculate standard deviation
        double variance = 0.0;
        for (int j = 0; j < period; j++) {
            double diff = stock->prices[i + j].close - bb->middle[i];
            variance += diff * diff;
        }
        double std_dev = sqrt(variance / period);
        
        // Calculate upper and lower bands
        bb->upper[i] = bb->middle[i] + (std_dev * std_multiplier);
        bb->lower[i] = bb->middle[i] - (std_dev * std_multiplier);
    }
    
    return bb;
}

/**
 * Get latest Bollinger Band values
 */
void get_latest_bollinger(BollingerBands *bb, double *upper, double *middle, double *lower) {
    if (!bb || bb->size == 0) {
        *upper = *middle = *lower = 0.0;
        return;
    }
    
    *upper = bb->upper[bb->size - 1];
    *middle = bb->middle[bb->size - 1];
    *lower = bb->lower[bb->size - 1];
}

/**
 * Free Bollinger Bands memory
 */
void free_bollinger_bands(BollingerBands *bb) {
    if (bb) {
        free(bb->upper);
        free(bb->middle);
        free(bb->lower);
        free(bb);
    }
}

// ============================================================================
// MACD (Moving Average Convergence Divergence)
// ============================================================================

/**
 * Calculate MACD
 * MACD Line = 12-day EMA - 26-day EMA
 * Signal Line = 9-day EMA of MACD Line
 * Histogram = MACD Line - Signal Line
 */
MACD* calculate_macd(Stock *stock, int fast_period, int slow_period, int signal_period) {
    if (!stock || stock->size < slow_period) return NULL;
    
    MACD *macd = (MACD*)malloc(sizeof(MACD));
    if (!macd) return NULL;
    
    macd->fast_period = fast_period;
    macd->slow_period = slow_period;
    macd->signal_period = signal_period;
    
    // Calculate EMAs
    MovingAverage *fast_ema = calculate_ema(stock, fast_period);
    MovingAverage *slow_ema = calculate_ema(stock, slow_period);
    
    if (!fast_ema || !slow_ema) {
        free_moving_average(fast_ema);
        free_moving_average(slow_ema);
        free(macd);
        return NULL;
    }
    
    // Calculate MACD line
    macd->size = slow_ema->size;
    macd->macd_line = (double*)malloc(macd->size * sizeof(double));
    
    int offset = fast_ema->size - slow_ema->size;
    for (int i = 0; i < macd->size; i++) {
        macd->macd_line[i] = fast_ema->values[i + offset] - slow_ema->values[i];
    }
    
    // Calculate signal line (EMA of MACD line)
    macd->signal_line = (double*)malloc(macd->size * sizeof(double));
    double multiplier = 2.0 / (signal_period + 1.0);
    
    // Initial signal value (SMA of first signal_period MACD values)
    double sum = 0.0;
    for (int i = 0; i < signal_period && i < macd->size; i++) {
        sum += macd->macd_line[i];
    }
    macd->signal_line[signal_period - 1] = sum / signal_period;
    
    // Calculate remaining signal values
    for (int i = signal_period; i < macd->size; i++) {
        macd->signal_line[i] = (macd->macd_line[i] - macd->signal_line[i-1]) * multiplier + 
                                macd->signal_line[i-1];
    }
    
    // Fill earlier signal values with 0
    for (int i = 0; i < signal_period - 1; i++) {
        macd->signal_line[i] = 0.0;
    }
    
    // Calculate histogram
    macd->histogram = (double*)malloc(macd->size * sizeof(double));
    for (int i = 0; i < macd->size; i++) {
        macd->histogram[i] = macd->macd_line[i] - macd->signal_line[i];
    }
    
    free_moving_average(fast_ema);
    free_moving_average(slow_ema);
    
    return macd;
}

/**
 * Get latest MACD values
 */
void get_latest_macd(MACD *macd, double *macd_val, double *signal_val, double *hist_val) {
    if (!macd || macd->size == 0) {
        *macd_val = *signal_val = *hist_val = 0.0;
        return;
    }
    
    *macd_val = macd->macd_line[macd->size - 1];
    *signal_val = macd->signal_line[macd->size - 1];
    *hist_val = macd->histogram[macd->size - 1];
}

/**
 * Free MACD memory
 */
void free_macd(MACD *macd) {
    if (macd) {
        free(macd->macd_line);
        free(macd->signal_line);
        free(macd->histogram);
        free(macd);
    }
}

// ============================================================================
// UTILITY FUNCTIONS
// ============================================================================

/**
 * Print indicator summary for a stock
 */
void print_indicator_summary(Stock *stock) {
    if (!stock) return;
    
    printf("\n============================================================\n");
    printf("          TECHNICAL INDICATORS: %-10s              \n", stock->symbol);
    printf("============================================================\n\n");
    
    // Calculate and display various indicators
    MovingAverage *sma20 = calculate_sma(stock, 20);
    MovingAverage *sma50 = calculate_sma(stock, 50);
    MovingAverage *ema12 = calculate_ema(stock, 12);
    RSI *rsi14 = calculate_rsi(stock, 14);
    BollingerBands *bb20 = calculate_bollinger_bands(stock, 20, 2.0);
    MACD *macd_indicator = calculate_macd(stock, 12, 26, 9);
    
    double current_price = stock->prices[stock->size - 1].close;
    
    printf("Current Price:      $%.2f\n\n", current_price);
    
    if (sma20) {
        printf("SMA(20):            $%.2f\n", get_latest_sma(sma20));
    }
    if (sma50) {
        printf("SMA(50):            $%.2f\n", get_latest_sma(sma50));
    }
    if (ema12) {
        printf("EMA(12):            $%.2f\n", get_latest_ema(ema12));
    }
    
    printf("\n");
    
    if (rsi14) {
        double rsi_val = get_latest_rsi(rsi14);
        printf("RSI(14):            %.2f ", rsi_val);
        if (rsi_val < 30) printf("[OVERSOLD]\n");
        else if (rsi_val > 70) printf("[OVERBOUGHT]\n");
        else printf("[NEUTRAL]\n");
    }
    
    printf("\n");
    
    if (bb20) {
        double upper, middle, lower;
        get_latest_bollinger(bb20, &upper, &middle, &lower);
        printf("Bollinger Bands(20, 2):\n");
        printf("  Upper:            $%.2f\n", upper);
        printf("  Middle:           $%.2f\n", middle);
        printf("  Lower:            $%.2f\n", lower);
        printf("  Position:         %.1f%% of band\n", 
               ((current_price - lower) / (upper - lower)) * 100);
    }
    
    printf("\n");
    
    if (macd_indicator) {
        double macd_val, signal_val, hist_val;
        get_latest_macd(macd_indicator, &macd_val, &signal_val, &hist_val);
        printf("MACD(12,26,9):\n");
        printf("  MACD Line:        %.3f\n", macd_val);
        printf("  Signal Line:      %.3f\n", signal_val);
        printf("  Histogram:        %.3f ", hist_val);
        if (hist_val > 0) printf("[BULLISH]\n");
        else printf("[BEARISH]\n");
    }
    
    printf("\n");
    
    // Cleanup
    free_moving_average(sma20);
    free_moving_average(sma50);
    free_moving_average(ema12);
    free_rsi(rsi14);
    free_bollinger_bands(bb20);
    free_macd(macd_indicator);
}