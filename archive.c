// SPDX-License-Identifier: GPL-2.0-or-later

#include "archive.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static unsigned fold(unsigned c)
{
    return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
}
static int same(const char *a, const char *b)
{
    while (*a && *b && fold((unsigned char)*a) == fold((unsigned char)*b)) { ++a; ++b; }
    return *a == *b;
}
void archive_close(archive *a)
{
    if (!a) return;
    if (a->file) fclose(a->file);
    free(a->entries);
    memset(a, 0, sizeof *a);
}
archive_result archive_open(archive *a, const char *path)
{
    archive tmp = {0};
    uint8_t b[16];
    size_t directory, records, i, j;
    long length;
    uint32_t previous = 0;
    archive_result err = ARCHIVE_INVALID;
    if (!a || !path || a->file || a->entries) return ARCHIVE_INVALID;
    tmp.file = fopen(path, "rb");
    if (!tmp.file) return ARCHIVE_IO;
    if (fseek(tmp.file, 0, SEEK_END) || (length = ftell(tmp.file)) < 0 || fseek(tmp.file, 0, SEEK_SET)) { err = ARCHIVE_IO; goto fail; }
    if (fread(b, 1, 2, tmp.file) != 2) goto fail;
    directory = (size_t)b[0] | ((size_t)b[1] << 8);
    if (directory < 16 || directory % 16 || (uintmax_t)length < directory + 2) goto fail;
    records = directory / 16;
    tmp.count = records - 1;
    tmp.entries = calloc(tmp.count ? tmp.count : 1, sizeof *tmp.entries);
    if (!tmp.entries) { err = ARCHIVE_NOMEM; goto fail; }
    for (i = 0; i < records; ++i) {
        uint32_t offset;
        if (fread(b, 1, 16, tmp.file) != 16) goto fail;
        offset = le32(b + 12);
        if (offset < directory + 2 || (uintmax_t)offset > (uintmax_t)length || (i && offset < previous)) goto fail;
        if (i) tmp.entries[i-1].size = offset - previous;
        previous = offset;
        if (i == tmp.count) {
            for (j = 0; j < 12; ++j) if (b[j]) goto fail;
        } else {
            if (!b[0]) goto fail;
            for (j = 0; j < 12 && b[j]; ++j) {
                if (b[j] < 32 || b[j] > 126 || b[j] == '/' || b[j] == '\\' || b[j] == ':') goto fail;
                tmp.entries[i].name[j] = (char)b[j];
            }
            tmp.entries[i].offset = offset;
        }
    }
    *a = tmp;
    return ARCHIVE_OK;
fail:
    archive_close(&tmp);
    return err;
}
const archive_entry *archive_find(const archive *a, const char *name)
{
    size_t i;
    if (!a || !name) return NULL;
    for (i = 0; i < a->count; ++i) if (same(a->entries[i].name, name)) return &a->entries[i];
    return NULL;
}
archive_result archive_read_index(archive *a, size_t index, uint8_t **data, size_t *size)
{
    const archive_entry *e;
    uint8_t *p;
    if (!data || !size) return ARCHIVE_INVALID;
    *data = NULL; *size = 0;
    if (!a || !a->file) return ARCHIVE_INVALID;
    if (index >= a->count) return ARCHIVE_NOT_FOUND;
    e = &a->entries[index];
#if SIZE_MAX < UINT32_MAX
    if (e->size > SIZE_MAX) return ARCHIVE_NOMEM;
#endif
#if LONG_MAX < UINT32_MAX
    if (e->offset > LONG_MAX) return ARCHIVE_IO;
#endif
    p = malloc(e->size ? (size_t)e->size : 1);
    if (!p) return ARCHIVE_NOMEM;
    if (fseek(a->file, (long)e->offset, SEEK_SET) || fread(p, 1, e->size, a->file) != e->size) { free(p); return ARCHIVE_IO; }
    *data = p; *size = e->size;
    return ARCHIVE_OK;
}
archive_result archive_read(archive *a, const char *name, uint8_t **data, size_t *size)
{
    const archive_entry *e;
    if (!data || !size) return ARCHIVE_INVALID;
    *data = NULL; *size = 0;
    if (!a || !a->file || !name) return ARCHIVE_INVALID;
    e = archive_find(a, name);
    if (!e) return ARCHIVE_NOT_FOUND;
    return archive_read_index(a, (size_t)(e - a->entries), data, size);
}
const char *archive_error(archive_result r)
{
    switch (r) {
    case ARCHIVE_OK: return "Success";
    case ARCHIVE_INVALID: return "Invalid archive or argument";
    case ARCHIVE_IO: return "File I/O error";
    case ARCHIVE_NOMEM: return "Out of memory";
    case ARCHIVE_NOT_FOUND: return "Resource not found";
    default: return "Unknown error";
    }
}
