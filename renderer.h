// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_RENDERER_H
#define TL_RENDERER_H
#include <SDL2/SDL.h>
#include "mrs.h"
typedef struct {
    SDL_Window *window;
    SDL_Renderer *device;
    SDL_Texture *texture;
    int width, height;
} tl_renderer;
/* Initialize to zero before opening. SDL video must be initialized. */
int renderer_open(tl_renderer *r);
void renderer_close(tl_renderer *r);
int renderer_image(tl_renderer *r, const mrs_image *image);
int renderer_draw(tl_renderer *r);
int renderer_fullscreen(tl_renderer *r);
#endif
