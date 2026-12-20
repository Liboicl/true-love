// SPDX-License-Identifier: GPL-2.0-or-later
#include <stdlib.h>
#include <string.h>

#include "renderer.h"
#include "log.h"

void renderer_close(tl_renderer *r)
{
    if (r->texture) SDL_DestroyTexture(r->texture);
    if (r->device) SDL_DestroyRenderer(r->device);
    if (r->window) SDL_DestroyWindow(r->window);
    memset(r, 0, sizeof *r);
}

int renderer_set_scale(tl_renderer *r, tl_scale_mode mode)
{
    int w, h;

    if (mode < 0 || mode >= TL_SCALE_COUNT)
        return SDL_SetError("Invalid scaling mode");

    if (mode == TL_SCALE_STRETCH) {
        if (SDL_RenderSetLogicalSize(r->device, 0, 0) < 0) return -1;

        if (SDL_RenderSetIntegerScale(r->device, SDL_FALSE) < 0) return -1;

        if (SDL_GetRendererOutputSize(r->device, &w, &h) < 0) return -1;

        if (SDL_RenderSetViewport(r->device, NULL) < 0) return -1;

        if (SDL_RenderSetScale(r->device, w / 640.0f, h / 400.0f) < 0) return -1;
    } else {
        if (SDL_RenderSetScale(r->device, 1.0f, 1.0f) < 0) return -1;

        if (SDL_RenderSetIntegerScale(r->device, mode == TL_SCALE_INTEGER) < 0) return -1;

        if (SDL_RenderSetLogicalSize(r->device, 640, 400) < 0) return -1;
    }

    r->scale_mode = mode;

    tl_log(TL_LOG_INFO, "[RENDERER] Scaling: %s\n",
        mode == TL_SCALE_INTEGER ? "Integer" :
        mode == TL_SCALE_ASPECT  ? "Aspect" :
                                   "Stretch");

    return 0;
}

int renderer_cycle_scale(tl_renderer *r)
{
    return renderer_set_scale(r,
        (r->scale_mode + 1) % TL_SCALE_COUNT);
}

void renderer_mouse_position(tl_renderer *r, int *x, int *y)
{
    int w, h;

    if (r->scale_mode != TL_SCALE_STRETCH) return;

    SDL_GetWindowSize(r->window, &w, &h);

    if (w <= 0 || h <= 0) return;

    *x = (int)(*x * 640.0f / w);
    *y = (int)(*y * 400.0f / h);
}

int renderer_open(tl_renderer *r)
{
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) < 0) return -1;

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

#ifdef __SWITCH__
    SDL_DisplayMode mode;

    if (SDL_GetCurrentDisplayMode(0, &mode) < 0) return -1;

    r->window = SDL_CreateWindow("True Love",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        mode.w, mode.h,
        SDL_WINDOW_FULLSCREEN_DESKTOP);
#else
    r->window = SDL_CreateWindow("True Love",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        640, 400,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
#endif

    if (!r->window) return -1;

    r->device = SDL_CreateRenderer(r->window, -1,
		SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    if (!r->device) r->device = SDL_CreateRenderer(r->window, -1, SDL_RENDERER_SOFTWARE);

#if defined(__SWITCH__)
    const tl_scale_mode default_scale = TL_SCALE_ASPECT;
#else
    const tl_scale_mode default_scale = TL_SCALE_INTEGER;
#endif

	if (!r->device ||
		renderer_set_scale(r, default_scale) < 0) {
		renderer_close(r);
		return -1;
	}

	int ww, wh, rw, rh, lw, lh;
	float sx, sy;
	SDL_Rect viewport;

	SDL_GetWindowSize(r->window, &ww, &wh);
	SDL_GetRendererOutputSize(r->device, &rw, &rh);
	SDL_RenderGetLogicalSize(r->device, &lw, &lh);
	SDL_RenderGetScale(r->device, &sx, &sy);
	SDL_RenderGetViewport(r->device, &viewport);

	tl_log(TL_LOG_DEBUG, "Window: %dx%d\n", ww, wh);
	tl_log(TL_LOG_DEBUG, "Renderer: %dx%d\n", rw, rh);
	tl_log(TL_LOG_DEBUG, "Logical: %dx%d\n", lw, lh);
	tl_log(TL_LOG_DEBUG, "Scale: %.3f x %.3f\n", sx, sy);
	tl_log(TL_LOG_DEBUG, "Viewport: %d,%d %dx%d\n",
		   viewport.x, viewport.y,
		   viewport.w, viewport.h);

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
