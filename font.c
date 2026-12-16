#include "font.h"

#include <string.h>

int font_open(tl_font *f, const char *path,
              unsigned size)
{
    memset(f, 0, sizeof(*f));

    if (FT_Init_FreeType(&f->library))
        return -1;

    if (FT_New_Face(f->library, path, 0, &f->face))
        goto failed;

    if (FT_Set_Pixel_Sizes(f->face, 0, size))
        goto failed;

    f->size = size;

    return 0;

failed:
    font_close(f);
    return -1;
}

void font_close(tl_font *f)
{
    if (f->face)
        FT_Done_Face(f->face);

    if (f->library)
        FT_Done_FreeType(f->library);

    memset(f, 0, sizeof(*f));
}

int font_measure(tl_font *f, const char *text,
                 size_t length)
{
    int width = 0;

    for (size_t i = 0; i < length; i++) {
        unsigned char ch = text[i];

        if (ch == ' ') {
            width += f->size / 2;
            continue;
        }

        if (FT_Load_Char(f->face, ch,
                         FT_LOAD_TARGET_MONO))
            return -1;

        width += f->face->glyph->advance.x >> 6;
    }

    return width;
}

int font_draw(tl_font *f, tl_canvas *canvas,
              int x, int y, const char *text,
              size_t length, uint8_t color)
{
    int start_x = x;
    int baseline = y +
        (f->face->size->metrics.ascender >> 6);

    for (size_t i = 0; i < length; i++) {
        unsigned char ch = text[i];

        if (ch == ' ') {
            x += f->size / 2;
            continue;
        }

        if (FT_Load_Char(f->face, ch,
                         FT_LOAD_RENDER |
                         FT_LOAD_TARGET_MONO |
                         FT_LOAD_MONOCHROME))
            return -1;

        FT_GlyphSlot glyph = f->face->glyph;
        FT_Bitmap *bitmap = &glyph->bitmap;

        int gx = x + glyph->bitmap_left;
        int gy = baseline - glyph->bitmap_top;

        for (unsigned row = 0;
             row < bitmap->rows; row++) {

            const uint8_t *src =
                bitmap->buffer +
                (ptrdiff_t)row * bitmap->pitch;

            for (unsigned col = 0;
                 col < bitmap->width; col++) {

                int px = gx + (int)col;
                int py = gy + (int)row;

                if (px < 0 || px >= TL_WIDTH ||
                    py < 0 || py >= TL_HEIGHT)
                    continue;

                if (src[col / 8] &
                    (0x80u >> (col % 8))) {

                    canvas->pixels[
                        py * TL_WIDTH + px
                    ] = color;
                }
            }
        }

        x += glyph->advance.x >> 6;
    }

    return x - start_x;
}