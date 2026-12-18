// SPDX-License-Identifier: GPL-2.0-or-later

#include "dat.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv) {
    FILE *f; long len; uint8_t *buf; tl_dat d; tl_instruction i; dat_result r; size_t count=0,bad=0,off;
    if(argc!=2) { fprintf(stderr,"usage: %s file.DAT\n",argv[0]); return 1; }
    f=fopen(argv[1],"rb"); if(!f) { perror(argv[1]); return 1; }
    if(fseek(f,0,SEEK_END) || (len=ftell(f))<0 || fseek(f,0,SEEK_SET)) { fclose(f); return 1; }
    buf=malloc(len?(size_t)len:1); if(!buf) { fclose(f); return 1; }
    if(fread(buf,1,(size_t)len,f)!=(size_t)len) { fclose(f); free(buf); return 1; } fclose(f);
    r=dat_open(&d,buf,(size_t)len); if(r!=DAT_OK) { fprintf(stderr,"header error %d\n",r); free(buf); return 1; }
    printf("%s: %s, code=0x%zx, labels=%zu\n",argv[1],d.version,d.code,d.labels);
    for(size_t j=0;j<d.labels;j++) if(dat_label(&d,j,&off)!=DAT_OK) bad++;
    while((r=dat_next(&d,&i))==DAT_OK) {
        printf("%06zx +%06zx  %02X %4zu  ",i.offset,i.offset-d.code,i.opcode,i.length);
        for(size_t j=0;j<i.length && j<32;j++) printf("%02x ",i.payload[j]);
        if(i.length>32) printf("...");
        putchar('\n'); count++;
    }
    printf("%zu instructions; %zu out-of-range labels; stop=0x%zx; status=%d\n",count,bad,d.pc,r);
    free(buf); return r!=DAT_END || bad!=0;
}
