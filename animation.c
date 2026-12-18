// SPDX-License-Identifier: GPL-2.0-or-later

#include "animation.h"

#include <stdlib.h>
#include <string.h>

static uint16_t be(const uint8_t *p)
{
    return ((uint16_t)p[0] << 8) | p[1];
}

void animation_free(tl_animation *a)
{
    mrs_free(&a->image);
    memset(a, 0, sizeof *a);
}

int animation_load(tl_animation *a,
                   const uint8_t *data, size_t size)
{
    tl_animation next = {0};

    if (!data || size < 1)
        return -1;

    unsigned count = data[size - 1];

    if (count > TL_ANIMATION_MAX_OBJECTS)
        return -1;

    size_t metadata_size = count * 128u + 1;

    if (metadata_size > size)
        return -1;

    size_t base = size - metadata_size;

    if (mrs_decode(data, base, &next.image) != MRS_OK)
        return -1;

    next.count = count;

    unsigned columns = next.image.width / 2;

    if (!columns)
        goto failed;

    for (unsigned i = 0; i < count; i++) {
        const uint8_t *p = data + base + i * 128;

        tl_animation_object *o = &next.objects[i];

        o->enabled       = p[0];
        o->frame_count   = p[1];
        o->current_frame = p[2];
        o->countdown     = p[3];
        o->random_base   = p[4];

        o->x      = be(p + 12);
        o->y      = be(p + 14);
        o->width  = be(p + 16) * 8;
        o->height = be(p + 18);

        if (!o->frame_count ||
            o->frame_count > TL_ANIMATION_MAX_FRAMES)
            goto failed;

        for (unsigned j = 0; j < 16; j++) {
            const uint8_t *f = p + 20 + j * 3;

            unsigned index = be(f);

            o->frames[j].offset =
                (index / columns) * next.image.width +
                (index % columns) * 8;

            o->frames[j].duration = f[2];
        }
    }

    /* Match the original MRS palette-index remapping. */
    for (size_t i = 0;
         i < (size_t)next.image.width * next.image.height;
         i++) {
        if (next.image.pixels[i] == 0)
            next.image.pixels[i] = 247;
    }

    animation_free(a);
    *a = next;

    return 0;

failed:
    animation_free(&next);
    return -1;
}

static void animation_draw(tl_animation *a,
                           tl_canvas *canvas,
                           tl_animation_object *o,
                           unsigned frame)
{
    if (frame >= o->frame_count)
        return;

    uint32_t offset = o->frames[frame].offset;

    unsigned sx = offset % a->image.width;
    unsigned sy = offset / a->image.width;

    if (sx + o->width > a->image.width ||
        sy + o->height > a->image.height)
        return;

    canvas_blit(canvas, &a->image,
                sx, sy,
                o->width, o->height,
                o->x, o->y,
                -1);
}

static void animation_tick(tl_animation *a,
                           tl_canvas *canvas)
{
    for (unsigned i = 0; i < a->count; i++) {
        tl_animation_object *o = &a->objects[i];

        if (!o->enabled || o->obstructed)
            continue;

        if (o->countdown) {
            o->countdown--;
            continue;
        }

        o->current_frame++;

        if (o->current_frame >= o->frame_count)
            o->current_frame = 0;

        o->countdown =
            o->frames[o->current_frame].duration;

        if (!o->countdown) {
            uint8_t r = rand() & 0xff;

            if (r < 250) {
                o->countdown =
                    o->random_base + (r & 0x3f);
            } else {
                o->countdown = (r & 0x0f) + 15;
            }
        }

        animation_draw(a, canvas, o,
                       o->current_frame);
    }
}

void animation_update(tl_animation *a,
                      tl_canvas *canvas,
                      uint32_t now)
{
    if (!a->count)
        return;

    if (!a->last_tick) {
        a->last_tick = now;
        return;
    }

    if ((uint32_t)(now - a->last_tick) <
        TL_ANIMATION_TICK_MS)
        return;

    a->last_tick = now;

    animation_tick(a, canvas);
}

void animation_enable(tl_animation *a,
                      tl_canvas *canvas,
                      unsigned index, int enabled)
{
    if (index >= a->count)
        return;

    tl_animation_object *o = &a->objects[index];

    int previously_enabled = o->enabled;

    o->enabled = enabled != 0;

    if (enabled) {
        o->current_frame = o->frame_count - 1;
        o->countdown = 0;
        return;
    }

    if (previously_enabled && !o->obstructed)
        animation_draw(a, canvas, o, 0);
}

void animation_disable_all(tl_animation *a,
                           tl_canvas *canvas)
{
    for (unsigned i = 0; i < a->count; i++)
        animation_enable(a, canvas, i, 0);
}