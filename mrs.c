// SPDX-License-Identifier: GPL-2.0-or-later

#include "mrs.h"

#include <stdlib.h>
#include <string.h>

#define HEADER_SIZE 780u
#define MAX_PIXELS (64u * 1024u * 1024u)

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(
        p[0] | ((unsigned)p[1] << 8)
    );
}

mrs_result mrs_decode(
    const uint8_t *data,
    size_t size,
    mrs_image *out)
{
    mrs_image img = {0};

    size_t pos = HEADER_SIZE;
    size_t written = 0;
    size_t total;
    size_t y, i;

    mrs_result error = MRS_INVALID;

    if (!data || !out)
        return MRS_INVALID;

    if (size < HEADER_SIZE)
        return MRS_TRUNCATED;

    if (memcmp(data, "CD", 2) &&
        memcmp(data, "DO", 2))
        return MRS_INVALID;

    memcpy(img.header, data, 12);

    img.width = le16(data + 4);
    img.height = le16(data + 6);

    if (!img.width || !img.height)
        return MRS_INVALID;

    if ((size_t)img.width > MAX_PIXELS / img.height)
        return MRS_OVERFLOW;

    total = (size_t)img.width * img.height;

    /* Convert BRG palette to RGB. */
    for (i = 0; i < 256; ++i) {
        const uint8_t *p = data + 12 + i * 3;

        img.palette[i][0] = p[1];
        img.palette[i][1] = p[2];
        img.palette[i][2] = p[0];
    }

    img.pixels = malloc(total);

    if (!img.pixels)
        return MRS_NOMEM;

    /* Decode one scanline at a time. */
    for (y = 0; y < img.height; ++y) {
        size_t end = (y + 1) * img.width;

        while (written < end) {
            unsigned cmd;
            size_t count;
            size_t distance = 0;

            if (pos == size) {
                error = MRS_TRUNCATED;
                goto fail;
            }

            cmd = data[pos++];

            if (cmd < 0x80) {
                count = cmd & 63u;

                if (!count) {
                    if (pos == size) {
                        error = MRS_TRUNCATED;
                        goto fail;
                    }

                    count = (size_t)data[pos++] + 64;
                }

                if (cmd >= 0x40)
                    ++count;

            } else {
                if (pos == size) {
                    error = MRS_TRUNCATED;
                    goto fail;
                }

                distance = ((cmd & 15u) << 8)
                         | data[pos++];

                ++distance;

                count = (cmd >> 4) & 7u;

                if (!count) {
                    if (pos == size) {
                        error = MRS_TRUNCATED;
                        goto fail;
                    }

                    count = (size_t)data[pos++] + 10;
                } else {
                    count += 2;
                }
            }

            if (count > end - written) {
                error = MRS_OVERFLOW;
                goto fail;
            }

            if (cmd < 0x40) {
                /* Literal pixels. */
                if (count > size - pos) {
                    error = MRS_TRUNCATED;
                    goto fail;
                }

                memcpy(
                    img.pixels + written,
                    data + pos,
                    count
                );

                pos += count;
                written += count;

            } else if (cmd < 0x80) {
                /* Repeat previous pixel. */
                if (!written) {
                    error = MRS_BAD_REFERENCE;
                    goto fail;
                }

                memset(
                    img.pixels + written,
                    img.pixels[written - 1],
                    count
                );

                written += count;

            } else {
                /* Overlapping LZ backreference. */
                if (distance > written) {
                    error = MRS_BAD_REFERENCE;
                    goto fail;
                }

                while (count--) {
                    img.pixels[written] =
                        img.pixels[written - distance];

                    ++written;
                }
            }
        }
    }

    img.consumed = pos;
    *out = img;

    return MRS_OK;

fail:
    free(img.pixels);
    return error;
}

void mrs_free(mrs_image *image)
{
    if (image) {
        free(image->pixels);
        memset(image, 0, sizeof *image);
    }
}

const char *mrs_error(mrs_result result)
{
    switch (result) {
        case MRS_OK:
            return "Success";

        case MRS_INVALID:
            return "Invalid header or argument";

        case MRS_TRUNCATED:
            return "Truncated input";

        case MRS_OVERFLOW:
            return "Image size or scanline overflow";

        case MRS_BAD_REFERENCE:
            return "Invalid pixel reference";

        case MRS_NOMEM:
            return "Out of memory";

        default:
            return "Unknown error";
    }
}