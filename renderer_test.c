// SPDX-License-Identifier: GPL-2.0-or-later

#include "renderer.h"
#include "archive.h"
#include <stdio.h>
#include <stdlib.h>

static int show(tl_renderer *r, archive *a, size_t index)
{
    uint8_t *data = NULL;
    size_t size = 0;
    mrs_image image = {0};
    archive_result ar = archive_read_index(a, index, &data, &size);
    mrs_result mr;
    char title[160];
    if (ar != ARCHIVE_OK) { fprintf(stderr, "%s: %s\n", a->entries[index].name, archive_error(ar)); return -1; }
    mr = mrs_decode(data, size, &image);
    free(data);
    if (mr != MRS_OK) { fprintf(stderr, "%s: %s\n", a->entries[index].name, mrs_error(mr)); return -1; }
    if (renderer_image(r, &image) < 0) { fprintf(stderr, "Texture: %s\n", SDL_GetError()); mrs_free(&image); return -1; }
    snprintf(title, sizeof title, "True Love | %zu/%zu | %s | %ux%u", index+1, a->count, a->entries[index].name, (unsigned)image.width, (unsigned)image.height);
    SDL_SetWindowTitle(r->window, title);
    puts(title);
    mrs_free(&image);
    return 0;
}
int main(int argc, char **argv)
{
    archive a = {0};
    tl_renderer r = {0};
    size_t index = 0;
    int running = 1, status = 1;
    archive_result ar;
    if (argc < 2 || argc > 3) { fprintf(stderr, "Usage: %s MRS [RESOURCE.MRS]\n", argv[0]); return 2; }
    ar = archive_open(&a, argv[1]);
    if (ar != ARCHIVE_OK) { fprintf(stderr, "%s\n", archive_error(ar)); return 1; }
    if (!a.count) { fprintf(stderr, "Empty archive\n"); goto done; }
    if (argc == 3) {
        const archive_entry *entry = archive_find(&a, argv[2]);
        if (!entry) { fprintf(stderr, "Resource not found: %s\n", argv[2]); goto done; }
        index = (size_t)(entry - a.entries);
    }
    if (SDL_Init(SDL_INIT_VIDEO) < 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); goto done; }
    if (renderer_open(&r) < 0) { fprintf(stderr, "Renderer: %s\n", SDL_GetError()); goto video_done; }
    if (show(&r, &a, index) < 0 || renderer_draw(&r) < 0) goto video_done;
    while (running) {
        SDL_Event e;
        size_t next = index;
        if (!SDL_WaitEvent(&e)) { fprintf(stderr, "Event: %s\n", SDL_GetError()); goto video_done; }
        if (e.type == SDL_QUIT) running = 0;
        if (e.type == SDL_KEYDOWN) {
            switch (e.key.keysym.sym) {
            case SDLK_ESCAPE: running = 0; break;
            case SDLK_RIGHT: next = (index+1)%a.count; break;
            case SDLK_LEFT: next = index ? index-1 : a.count-1; break;
            case SDLK_PAGEUP: next = index >= 10 ? index-10 : 0; break;
            case SDLK_PAGEDOWN: next = a.count-1-index >= 10 ? index+10 : a.count-1; break;
            case SDLK_HOME: next = 0; break;
            case SDLK_END: next = a.count-1; break;
            case SDLK_F11: if (renderer_fullscreen(&r)<0) fprintf(stderr, "%s\n", SDL_GetError()); break;
            default: break;
            }
        }
        if (!running) break;
        if (next != index && show(&r, &a, next) == 0) index = next;
        if (renderer_draw(&r) < 0) { fprintf(stderr, "Draw: %s\n", SDL_GetError()); goto video_done; }
    }
    status = 0;
video_done:
    renderer_close(&r);
    SDL_Quit();
done:
    archive_close(&a);
    return status;
}
