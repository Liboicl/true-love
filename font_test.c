// SPDX-License-Identifier: GPL-2.0-or-later

#include "font.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    static tl_canvas canvas;
    static uint8_t rgb[TL_WIDTH * TL_HEIGHT * 3];

    tl_font font = {0};

    const char *text = "True Love - ABCDEFG";

    if (argc != 2) {
        fprintf(stderr, "Usage: %s font.ttf\n",
                argv[0]);
        return 1;
    }

    if (font_open(&font, argv[1], 16)) {
        fprintf(stderr, "Unable to open font\n");
        return 1;
    }

    canvas_clear(&canvas, 0);

    canvas.palette[15][0] = 255;
    canvas.palette[15][1] = 255;
    canvas.palette[15][2] = 255;

    printf("Measured width: %d\n",
           font_measure(&font, text, strlen(text)));

    printf("Drawn width: %d\n",
           font_draw(&font, &canvas, 32, 32,
                     text, strlen(text), 15));

    font_draw(&font, &canvas, 232, 88,
              "A", 1, 15);

    canvas_rgb(&canvas, rgb);

    FILE *out = fopen("font_test.ppm", "wb");

    if (!out) {
        font_close(&font);
        return 1;
    }

    fprintf(out, "P6\n%d %d\n255\n",
            TL_WIDTH, TL_HEIGHT);

    fwrite(rgb, 1, sizeof(rgb), out);

    fclose(out);
    font_close(&font);

    return 0;
}