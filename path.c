// SPDX-License-Identifier: GPL-2.0-or-later

#include "path.h"

#include <stdio.h>
#include <string.h>

int path_join(char *out, size_t capacity,
              const char *directory,
              const char *filename)
{
    size_t len = strlen(directory);

    const char *separator =
        len == 0 ||
        directory[len - 1] == '/' ||
        directory[len - 1] == '\\'
        ? "" : "/";

    int n = snprintf(out, capacity, "%s%s%s",
                     directory, separator, filename);

    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}