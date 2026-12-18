// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_SAVE_H
#define TL_SAVE_H

#include <stdint.h>

#define TL_SAVE_RECORD_SIZE 1324
#define TL_SAVE_SLOT_COUNT 9
#define TL_SAVE_FILE_SIZE (TL_SAVE_RECORD_SIZE * TL_SAVE_SLOT_COUNT)

typedef struct {
    uint8_t flags[256];
    uint8_t flags2[256];
    uint8_t byte_variables[256];
    uint16_t variables[256];
    uint8_t settings[16];

    uint16_t primary_checkpoint;
    char primary_script[9];

    uint16_t script_context;
    uint16_t secondary_checkpoint;
    char secondary_script[9];

    uint16_t continuation_pc;
} tl_save;

int save_read(const char *path, unsigned slot, tl_save *save);
int save_write(const char *path, unsigned slot,
               const tl_save *save);
void save_defaults(tl_save *s);
int save_init(const char *path);

#endif