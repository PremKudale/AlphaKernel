/*
 * ============================================================================
 * File: timing.c
 * Description: High-resolution timing implementation.
 *              Platform-specific: Windows (QPC) and POSIX (clock_gettime).
 * ============================================================================
 */

#include "../../include/utils/timing.h"
#include <stdio.h>
#include <string.h>
#include <float.h>

/* ========================================================================== */
/*  PLATFORM-SPECIFIC TIMESTAMP                                                */
/* ========================================================================== */

#ifdef _WIN32
#include <windows.h>

static uint64_t g_qpc_freq = 0;

static void timing_init_freq(void)
{
    if (g_qpc_freq == 0) {
        LARGE_INTEGER freq;
        QueryPerformanceFrequency(&freq);
        g_qpc_freq = (uint64_t)freq.QuadPart;
    }
}

uint64_t timing_now_ns(void)
{
    timing_init_freq();
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    /* Convert to nanoseconds: counter * 1e9 / freq */
    return (uint64_t)((double)counter.QuadPart * 1e9 / (double)g_qpc_freq);
}

#else /* POSIX */
#include <time.h>

uint64_t timing_now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

#endif

uint64_t timing_now_us(void)
{
    return timing_now_ns() / 1000;
}

uint64_t timing_elapsed_ns(uint64_t start_ns)
{
    return timing_now_ns() - start_ns;
}

double timing_elapsed_us(uint64_t start_ns)
{
    return (double)timing_elapsed_ns(start_ns) / 1000.0;
}

/* ========================================================================== */
/*  LATENCY HISTOGRAM                                                          */
/* ========================================================================== */

void histogram_init(LatencyHistogram *h, uint64_t max_latency_ns)
{
    if (!h) return;
    memset(h, 0, sizeof(LatencyHistogram));
    h->min_ns = UINT64_MAX;
    h->max_ns = 0;
    h->bucket_width_ns = (double)max_latency_ns / HISTOGRAM_BUCKETS;
}

void histogram_record(LatencyHistogram *h, uint64_t latency_ns)
{
    if (!h) return;

    h->count++;
    h->total_ns += latency_ns;

    if (latency_ns < h->min_ns) h->min_ns = latency_ns;
    if (latency_ns > h->max_ns) h->max_ns = latency_ns;

    int bucket = (int)((double)latency_ns / h->bucket_width_ns);
    if (bucket >= HISTOGRAM_BUCKETS) bucket = HISTOGRAM_BUCKETS - 1;
    if (bucket < 0) bucket = 0;
    h->buckets[bucket]++;
}

uint64_t histogram_percentile(const LatencyHistogram *h, double p)
{
    if (!h || h->count == 0) return 0;

    uint64_t target = (uint64_t)(h->count * p / 100.0);
    uint64_t cumulative = 0;

    for (int i = 0; i < HISTOGRAM_BUCKETS; i++) {
        cumulative += h->buckets[i];
        if (cumulative >= target) {
            return (uint64_t)((i + 0.5) * h->bucket_width_ns);
        }
    }

    return h->max_ns;
}

void histogram_print(const LatencyHistogram *h, const char *label)
{
    if (!h || h->count == 0) {
        printf("  %s: No samples recorded\n", label ? label : "Histogram");
        return;
    }

    double avg_ns = (double)h->total_ns / (double)h->count;

    printf("\n  %s Latency Statistics\n", label ? label : "");
    printf("  ──────────────────────────────────────\n");
    printf("  Samples:     %llu\n", (unsigned long long)h->count);
    printf("  Min:         %.2f us\n", h->min_ns / 1000.0);
    printf("  Max:         %.2f us\n", h->max_ns / 1000.0);
    printf("  Avg:         %.2f us\n", avg_ns / 1000.0);
    printf("  P50:         %.2f us\n", histogram_percentile(h, 50) / 1000.0);
    printf("  P95:         %.2f us\n", histogram_percentile(h, 95) / 1000.0);
    printf("  P99:         %.2f us\n", histogram_percentile(h, 99) / 1000.0);
    printf("\n");
}
