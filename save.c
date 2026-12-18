// SPDX-License-Identifier: GPL-2.0-or-later

#include "save.h"

#include <stdio.h>
#include <string.h>
#include <errno.h>

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static void write_le16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void encode_name(uint8_t *dst, const char *src)
{
    for (unsigned i = 0; i < 8; i++) {
        uint8_t c = (uint8_t)src[i];
        dst[i] = (uint8_t)((c >> 2) | (c << 6));
    }
}

static void decode_name(char *dst, const uint8_t *src)
{
    for (unsigned i = 0; i < 8; i++) {
        uint8_t c = src[i];
        dst[i] = (char)((c << 2) | (c >> 6));
    }

    dst[8] = '\0';
}

static void save_decode(tl_save *s, const uint8_t *b)
{
    memset(s, 0, sizeof(*s));

    memcpy(s->flags,          b + 0x000, 256);
    memcpy(s->flags2,         b + 0x100, 256);
    memcpy(s->byte_variables, b + 0x200, 256);

    for (unsigned i = 0; i < 256; i++)
        s->variables[i] = read_le16(b + 0x300 + i * 2);

    memcpy(s->settings, b + 0x500, 16);

    s->primary_checkpoint = read_le16(b + 0x510);
    decode_name(s->primary_script, b + 0x514);

    s->script_context = read_le16(b + 0x51c);
    s->secondary_checkpoint = read_le16(b + 0x51e);
    decode_name(s->secondary_script, b + 0x522);

    s->continuation_pc = read_le16(b + 0x52a);
}

static void save_encode(uint8_t *b, const tl_save *s)
{
    memset(b, 0, TL_SAVE_RECORD_SIZE);

    memcpy(b + 0x000, s->flags,          256);
    memcpy(b + 0x100, s->flags2,         256);
    memcpy(b + 0x200, s->byte_variables, 256);

    for (unsigned i = 0; i < 256; i++)
        write_le16(b + 0x300 + i * 2, s->variables[i]);

    memcpy(b + 0x500, s->settings, 16);

    write_le16(b + 0x510, s->primary_checkpoint);
    encode_name(b + 0x514, s->primary_script);

    write_le16(b + 0x51c, s->script_context);
    write_le16(b + 0x51e, s->secondary_checkpoint);
    encode_name(b + 0x522, s->secondary_script);

    write_le16(b + 0x52a, s->continuation_pc);
}

int save_read(const char *path, unsigned slot, tl_save *s)
{
    uint8_t buffer[TL_SAVE_RECORD_SIZE];

    if (!path || !s || slot >= TL_SAVE_SLOT_COUNT) return -1;

    FILE *f = fopen(path, "rb");
    if (!f) return -1;

    int ok =
        fseek(f, (long)slot * TL_SAVE_RECORD_SIZE, SEEK_SET) == 0 &&
        fread(buffer, 1, sizeof(buffer), f) == sizeof(buffer);

    fclose(f);

    if (!ok) return -1;

    save_decode(s, buffer);
    return 0;
}

int save_write(const char *path, unsigned slot,
               const tl_save *s)
{
    uint8_t buffer[TL_SAVE_RECORD_SIZE];

    if (!path || !s || slot >= TL_SAVE_SLOT_COUNT) return -1;

    FILE *f = fopen(path, "r+b");
    if (!f) return -1;

    save_encode(buffer, s);

    int ok =
        fseek(f, (long)slot * TL_SAVE_RECORD_SIZE, SEEK_SET) == 0 &&
        fwrite(buffer, 1, sizeof(buffer), f) == sizeof(buffer);

    if (fclose(f) != 0) ok = 0;

    return ok ? 0 : -1;
}

void save_defaults(tl_save *s)
{
    static const uint8_t settings[16] = {
        0, 0, 0, 0, 1, 0, 1, 0,
        0, 0, 1, 0, 0, 0, 1, 10
    };

    memset(s, 0, sizeof(*s));

    memcpy(s->settings, settings, sizeof(settings));

    s->primary_checkpoint = 0x0798;
    memcpy(s->primary_script, "RO_01", 6);

    s->secondary_checkpoint = 0x0798;
    s->continuation_pc = 0x0798;
}

int save_init(const char *path)
{
    if (!path) return -1;

    FILE *f = fopen(path, "rb");

    if (f) {
        int ok =
            fseek(f, 0, SEEK_END) == 0 &&
            ftell(f) == TL_SAVE_FILE_SIZE;

        if (fclose(f) != 0)
            ok = 0;

        return ok ? 0 : -1;
    }

    if (errno != ENOENT) return -1;

    tl_save s;
    uint8_t buffer[TL_SAVE_RECORD_SIZE];

    save_defaults(&s);
    save_encode(buffer, &s);

    f = fopen(path, "wb");

    if (!f) return -1;

    int ok = 1;

    for (unsigned i = 0; i < TL_SAVE_SLOT_COUNT; i++) {
        if (fwrite(buffer, 1, sizeof(buffer), f)
                != sizeof(buffer)) {
            ok = 0;
            break;
        }
    }

    if (fclose(f) != 0) ok = 0;

    if (!ok) remove(path);

    return ok ? 0 : -1;
}