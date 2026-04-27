/*
 * ============================================================================
 * File: logger.h
 * Description: Structured logging system with severity levels, module tags,
 *              and optional file output. Thread-timestamp on every line.
 *
 * Author: Prem Kudale
 * ============================================================================
 */

#ifndef LOGGER_H
#define LOGGER_H

#include <stdio.h>
#include <stdarg.h>
#include <stdbool.h>

/* ========================================================================== */
/*  LOG LEVELS                                                                 */
/* ========================================================================== */

typedef enum {
    LOG_TRACE = 0,
    LOG_DEBUG = 1,
    LOG_INFO  = 2,
    LOG_WARN  = 3,
    LOG_ERROR = 4,
    LOG_FATAL = 5,
} LogLevel;

/* ========================================================================== */
/*  API                                                                        */
/* ========================================================================== */

/**
 * Initialise the logging subsystem.
 * @param log_file   Path to log file (NULL = stdout only)
 * @param min_level  Minimum severity to emit
 * @param to_stdout  Also echo to stdout?
 */
void log_init(const char *log_file, LogLevel min_level, bool to_stdout);

/**
 * Shut down the logging subsystem (flushes and closes files).
 */
void log_shutdown(void);

/**
 * Set the minimum log level at runtime.
 */
void log_set_level(LogLevel level);

/**
 * Core logging function.
 * Prefer the convenience macros below.
 */
void log_msg(LogLevel level, const char *module, const char *fmt, ...);

/* ---- Convenience Macros -------------------------------------------------- */

#define LOG_TRACE(mod, ...) log_msg(LOG_TRACE, (mod), __VA_ARGS__)
#define LOG_DEBUG(mod, ...) log_msg(LOG_DEBUG, (mod), __VA_ARGS__)
#define LOG_INFO(mod, ...)  log_msg(LOG_INFO,  (mod), __VA_ARGS__)
#define LOG_WARN(mod, ...)  log_msg(LOG_WARN,  (mod), __VA_ARGS__)
#define LOG_ERROR(mod, ...) log_msg(LOG_ERROR, (mod), __VA_ARGS__)
#define LOG_FATAL(mod, ...) log_msg(LOG_FATAL, (mod), __VA_ARGS__)

/**
 * Get string representation of a log level.
 */
const char *log_level_str(LogLevel level);

#endif /* LOGGER_H */
