// SPDX-License-Identifier: GPL-2.0-or-later

#include "graphics.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

void graphics_init(tl_graphics *g){
	memset(g,0,sizeof *g);
}

void graphics_activate(tl_graphics *g){
	memcpy(g->display,g->surface[0].palette,sizeof g->display);
	g->fading=0;
}

int graphics_load(tl_graphics *g,int s,const mrs_image *im,int x,int y){
	if(!im||!im->pixels) return -1;
	
	tl_canvas *c = graphics_surface(g, s);
	
	if (!c) return -1;
	
	canvas_palette(c,im);
	canvas_blit(c,im,0,0,im->width,im->height,x,y,-1);
	
	if(s==0) graphics_activate(g);
	
	return 0;
}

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
    uint32_t now)
{
    tl_dissolve *d = &g->dissolve;

    if (d->active) return -1;

	if (!graphics_surface(g, source)) return -1;

    if (!spacing || !block || block > spacing) return -1;

    if (spacing % block) return -1;

    unsigned grid = spacing / block;

    if (grid > 256) return -1;

    unsigned count = grid * grid;

    uint8_t *remaining = malloc(count);

    if (!remaining) return -1;

    memset(remaining, 1, count);
    memset(d, 0, sizeof *d);

    d->remaining = remaining;
    d->active = 1;
    d->source = source;
    d->sx = sx;
    d->sy = sy;
    d->dx = dx;
    d->dy = dy;
    d->width = width;
    d->height = height;
    d->key = key;
    d->spacing = spacing;
    d->block = block;
    d->grid = grid;
    d->count = count;
    d->batch = 1u << (exponent > 3 ? 3 : exponent);
    d->start = now;
    d->duration = (duration ? duration : count) * 17u;

    return 0;
}

void graphics_dissolve_update(
    tl_graphics *g, uint32_t now)
{
    tl_dissolve *d = &g->dissolve;

    if (!d->active)
        return;

    uint32_t elapsed = now - d->start;

    uint32_t deadline =
        (uint32_t)(
            (uint64_t)d->processed *
            d->duration / d->count
        );

    if (elapsed < deadline)
        return;

    for (unsigned i = 0;
         i < d->batch && d->processed < d->count;
         i++) {

        unsigned left = d->count - d->processed;
        unsigned selection = (unsigned)rand() % left;
        unsigned index;

        for (index = 0; index < d->count; index++) {
            if (!d->remaining[index])
                continue;

            if (selection == 0)
                break;

            selection--;
        }

        d->remaining[index] = 0;

        unsigned ox = (index % d->grid) * d->block;
        unsigned oy = (index / d->grid) * d->block;

        for (int y = (int)oy;
             y < d->height;
             y += (int)d->spacing) {

            for (int x = (int)ox;
                 x < d->width;
                 x += (int)d->spacing) {

                int w = (int)d->block;
                int h = (int)d->block;

                if (x + w > d->width)
                    w = d->width - x;

                if (y + h > d->height)
                    h = d->height - y;

                graphics_blit(
                    g, d->source, 0,
                    d->sx + x, d->sy + y,
                    w, h,
                    d->dx + x, d->dy + y,
                    d->key
                );
            }
        }

        d->processed++;
    }

    if (d->processed == d->count) {
        free(d->remaining);
        d->remaining = NULL;
        d->active = 0;
    }
}

void graphics_close(tl_graphics *g)
{
    free(g->dissolve.remaining);
    g->dissolve.remaining = NULL;
    g->dissolve.active = 0;
    
    graphics_release_extra(g);
}

tl_canvas *graphics_surface(tl_graphics *g, int index)
{
    if (index < 0 || index >= TL_MAX_SURFACES) return NULL;

    if (index < 2) return &g->surface[index];

    return g->extra[index - 2];
}

void graphics_release_extra(tl_graphics *g)
{
    for (unsigned i = 0; i < TL_EXTRA_SURFACES; i++) {
        free(g->extra[i]);
        g->extra[i] = NULL;
    }
}

