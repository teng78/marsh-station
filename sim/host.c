#include "render.h"
#include "sound.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned fires;
void sound_command(unsigned c){fires+=c==A_FIRE;}
static unsigned run(Game *g,Clock *c,unsigned t,InputFrame f){
    unsigned mode=g->mode,reload=g->reload,prev=g->shots;
    unsigned k=game_service(g,c,t,&f);
    sound_events(g,mode,reload,k);
    if(g->mode!=READY)assert(g->shots==prev+!!(k&SHOT_EVENT));
    return k;
}
static InputFrame button(unsigned key){return (InputFrame){.count=1,.edge={key}};}
static void check_view(Game *g){
    Scene v;game_scene(g,&v);
    unsigned n=0;
    for(int j=0;j<3;j++)n+=v.slot[j].live;
    assert(n==g->active);
    Painter p={.view=v,.pose=weapon_pose(g)};
    for(unsigned j=0;j<92;j++){
        Command a;
        int k=compose(&p,&p.page[0],&a);
        if(k<0)return;
        if(!k)continue;
        if(a.op==G_WORD)assert(!(a.wh&0x80808080));
        if(a.op==G_SPRITE)assert((a.ink>>8&255)<131);
        if(a.op==G_BIRD)assert((a.wh&65535)>=10 && (a.wh&65535)<=18);
    }
    assert(0);
}
static void cadence(void){
    Game g;Clock c={0};game_start(&g,SEED);fires=0;
    InputFrame hold={.count=1,.edge={FIRE},.held=1},none={0};
    g.camera.y=LIMIT;
    assert(!g.shots);
    for(int i=0;i<=3300;i++){
        run(&g,&c,i,hold);
        assert(fires==g.shots && g.shots==(i>=2900?30u:(unsigned)i/100+1));
        if(i%100==0)printf("t=%d shots=%u ammo=%u fires=%u score=%d\n",i,g.shots,g.ammo,fires,g.score);
        hold.count=i==9||i==40;
    }
    assert(g.score==-60 && !g.ammo);
    run(&g,&c,3301,button(RELOAD));
    for(int i=1;i<=700;i++){
        run(&g,&c,3301+i,hold);assert(g.reload==21u-i*30u/1000);
    }
    run(&g,&c,4100,hold);assert(g.shots==30 && g.ammo==30);
    run(&g,&c,4101,none);run(&g,&c,4102,hold);
    run(&g,&c,4150,none);run(&g,&c,4210,none);assert(g.shots==31);
    run(&g,&c,4211,button(PAUSE));run(&g,&c,5211,hold);run(&g,&c,5212,button(PAUSE));
    run(&g,&c,8812,hold);assert(g.shots==31);
    run(&g,&c,8813,none);run(&g,&c,9000,hold);assert(g.shots==32);
    run(&g,&c,9010,button(BACK));assert(g.mode==READY && !g.shots && !g.cool);
    run(&g,&c,9020,(InputFrame){.mouse=1,.held=1,.count=1,.edge={0}});
    for(int i=1;i<=200;i++)run(&g,&c,9020+i,(InputFrame){.mouse=1,.held=1});
    assert(!g.shots && g.mode==PLAYING);
    run(&g,&c,9230,(InputFrame){.mouse=1});
    run(&g,&c,9231,(InputFrame){.mouse=1,.held=1});assert(g.shots==1);
    run(&g,&c,9232,(InputFrame){.fault=INPUT_PROTOCOL});assert(g.mode==READY && !g.shots);
    puts("PASS edge held repeat release pause disconnect reload 21 ticks magazine/negative");
}
static void projection(void){
    Game g;Clock c={0};game_start(&g,SEED);
    for(int i=0;i<10240;i++)
        run(&g,&c,0,(InputFrame){.turn_x=2,.turn_y=2});
    assert(!g.camera.x && g.camera.y==LIMIT);
    for(int i=0;i<10240;i++)run(&g,&c,0,(InputFrame){.turn_x=-2,.turn_y=-2});
    assert(!g.camera.x && g.camera.y==-LIMIT);
    g.camera.y=0;
    double worst=0;
    int front=0,back=0,clip=0;
    for(int i=-1024;i<2048;i++){
        g.slot[0].pos.x=(i*256)&(TURN-1);
        Scene v;game_scene(&g,&v);Sprite s=v.slot[0];
        double a=i*2*acos(-1)/1024;
        double e=hypot(14+9*sin(a)-s.radar.x,14-9*cos(a)-s.radar.y);
        assert(e<.71);if(e>worst)worst=e;
        int x=delta_angle(g.slot[0].pos.x,0)/256;
        if(x==0){assert(s.visible && selected_target(&g)==0);front++;}
        if(abs(x)>=256){assert(!s.visible && selected_target(&g)==3);back++;}
        if(s.visible){
            assert(fabs(s.pos.x+8-80-136*tan(a))<.8);
            clip+=s.pos.x<0 || s.pos.x>144;
        }
        if(x==0 || abs(x)==256 || x==-512 || abs(x)==86)printf("az=%d radar=%d,%d visible=%u screen=%d\n",i,s.radar.x,s.radar.y,s.visible,s.pos.x);
    }
    assert(front==3 && back && clip);
    g.slot[0].pos.x=6*256;
    assert(selected_target(&g)==0);g.slot[0].size=10;assert(selected_target(&g)==3);
    g.slot[0].pos.x=0;g.slot[0].kind=GOLDEN;g.slot[0].depth=99;
    g.slot[1]=g.slot[0];g.slot[1].depth=12;g.slot[1].kind=TOUGH;g.slot[1].hp=3;g.slot[1].size=18;
    g.active=2;g.delay=300;
    Scene v;game_scene(&g,&v);assert(v.slot[0].depth==99 && v.slot[1].depth==12);
    for(unsigned i=0;i<4;i++){
        assert(selected_target(&g)==(i==3?0:1));
        run(&g,&c,100*i,button(FIRE));
        assert(g.target_hits==i+1 && g.kills==(i<2?0:i-1));
        assert(g.score==(i<2?0:i==2?30:80));
        if(i<2)assert(g.slot[1].flash && g.slot[1].hp==2-i);
        check_view(&g);
    }
    printf("PASS projection 10 turns each way clip=%d max radar error %.4f px, nearest/armor/Golden\n",clip,worst);
}
static void rounds(unsigned miss){
    Game g;Clock c={0};game_start(&g,SEED);fires=0;
    unsigned n[3][5]={0},t=0,last=0;
    unsigned want[3][5]={{5,2,1,1,1},{4,2,2,1,1},{3,2,2,2,1}};
    for(;t<240000 && g.mode!=WON && g.mode!=OVER;t+=5){
        InputFrame f={0};
        if(g.mode==PLAYING && g.active){
            Target *a=NULL;
            for(int i=0;i<3;i++)if(g.slot[i].live){a=g.slot+i;break;}
            assert(a);
            if(g.bird+10*(g.wave-1)>last){
                Target *young=a;
                for(int i=0;i<3;i++)if(g.slot[i].live && g.slot[i].age<young->age)young=g.slot+i;
                ++n[g.wave-1][young->kind];last++;
            }
            if(!g.cool && g.escapes>=miss){g.camera=a->pos;f=button(FIRE);}
        }
        run(&g,&c,t,f);
        if(t%50==0)check_view(&g);
    }
    if(miss<=2)assert(g.mode==WON && g.kills==30-miss && !memcmp(want,n,sizeof n));
    else assert(g.mode==OVER && g.escapes==3);
    if(!miss)assert(g.score==590 && g.shots==40 && g.target_hits==40 && g.best==30 && fires==40);
    for(int i=0;i<=90;i++){g.ending=i;check_view(&g);}
    printf("PASS round mode=%d kills=%d hits=%d shots=%d accuracy=%u/1000 score=%d best=%d lives=%d escapes=%d time=%u\n",g.mode,g.kills,g.target_hits,g.shots,accuracy10(g.target_hits,g.shots),g.score,g.best,g.lives,g.escapes,g.elapsed_ms);
}
int main(void){
    cadence();projection();rounds(0);rounds(2);rounds(3);return 0;
}
