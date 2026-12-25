#include "render.h"

#ifndef GFX_HOST
unsigned gfx_read(void) {return *(volatile unsigned *)(G_BASE+G_STATUS);}
void gfx_write(unsigned offset,unsigned value) {
    *(volatile unsigned *)(G_BASE+offset)=value;
}
#endif

/* Invalidate both page descriptions even if a flip won the boundary race. */
static void discard(Painter *p,unsigned reason) {
    // A DDR publication already in flight has to retire at vblank.
    // Bound the wait even if scanout stops.
    #ifndef GFX_HOST
    unsigned start=*(volatile unsigned*)0x400000;
    while((gfx_read()&G_BUSY) && *(volatile unsigned*)0x400000-start<40){}
    #endif
    gfx_write(G_ABORT,G_CANCEL);
    p->page[0].valid=p->page[1].valid=0;
    p->waiting=p->building=p->next=0;
    p->dirty=1;
    if(reason) {
        p->last_error=reason;
        p->fault=1;
    }
}
static void issue(Painter *p,const Command *c,unsigned now) {
    if(c->op!=G_FLIP) {
        gfx_write(G_XY,c->xy);
        gfx_write(G_WH,c->wh);
        gfx_write(G_INK,c->ink);
    }
    if(c->op==G_FLIP){
        unsigned dim=16;
        if(p->view.mode==WON && p->view.ending<ENTRANCE){
            unsigned t=p->view.ending;
            dim=t>=FADE_TICKS?0:16-((t*171u)>>8);
        }
        gfx_write(G_DIM,dim);
    }
    gfx_write(G_CMD,c->op);
    p->issued=now;
    p->waiting=c->op;
}
/* At most one transaction per input poll. Keep a single immutable snapshot
 * and a dirty bit. Game remains the authoritative latest state. */
void service_paint(Painter *p,const Game *g,unsigned changed,unsigned cancel,unsigned now) {
    if(cancel) {discard(p,0);p->fault=0;return;}
    if(changed) {
        if(p->dirty) ++p->coalesced;
        p->dirty=1;
    }
    unsigned s=gfx_read();
    if(s&G_ERROR) {discard(p,0x100|((s>>8)&15));return;}
    if(s&G_BUSY) {
        if(!p->waiting || now-p->issued>(p->waiting==G_FLIP?32u:8u)) discard(p,2);
        return;
    }
    if(p->waiting) {
        if(!(s&G_DONE)) {discard(p,3);return;}
        if(p->waiting==G_FLIP) {
            if(!!(s&G_FRONT)!=p->back || !(s&G_GRAPHICS)) {discard(p,4);return;}
            p->building=p->waiting=0;
            ++p->complete;
        }
        p->waiting=0;
    }
    if(!p->building) {
        if(!p->dirty) return;
        p->back=!!(s&G_BACK);
        p->building=1;p->dirty=p->next=0;
        p->start=now;p->pose=weapon_pose(g);
        if(p->fault) {
            p->view=(Scene){.mode=READY,.fault=0x100,.selected=NO_TARGET};
        } else game_scene(g,&p->view);
        return;
    }
    if(p->back!=!!(s&G_BACK) || (s&G_PENDING)) {discard(p,5);return;}
    Command c;
    Page *dest=&p->page[p->back];
    int r=compose(p,dest,&c);
    if(r<0) {
        dest->valid=1;
        c.op=G_FLIP;
    } else if(!r) {++p->skipped;return;}
    issue(p,&c,now);
}
