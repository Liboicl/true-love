// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_MIDI_H
#define TL_MIDI_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    void *synth;
    void *messages;
    void *current;

    unsigned sample_rate;
    uint64_t position;

    int playing;
    int looping;
} tl_midi;

int midi_open(tl_midi *m, const char *soundfont,
              unsigned sample_rate);

void midi_close(tl_midi *m);

int midi_load(tl_midi *m, const uint8_t *data,
              size_t size);

void midi_unload(tl_midi *m);
void midi_play(tl_midi *m);
void midi_stop(tl_midi *m);

void midi_render(tl_midi *m, int16_t *output,
                 unsigned frames);

#endif