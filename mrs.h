// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef MRS_H
#define MRS_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint16_t width;
    uint16_t height;

    uint8_t header[12];
    uint8_t palette[256][3];
    uint8_t *pixels;

    size_t consumed;
} mrs_image;

typedef enum {
    MRS_OK,
    MRS_INVALID,
    MRS_TRUNCATED,
    MRS_OVERFLOW,
    MRS_BAD_REFERENCE,
    MRS_NOMEM
} mrs_result;

mrs_result mrs_decode(
    const uint8_t *data,
    size_t size,
    mrs_image *out
);

void mrs_free(mrs_image *image);

const char *mrs_error(mrs_result result);

#endif