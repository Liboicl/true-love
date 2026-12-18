// SPDX-License-Identifier: GPL-2.0-or-later

#include "canvas.h"
#include "archive.h"
#include "renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static tl_canvas canvas;
static int load(archive *a,const char *name,mrs_image *im) {
    uint8_t *data=NULL; size_t size=0; archive_result ar=archive_read(a,name,&data,&size); mrs_result mr;
    if(ar!=ARCHIVE_OK) { fprintf(stderr,"%s: %s\n",name,archive_error(ar)); return -1; }
    mr=mrs_decode(data,size,im); free(data);
    if(mr!=MRS_OK) { fprintf(stderr,"%s: %s\n",name,mrs_error(mr)); return -1; } return 0;
}
static int redraw(tl_renderer *r,mrs_image *bg,mrs_image *fg,int x,int y,int key,int pal,int visible) {
    mrs_image view={0}; char title[160];
    canvas_clear(&canvas,0); canvas_palette(&canvas,pal?fg:bg);
    canvas_blit(&canvas,bg,0,0,bg->width,bg->height,0,0,-1);
    if(visible) canvas_blit(&canvas,fg,0,0,fg->width,fg->height,x,y,key);
    view.width=TL_WIDTH; view.height=TL_HEIGHT; view.pixels=canvas.pixels;
    memcpy(view.palette,canvas.palette,sizeof view.palette);
    snprintf(title,sizeof title,"Compositor | x=%d y=%d key=%d palette=%s overlay=%s",x,y,key,pal?"overlay":"background",visible?"on":"off");
    SDL_SetWindowTitle(r->window,title);
    if(renderer_image(r,&view)<0) return -1;
    return renderer_draw(r);
}
int main(int argc,char **argv) {
    archive a={0}; mrs_image bg={0},fg={0}; tl_renderer r={0}; SDL_Event e;
    int x=0,y=0,key=0,pal=0,visible=1,rc=1,done=0,initialized=0;
    if(argc!=4) { fprintf(stderr,"Usage: %s ARCHIVE BACKGROUND OVERLAY\n",argv[0]); return 2; }
    if(archive_open(&a,argv[1])!=ARCHIVE_OK) { fprintf(stderr,"Cannot open archive\n"); goto end; }
    if(load(&a,argv[2],&bg)||load(&a,argv[3],&fg)) goto end;
    if(SDL_Init(SDL_INIT_VIDEO)<0) goto sdlerr;
    initialized=1;
    if(renderer_open(&r)<0 || redraw(&r,&bg,&fg,x,y,key,pal,visible)<0) goto sdlerr;
    while(!done) {
        int update=0,step;
        if(!SDL_WaitEvent(&e)) goto sdlerr;
        if(e.type==SDL_QUIT) break;
        if(e.type==SDL_WINDOWEVENT) { if(renderer_draw(&r)<0) goto sdlerr; }
        if(e.type!=SDL_KEYDOWN) continue;
        step=(e.key.keysym.mod & KMOD_SHIFT)?16:1;
        switch(e.key.keysym.sym) {
        case SDLK_ESCAPE: done=1; break;
        case SDLK_LEFT: if(x>-65536) x-=step; update=1; break;
        case SDLK_RIGHT: if(x<65536) x+=step; update=1; break;
        case SDLK_UP: if(y>-65536) y-=step; update=1; break;
        case SDLK_DOWN: if(y<65536) y+=step; update=1; break;
        case SDLK_HOME: x=y=0; update=1; break;
        case SDLK_t: key=key==0?-1:0; update=1; break;
        case SDLK_LEFTBRACKET: key=key<=-1?255:key-1; update=1; break;
        case SDLK_RIGHTBRACKET: key=key>=255?-1:key+1; update=1; break;
        case SDLK_p: pal=!pal; update=1; break;
        case SDLK_SPACE: visible=!visible; update=1; break;
        case SDLK_F11: if(renderer_fullscreen(&r)<0) goto sdlerr; break;
        default: break;
        }
        if(update && redraw(&r,&bg,&fg,x,y,key,pal,visible)<0) goto sdlerr;
    }
    rc=0; goto end;
sdlerr: fprintf(stderr,"SDL: %s\n",SDL_GetError());
end: renderer_close(&r); if(initialized) SDL_Quit(); mrs_free(&bg); mrs_free(&fg); archive_close(&a); return rc;
}
