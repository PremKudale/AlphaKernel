/*
 * ============================================================================
 * File: timing.h
 * Description: High-resolution timing utilities for latency measurement.
 *              Uses QueryPerformanceCounter on Windows,
 *              clock_gettime(CLOCK_MONOTONIC) on POSIX.
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#ifndef TIMING_H
#define TIMING_H

#include <stdint.h>

/* ========================================================================== */
/*  TIMESTAMP                                                                  */
/* ========================================================================== */

/**
 * Get current timestamp in nanoseconds (monotonic clock).
 */
uint64_t timing_now_ns(void);

/**
 * Get current timestamp in microseconds.
 */
uint64_t timing_now_us(void);

/**
 * Get elapsed nanoseconds since `start_ns`.
 */
uint64_t timing_elapsed_ns(uint64_t start_ns);

/**
 * Get elapsed microseconds since `start_ns`.
 */
double timing_elapsed_us(uint64_t start_ns);

/* ========================================================================== */
/*  LATENCY HISTOGRAM                                                          */
/* ========================================================================== */

#define HISTOGRAM_BUCKETS 64

typedef struct {
    uint64_t buckets[HISTOGRAM_BUCKETS]; /* count per bucket              */
    uint64_t min_ns;
    uint64_t max_ns;
    uint64_t total_ns;
    uint64_t count;
    double   bucket_width_ns;            /* width of each bucket          */
} LatencyHistogram;

/**
 * Initialise a latency histogram.
 * @param max_latency_ns  Upper bound of the histogram range
 */
void histogram_init(LatencyHistogram *h, uint64_t max_latency_ns);

/**
 * Record a latency sample.
 */
void histogram_record(LatencyHistogram *h, uint64_t latency_ns);

/**
 * Get the p-th percentile latency (p in 0–100).
 */
uint64_t histogram_percentile(const LatencyHistogram *h, double p);

/**
 * Print a human-readable histogram summary.
 */
void histogram_print(const LatencyHistogram *h, const char *label);

/* ========================================================================== */
/*  BENCHMARK MACRO                                                            */
/* ========================================================================== */

#define BENCHMARK_START(name)  uint64_t _bench_##name = timing_now_ns()
#define BENCHMARK_END(name)    timing_elapsed_us(_bench_##name)

#endif /* TIMING_H */
