#include "game.h"
#include <stdio.h>
#include <assert.h>
static unsigned rate(int x,int y){return 512u|((x&1023u)<<10)|((y&1023u)<<20);}
static FILE *logfptr;
static void trigger(unsigned source){
    Clock c={0};Game g;game_ready(&g,0);
    InputFrame f={.board=9};
    assert(game_service(&g,&c,1,&f)==CHANGED && g.mode==PLAYING && !g.shots);
    f.board=1;game_service(&g,&c,101,&f);assert(!g.shots);
    f.board=0;game_service(&g,&c,102,&f);
    unsigned last=0;
    for(unsigned t=0;t<=1300;t++){
        f.mouse=!!(source&2);f.held=(source&3u) && t<(source==7?1100:1000);
        f.board=((source&4) && t<1000)?(t?1:9):0;
        f.count=t==0 && f.held?1:0;f.edge[0]=FIRE;
        unsigned e=game_service(&g,&c,103+t,&f);
        if(e&SHOT_EVENT){assert(t==0 || t-last==100);last=t;}
        if(t%10==0)fprintf(logfptr,"%u,%u,%u,%u,%u,%u,%u,%u\n",t,source,f.held,f.board&1,!!(e&SHOT_EVENT),g.shots,g.ammo,g.cool);
    }
    assert(g.shots==(source==7?11:10));
}
int main(void){
    logfptr=fopen("outputs/shots.csv","w");assert(logfptr);
    fprintf(logfptr,"ms,source,held,up,shot,shots,ammo,cool\n");
    for(unsigned i=1;i<=7;i++)trigger(i);
    fclose(logfptr);
    puts("PASS 7 source masks, 100 ms spacing, release overlap, start interlock");
    Clock c={0};Game g;game_start(&g,SEED);
    InputFrame f={.board=rate(128,-180),.dirs=DIR_LEFT|DIR_UP,.turn_x=12,.turn_y=1};
    game_service(&g,&c,34,&f);assert(!g.camera.x && g.camera.y==996);
    f=(InputFrame){.board=rate(192,192),.mouse=1,.turn_x=1};
    game_service(&g,&c,68,&f);assert(g.camera.x==1664);
    f.turn_x=0;
    for(int t=1;t<=540;t++){
        for(int i=0;i<3;i++)if(g.slot[i].live)g.slot[i].age=0;
        game_service(&g,&c,68+34*t,&f);
        assert(g.camera.x==((1664+1536*t)&(TURN-1)));
    }
    assert(g.camera.y==LIMIT);
    printf("PASS 540 ticks > 3 turns, x=%d pitch=%d\n",g.camera.x,g.camera.y);
    int prev=g.camera.x;
    f.board=rate(-192,-192);
    game_service(&g,&c,c.prev+5000,&f);assert(delta_angle(g.camera.x,prev)==-1536);
    for(int i=0;i<100;i++)game_service(&g,&c,c.prev+34,&f);
    assert(g.camera.y==-LIMIT);
    for(unsigned i=0;i<4;i++)if(i!=2){
        prev=g.camera.x;f.board=(rate(192,-192)&~768u)|(i<<8);f.turn_x=1;
        game_service(&g,&c,c.prev+34,&f);assert(delta_angle(g.camera.x,prev)==128);
    }
    puts("PASS mouse + directions + ACC, cancel, reverse, clamp, dt cap, OFF/CAL/ERR");
    game_start(&g,SEED);f=(InputFrame){.board=9,.held=1,.count=1,.edge={FIRE}};
    assert(game_service(&g,&c,c.prev+1,&f)&SHOT_EVENT);
    f.board=32+1;f.edge[0]=PAUSE;
    game_service(&g,&c,c.prev+1,&f);assert(g.mode==PAUSED);
    f=(InputFrame){.mouse=1,.board=rate(190,120)|9,.held=1,.turn_x=42};
    game_service(&g,&c,c.prev+2000,&f);assert(!g.camera.x && g.shots==1);
    f.board=33;f.count=1;f.edge[0]=PAUSE;
    game_service(&g,&c,c.prev+1,&f);assert(g.mode==PLAYING);
    f.board=1;f.count=0;game_service(&g,&c,c.prev+200,&f);assert(g.shots==1);
    f=(InputFrame){.board=16,.count=1,.edge={RELOAD}};
    assert(game_service(&g,&c,c.prev+1,&f)&LOAD_EVENT);
    assert(!(game_service(&g,&c,c.prev+1,&f)&LOAD_EVENT));
    f=(InputFrame){.board=9};game_service(&g,&c,c.prev+750,&f);
    assert(!g.reload && g.ammo==30 && g.shots==1);
    f.board=1;game_service(&g,&c,c.prev+100,&f);assert(g.shots==1);
    f.board=0;game_service(&g,&c,c.prev+1,&f);
    f.board=9;assert(game_service(&g,&c,c.prev+1,&f)&SHOT_EVENT);
    f=(InputFrame){.count=1,.edge={BACK}};assert(game_service(&g,&c,c.prev+1,&f)&EXIT_ROUND);
    assert(g.mode==READY);
    for(int i=READY;i<=OVER;i++)if(i!=PLAYING){
        g.mode=i;g.camera=(Point){129,55};f=(InputFrame){.mouse=1,.board=rate(192,192)|16,.turn_x=10};
        game_service(&g,&c,c.prev+34,&f);assert(g.mode==(unsigned)i && g.camera.x==129 && g.camera.y==55);
    }
    puts("PASS single PAUSE/RESUME, held block, reload coalescing, exit, stationary non-play");
}
