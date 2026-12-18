// SPDX-License-Identifier: GPL-2.0-or-later

#include <stdio.h>
#include <stdarg.h>

#include "log.h"

static tl_log_level verbosity = TL_LOG_INFO;

void log_set_level(tl_log_level level)
{
    verbosity = level;
}

int log_enabled(tl_log_level level)
{
    return level <= verbosity;
}

void tl_log(tl_log_level level,
            const char *format, ...)
{
    if (!log_enabled(level)) return;

    va_list args;

    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
}