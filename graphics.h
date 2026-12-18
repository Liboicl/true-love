// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_GRAPHICS_H
#define TL_GRAPHICS_H
#include "canvas.h"
#define TL_SURFACES 2
#define TL_MAX_SURFACES 16
#define TL_EXTRA_SURFACES 14

typedef struct {
    int active;
    int source;
    int sx, sy;
    int dx, dy;
    int width, height;
    int key;
    unsigned spacing;
    unsigned block;
    unsigned grid;
    unsigned count;
    unsigned processed;
    unsigned batch;
    uint32_t start;
    uint32_t duration;
    uint8_t *remaining;
} tl_dissolve;

typedef struct {
    int active;
    int mode;
    int src, dst;
    int sx, sy;
    int w, h;
    int dx, dy;
    int key;

    int parameter1;
    int parameter2;
    int parameter3;

    int step;
    int steps;

    uint32_t next_tick;
    uint32_t delay;
} tl_transition;

typedef struct {
    tl_canvas surface[TL_SURFACES];
    uint8_t display[256][3], from[256][3], target[256][3], saved_palette[256][3];
    uint32_t start, duration;
    int blank, fading;
    tl_dissolve dissolve;
    tl_transition transition;
    
    tl_canvas *extra[TL_EXTRA_SURFACES];
    
} tl_graphics;

int graphics_dissolve(
    tl_graphics *g,
    int source,
    int sx, int sy,
    int width, int height,
    int dx, int dy,
    int key,
    unsigned exponent,
    unsigned spacing,
    unsigned block,
    unsigned duration,
    uint32_t now
);

int graphics_transition_start(
    tl_graphics *g,
    int mode, int key,
    int src, int dst,
    int sx, int sy,
    int w, int h,
    int dx, int dy,
    int parameter1,
    int parameter2,
    int parameter3,
    uint32_t now);

int graphics_transition_update(
    tl_graphics *g,
    uint32_t now);

void graphics_dissolve_update(
    tl_graphics *g, uint32_t now
);

void graphics_close(tl_graphics *g);
tl_canvas *graphics_surface(tl_graphics *g, int index);
int graphics_allocate_extra(tl_graphics *g, unsigned count);
void graphics_release_extra(tl_graphics *g);

void graphics_save_palette(tl_graphics *g);
void graphics_restore_palette(tl_graphics *g);

void graphics_init(tl_graphics *g);

int graphics_fill(tl_graphics *g, int surface,
                  int x, int y, int width, int height,
                  uint8_t color);
                  
int graphics_xor_rect(tl_graphics *g, int surface,
                      int x, int y, int width, int height,
                      uint8_t mask);
                      
int graphics_stripe_step(
    tl_graphics *g,
    int src, int dst,
    int sx, int sy,
    int w, int h,
    int dx, int dy,
    int key,
    int spacing,
    int increment,
    int step,
    int mode);
                  
int graphics_load(tl_graphics *g,int s,const mrs_image *im,int x,int y);
int graphics_blit(tl_graphics *g,int src,int dst,int sx,int sy,int w,int h,int dx,int dy,int key);
int graphics_copy_palette(tl_graphics *g,int src,int dst);
void graphics_activate(tl_graphics *g);
void graphics_blank(tl_graphics *g,int blank);
void graphics_fade(tl_graphics *g,int black,uint32_t now,uint32_t duration);
void graphics_update(tl_graphics *g,uint32_t now);
/* Borrowed pixels remain valid until g is destroyed. Do not mrs_free this view. */
void graphics_view(tl_graphics *g,mrs_image *out);
#endif
