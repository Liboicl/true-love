// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_LOG_H
#define TL_LOG_H

typedef enum {
    TL_LOG_ERROR = 0,
    TL_LOG_WARNING = 0,
    TL_LOG_INFO = 1,
    TL_LOG_DEBUG = 2,
    TL_LOG_TRACE = 3
} tl_log_level;

void log_set_level(tl_log_level level);
int log_enabled(tl_log_level level);

void tl_log(tl_log_level level,
            const char *format, ...);

#endif