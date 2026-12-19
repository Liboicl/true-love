// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_FONT_SYSTEM_H
#define TL_FONT_SYSTEM_H

#include "font.h"

int font_open_system(tl_font *f,
                     tl_font_mode mode,
                     FT_Face *face);

#endif