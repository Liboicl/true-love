// SPDX-License-Identifier: GPL-2.0-or-later

#include "audio.h"
#include "log.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>

static int audio_queue_effect(tl_audio *a,
                              const Uint8 *samples,
                              size_t length)
{
    size_t remaining;
    size_t required;

    SDL_LockAudioDevice(a->device);

    remaining = a->effect_length -
                a->effect_position;

    if (length > SIZE_MAX - remaining) {
        SDL_UnlockAudioDevice(a->device);
        return -1;
    }

    required = remaining + length;

    if (required > a->effect_capacity) {
        uint8_t *buffer = SDL_realloc(
            a->effect_buffer, required);

        if (!buffer) {
            SDL_UnlockAudioDevice(a->device);
            return -1;
        }

        a->effect_buffer = buffer;
        a->effect_capacity = required;
    }

    if (remaining && a->effect_position) {
        memmove(a->effect_buffer,
                a->effect_buffer + a->effect_position,
                remaining);
    }

    if (length) {
        memcpy(a->effect_buffer + remaining,
               samples, length);
    }

    a->effect_position = 0;
    a->effect_length = required;

    SDL_UnlockAudioDevice(a->device);

    return 0;
}

static void audio_callback(void *userdata,
                           Uint8 *stream, int len)
{
    tl_audio *a = userdata;

    midi_render(
    &a->midi,
    (int16_t *)stream,
    (unsigned)len / (2 * sizeof(int16_t)));

    if (a->effect_position < a->effect_length) {
        size_t remaining =
            a->effect_length - a->effect_position;

        size_t count = remaining < (size_t)len
                     ? remaining : (size_t)len;

        SDL_MixAudioFormat(
            stream,
            a->effect_buffer + a->effect_position,
            a->spec.format,
            (Uint32)count,
            SDL_MIX_MAXVOLUME);

        a->effect_position += count;
    }
}

int audio_open(tl_audio *a, archive *effects)
{
    SDL_AudioSpec desired = {0};

    memset(a, 0, sizeof *a);

    a->effects = effects;

	if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
		tl_log(TL_LOG_WARNING,
			   "Audio initialization failed: %s\n",
			   SDL_GetError());
		return -1;
	}

    desired.freq = 44100;
    desired.format = AUDIO_S16SYS;
    desired.channels = 2;
    desired.samples = 1024;
    desired.callback = audio_callback;
	desired.userdata = a;

    a->device = SDL_OpenAudioDevice(
        NULL, 0, &desired, &a->spec, 0);

	if (!a->device) {
		tl_log(TL_LOG_WARNING,
			   "Unable to open audio device: %s\n",
			   SDL_GetError());
		return -1;
	}

    SDL_PauseAudioDevice(a->device, 0);

    return 0;
}

void audio_close(tl_audio *a)
{
    if (a->device) SDL_CloseAudioDevice(a->device);

    midi_close(&a->midi);

    SDL_free(a->effect_buffer);

    memset(a, 0, sizeof *a);
}

int audio_busy(const tl_audio *a)
{
    int busy;

    if (!a || !a->device)
        return 0;

    SDL_LockAudioDevice(a->device);

    busy = a->effect_position < a->effect_length;

    SDL_UnlockAudioDevice(a->device);

    return busy;
}

void audio_stop(tl_audio *a)
{
    if (!a || !a->device)
        return;

    SDL_LockAudioDevice(a->device);

    a->effect_position = 0;
    a->effect_length = 0;

    SDL_UnlockAudioDevice(a->device);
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

    if (!a || !a->device || !a->effects) return -1;

    if (strlen(name) > 8) return -1;

    snprintf(filename, sizeof filename,
             "%s.WAV", name);

    if (archive_read(a->effects, filename,
                     &data, &size) != ARCHIVE_OK) return -1;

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
		result = audio_queue_effect(
			a, samples, length);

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
		result = audio_queue_effect(
			a, cvt.buf, cvt.len_cvt);

    SDL_free(cvt.buf);

    return result;
}

int audio_midi_open(tl_audio *a, archive *music,
                    const char *soundfont)
{
    if (!a->device)
        return -1;

    SDL_LockAudioDevice(a->device);

    int result = midi_open(
        &a->midi,
        soundfont,
        a->spec.freq
    );

    if (result == 0)
        a->music = music;

    SDL_UnlockAudioDevice(a->device);

    return result;
}

int audio_midi_load(tl_audio *a, const char *name)
{
    char filename[13];
    uint8_t *data = NULL;
    size_t size = 0;

    if (!a->device || !a->music)
        return -1;

    if (!name || !*name || strlen(name) > 8)
        return -1;

    snprintf(filename, sizeof filename,
             "%s.MID", name);

    if (archive_read(a->music, filename,
                     &data, &size) != ARCHIVE_OK)
        return -1;

    SDL_LockAudioDevice(a->device);

    int result = midi_load(&a->midi, data, size);

    SDL_UnlockAudioDevice(a->device);

    free(data);

    return result;
}

void audio_midi_play(tl_audio *a)
{
    if (!a->device)
        return;

    SDL_LockAudioDevice(a->device);
    midi_play(&a->midi);
    SDL_UnlockAudioDevice(a->device);
}

void audio_midi_stop(tl_audio *a)
{
    if (!a->device)
        return;

    SDL_LockAudioDevice(a->device);
    midi_stop(&a->midi);
    SDL_UnlockAudioDevice(a->device);
}