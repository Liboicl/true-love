// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_TEXT_TABLE_H
#define TL_TEXT_TABLE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data;
    size_t stride;
    size_t capacity;
    size_t count;
} tl_text_table;

typedef enum {
    TEXT_TABLE_OK,
    TEXT_TABLE_INVALID,
    TEXT_TABLE_TRUNCATED,
    TEXT_TABLE_OVERFLOW,
    TEXT_TABLE_NOMEM
} text_table_result;

text_table_result text_table_decode(
    tl_text_table *table,
    const uint8_t *data,
    size_t size,
    size_t stride,
    size_t capacity
);

const char *text_table_get(
    const tl_text_table *table,
    size_t index
);

void text_table_free(tl_text_table *table);
int text_table_set(tl_text_table *t, size_t index, const char *text);

#endif