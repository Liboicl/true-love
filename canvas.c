// SPDX-License-Identifier: GPL-2.0-or-later

#include "canvas.h"
#include <string.h>
void canvas_clear(tl_canvas *c, uint8_t index) { memset(c->pixels,index,sizeof c->pixels); }
void canvas_palette(tl_canvas *c, const mrs_image *im) { memcpy(c->palette,im->palette,sizeof c->palette); }
void canvas_blit(tl_canvas *c,const mrs_image *im,int sx,int sy,int w,int h,int dx,int dy,int key)
{
    int x,y;
    if (!c || !im || !im->pixels || w<=0 || h<=0) return;
    /* Iterate only over visible destination pixels; wide arithmetic avoids overflow. */
    for(y=0;y<TL_HEIGHT;y++) {
        int64_t j=(int64_t)y-dy, iy=(int64_t)sy+j;
        if(j<0 || j>=h || iy<0 || iy>=im->height) continue;
        for(x=0;x<TL_WIDTH;x++) {
            int64_t i=(int64_t)x-dx, ix=(int64_t)sx+i;
            uint8_t p;
            if(i<0 || i>=w || ix<0 || ix>=im->width) continue;
            p=im->pixels[(size_t)iy*im->width+(size_t)ix];
            if((int)p!=key) c->pixels[y*TL_WIDTH+x]=p;
        }
    }
}
void canvas_rgb(const tl_canvas *c,uint8_t *rgb) {
    size_t i; for(i=0;i<sizeof c->pixels;i++) memcpy(rgb+3*i,c->palette[c->pixels[i]],3);
}
