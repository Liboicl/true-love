// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_ANIMATION_H
#define TL_ANIMATION_H

#include <stdint.h>
#include <stddef.h>

#include "mrs.h"
#include "canvas.h"

#define TL_ANIMATION_MAX_OBJECTS 20
#define TL_ANIMATION_MAX_FRAMES 16
#define TL_ANIMATION_TICK_MS 17

typedef struct {
    uint32_t offset;
    uint8_t duration;
} tl_animation_frame;

typedef struct {
    uint8_t enabled;
    uint8_t frame_count;
    uint8_t current_frame;
    uint8_t countdown;
    uint8_t random_base;
    uint8_t obstructed;

    uint16_t x, y;
    uint16_t width, height;

    tl_animation_frame frames[TL_ANIMATION_MAX_FRAMES];
} tl_animation_object;

typedef struct {
    mrs_image image;

    tl_animation_object objects[TL_ANIMATION_MAX_OBJECTS];

    unsigned count;
    uint32_t last_tick;
} tl_animation;

int animation_load(tl_animation *a,
                   const uint8_t *data, size_t size);

void animation_free(tl_animation *a);

void animation_update(tl_animation *a,
                      tl_canvas *canvas,
                      uint32_t now);

void animation_enable(tl_animation *a,
                      tl_canvas *canvas,
                      unsigned index, int enabled);

void animation_disable_all(tl_animation *a,
                           tl_canvas *canvas);

#endif