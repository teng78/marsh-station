/* Deterministic auto-play check using the production game, effects and
 * sound event routing. Only the MMIO sinks and audio timer are modeled. */
#include <assert.h>
#include <stdio.h>
#include "scene.h"
#include "sound.h"
#include "../app/old/attract12.h"

static unsigned fires,loads,hits,current,peak;
void sound_command(unsigned cmd){
    if(cmd==A_FIRE)fires++;
    if(cmd==A_LOAD)loads++;
    if(cmd==9 || cmd==10)hits++;
}
void gpu(unsigned reg,unsigned value){
    if(reg==56)current++;
    if(reg==G_CMD && value==4){
        if(current>peak)peak=current;
        current=0;
    }
}
static void simulate(unsigned step,unsigned wrap){
    Game g;Clock c={.sync=1};Fx fx={0};Pilot12 p={0};InputFrame f;
    unsigned loading_at=0,reloaded=0,post=0,turn=0,remained=0;
    unsigned before_ticks=0;
    fires=loads=hits=0;game_ready(&g,0);
    for(unsigned ms=0;ms<TOUR_PLAY_MS;ms+=step){
        unsigned before=g.mode,was=g.reload;
        if(was){
            unsigned elapsed=ms-loading_at;
            c.remaining=elapsed>=700?0:21-elapsed*30/1000;
        }
        steer12(&p,&g,ms,&f);
        int prev=g.camera.x;
        unsigned events=game_service(&g,&c,ms+wrap,&f);
        if(ms<TOUR_READY_MS)assert(g.mode==READY);
        if(g.ticks!=before_ticks){advance_fx(&fx,&g);before_ticks=g.ticks;}
        if(events&SHOT_EVENT){shot(&fx,&g);post+=reloaded;}
        if(events&LOAD_EVENT){assert(g.kills>=2);loading_at=ms;}
        if(was && !g.reload){assert(g.ammo==MAGAZINE);reloaded++;}
        if(g.reload)remained|=1u<<g.reload;
        sound_events(&g,before,was,events);
        if(g.camera.x!=prev)turn++;
        scene(&g,&fx);
    }
    assert(g.mode==PLAYING && g.kills>=3 && p.reloading && !g.reload);
    assert(fires==g.shots && hits==g.target_hits && hits>=g.kills);
    assert(loads==1 && reloaded==1 && post && turn>50);
    assert((remained&0x3ffffe)==0x3ffffe && peak<=220);
    printf("step=%u shots=%u hits=%u kills=%u reloads=%u post=%u camera_changes=%u peak_ops=%u\n",
           step,fires,hits,g.kills,loads,post,turn,peak);
}
int main(void){
    const unsigned dt[]={1,3,7,11,16,17,21,25,30,33};
    for(unsigned i=0;i<sizeof dt/sizeof *dt;i++)simulate(dt[i],0xfffff000u);
    puts("PASS R12 tour gameplay, real hits and effects, 21 reload poses, resumed fire");
}
