// SPDX-License-Identifier: GPL-2.0-or-later

#include "renderer.h"
#include <stdlib.h>
#include <string.h>

void renderer_close(tl_renderer *r)
{
    if (r->texture) SDL_DestroyTexture(r->texture);
    if (r->device) SDL_DestroyRenderer(r->device);
    if (r->window) SDL_DestroyWindow(r->window);
    memset(r, 0, sizeof *r);
}
int renderer_open(tl_renderer *r)
{
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    r->window = SDL_CreateWindow("True Love graphics viewer",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 600,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!r->window) return -1;
    r->device = SDL_CreateRenderer(r->window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!r->device) r->device = SDL_CreateRenderer(r->window, -1, SDL_RENDERER_SOFTWARE);
    if (!r->device || SDL_RenderSetLogicalSize(r->device, 640, 400) < 0) {
        renderer_close(r);
        return -1;
    }
    SDL_RenderSetIntegerScale(r->device, SDL_TRUE);
    return 0;
}
int renderer_image(tl_renderer *r, const mrs_image *image)
{
    SDL_Texture *texture;
    SDL_Surface *surface;
    int y, x;
    if (!image || !image->pixels || !image->width || !image->height)
        return SDL_SetError("Invalid MRS image");
    surface = SDL_CreateRGBSurfaceWithFormat(0, image->width, image->height, 24, SDL_PIXELFORMAT_RGB24);
    if (!surface) return -1;
    if (SDL_LockSurface(surface) < 0) { SDL_FreeSurface(surface); return -1; }
    for (y = 0; y < image->height; ++y) {
        uint8_t *row = (uint8_t *)surface->pixels + (size_t)y * surface->pitch;
        for (x = 0; x < image->width; ++x)
            memcpy(row + 3*x, image->palette[image->pixels[(size_t)y*image->width+x]], 3);
    }
    SDL_UnlockSurface(surface);
    texture = SDL_CreateTextureFromSurface(r->device, surface);
    SDL_FreeSurface(surface);
    if (!texture) return -1;
    if (r->texture) SDL_DestroyTexture(r->texture);
    r->texture = texture;
    r->width = image->width;
    r->height = image->height;
    return 0;
}
int renderer_draw(tl_renderer *r)
{
    SDL_Rect dst = {(640-r->width)/2, (400-r->height)/2, r->width, r->height};
    if (SDL_SetRenderDrawColor(r->device, 0, 0, 0, 255) < 0 || SDL_RenderClear(r->device) < 0) return -1;
    if (r->texture && SDL_RenderCopy(r->device, r->texture, NULL, &dst) < 0) return -1;
    SDL_RenderPresent(r->device);
    return 0;
}
int renderer_fullscreen(tl_renderer *r)
{
    return SDL_SetWindowFullscreen(r->window,
        (SDL_GetWindowFlags(r->window) & SDL_WINDOW_FULLSCREEN) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
}
