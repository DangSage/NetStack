/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * Unified Logger - Common logging interface for NetStack
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef COMMON_LOGGER_H
#define COMMON_LOGGER_H

#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <string.h>
// Log levels (ordered by verbosity)
typedef enum {
    LOG_LEVEL_FATAL = 0,
    LOG_LEVEL_ERROR,
    LOG_LEVEL_WARN,
    LOG_LEVEL_INFO,
    LOG_LEVEL_DEBUG,
    LOG_LEVEL_TRACE,
    LOG_LEVEL_COUNT
} LogLevel;

// Simplified logger configuration (no categories, no mutex)
typedef struct {
    LogLevel console_level;
    LogLevel file_level;
    FILE* log_file;
    char log_file_path[256];
    int log_to_console;
    int log_to_file;
    char timestamp_format[32];
} LoggerConfig;

// Initialize/cleanup
void logger_init(void);
void logger_init_with_file(const char* filename);
void logger_close(void);

// Configuration
void logger_set_console_level(LogLevel level);
void logger_set_file_level(LogLevel level);
void logger_set_console_output(int enabled);
void logger_set_file_output(int enabled);
LogLevel logger_get_console_level(void);
LogLevel logger_get_file_level(void);

// Core logging function (internal)
void _logger_log(LogLevel level, const char* file, int line, const char* format, ...);

// Convenience macros (category parameter kept for compatibility but ignored)
#define LOG_FATAL(cat, ...)   _logger_log(LOG_LEVEL_FATAL, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_ERROR(cat, ...)   _logger_log(LOG_LEVEL_ERROR, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_WARN(cat, ...)    _logger_log(LOG_LEVEL_WARN, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_INFO(cat, ...)    _logger_log(LOG_LEVEL_INFO, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_DEBUG(cat, ...)   _logger_log(LOG_LEVEL_DEBUG, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_TRACE(cat, ...)   _logger_log(LOG_LEVEL_TRACE, __FILE__, __LINE__, __VA_ARGS__)

// Compatibility macros for old code
#define Logger_Log(msg) _logger_log(LOG_LEVEL_INFO, __FILE__, __LINE__, "%s", msg)
#define Logger_LogToFile(msg) _logger_log(LOG_LEVEL_DEBUG, __FILE__, __LINE__, "%s", msg)
#define Logger_SetVerboseConsole(enabled) logger_set_console_level(enabled ? LOG_LEVEL_DEBUG : LOG_LEVEL_INFO)

// Initialize logger on program start (called automatically)
void _logger_auto_init(void);

// Access to internal arrays for UI
extern const char* log_level_names[];
extern LoggerConfig logger_config;

#endif // COMMON_LOGGER_H