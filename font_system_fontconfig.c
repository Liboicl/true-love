// SPDX-License-Identifier: GPL-2.0-or-later

#include "font_system.h"

#include <fontconfig/fontconfig.h>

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

int font_open_system(tl_font *f,
                     tl_font_mode mode,
                     FT_Face *face)
{
    const char *pattern_name = f->native
        ? font_patterns_native[mode]
        : font_patterns_classic[mode];

    FcPattern *pattern = FcNameParse(
        (const FcChar8 *)pattern_name
    );

    if (!pattern) return -1;

    FcConfigSubstitute(NULL, pattern, FcMatchPattern);
    FcDefaultSubstitute(pattern);

    FcResult result;
    FcPattern *match = FcFontMatch(NULL, pattern, &result);

    FcPatternDestroy(pattern);

    if (!match) return -1;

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