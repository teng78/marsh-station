#pragma once
#include "game.h"

/* The tour acts as an input source. Every target, hit and reload still
 * belongs to game_service(), including the real audio-driven reload clock. */
enum { TOUR_READY_MS=3000, TOUR_PLAY_MS=16000 };
typedef struct {
    unsigned last_move,last_outside,reloading;
} Pilot12;

static int limit12(int n,int max){return n < -max ? -max : n > max ? max : n;}

static void steer12(Pilot12 *p,const Game *g,unsigned ms,InputFrame *f){
    *f=(InputFrame){0};
    if(g->mode==READY){
        if(ms>=TOUR_READY_MS){f->edge[0]=CONFIRM;f->count=1;}
        return;
    }
    if(g->mode!=PLAYING)return;
    if(g->reload)p->reloading=1;
    if(!p->reloading && g->kills>=2 && g->feedback==0){
        f->edge[0]=RELOAD;f->count=1;return;
    }
    /* Track the oldest live bird, taking the short path across the seam.
     * Limit angular speed even on a fast processor. */
    const Target *oldest=0;
    for(unsigned i=0;i<SLOTS;i++){
        const Target *d=g->slot+i;
        if(d->live && (!oldest || d->age>oldest->age))oldest=d;
    }
    if(!oldest){p->last_outside=ms;return;}
    if(ms-p->last_move>=16){
        p->last_move=ms;
        f->turn_x=limit12(delta_angle(oldest->pos.x,g->camera.x)/128,14);
        f->turn_y=limit12((oldest->pos.y-g->camera.y)/104,6);
    }
    if(selected_target(g)==NO_TARGET)p->last_outside=ms;
    else if(!g->reload && oldest->age>=23 && ms-p->last_outside>=220){
        f->edge[0]=FIRE;f->count=1;
    }
}
