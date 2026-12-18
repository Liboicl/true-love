// SPDX-License-Identifier: GPL-2.0-or-later

#include "graphics.h"
#include <assert.h>
#include <stdio.h>
static tl_graphics g;
int main(void){
 uint8_t p[]={1,2,3,4};mrs_image im={0},view;
 graphics_init(&g);im.width=2;im.height=2;im.pixels=p;im.palette[1][0]=200;
 assert(!graphics_load(&g,1,&im,0,0));assert(g.display[1][0]==0);
 assert(!graphics_blit(&g,1,0,0,0,2,2,0,0,-1));assert(g.surface[0].pixels[640]==3);
 assert(!graphics_copy_palette(&g,1,0));assert(g.display[1][0]==0);
 graphics_activate(&g);assert(g.display[1][0]==200);
 graphics_fade(&g,1,100,500);graphics_update(&g,350);assert(g.display[1][0]==100);
 graphics_update(&g,600);assert(g.display[1][0]==0&&!g.fading);
 graphics_fade(&g,0,600,500);graphics_update(&g,1100);assert(g.display[1][0]==200);
 graphics_blank(&g,1);graphics_view(&g,&view);assert(view.palette[1][0]==0&&view.pixels[0]==1);
 graphics_blank(&g,0);graphics_view(&g,&view);assert(view.palette[1][0]==200);
 assert(!graphics_blit(&g,0,0,0,0,2,1,1,0,-1));assert(g.surface[0].pixels[2]==2);
 puts("Graphics tests passed");return 0;
}
