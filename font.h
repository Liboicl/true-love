// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_FONT_H
#define TL_FONT_H

#include <stddef.h>
#include <stdint.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "canvas.h"

typedef enum {
    TL_FONT_INITIAL,
    TL_FONT_NORMAL,
    TL_FONT_BOLD,
    TL_FONT_COUNT
} tl_font_mode;

typedef struct {
    FT_Library library;
    FT_Face face;
    FT_Face faces[TL_FONT_COUNT];
    FT_Face local_face;

    unsigned size;
    tl_font_mode mode;
    int bold;

    char directory[4096];
	int native;
} tl_font;

int font_select(tl_font *f, tl_font_mode mode);

int font_open(tl_font *f, const char *path,
              unsigned size);

int font_open_ex(tl_font *f, const char *directory,
                 unsigned size, int native);

void font_close(tl_font *f);

int font_measure(tl_font *f, const char *text,
                 size_t length);

int font_draw(tl_font *f, tl_canvas *canvas,
              int x, int y, const char *text,
              size_t length, uint8_t color);

#endif