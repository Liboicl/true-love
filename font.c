// SPDX-License-Identifier: GPL-2.0-or-later

#include <string.h>

#include "font.h"
#include "path.h"
#include "log.h"

#include FT_SYNTHESIS_H

#ifdef HAVE_FONTCONFIG
#include <fontconfig/fontconfig.h>
#endif

#ifdef HAVE_FONTCONFIG

static const char *font_patterns_classic[TL_FONT_COUNT] = {
    [TL_FONT_INITIAL] = "MS Serif,serif:lang=en:weight=regular",
    [TL_FONT_NORMAL]  = "Courier,monospace:lang=en:weight=regular",
    [TL_FONT_BOLD]    = "Courier New,monospace:lang=en:weight=bold"
};

static const char *font_patterns_native[TL_FONT_COUNT] = {
    [TL_FONT_INITIAL] = "serif:lang=en:weight=regular",
    [TL_FONT_NORMAL]  = "monospace:lang=ja:weight=regular",
    [TL_FONT_BOLD]    = "monospace:lang=ja:weight=extrabold"
};

static int font_open_system(tl_font *f,
                            tl_font_mode mode,
                            FT_Face *face)
{
	const char *pattern_name = f->native
		? font_patterns_native[mode]
		: font_patterns_classic[mode];

	FcPattern *pattern = FcNameParse(
		(const FcChar8 *)pattern_name
	);

    if (!pattern)
        return -1;

    FcConfigSubstitute(NULL, pattern, FcMatchPattern);
    FcDefaultSubstitute(pattern);

    FcResult result;
    FcPattern *match = FcFontMatch(NULL, pattern, &result);

    FcPatternDestroy(pattern);

    if (!match)
        return -1;

    FcChar8 *file;
    int index = 0;
    int ret = -1;

    if (FcPatternGetString(match, FC_FILE, 0, &file)
        == FcResultMatch) {

        FcPatternGetInteger(match, FC_INDEX, 0, &index);

        ret = FT_New_Face(
            f->library,
            (const char *)file,
            index,
            face
        );
    }

    FcPatternDestroy(match);

    return ret;
}

#endif

static void font_inspect(FT_Library library, const char *path)
{
    FT_Face face;

    if (FT_New_Face(library, path, -1, &face)) return;

    long count = face->num_faces;
    FT_Done_Face(face);

    tl_log(TL_LOG_DEBUG,"[FONT] %s: %ld faces\n", path, count);

	if(log_enabled(TL_LOG_DEBUG)){
		for (long i = 0; i < count; i++) {
			if (FT_New_Face(library, path, i, &face)) continue;

			printf("  Face %ld: %s (%s), scalable=%d\n",
				   i,
				   face->family_name,
				   face->style_name,
				   !!FT_IS_SCALABLE(face));

			for (int j = 0; j < face->num_fixed_sizes; j++) {
				FT_Bitmap_Size *s = &face->available_sizes[j];

				printf("    Strike %d: width=%d height=%d "
					   "x_ppem=%.2f y_ppem=%.2f\n",
					   j,
					   s->width,
					   s->height,
					   s->x_ppem / 64.0,
					   s->y_ppem / 64.0);
			}

			FT_Done_Face(face);
		}
	}
}

static int font_set_size(FT_Face face, unsigned size)
{
    if (!FT_IS_SCALABLE(face) && face->num_fixed_sizes > 0) {
        int best = 0;
        int difference = 0x7fffffff;

        for (int i = 0; i < face->num_fixed_sizes; i++) {
            int delta = face->available_sizes[i].height
                        - (int)size;

            if (delta < 0)
                delta = -delta;

            if (delta < difference) {
                best = i;
                difference = delta;
            }
        }

        return FT_Select_Size(face, best);
    }

    FT_Size_RequestRec request = {
        .type = FT_SIZE_REQUEST_TYPE_NOMINAL,
        .width = 0,
        .height = size * 64 * 3 / 4,
        .horiResolution = 0,
        .vertResolution = 0
    };

    return FT_Request_Size(face, &request);
}

