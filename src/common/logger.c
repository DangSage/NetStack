/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * Simplified Logger - Common logging implementation for NetStack
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include "logger.h"
#include <stdlib.h>
#include <stdarg.h>
#include <time.h>

// Global logger configuration
LoggerConfig logger_config = {
    .console_level = LOG_LEVEL_DEBUG,
    .file_level = LOG_LEVEL_DEBUG,
    .log_file = NULL,
    .log_file_path = {0},
    .log_to_console = 1,
    .log_to_file = 0,
    .timestamp_format = "%Y-%m-%d %H:%M:%S"
};

// Log level names
const char* log_level_names[] = {
    "FATAL", "ERROR", "WARN", "INFO", "DEBUG", "TRACE"
};

// Static helper function to get timestamp
static void _get_timestamp(char* buffer, size_t buffer_size) {
    time_t now = time(NULL);
    struct tm* tm_info = localtime(&now);
    strftime(buffer, buffer_size, logger_config.timestamp_format, tm_info);
}

static const char* _get_level_name(LogLevel level) {
    if (level >= 0 && level < LOG_LEVEL_COUNT) {
        return log_level_names[level];
    }
    return "UNKNOWN";
}

void logger_init(void) {
    // Initialize with default settings (no file)
    // Nothing to do - static initialization already done
}

void logger_init_with_file(const char* filename) {
    logger_init();
    
    if (logger_config.log_file != NULL) {
        fclose(logger_config.log_file);
    }
    
    logger_config.log_file = fopen(filename, "a");
    if (logger_config.log_file == NULL) {
        // Log to stderr since file logging failed
        fprintf(stderr, "[LOGGER] Warning: Could not open log file '%s'\n", filename);
    } else {
        strncpy(logger_config.log_file_path, filename, sizeof(logger_config.log_file_path) - 1);
        logger_config.log_file_path[sizeof(logger_config.log_file_path) - 1] = '\0';
        logger_config.log_to_file = 1;
        
        // Write session start marker
        time_t now = time(NULL);
        char time_str[64];
        _get_timestamp(time_str, sizeof(time_str));
        fprintf(logger_config.log_file, "\n=== Session started: %s ===\n", time_str);
        fflush(logger_config.log_file);
    }
}

void logger_close(void) {
    if (logger_config.log_file != NULL) {
        // Write session end marker
        time_t now = time(NULL);
        char time_str[64];
        _get_timestamp(time_str, sizeof(time_str));
        fprintf(logger_config.log_file, "=== Session stopped: %s ===\n\n", time_str);
        fflush(logger_config.log_file);
        fclose(logger_config.log_file);
        logger_config.log_file = NULL;
    }
}

void logger_set_console_level(LogLevel level) {
    logger_config.console_level = level;
}

void logger_set_file_level(LogLevel level) {
    logger_config.file_level = level;
}

void logger_set_console_output(int enabled) {
    logger_config.log_to_console = enabled ? 1 : 0;
}

void logger_set_file_output(int enabled) {
    logger_config.log_to_file = enabled ? 1 : 0;
}

LogLevel logger_get_console_level(void) {
    return logger_config.console_level;
}

LogLevel logger_get_file_level(void) {
    return logger_config.file_level;
}

void _logger_log(LogLevel level, const char* file, int line, const char* format, ...) {
    // Early exit if level is below threshold for both console and file
    if (level > logger_config.console_level && level > logger_config.file_level) {
        return;
    }
    
    // Prepare log message
    char timestamp[64];
    _get_timestamp(timestamp, sizeof(timestamp));
    
    const char* level_name = _get_level_name(level);
    
    // Format the message
    va_list args;
    char message[1024];
    
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    
    // Log to console if enabled and level is high enough
    if (logger_config.log_to_console && level <= logger_config.console_level) {
        // Simple format for console: [LEVEL] message
        fprintf(stdout, "[%s] %s\n", level_name, message);
        fflush(stdout);
    }
    
    // Log to file if enabled and level is high enough
    if (logger_config.log_to_file && logger_config.log_file != NULL && level <= logger_config.file_level) {
        // Detailed format for file: timestamp [LEVEL] file:line message
        fprintf(logger_config.log_file, "%s [%s] %s:%d %s\n", 
                timestamp, level_name, file, line, message);
        fflush(logger_config.log_file);
    }
    
    // Special handling for FATAL errors - abort
    if (level == LOG_LEVEL_FATAL) {
        fprintf(stderr, "FATAL ERROR: %s\n", message);
        abort();
    }
}

// Auto-initialize on program start (called from main)
void _logger_auto_init(void) {
    static int initialized = 0;
    if (!initialized) {
        logger_init();
        initialized = 1;
    }
}