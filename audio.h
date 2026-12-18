// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_AUDIO_H
#define TL_AUDIO_H

#include <SDL2/SDL.h>

#include "archive.h"
#include "midi.h"

typedef struct {
    SDL_AudioDeviceID device;
    SDL_AudioSpec spec;
    archive *effects;

    uint8_t *effect_buffer;
    size_t effect_capacity;
    size_t effect_length;
    size_t effect_position;
    
    tl_midi midi;
	archive *music;
} tl_audio;

int audio_open(tl_audio *a, archive *effects);
void audio_close(tl_audio *a);
int audio_play(tl_audio *a, const char *name);
int audio_busy(const tl_audio *a);
void audio_stop(tl_audio *a);

int audio_midi_open(tl_audio *a, archive *music,
                    const char *soundfont);

int audio_midi_load(tl_audio *a, const char *name);

void audio_midi_play(tl_audio *a);
void audio_midi_stop(tl_audio *a);

#endif