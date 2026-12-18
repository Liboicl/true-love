// SPDX-License-Identifier: GPL-2.0-or-later

#include "dat.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    uint8_t b[]={0,14,0,2,0,10,'v','e','r',' ','1','.','1','7',0x31,0,0x33,0x80,3,1,2,3};
    tl_dat d; tl_instruction i; size_t off;
    assert(dat_open(&d,b,sizeof b)==DAT_OK && d.labels==1);
    assert(dat_label(&d,0,&off)==DAT_OK && off==16);
    assert(dat_label(&d,1,&off)==DAT_INVALID);
    assert(dat_next(&d,&i)==DAT_OK && i.opcode==0x31 && i.length==0);
    assert(dat_next(&d,&i)==DAT_OK && i.length==3 && i.payload[2]==3);
    assert(dat_next(&d,&i)==DAT_END);
    assert(dat_seek(&d,16)==DAT_OK);
    assert(dat_next(&d,&i)==DAT_OK && i.opcode==0x33);
    assert(dat_open(&d,b,sizeof b-1)==DAT_OK);
    assert(dat_seek(&d,16)==DAT_OK && dat_next(&d,&i)==DAT_TRUNCATED && d.pc==16);
    puts("DAT tests passed"); return 0;
}
