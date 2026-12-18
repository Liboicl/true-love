// SPDX-License-Identifier: GPL-2.0-or-later

#include "canvas.h"
#include <assert.h>
#include <stdio.h>
static tl_canvas c;
static uint8_t rgb[TL_WIDTH*TL_HEIGHT*3];
int main(void) {
    uint8_t p[]={0,2,3,4}; mrs_image im={0};
    im.width=2; im.height=2; im.pixels=p; im.palette[2][0]=123;
    canvas_clear(&c,9); canvas_palette(&c,&im);
    canvas_blit(&c,&im,0,0,2,2,0,0,0);
    assert(c.pixels[0]==9 && c.pixels[1]==2 && c.pixels[640]==3 && c.pixels[641]==4);
    canvas_blit(&c,&im,0,0,2,2,-1,-1,-1); assert(c.pixels[0]==4);
    canvas_blit(&c,&im,1,0,1,1,639,399,-1); assert(c.pixels[255999]==2);
    canvas_blit(&c,&im,0,0,2,2,639,399,-1); assert(c.pixels[255999]==0);
    canvas_rgb(&c,rgb); assert(rgb[3]==123);
    im.palette[2][0]=77; canvas_palette(&c,&im); canvas_rgb(&c,rgb); assert(rgb[3]==77);
    puts("Canvas tests passed"); return 0;
}
