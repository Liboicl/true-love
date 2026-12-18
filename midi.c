// SPDX-License-Identifier: GPL-2.0-or-later

#include "midi.h"

#include <string.h>
#include <limits.h>

#ifdef HAVE_MIDI

#define TSF_IMPLEMENTATION
#include "third_party/tinysoundfont/tsf.h"

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif

#define TML_IMPLEMENTATION
#include "third_party/tinysoundfont/tml.h"

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

static void midi_reset(tl_midi *m)
{
    tsf *synth = m->synth;

    tsf_reset(synth);

    for (int channel = 0; channel < 16; channel++) {
        tsf_channel_set_presetnumber(
            synth, channel, 0, channel == 9);
    }

    m->current = m->messages;
    m->position = 0;
}

int midi_open(tl_midi *m, const char *soundfont,
              unsigned sample_rate)
{
    memset(m, 0, sizeof *m);

    if (!soundfont || !sample_rate)
        return -1;

    m->synth = tsf_load_filename(soundfont);

    if (!m->synth)
        return -1;

    m->sample_rate = sample_rate;
    m->looping = 1;

    tsf_set_output(
        m->synth,
        TSF_STEREO_INTERLEAVED,
        sample_rate,
        -6.0f
    );

    midi_reset(m);

    return 0;
}

void midi_stop(tl_midi *m)
{
    m->playing = 0;

    if (m->synth)
        midi_reset(m);
}

void midi_unload(tl_midi *m)
{
    midi_stop(m);

    if (m->messages)
        tml_free(m->messages);

    m->messages = NULL;
    m->current = NULL;
    m->position = 0;
}

void midi_close(tl_midi *m)
{
    midi_unload(m);

    if (m->synth)
        tsf_close(m->synth);

    memset(m, 0, sizeof *m);
}

int midi_load(tl_midi *m, const uint8_t *data,
              size_t size)
{
    if (!m->synth || !data || !size ||
        size > INT_MAX)
        return -1;

    tml_message *messages =
        tml_load_memory(data, (int)size);

    if (!messages)
        return -1;

    midi_unload(m);

    m->messages = messages;
    m->current = messages;

    return 0;
}

void midi_play(tl_midi *m)
{
    if (!m->synth || !m->messages)
        return;

    midi_reset(m);
    m->playing = 1;
}

static void midi_event(tl_midi *m,
                       const tml_message *event)
{
    tsf *synth = m->synth;

    switch (event->type) {
        case TML_PROGRAM_CHANGE:
            tsf_channel_set_presetnumber(
                synth,
                event->channel,
                event->program,
                event->channel == 9
            );
            break;

        case TML_NOTE_ON:
            if (event->velocity) {
                tsf_channel_note_on(
                    synth,
                    event->channel,
                    event->key,
                    event->velocity / 127.0f
                );
            } else {
                tsf_channel_note_off(
                    synth,
                    event->channel,
                    event->key
                );
            }
            break;

        case TML_NOTE_OFF:
            tsf_channel_note_off(
                synth,
                event->channel,
                event->key
            );
            break;

        case TML_PITCH_BEND:
            tsf_channel_set_pitchwheel(
                synth,
                event->channel,
                event->pitch_bend
            );
            break;

        case TML_CONTROL_CHANGE:
            tsf_channel_midi_control(
                synth,
                event->channel,
                event->control,
                event->control_value
            );
            break;
    }
}

void midi_render(tl_midi *m, int16_t *output,
                 unsigned frames)
{
    memset(output, 0,
           (size_t)frames * 2 * sizeof *output);

    if (!m->synth || !m->playing)
        return;

    while (frames && m->playing) {
        tml_message *event = m->current;

        while (event) {
            uint64_t target =
                ((uint64_t)event->time *
                 m->sample_rate + 999) / 1000;

            if (target > m->position)
                break;

            midi_event(m, event);

            event = event->next;
            m->current = event;
        }

        if (!event) {
            if (!m->looping || !m->position) {
                midi_stop(m);
                break;
            }

            midi_reset(m);
            continue;
        }

        uint64_t target =
            ((uint64_t)event->time *
             m->sample_rate + 999) / 1000;

        uint64_t remaining = target - m->position;

        unsigned count = frames;

        if (remaining < count)
            count = (unsigned)remaining;

        tsf_render_short(
            m->synth,
            output,
            count,
            0
        );

        output += count * 2;
        frames -= count;
        m->position += count;
    }
}

#else

/* Builds without MIDI support. */

int midi_open(tl_midi *m, const char *soundfont,
              unsigned sample_rate)
{
    (void)soundfont;
    (void)sample_rate;

    memset(m, 0, sizeof *m);

    return -1;
}

void midi_close(tl_midi *m)
{
    memset(m, 0, sizeof *m);
}

int midi_load(tl_midi *m, const uint8_t *data,
              size_t size)
{
    (void)m;
    (void)data;
    (void)size;

    return -1;
}

void midi_unload(tl_midi *m)
{
    (void)m;
}

void midi_play(tl_midi *m)
{
    (void)m;
}

void midi_stop(tl_midi *m)
{
    (void)m;
}

void midi_render(tl_midi *m, int16_t *output,
                 unsigned frames)
{
    (void)m;

    memset(output, 0,
           (size_t)frames * 2 * sizeof *output);
}

#endif