// SPDX-License-Identifier: GPL-2.0-or-later

#include "mrs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int convert(const char *path)
{
    FILE *f;
    long length;

    uint8_t *data;
    mrs_image img = {0};
    mrs_result result;

    char *name;
    size_t i, n;
    int ok = 1;

    f = fopen(path, "rb");

    if (!f) {
        perror(path);
        return 0;
    }

    if (fseek(f, 0, SEEK_END) ||
        (length = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET)) {
        fclose(f);
        return 0;
    }

    if ((uintmax_t)length > SIZE_MAX) {
        fclose(f);
        return 0;
    }

    data = malloc(length ? (size_t)length : 1);

    if (!data) {
        fclose(f);
        return 0;
    }

    if (fread(data, 1, (size_t)length, f)
        != (size_t)length) {
        free(data);
        fclose(f);
        return 0;
    }

    fclose(f);

    result = mrs_decode(
        data,
        (size_t)length,
        &img
    );

    free(data);

    if (result != MRS_OK) {
        fprintf(stderr, "%s: %s\n",
                path, mrs_error(result));

        return 0;
    }

    n = strlen(path);
    name = malloc(n + 5);

    if (!name) {
        mrs_free(&img);
        return 0;
    }

    memcpy(name, path, n);
    memcpy(name + n, ".ppm", 5);

    f = fopen(name, "wb");

    if (!f) {
        perror(name);
        ok = 0;

    } else {
        if (fprintf(f, "P6\n%u %u\n255\n",
                    (unsigned)img.width,
                    (unsigned)img.height) < 0)
            ok = 0;

        for (i = 0;
             ok && i < (size_t)img.width * img.height;
             ++i) {

            if (fwrite(
                    img.palette[img.pixels[i]],
                    1, 3, f) != 3)
                ok = 0;
        }

        if (fclose(f))
            ok = 0;
    }

    if (ok) {
        printf(
            "%s: %ux%u, consumed %zu/%ld, saved %s\n",
            path,
            (unsigned)img.width,
            (unsigned)img.height,
            img.consumed,
            length,
            name
        );
    } else {
        fprintf(stderr, "%s: Output failed\n", path);
    }

    free(name);
    mrs_free(&img);

    return ok;
}

int main(int argc, char **argv)
{
    int i;
    int failures = 0;

    if (argc < 2) {
        fprintf(stderr,
                "Usage: %s FILE.MRS [...]\n",
                argv[0]);

        return 2;
    }

    for (i = 1; i < argc; ++i) {
        if (!convert(argv[i]))
            ++failures;
    }

    printf(
        "%d/%d decoded successfully\n",
        argc - 1 - failures,
        argc - 1
    );

    return failures ? 1 : 0;
}