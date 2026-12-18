// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_CANVAS_H
#define TL_CANVAS_H
#include "mrs.h"
#define TL_WIDTH 640
#define TL_HEIGHT 400
typedef struct { uint8_t pixels[TL_WIDTH*TL_HEIGHT]; uint8_t palette[256][3]; } tl_canvas;
void canvas_clear(tl_canvas *c, uint8_t index);
void canvas_palette(tl_canvas *c, const mrs_image *im);
/* key=-1 for opaque; otherwise skip matching source indices. */
void canvas_blit(tl_canvas *c, const mrs_image *im, int sx, int sy, int w, int h, int dx, int dy, int key);
void canvas_rgb(const tl_canvas *c, uint8_t *rgb);
#endif
