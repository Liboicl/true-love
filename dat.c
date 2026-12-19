// SPDX-License-Identifier: GPL-2.0-or-later

#include "dat.h"
#include <string.h>

static unsigned be16(const uint8_t *p) { return ((unsigned)p[0]<<8)|p[1]; }

dat_result dat_open(tl_dat *d,const uint8_t *data,size_t size) {
    size_t code;
    if (!d) return DAT_INVALID;
    memset(d,0,sizeof *d);
    if (!data || size<12) return DAT_TRUNCATED;
    code=be16(data);
    if(code<12 || (code&1)) return DAT_INVALID;
    if(code>size) return DAT_TRUNCATED;
    if(be16(data+code-10)!=10 || memcmp(data+code-8,"ver ",4)) return DAT_INVALID;
    d->data=data; d->size=size; d->code=d->pc=code; d->labels=(code-12)/2;
    memcpy(d->version,data+code-8,8);
    return DAT_OK;
}

dat_result dat_label(const tl_dat *d,size_t index,size_t *offset) {
    size_t rel;
    if(!d || !d->data || !offset || index>=d->labels) return DAT_INVALID;
    rel=be16(d->data+2+2*index);
    if(rel>d->size-d->code) return DAT_INVALID;
    *offset=d->code+rel; return DAT_OK;
}

dat_result dat_seek(tl_dat *d,size_t offset) {
    if(!d || !d->data || offset<d->code || offset>d->size) return DAT_INVALID;
    d->pc=offset; return DAT_OK;
}

dat_result dat_next(tl_dat *d,tl_instruction *i) {
    size_t p,n; uint8_t op;
    if(!d || !d->data || !i || d->pc<d->code || d->pc>d->size) return DAT_INVALID;
    p=d->pc;
    if(p==d->size) return DAT_END;
    if(d->size-p<2) return DAT_TRUNCATED;
    op=d->data[p++]; n=d->data[p++];
    if(n&128) { if(p==d->size) return DAT_TRUNCATED; n=((n&127)<<8)|d->data[p++]; }
    if(n>d->size-p) return DAT_TRUNCATED;
    i->opcode=op; i->payload=d->data+p; i->length=n; i->offset=d->pc; i->next=p+n;
    d->pc=i->next; return DAT_OK;
}

dat_result dat_validate_offset(const tl_dat *d, size_t offset)
{
    tl_dat scan;
    tl_instruction i;
    dat_result result;

    if (!d || !d->data || offset < d->code || offset >= d->size) return DAT_INVALID;

    scan = *d;
    scan.pc = scan.code;

    while (scan.pc <= offset) {
        result = dat_next(&scan, &i);

        if (result != DAT_OK) return result;

        if (i.offset == offset) return DAT_OK;

        if (i.next > offset) return DAT_INVALID;
    }

    return DAT_INVALID;
}