int graphics_allocate_extra(tl_graphics *g, unsigned count)
{
    if (count > TL_EXTRA_SURFACES) return -1;

    graphics_release_extra(g);

    for (unsigned i = 0; i < count; i++) {
        g->extra[i] = calloc(1, sizeof(tl_canvas));

        if (!g->extra[i]) {
            graphics_release_extra(g);
            return -1;
        }
    }

    return 0;
}

int graphics_fill(tl_graphics *g, int surface,
                  int x, int y, int width, int height,
                  uint8_t color)
{
    tl_canvas *c = graphics_surface(g, surface);

    if (!c)
        return -1;

    int left = x;
    int top = y;
    int right = x + width;
    int bottom = y + height;

    if (left < 0)
        left = 0;

    if (top < 0)
        top = 0;

    if (right > TL_WIDTH)
        right = TL_WIDTH;

    if (bottom > TL_HEIGHT)
        bottom = TL_HEIGHT;

    if (right <= left || bottom <= top)
        return 0;

    for (int row = top; row < bottom; row++) {
        memset(c->pixels + row * TL_WIDTH + left,
               color,
               right - left);
    }

    return 0;
}

int graphics_xor_rect(tl_graphics *g, int surface,
                      int x, int y, int width, int height,
                      uint8_t mask)
{
    tl_canvas *c = graphics_surface(g, surface);

    if (!c) return -1;

    if (x < 0) {
        width += x;
        x = 0;
    }

    if (y < 0) {
        height += y;
        y = 0;
    }

    if (x >= TL_WIDTH || y >= TL_HEIGHT) return 0;

    if (width > TL_WIDTH - x)
        width = TL_WIDTH - x;

    if (height > TL_HEIGHT - y)
        height = TL_HEIGHT - y;

    if (width <= 0 || height <= 0) return 0;
					
    for (int row = 0; row < height; row++) {
        uint8_t *pixel =
            &c->pixels[(y + row) * TL_WIDTH + x];

        for (int col = 0; col < width; col++) {
            uint8_t value = pixel[col];

            if (value == 247) value = 0;
            
            value ^= mask;

            if (value == 0) value = 247;

            pixel[col] = value;
        }
    }

    return 0;
}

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
    int mode)
{
    if (spacing <= 0 || increment <= 0 || step < 0) return -1;

    int half = h / 2;
    int count = half / spacing;

    int first = step * increment;
    int last = first + increment;

    if (key == 0){
        key = 247;
    }else if (key == 255){
        key = -1;
	}

    for (int i = 0; i <= count; i++) {
        for (int row = first; row <= last; row++) {
            int r = i * spacing + row;

            if (r >= half) continue;

			int bottom, top;

			if (mode == 0x16) {
				top = r;
				bottom = h - r - 1;
			} else {
				top = half - r - 1;
				bottom = half + r;
			}

            if (graphics_blit(g, src, dst,
                              sx, sy + bottom,
                              w, 1,
                              dx, dy + bottom,
                              key) != 0) return -1;

            if (graphics_blit(g, src, dst,
                              sx, sy + top,
                              w, 1,
                              dx, dy + top,
                              key) != 0) return -1;
        }
    }

    return 0;
}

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
    uint32_t now)
{
    tl_transition *t = &g->transition;

    if (t->active) return -1;

    if (!graphics_surface(g, src) ||
        !graphics_surface(g, dst)) return -1;

    if (w <= 0 || h <= 0) return -1;

    if (mode != 0x17 && mode != 0x16) return -1;

    parameter1 = (parameter1 + 1) % 640;
    parameter2 %= 640;

    if (parameter1 <= 0 || parameter2 <= 0) return -1;

    memset(t, 0, sizeof(*t));

    t->mode = mode;
    t->src = src;
    t->dst = dst;

    t->sx = sx;
    t->sy = sy;
    t->w = w;
    t->h = h;
    t->dx = dx;
    t->dy = dy;

    t->key = key == 0 ? 247 : key;

    t->parameter1 = parameter1;
    t->parameter2 = parameter2;
    t->parameter3 = parameter3;

    t->steps = (parameter1 + parameter2 - 1)
               / parameter2;

    t->step = 0;
    t->delay = (uint32_t)parameter3 * 17u;
    t->next_tick = now + t->delay;
    t->active = 1;

    return 0;
}

