// SPDX-License-Identifier: GPL-2.0-or-later

#include "archive.h"
#include "text_table.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    archive a = {0};
    tl_text_table table = {0};
    uint8_t *data;
    size_t size;
    size_t i;
    text_table_result result;

    if (argc != 3) {
        fprintf(stderr,
            "Usage: %s archive resource\n", argv[0]);
        return 1;
    }

       archive_result ar;

    ar = archive_open(&a, argv[1]);

    if (ar != ARCHIVE_OK) {
        fprintf(stderr, "Archive open failed: %s\n",
                archive_error(ar));
        return 1;
    }

    ar = archive_read(&a, argv[2], &data, &size);

    if (ar != ARCHIVE_OK) {
        fprintf(stderr, "Archive read failed: %s\n",
                archive_error(ar));
        archive_close(&a);
        return 1;
    }

    fprintf(stderr, "Resource loaded: %zu bytes\n", size);

    result = text_table_decode(
        &table, data, size, 20, 256
    );

    free(data);
    archive_close(&a);

    if (result != TEXT_TABLE_OK) {
        fprintf(stderr, "Decode failed: %d\n", result);
        return 1;
    }

    printf("Entries: %zu\n", table.count);
    printf("Stride: %zu\n", table.stride);
    printf("Capacity: %zu\n\n", table.capacity);

    for (i = 0; i < table.count; i++)
        printf("%3zu: \"%s\"\n",
            i, text_table_get(&table, i));

    text_table_free(&table);
    return 0;
}