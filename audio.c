#include "audio.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>

int audio_open(tl_audio *a, archive *effects)
{
    SDL_AudioSpec desired = {0};

    memset(a, 0, sizeof *a);

    a->effects = effects;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
        return -1;

    desired.freq = 44100;
    desired.format = AUDIO_S16SYS;
    desired.channels = 2;
    desired.samples = 1024;

    a->device = SDL_OpenAudioDevice(
        NULL, 0, &desired, &a->spec, 0);

    if (!a->device)
        return -1;

    SDL_PauseAudioDevice(a->device, 0);

    return 0;
}

void audio_close(tl_audio *a)
{
    if (a->device)
        SDL_CloseAudioDevice(a->device);

    memset(a, 0, sizeof *a);
}

int audio_busy(const tl_audio *a)
{
    return a && a->device &&
           SDL_GetQueuedAudioSize(a->device) != 0;
}

void audio_stop(tl_audio *a)
{
    if (a && a->device)
        SDL_ClearQueuedAudio(a->device);
}

int audio_play(tl_audio *a, const char *name)
{
    char filename[13];

    uint8_t *data = NULL;
    size_t size = 0;

    SDL_AudioSpec source;
    Uint8 *samples = NULL;
    Uint32 length = 0;

    SDL_AudioCVT cvt;

    if (!a || !a->device || !a->effects)
        return -1;

    if (strlen(name) > 8)
        return -1;

    snprintf(filename, sizeof filename,
             "%s.WAV", name);

    if (archive_read(a->effects, filename,
                     &data, &size) != ARCHIVE_OK)
        return -1;

    if (size > INT_MAX) {
        free(data);
        return -1;
    }

    SDL_RWops *rw =
        SDL_RWFromConstMem(data, (int)size);

    if (!rw) {
        free(data);
        return -1;
    }

    if (!SDL_LoadWAV_RW(rw, 1, &source,
                        &samples, &length)) {
        free(data);
        return -1;
    }

    free(data);

    int result = SDL_BuildAudioCVT(
        &cvt,
        source.format,
        source.channels,
        source.freq,
        a->spec.format,
        a->spec.channels,
        a->spec.freq);

    if (result < 0) {
        SDL_FreeWAV(samples);
        return -1;
    }

    if (result == 0) {
        result = SDL_QueueAudio(
            a->device, samples, length);

        SDL_FreeWAV(samples);
        return result;
    }

    if (length > (Uint32)(INT_MAX / cvt.len_mult)) {
        SDL_FreeWAV(samples);
        return -1;
    }

    cvt.len = (int)length;
    cvt.buf = SDL_malloc(length * cvt.len_mult);

    if (!cvt.buf) {
        SDL_FreeWAV(samples);
        return -1;
    }

    memcpy(cvt.buf, samples, length);
    SDL_FreeWAV(samples);

    result = SDL_ConvertAudio(&cvt);

    if (result == 0)
        result = SDL_QueueAudio(
            a->device, cvt.buf, cvt.len_cvt);

    SDL_free(cvt.buf);

    return result;
}