int graphics_transition_update(
    tl_graphics *g,
    uint32_t now)
{
    tl_transition *t = &g->transition;

    if (!t->active) return 0;

    if ((int32_t)(now - t->next_tick) < 0) return 0;

    int result;

    switch (t->mode) {
	case 0x16:
    case 0x17:
        result = graphics_stripe_step(
            g,
            t->src, t->dst,
            t->sx, t->sy,
            t->w, t->h,
            t->dx, t->dy,
            t->key,
            t->parameter1,
            t->parameter2,
            t->step,
            t->mode);
        break;

    default:
        result = -1;
        break;
    }

    if (result != 0) {
        t->active = 0;
        return -1;
    }

    t->step++;

    if (t->step >= t->steps) {
        t->active = 0;
        return 0;
    }

    t->next_tick = now + t->delay;

    return 0;
}

void graphics_save_palette(tl_graphics *g)
{
    memcpy(g->saved_palette,
           g->surface[0].palette,
           sizeof g->saved_palette);
}

void graphics_restore_palette(tl_graphics *g)
{
    memcpy(g->surface[0].palette,
           g->saved_palette,
           sizeof g->saved_palette);
}


int graphics_blit(tl_graphics *g, int src, int dst,
                  int sx, int sy, int w, int h,
                  int dx, int dy, int key)
{
    mrs_image im = {0};
    uint8_t *copy = NULL;

    tl_canvas *source = graphics_surface(g, src);
    tl_canvas *dest = graphics_surface(g, dst);

    if (!source || !dest || key < -1 || key > 255)
        return -1;

    im.width = TL_WIDTH;
    im.height = TL_HEIGHT;
    im.pixels = source->pixels;

    if (src == dst) {
        copy = malloc(sizeof source->pixels);

        if (!copy)
            return -1;

        memcpy(copy, im.pixels, sizeof source->pixels);
        im.pixels = copy;
    }

    canvas_blit(dest, &im, sx, sy, w, h, dx, dy, key);

    free(copy);
    return 0;
}

int graphics_copy_palette(tl_graphics *g, int src, int dst){
    tl_canvas *source = graphics_surface(g, src);
    tl_canvas *dest = graphics_surface(g, dst);

    if (!source || !dest)
        return -1;

    if (src != dst)
        memcpy(dest->palette, source->palette,
               sizeof dest->palette);

    return 0;
}

void graphics_blank(tl_graphics *g,int blank){g->blank=!!blank;}
void graphics_update(tl_graphics *g,uint32_t now){
 uint32_t elapsed=now-g->start; unsigned i,j;
 if(!g->fading)return;
 if(elapsed>=g->duration){memcpy(g->display,g->target,sizeof g->display);g->fading=0;return;}
 for(i=0;i<256;i++)for(j=0;j<3;j++)g->display[i][j]=(uint8_t)(((uint64_t)g->from[i][j]*(g->duration-elapsed)+(uint64_t)g->target[i][j]*elapsed)/g->duration);
}
void graphics_fade(tl_graphics *g,int black,uint32_t now,uint32_t duration){
 graphics_update(g,now);memcpy(g->from,g->display,sizeof g->from);
 if(black)memset(g->target,0,sizeof g->target);else memcpy(g->target,g->surface[0].palette,sizeof g->target);
 g->start=now;g->duration=duration;g->fading=1;graphics_update(g,now);
}
void graphics_view(tl_graphics *g,mrs_image *out){memset(out,0,sizeof *out);out->width=TL_WIDTH;out->height=TL_HEIGHT;out->pixels=g->surface[0].pixels;if(!g->blank)memcpy(out->palette,g->display,sizeof out->palette);}
