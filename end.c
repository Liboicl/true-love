// SPDX-License-Identifier: GPL-2.0-or-later

#include "end.h"

#include <stdio.h>
#include <stdint.h>
#include <errno.h>

int end_init(const char *path)
{
    FILE *fp = fopen(path, "rb");

    if (fp) {
        int valid = fseek(fp, 0, SEEK_END) == 0 &&
                    ftell(fp) == TL_END_SIZE;

        fclose(fp);
        return valid ? 0 : -1;
    }

    if (errno != ENOENT) return -1;

    uint8_t data[TL_END_SIZE] = {0};

    fp = fopen(path, "wb");

    if (!fp) return -1;

    int ok = fwrite(data, 1, sizeof(data), fp) == sizeof(data);

    if (fclose(fp) != 0) ok = 0;

    return ok ? 0 : -1;
}