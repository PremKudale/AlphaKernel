/*
 * ============================================================================
 * File: logger.c
 * Description: Structured logging implementation.
 * ============================================================================
 */

#include "../../include/utils/logger.h"
#include <time.h>
#include <string.h>

/* ========================================================================== */
/*  INTERNAL STATE                                                             */
/* ========================================================================== */

static FILE     *g_log_file   = NULL;
static LogLevel  g_min_level  = LOG_INFO;
static bool      g_to_stdout  = true;
static bool      g_initialised = false;

static const char *LEVEL_NAMES[] = {
    "TRACE", "DEBUG", "INFO ", "WARN ", "ERROR", "FATAL"
};

static const char *LEVEL_COLORS[] = {
    "\033[90m",     /* TRACE: gray       */
    "\033[36m",     /* DEBUG: cyan       */
    "\033[32m",     /* INFO:  green      */
    "\033[33m",     /* WARN:  yellow     */
    "\033[31m",     /* ERROR: red        */
    "\033[1;31m",   /* FATAL: bold red   */
};

#define COLOR_RESET "\033[0m"

/* ========================================================================== */
/*  API IMPLEMENTATION                                                         */
/* ========================================================================== */

void log_init(const char *log_file, LogLevel min_level, bool to_stdout)
{
    g_min_level = min_level;
    g_to_stdout = to_stdout;

    if (log_file) {
        g_log_file = fopen(log_file, "a");
        if (!g_log_file) {
            fprintf(stderr, "[LOGGER] Failed to open log file: %s\n", log_file);
        }
    }

    g_initialised = true;
}

void log_shutdown(void)
{
    if (g_log_file) {
        fflush(g_log_file);
        fclose(g_log_file);
        g_log_file = NULL;
    }
    g_initialised = false;
}

void log_set_level(LogLevel level)
{
    g_min_level = level;
}

const char *log_level_str(LogLevel level)
{
    if (level >= 0 && level <= LOG_FATAL) {
        return LEVEL_NAMES[level];
    }
    return "?????";
}

void log_msg(LogLevel level, const char *module, const char *fmt, ...)
{
    if (level < g_min_level) return;

    /* Get current time */
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buf[32];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);

    /* Format the user message */
    char msg_buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg_buf, sizeof(msg_buf), fmt, args);
    va_end(args);

    /* Write to stdout with colors */
    if (g_to_stdout) {
        fprintf(stdout, "%s %s[%s]%s [%-12s] %s\n",
                time_buf,
                LEVEL_COLORS[level], LEVEL_NAMES[level], COLOR_RESET,
                module ? module : "SYSTEM",
                msg_buf);
        fflush(stdout);
    }

    /* Write to file without colors */
    if (g_log_file) {
        fprintf(g_log_file, "%s [%s] [%-12s] %s\n",
                time_buf, LEVEL_NAMES[level],
                module ? module : "SYSTEM",
                msg_buf);
        fflush(g_log_file);
    }
}
