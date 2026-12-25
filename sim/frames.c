#include <string.h>
#include "scene.h"
#include "station.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
static FILE *out;
static void start(const char *name,int i){
    char file[128];if(out)fclose(out);
    sprintf(file,"out/reference/%s%03d.gpu",name,i);out=fopen(file,"wb");assert(out);
}
void gpu(unsigned a,unsigned d){fwrite(&a,4,1,out);fwrite(&d,4,1,out);}
static unsigned alive(const Fx *f){
    unsigned k=0;for(unsigned i=0;i<POOL;i++)k+=!!f->p[i].life;return k;
}
static void sequence(const char *name,int t,const Game *g,const Fx *f){
    start(name,t);scene(g,f);
    int count[5]={0},old=0,newest=999;
    for(int i=0;i<POOL;i++){
        const Mote *p=f->p+i;if(!p->life)continue;
        count[p->kind]++;
        if((int)p->age>old)old=p->age;
        if((int)p->age<newest)newest=p->age;
    }
    printf("%s,%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%d,%u,%u\n",
       name,t,g->mode,count[0],count[1],count[2],count[3],count[4],old,newest,g->camera.x,
       g->ammo,g->shots,g->kills,g->target_hits,g->ending,g->score,g->elapsed_ms,g->best);
}
static unsigned fire(Game *g,Clock *c,Fx *f,unsigned now){
    unsigned flags=game_service(g,c,now,&(InputFrame){.held=1});
    if(flags&SHOT_EVENT)shot(f,g);
    return flags&SHOT_EVENT;
}
static void target(Game *g,int kind){
    game_start(g,SEED);g->slot[0].kind=kind;g->slot[0].hp=kind==TOUGH?3:1;
    g->slot[0].dx=0;g->slot[0].dy=0;
}
int main(){
    Game g;Fx f={0};Clock clk={0};
    puts("set,tick,mode,flame,feather,smoke,case,confetti,max_age,min_age,yaw,ammo,shots,kills,hits,ending,score,ms,best");
    for(int i=0;i<5;i++){start("intro",i);desk_paint(0,i,4,0,0,8*i,0);}
    for(int i=0;i<4;i++){
       start("desk",i);desk_paint(i,4,4,0,0,13+40*i,0);
       start("mouse",i);desk_paint(i,4,5,198+370*(i&1),174+215*(i>>1),i*43,0);
       start("open",i);desk_paint(i,4,5,198+370*(i&1),174+215*(i>>1),i*43+2,1);
    }
    for(int i=0;i<24;i++){start("wall",i);desk_paint(1,4,1,0,0,i*11,0);}
    start("return",0);desk_paint(2,4,4,0,0,331,0);
    start("test",0);view(0,1152,0x80000000u);text(204,15,2,0xf54,"NATIVE 01");swap();
    start("test",1);view(0,1152,0x80000000u);
    image(-19,-43,0,86,64,0,0);image(775,563,0,86,64,1,0);
    image(231,202,0,128,64,0,0);image(441,202,0,128,64,1,0);swap();
    for(int i=0;i<47;i++){
        start("art",i);view(0,1152,0);image(272,102,i,256,i<10?64:i<33?40:i<41?96:i<45?64:32,0,0);swap();
    }
    game_ready(&g,0);sequence("ready",0,&g,&f);
    game_start(&g,SEED);sequence("play",0,&g,&f);
    for(int a=0;a<=360;a++)if(a%90==0 || a==359 || a==1){
       g.camera.x=a*TURN/360;
       sequence("yaw",a,&g,&f);
    }
    g.camera.x=0;
    for(int i=0;i<3;i++){g.camera.y=(i-1)*LIMIT;sequence("pitch",i,&g,&f);}g.camera.y=0;
    for(int i=0;i<4;i++){start("layer",i);view(0,1152,1u<<(24+i));swap();}
    for(int i=0;i<5;i++){
        target(&g,i);g.slot[0].pos.x=-40*256;g.slot[0].pos.y=25*256;
        g.slot[0].size=i==1?10:i==2?18:16;f.t=i*3;
        sequence("type",i,&g,&f);
    }
    target(&g,0);
    int a[]={-100,-89,-86,-84,0,84,86,89,100,512,1023};
    for(int i=0;i<11;i++){g.slot[0].pos.x=a[i]*256;sequence("edge",i,&g,&f);}
    for(int i=0;i<3;i++){
        f=(Fx){0};clk=(Clock){0};
        target(&g,i==0?TOUGH:i==1?GOLDEN:COMMON);
        if(i==2){
            g.active=g.bird=3;
            for(int j=0;j<3;++j){g.slot[j]=g.slot[0];g.slot[j].kind=j;g.slot[j].depth=300-j;}
            assert(selected_target(&g)==2);
        }
        for(int j=0;j<40;j++){
            if(j)advance_fx(&f,&g);
            if(!j || (!i && (j==3 || j==6)))assert(fire(&g,&clk,&f,j*1000/30));
            if(!i && j<6)assert(g.slot[0].live && !g.kills);
            if(i==2)assert(!g.slot[2].live && g.slot[1].live && g.slot[0].live);
            sequence(i==0?"armor":i==1?"gold":"overlap",j,&g,&f);
        }
        assert(!alive(&f));
    }
    game_start(&g,SEED);f=(Fx){0};clk=(Clock){0};
    for(unsigned j=0;j<121;j++){
        if(j)advance_fx(&f,&g);
        unsigned now=(j*1000)/30;
        unsigned actual=fire(&g,&clk,&f,now);
        assert(!!actual==(j%3==0 && j<90));
        sequence("auto",j,&g,&f);
        if(!j){start("shot",0);scene(&g,&f);}
        if(j==7){
           Fx frozen=f; Game live=g; Clock c0=clk;
           game_service(&g,&clk,now,&(InputFrame){.count=1,.edge={PAUSE}});
           for(int n=0;n<=10;n++){
              game_service(&g,&clk,now+n,&(InputFrame){0});
              assert(g.mode==PAUSED && !memcmp(&frozen,&f,sizeof f));
              if(n%10==0)sequence("freeze",n,&g,&f);
           }
           game_service(&g,&clk,now+10,&(InputFrame){.count=1,.edge={PAUSE}});
           assert(g.blocked);g=live;clk=c0;
        }
    }
    assert(!g.ammo && g.shots==30 && !alive(&f));
    for(int j=0;j<21;j++){g.reload=21-j;sequence("reload",j,&g,&f);}
    target(&g,GOLDEN);g.active=g.bird=3;
    for(int j=0;j<3;++j){g.slot[j]=g.slot[0];g.slot[j].pos.x=(j-1)*32*256;}
    for(int j=0;j<120;++j)mote(&f,BRASS,32+(j*53)%720,210+(j*13)%260,0,0,27,HONEY);
    assert(alive(&f)==POOL);sequence("stress",0,&g,&f);
    for(int i=0;i<2;i++){
       f=(Fx){0};clk=(Clock){0};target(&g,GOLDEN);
       if(!i){
          g.wave=3;g.bird=10;g.shots=g.target_hits=39;g.best=g.streak=g.kills=29;g.score=540;
          g.elapsed_ms=42683;g.ammo=16;
          sequence("last",0,&g,&f);assert(fire(&g,&clk,&f,0));assert(g.mode==WON && g.score==590);
       }else{
          g.lives=1;g.escapes=2;g.slot[0].age=g.slot[0].limit-1;g.elapsed_ms=20166;
          game_service(&g,&clk,34,&(InputFrame){0});assert(g.mode==OVER);
       }
       Game frozen=g;
       for(int j=0;j<=204;j++){
          if(j){
              game_service(&g,&clk,(i?34:0)+(j*1000+29)/30,&(InputFrame){0});
              advance_fx(&f,&g);
          }
          assert(g.ending==(unsigned)j && g.shots==frozen.shots && g.target_hits==frozen.target_hits &&
             g.score==frozen.score && g.elapsed_ms==frozen.elapsed_ms && g.best==frozen.best);
          sequence(i?"loss":"win",j,&g,&f);
       }
       unsigned r=game_service(&g,&clk,8000,&(InputFrame){.count=1,.edge={BACK}});
       f=(Fx){0};assert((r&EXIT_ROUND)&&g.mode==READY && !g.ending && !alive(&f));
       sequence("clear",i,&g,&f);
    }
    fclose(out);return 0;
}
