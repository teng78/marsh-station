/* Build with app/game/game.c, using app/game and app/input as include paths. */
#include "game.h"
#include <assert.h>
#include <stdio.h>

static unsigned service(Game *g,Clock *c,InputFrame f){
    return game_service(g,c,c->prev+34,&f);
}
static void press(Game *g,Clock *c,unsigned key){
    for(int j=0;j<9;j++)service(g,c,(InputFrame){.dirs=key});
    service(g,c,(InputFrame){0});
}
static void drag(Game *g,Clock *c,int x,int y){
    unsigned last=g->profile;
    for(int j=0;j<6;j++){
        service(g,c,(InputFrame){.mouse=1,.held=4,.turn_x=x,.turn_y=y});
        if(!j)assert(g->profile==last);
    }
    service(g,c,(InputFrame){.mouse=1,.turn_x=90,.turn_y=15});
}
static void ready(void){
    Game g;Clock c={0};game_ready(&g,0);
    assert(g.profile==0 && quota(&g)==10 && goal(&g)==28);
    press(&g,&c,DIR_LEFT);press(&g,&c,DIR_DOWN);assert(g.profile==5);
    press(&g,&c,DIR_LEFT);press(&g,&c,DIR_DOWN);assert(g.profile==5);
    press(&g,&c,DIR_RIGHT);press(&g,&c,DIR_UP);assert(g.profile==0);
    press(&g,&c,DIR_RIGHT);press(&g,&c,DIR_UP);assert(g.profile==10);
    press(&g,&c,DIR_RIGHT);press(&g,&c,DIR_UP);assert(g.profile==10);
    drag(&g,&c,-16,2);drag(&g,&c,3,-16);assert(g.profile==0);
    drag(&g,&c,-12,-1);drag(&g,&c,1,-12);assert(g.profile==5);
    drag(&g,&c,12,-1);drag(&g,&c,2,12);assert(g.profile==0);
    drag(&g,&c,12,0);drag(&g,&c,0,12);assert(g.profile==10);
    service(&g,&c,(InputFrame){.mouse=1,.count=1,.edge={FIRE},.held=1});
    assert(g.mode==PLAYING && g.profile==10 && !g.shots);
    service(&g,&c,(InputFrame){.fault=INPUT_RESYNC});
    assert(g.mode==READY && g.profile==10);
    assert(service(&g,&c,(InputFrame){.mouse=1,.count=1,.edge={RELOAD}})&EXIT_ROUND);
    assert(g.mode==READY && g.profile==10);
    puts("PASS READY direction edges, middle drag dead band, saturation, start and exit, input reset");
}
static void move(unsigned gain,InputFrame f,int dx,int dy){
    Game g;Clock c={0};game_start(&g,SEED);
    g.profile=gain<<2;
    service(&g,&c,f);
    int mult=gain==1?1:gain==2?3:2;
    assert(delta_angle(g.camera.x,0)==dx*mult/2 && g.camera.y==dy*mult/2);
    assert(g.profile==gain<<2);
}
static void play(unsigned difficulty,unsigned misses){
    Game g;Clock c={0};game_ready(&g,0);
    unsigned count=difficulty==1?6:difficulty==2?14:10;
    g.profile=difficulty;
    service(&g,&c,(InputFrame){.count=1,.edge={CONFIRM}});
    assert(quota(&g)==count && goal(&g)==count*3-2);
    unsigned total=0,max_active=0;
    for(unsigned t=0;t<15000 && g.mode!=WON && g.mode!=OVER;t++){
        InputFrame f={0};
        assert(g.wave>=1 && g.wave<=3 && g.active<=3 && g.bird<=count);
        if(g.active>max_active)max_active=g.active;
        if(g.active && g.escapes>=misses && !g.cool){
            unsigned i=0;
            while(i<SLOTS && !g.slot[i].live)i++;
            assert(i<SLOTS);
            g.camera=g.slot[i].pos;
            f.count=1;f.edge[0]=FIRE;
        }
        if(g.mode==WAVE_BREAK)assert(g.bird==count && !g.active);
        total=(g.wave-1)*count+g.bird;
        assert(total==g.kills+g.escapes+g.active);
        service(&g,&c,f);
    }
    if(misses){
        assert(max_active==3);
        assert(g.escapes==misses);
    }
    if(misses<3)assert(g.mode==WON && total==count*3 && g.kills==total-misses);
    else assert(g.mode==OVER && !g.lives);
    printf("wave=%u goal=%u kills=%u escapes=%u peak=%u %s\n",
           count,goal(&g),g.kills,g.escapes,max_active,g.mode==WON?"WON":"OVER");
    service(&g,&c,(InputFrame){.count=1,.edge={BACK}});
    assert(g.profile==difficulty && g.mode==READY && g.shots==0);
}
int main(void){
    ready();
    for(unsigned i=0;i<3;i++){
        move(i,(InputFrame){.dirs=DIR_RIGHT|DIR_DOWN},2560,-1792);
        move(i,(InputFrame){.mouse=1,.turn_x=-20,.turn_y=14},-2560,1456);
        move(i,(InputFrame){.board=512u|(100u<<10)|((1024u-160)<<20)},800,-800);
        for(unsigned missed=0;missed<=3;missed++)play(i,missed);
    }
    puts("PASS 3 gains x 3 controls, 12 rounds, 3 target slots, wave limits, goals and losses");
}
