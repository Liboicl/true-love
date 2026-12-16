#ifndef TL_AUDIO_H
#define TL_AUDIO_H

#include <SDL2/SDL.h>

#include "archive.h"

typedef struct {
    SDL_AudioDeviceID device;
    SDL_AudioSpec spec;
    archive *effects;
} tl_audio;

int audio_open(tl_audio *a, archive *effects);
void audio_close(tl_audio *a);
int audio_play(tl_audio *a, const char *name);
int audio_busy(const tl_audio *a);
void audio_stop(tl_audio *a);

#endif