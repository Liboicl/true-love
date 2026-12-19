// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_DAT_H
#define TL_DAT_H
#include <stddef.h>
#include <stdint.h>
/* Borrows input bytes; caller retains ownership. Offsets are file-relative. */
typedef struct { const uint8_t *data; size_t size, code, labels, pc; char version[9]; } tl_dat;
typedef struct { uint8_t opcode; const uint8_t *payload; size_t length, offset, next; } tl_instruction;
typedef enum { DAT_OK, DAT_END, DAT_INVALID, DAT_TRUNCATED } dat_result;
dat_result dat_open(tl_dat *d, const uint8_t *data, size_t size);
dat_result dat_label(const tl_dat *d, size_t index, size_t *offset);
dat_result dat_seek(tl_dat *d, size_t offset);
dat_result dat_next(tl_dat *d, tl_instruction *i);
dat_result dat_validate_offset(const tl_dat *d, size_t offset);
#endif
