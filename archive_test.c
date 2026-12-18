// SPDX-License-Identifier: GPL-2.0-or-later

#include "archive.h"
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

int main(int argc, char **argv)
{
    archive a = {0};
    archive_result r;
    size_t i, n;
    uint8_t *data;
    int status = 0;
    if (argc != 2 && argc != 4) {
        fprintf(stderr, "Usage: %s ARCHIVE [RESOURCE OUTPUT]\n", argv[0]); return 2;
    }
    r = archive_open(&a, argv[1]);
    if (r != ARCHIVE_OK) { fprintf(stderr, "%s: %s\n", argv[1], archive_error(r)); return 1; }
    if (argc == 4) {
        r = archive_read(&a, argv[2], &data, &n);
        if (r != ARCHIVE_OK) { fprintf(stderr, "%s\n", archive_error(r)); status = 1; }
        else {
            FILE *f = fopen(argv[3], "wb");
            if (!f) { perror(argv[3]); status = 1; }
            else { if (fwrite(data, 1, n, f) != n) status = 1; if (fclose(f)) status = 1; }
            free(data);
            if (!status) printf("Extracted %s: %zu bytes\n", argv[2], n);
        }
    } else {
        for (i = 0; i < a.count; ++i) {
            const archive_entry *e = &a.entries[i];
            r = archive_read_index(&a, i, &data, &n);
            if (r != ARCHIVE_OK) { fprintf(stderr, "%s: %s\n", e->name, archive_error(r)); status = 1; break; }
            printf("%-12s offset=%8" PRIu32 " size=%8" PRIu32 "\n", e->name, e->offset, e->size);
            free(data);
        }
        printf("%zu/%zu resources read successfully\n", i, a.count);
    }
    archive_close(&a);
    return status;
}
