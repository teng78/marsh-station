#pragma once
#include "field.h"
#include "game.h"
enum {FLAME,FEATHER,SMOKE,BRASS,CONFETTI,POOL=80};
typedef struct {
    int x,y,dx,dy;
    unsigned age,life,kind,ink,spin;
} Mote;
typedef struct {
    Mote p[POOL];
    unsigned head,t,seed,clock,falls,kind,fire,age,high;
} Fx;
static unsigned roll(Fx *f){
    unsigned r=f->seed+0x1395u;r^=r<<13;r^=r>>17;r^=r<<5;return f->seed=r;
}
static void mote(Fx *f,unsigned kind,int x,int y,int dx,int dy,int life,unsigned c){
    // Ring, skip free entries first. At saturation retire the oldest emission.
    unsigned j=f->head;
    for(unsigned k=0;k<POOL;k++){
        if(!f->p[j].life)break;
        if(++j==POOL)j=0;
    }
    f->head=j+1==POOL?0:j+1;
    f->p[j]=(Mote){x*16,y*16,dx,dy,0,life,kind,c,roll(f)&3};
}
static void burst(Fx *f,int x,int y,int n,unsigned c,int ending){
    for(int j=0;j<n;j++){
        unsigned r=roll(f);
        mote(f,ending?CONFETTI:FEATHER,x,y,(int)(r&255)-128,-56-(int)((r>>8)&191),
            ending?42+(r>>26):16+(r>>28),(j&1)?c:PEARL);
    }
}
static void shot(Fx *f,const Game *g){
    f->fire=3;f->age=0;
    mote(f,FLAME,531,373,-130,-104,3,0xff7);
    for(int j=0;j<4;j++){
        unsigned r=roll(f);
        mote(f,FLAME,531,373,-180-(int)(r&255),30-(int)((r>>9)&255),2+(j&1),j&1?CORAL:HONEY);
        mote(f,SMOKE,531,373, -37+(int)(r&63),-37-(int)((r>>6)&31),13+j*2,0xdee);
    }
    mote(f,BRASS,636,448,132+(roll(f)&31),-182,27,0xfc4);
    if(g->notice==HIT || g->notice==ARMOR){
       unsigned k=g->hit_kind;
       burst(f,400,300,g->notice==ARMOR?5:k==GOLDEN?19:11,k==GOLDEN?0xfd2:k==TOUGH?0x79a:JADE,0);
       if(g->notice==HIT){f->falls=12;f->kind=k;}
    }
}
static void advance_fx(Fx *f,const Game *g){
    f->t++;
    if(f->falls)f->falls--;
    if(f->fire)f->fire--;
    unsigned active=0;
    for(int i=0;i<POOL;i++){
        Mote *p=f->p+i;
        if(!p->life)continue;
        if(++p->age>=p->life){p->life=0;continue;}
        active++;
        p->x+=p->dx;p->y+=p->dy;
        if(p->kind==BRASS){
            p->dy+=19;if(p->y>=8870 && p->dy>0)p->dy=-(p->dy>>1);
        }else if(p->kind==SMOKE){p->dx+=p->spin<2?2:-2;p->dy+=1;}
        else if(p->kind!=FLAME){
            p->dx-=p->dx>>4;
            p->x+=((p->age+3*p->spin)&8)?18:-18;
            if(p->dy<94)p->dy+=p->kind==CONFETTI?8:17;
        }
    }
    if(active>f->high)f->high=active;
    if(g->mode==WON && (g->ending==79 || g->ending==97 || g->ending==115)){
        burst(f,233,250,11,0xfd5,1);burst(f,561,252,11,0xf86,1);
    }
}
static void particles(const Fx *f){
    for(unsigned i=0;i<POOL;i++){
        const Mote *p=f->p+i;if(!p->life)continue;
        unsigned age=p->age,alpha=p->life-age;
        int x=p->x>>4,y=p->y>>4;
        if(p->kind==FLAME)spark(x,y,i%3?2:4,p->ink,0,8);
        else if(p->kind==SMOKE)spark(x,y,2+(age>>2),p->ink,1,alpha>8?3:alpha>4?2:1);
        else {
            unsigned rot=(age/2+p->spin)&3;
            spark(x,y,p->kind==BRASS?2:1,p->ink,2+rot,alpha>7?8:alpha);
            if(p->kind==BRASS)box(x,y,3,3,0xffb);
        }
    }
}
static void digits(char *s,unsigned x,int n){
    s[n]=0;while(n){s[--n]=(char)('0'+x%10);x/=10;}
}
static void number(int x,int y,unsigned z,unsigned color,int val,int n){
    char a[10];digits(a+1,val<0?-val:val,n);
    *a='-';text(x,y,z,color,a+(val>=0));
}
static void gun(const Game *g,const Fx *f){
    int t=f->t&31;if(t>15)t=31-t;
    int kick=f->fire;
    unsigned id=g->reload?12+21-g->reload:kick==3 || !g->ammo?11:10;
    int x=454+kick*4,y=364-kick*2+(kick?0:t/3)+(g->ammo?0:9);
    image(x,y,id,320,40,0,0);
    if(kick){
        spark(x+65,y+15,3+kick,0xf82,0,8);
        spark(x+62,y+13,2+kick,PEARL,0,8);
    }
}
static unsigned auto_play(void){
#ifdef TOUR_RUNTIME
    return tour_active();
#else
    return 0;
#endif
}
static void hud(const Game *g,const Scene *s){
    box(18,15,114,114,DEEP);edge(18,15,114,114,JADE);
    edge(30,27,90,90,SLATE);box(70,19,9,7,PEARL);
    box(65,70,21,3,JADE);box(74,61,3,21,JADE);
    for(unsigned i=0;i<3;++i)if(s->slot[i].live)
       box(20+4*s->slot[i].radar.x-5,16+4*s->slot[i].radar.y-5,10,10,0xf44);
    box(146,15,635,76,NAVY);box(146,15,635,3,JADE);
    text(164,29,3,PEARL,"W");number(183,29,3,PEARL,s->wave,1);
    text(228,29,3,JADE,"K");number(252,29,3,JADE,s->kills,2);
    char needed[4]={'/'};digits(needed+1,goal(g),2);text(290,29,3,JADE,needed);
    text(363,29,3,CORAL,"HP");number(404,29,3,CORAL,s->lives,1);
    text(454,29,3,HONEY,"PTS");number(516,29,3,HONEY,g->score,4);
    text(642,29,3,PEARL,"X");number(670,29,3,PEARL,g->streak,2);
    text(164,64,2,HONEY,g->reload?"RELOADING":!g->ammo?"EMPTY":s->notice==ARMOR?"ARMOR HIT":s->notice==MISS?"MISS -2":s->notice==HIT?"DOWN":s->notice==ESCAPED?"ESCAPED":"LIVE");
    text(338,64,2,FOAM,"HIT");number(384,64,2,FOAM,s->target_hits,3);
    text(452,64,2,FOAM,"ESC");number(503,64,2,FOAM,s->escapes,1);
    if(s->active){number(562,64,2,PEARL,s->next_escape,2);text(590,64,2,PEARL,"S");}
    number(657,60,3,HONEY,s->ammo,2);text(699,60,3,PEARL,"/30");
    if(!auto_play()){
        box(0,558,800,42,DEEP);
        center_text(400,572,2,FOAM,s->mouse?(g->mode==PAUSED?"MIDDLE RESUME     RIGHT READY":"LEFT FIRE     RIGHT LOAD     MIDDLE PAUSE"):
            "ARROWS AIM    SPACE FIRE    R LOAD    P PAUSE    ESC BACK");
    }
    if(g->mode==PAUSED || g->mode==WAVE_BREAK){
        box(278,169,244,48,DEEP);
        center_text(400,181,3,HONEY,g->mode==PAUSED?"PAUSED":"NEXT WAVE");
    }
    unsigned c=s->selected<3?0xf53:PEARL;
    for(int j=-1;j<2;j+=2){
       box(393+j*18,297,15,7,DEEP);box(397,293+j*18,7,15,DEEP);
       box(395+j*18,299,11,3,c);box(399,295+j*18,3,11,c);
    }
    box(397,297,6,6,c);
}
static void podium(const Game *g,const Scene *s){
    int win=g->mode==WON;
    int t=g->ending;
    int tone=win?HONEY:CORAL;
    if(t>=20){
       box(173,43,454,81,DEEP);edge(173,43,454,81,tone);
       center_text(400,63,6,tone,win?"VICTORY!":"GAME OVER");
    }
    for(int i=0;i<4;i++){
       int k=t-(win?32:21)-7*i;if(k<0)continue;
       int a=k<37?37-k:0;
       int x=i<2?55+125*i-a*a/4:614-125*(3-i)+a*a/4;
       int y=294+((i&1)?35:0)-a*a/9;
       if(!win)y+=((t+i*4)&8)?12:0;
       if(win)image(x,y,45+(((t>>3)+i)&1),160,32,i>=2,0);
       else image(x,y,((t>>1)+i)&7,102,64,i>=2,3);
    }
    if(t>=33){
       int d=t>=73?0:73-t;
       int anim=win?(t<51?0:t<62?1:t<80?2:t<133?4+((t>>2)&1):t<168?3:6):
            (t<63?2:t<93?3:7);
       image(321,134+d*d/5,33+anim,208,96,0,0);
    }
    box(0,432,800,168,DEEP);box(0,432,800,3,tone);
    const char *const names[]={"SHOTS","ACCURACY","SCORE","TIME","BEST"};
    for(int i=0;i<5;i++){
       int k=t-(win?120:82)-i*10;
       if(k<0)continue;
       int x=14+156*i,y=455+(k<12?(12-k)*3:0);
       box(x,y-6,145,71,NAVY);box(x,y-6,145,3,k<12?PEARL:tone);
       center_text(x+72,y+4,2,FOAM,names[i]);
       char a[10];
       if(i==1){
           digits(a,s->accuracy/10,3);a[3]='.';a[4]='0'+s->accuracy%10;a[5]='%';a[6]=0;
           center_text(x+72,y+31,3,tone,s->shots?a:"--");
       }else if(i==3){
           digits(a,s->elapsed_ms/60000,2);a[2]=':';digits(a+3,s->elapsed_ms/1000%60,2);
           center_text(x+72,y+31,3,tone,a);
       }else number(x+(i==4?54:32),y+31,3,tone,i==0?(int)s->shots:i==2?s->score:(int)s->best,i==4?2:4);
    }
    center_text(400,555,3,PEARL,s->mouse?"LEFT READY   /   RIGHT DESK":"ENTER OR ESC   /   READY");
}
static void scene(const Game *g,const Fx *f){
    Scene s;game_scene(g,&s);
    unsigned end=g->mode==WON || g->mode==OVER,t=g->ending;
    unsigned env=f->t&65535;
    if(end)env|=SUNSET|((t>=48?8:t/6)<<20);
    view(g->camera.x>>6,1152-(g->camera.y>>6),env);
    if(g->mode==READY){
        box(125,156,550,259,DEEP);edge(125,156,550,259,JADE);
        image(138,182,(f->t>>1)&7,87,64,0,0);image(574,182,(f->t>>1)&7,87,64,1,4);
        center_text(400,200,7,HONEY,"REED RUN");
        unsigned d=g->profile&3,a=(g->profile>>2)&3;
        box(152,275,242,40,NAVY);box(406,275,242,40,NAVY);
        center_text(273,285,3,JADE,d==1?"EASY":d==2?"HARD":"NORMAL");
        center_text(527,285,3,HONEY,a==1?"AIM 50%":a==2?"AIM 150%":"AIM 100%");
        center_text(400,330,2,PEARL,g->fault?"INPUT RESET   /   RETRY":
            d==1?"3 WAVES X 6     GOAL 16     3 HP":
            d==2?"3 WAVES X 14    GOAL 40     3 HP":"3 WAVES X 10    GOAL 28     3 HP");
        box(152,359,496,40,JADE);
        center_text(400,369,3,DEEP,auto_play()?"AUTO PLAY":g->mouse?"LEFT START    RIGHT DESK":"ENTER START    ESC DESK");
    }else{
        if(!end || t<19){
           for(unsigned i=0;i<3;i++){
             Sprite *d=s.slot+i;if(!d->visible)continue;
             unsigned n=(f->t>>(d->kind==SWIFT?0:1))+i;
             unsigned pose=(n%32>=29)?8:n&7;
             image(d->pos.x*5,d->pos.y*5,pose,d->size*5,64,d->flip,d->flash?5:d->kind);
             if(d->kind==GOLDEN)spark(d->pos.x*5+17,d->pos.y*5+8,1+(n&1),0xffb,0,8);
           }
           gun(g,f);
        }
        if(f->falls)image(360,260+(12-f->falls)*(12-f->falls),9,80,64,0,f->falls>9?5:f->kind);
        particles(f);
        if(end && t>=19)podium(g,&s);else hud(g,&s);
    }
    if(!end && !auto_play()){
        unsigned col=g->accel==2?JADE:g->accel==3?CORAL:g->accel==1?HONEY:FOAM;
        const char *acc=g->accel==2?"SW2 ACC ON":g->accel==3?"SW2 ACC ERR":g->accel==1?"SW2 ACC CAL":"SW2 ACC OFF";
        if(g->mode==READY){
            box(125,427,550,119,DEEP);
            center_text(400,440,2,HONEY,g->mouse?"HOLD MIDDLE AND DRAG":"ARROW KEYS");
            center_text(400,465,2,PEARL,"LEFT/RIGHT DIFFICULTY    UP/DOWN AIM");
            center_text(400,492,2,col,acc);
            center_text(400,517,2,PEARL,"U START/FIRE    D PAUSE    R RELOAD");
        }else{
            box(636,96,150,24,DEEP);text(645,101,2,col,acc);
        }
    }
    swap();
}
