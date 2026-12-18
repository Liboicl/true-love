// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_PATH_H
#define TL_PATH_H

#include <stddef.h>

#define TL_PATH_CAPACITY 4096

int path_join(char *out, size_t capacity,
              const char *directory,
              const char *filename);

#endif