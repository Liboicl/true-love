// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_ARCHIVE_H
#define TL_ARCHIVE_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum { ARCHIVE_OK, ARCHIVE_INVALID, ARCHIVE_IO, ARCHIVE_NOMEM, ARCHIVE_NOT_FOUND } archive_result;
typedef struct { char name[13]; uint32_t offset, size; } archive_entry;
typedef struct { FILE *file; archive_entry *entries; size_t count; } archive;
/* Initialize archive to {0} before opening. Close before reopening. */
archive_result archive_open(archive *a, const char *path);
void archive_close(archive *a);
const archive_entry *archive_find(const archive *a, const char *name);
/* Caller owns returned data and must free it, even for empty resources. */
archive_result archive_read(archive *a, const char *name, uint8_t **data, size_t *size);
archive_result archive_read_index(archive *a, size_t index, uint8_t **data, size_t *size);
const char *archive_error(archive_result result);
#endif
