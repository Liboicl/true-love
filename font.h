#ifndef TL_FONT_H
#define TL_FONT_H

#include <stddef.h>
#include <stdint.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include "canvas.h"

typedef struct {
    FT_Library library;
    FT_Face face;
    unsigned size;
} tl_font;

int font_open(tl_font *f, const char *path,
              unsigned size);

void font_close(tl_font *f);

int font_measure(tl_font *f, const char *text,
                 size_t length);

int font_draw(tl_font *f, tl_canvas *canvas,
              int x, int y, const char *text,
              size_t length, uint8_t color);

#endif