static int font_open_local(tl_font *f,
                           tl_font_mode mode,
                           FT_Face *face)
{
    static const char *names[] = {
        "initial",
        "normal",
        "bold"
    };

    static const char *extensions[] = {
        "ttf", "otf", "ttc", "fon",
        "fnt", "bdf", "pcf",
        "TTF", "OTF", "TTC", "FON",
        "FNT", "BDF", "PCF"
    };

    char path[TL_PATH_CAPACITY];
    char filename[32];

    for (size_t i = 0;
         i < sizeof(extensions) / sizeof(extensions[0]);
         i++) {

        int length = snprintf(
            filename, sizeof(filename),
            "%s.%s",
            names[mode],
            extensions[i]
        );

        if (length < 0 ||
            (size_t)length >= sizeof(filename)) continue;

        if (path_join(path, sizeof(path),
                      f->directory, filename)) continue;

        FT_Face loaded = NULL;

        if (FT_New_Face(f->library, path, 0, &loaded)) continue;

		if (log_enabled(TL_LOG_DEBUG) &&
			!FT_IS_SCALABLE(loaded))
			font_inspect(f->library, path);

        if (font_set_size(loaded, f->size)) {
            FT_Done_Face(loaded);
            continue;
        }

        tl_log(TL_LOG_INFO, "[FONT] Local override: %s\n", path);

        *face = loaded;
        return 0;
    }

    return -1;
}

int font_select(tl_font *f, tl_font_mode mode)
{
    if ((unsigned)mode >= TL_FONT_COUNT)
        return -1;

    if (!f->faces[mode]) {
        FT_Face loaded = NULL;

        if (!font_open_local(f, mode, &loaded)) {
            f->faces[mode] = loaded;
        } else if (!f->local_face) {
#ifdef HAVE_FONTCONFIG
            if (font_open_system(f, mode, &loaded))
                return -1;

            if (font_set_size(loaded, f->size)) {
                FT_Done_Face(loaded);
                return -1;
            }

            f->faces[mode] = loaded;
#else
            return -1;
#endif
        }
    }

    f->face = f->faces[mode]
        ? f->faces[mode]
        : f->local_face;

    f->mode = mode;

    f->bold = f->face == f->local_face &&
        mode == TL_FONT_BOLD &&
        !(f->face->style_flags & FT_STYLE_FLAG_BOLD);

    tl_log(TL_LOG_DEBUG,"[FONT] Selected mode %d: %s (%s)%s\n",
           mode,
           f->face->family_name,
           f->face->style_name,
           f->bold ? " [synthetic bold]" : "");

	tl_log(TL_LOG_DEBUG,
       "[FONT] Height=%ld Ascent=%ld Descent=%ld "
       "A=%d i=%d W=%d\n",
       (long)(f->face->size->metrics.height >> 6),
       (long)(f->face->size->metrics.ascender >> 6),
       (long)(-(f->face->size->metrics.descender >> 6)),
       font_measure(f, "A", 1),
       font_measure(f, "i", 1),
       font_measure(f, "W", 1));
    return 0;
}

int font_open(tl_font *f, const char *path,
              unsigned size)
{
    memset(f, 0, sizeof(*f));

    if (FT_Init_FreeType(&f->library))
        return -1;

    f->size = size;

    if (path) {
        FT_Face local = NULL;

        if (!FT_New_Face(f->library, path, 0, &local)) {
            if (!font_set_size(local, size))
                f->local_face = local;
            else
                FT_Done_Face(local);
        }
    }

    if (font_select(f, TL_FONT_INITIAL))
        goto failed;

    return 0;

failed:
    font_close(f);
    return -1;
}

int font_open_ex(tl_font *f, const char *directory,
                 unsigned size, int native)
{
    memset(f, 0, sizeof(*f));

    if (FT_Init_FreeType(&f->library)) return -1;

    f->size = size;
    f->native = native;

    int length = snprintf(
        f->directory, sizeof(f->directory),
        "%s", directory ? directory : "fonts"
    );

    if (length < 0 ||
        (size_t)length >= sizeof(f->directory)) goto failed;

    char path[TL_PATH_CAPACITY];

    if (path_join(path, sizeof(path),
                  f->directory, "font.ttf") == 0) {

        FT_Face local = NULL;

        if (!FT_New_Face(f->library, path, 0, &local)) {
            if (!font_set_size(local, size))
                f->local_face = local;
            else
                FT_Done_Face(local);
        }
    }

    if (font_select(f, TL_FONT_INITIAL)) goto failed;

    return 0;

failed:
    font_close(f);
    return -1;
}

void font_close(tl_font *f)
{
    if (f->local_face)
        FT_Done_Face(f->local_face);

    for (int i = 0; i < TL_FONT_COUNT; i++) {
        if (f->faces[i])
            FT_Done_Face(f->faces[i]);
    }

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
						 FT_LOAD_RENDER |
						 FT_LOAD_TARGET_MONO |
						 FT_LOAD_MONOCHROME)) return -1;

		if (f->bold) FT_GlyphSlot_Embolden(f->face->glyph);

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
                         FT_LOAD_MONOCHROME)) return -1;

        if (f->bold) FT_GlyphSlot_Embolden(f->face->glyph);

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