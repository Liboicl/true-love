// SPDX-License-Identifier: GPL-2.0-or-later

#include "text_table.h"

#include <stdlib.h>
#include <string.h>

void text_table_free(tl_text_table *table)
{
    if (!table)
        return;

    free(table->data);
    memset(table, 0, sizeof *table);
}

text_table_result text_table_decode(
    tl_text_table *table,
    const uint8_t *data,
    size_t size,
    size_t stride,
    size_t capacity)
{
    tl_text_table tmp = {0};
    size_t pos = 2;
    size_t row = 0;
    size_t col = 0;
    unsigned signature;
    unsigned mode;
    uint8_t key = 0;
    text_table_result result = TEXT_TABLE_TRUNCATED;

    if (!table || !data || stride < 2 || !capacity)
        return TEXT_TABLE_INVALID;

    if (size < 2)
        return TEXT_TABLE_TRUNCATED;

    if (stride == SIZE_MAX ||
        capacity > SIZE_MAX / (stride + 1))
        return TEXT_TABLE_OVERFLOW;

    signature = ((unsigned)data[0] << 8) | data[1];

    switch (signature) {
    case 0x9597:
        mode = 0;
        break;

    case 0x97d1:
        mode = 1;
        break;

    case 0x89ce:
        if (size < 3)
            return TEXT_TABLE_TRUNCATED;

        mode = 2;
        key = data[pos++];
        break;

    default:
        mode = 3;
        break;
    }

    tmp.data = calloc(capacity, stride + 1);

    if (!tmp.data)
        return TEXT_TABLE_NOMEM;

    tmp.stride = stride;
    tmp.capacity = capacity;

    while (pos < size) {
        uint8_t c = data[pos++];

        switch (mode) {
        case 0:
            c = (uint8_t)((c >> 2) | (c << 6));
            break;

        case 1:
            c = (uint8_t)~c;
            break;

        case 2:
            c ^= key;
            break;
        }

        if (c == 0x1a) {
            tmp.count = row + (col != 0);

            text_table_free(table);
            *table = tmp;

            return TEXT_TABLE_OK;
        }

        if (row >= capacity) {
            result = TEXT_TABLE_OVERFLOW;
            break;
        }

        if (c == 0) {
            tmp.data[row * stride + col] = 0;

            row++;
            col = 0;
            continue;
        }

        if (col >= stride - 1) {
            result = TEXT_TABLE_OVERFLOW;
            break;
        }

        tmp.data[row * stride + col++] = c;
    }

    text_table_free(&tmp);
    return result;
}

const char *text_table_get(
    const tl_text_table *table,
    size_t index)
{
    if (!table || !table->data ||
        index >= table->capacity)
        return NULL;

    return (const char *)
        (table->data + index * table->stride);
}

int text_table_set(tl_text_table *t, size_t index,
                   const char *text)
{
    uint8_t *dest;
    size_t length;

    if (!t || !t->data || !text ||
        !t->stride || index >= t->capacity) return -1;

    length = strlen(text);

    if (length >= t->stride) return -1;

    dest = t->data + index * t->stride;

    memset(dest, 0, t->stride);
    memcpy(dest, text, length);

    if (index >= t->count) t->count = index + 1;

    return 0;
}