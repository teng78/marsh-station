#include "render.h"
#define PACK(x,y) ((unsigned)(uint16_t)(x)|((unsigned)(uint16_t)(y)<<16))
#define COLOR(f,b) ((f)|((b)<<8))
#define FOUR(a,b,c,d) ((unsigned)(a)|((unsigned)(b)<<8)|((unsigned)(c)<<16)|((unsigned)(d)<<24))
static unsigned four(const char *s) {
    return FOUR(s[0],s[1],s[2],s[3]);
}
static int rect(Command *c,int x,int y,int w,int h,unsigned color) {
    *c=(Command){G_RECT,PACK(x,y),PACK(w,h),color};return 1;
}
static int tile(Command *c,int x,int y,int w,int h,unsigned id) {
    *c=(Command){G_SPRITE,PACK(x,y),PACK(w,h),0xff0000u|(id<<8)};return 1;
}
static int word(Command *c,int x,int y,unsigned pixels,unsigned ink) {
    *c=(Command){G_WORD,PACK(x,y),pixels,ink};return 1;
}
/* Round counters never reach 10000. */
static unsigned pair(unsigned n){
    return n<10?FOUR(' ','0'+n,0,0):n<20?FOUR('1','0'+n-10,0,0):
           n<30?FOUR('2','0'+n-20,0,0):FOUR('3','0',0,0);
}
static unsigned number(unsigned prefix,unsigned n) {
    unsigned a='0',b='0';
    while(n>=100) {n-=100;a++;}
    while(n>=10) {n-=10;b++;}
    return FOUR(prefix,a,b,'0'+n);
}
static unsigned digits(unsigned n){
    unsigned d='0';
    while(n>=1000){n-=1000;d++;}
    return number(d,n);
}
static unsigned percent(const Scene *s,unsigned right) {
    if(!s->shots) return four(right?".-% ":"  --");
    unsigned n=s->accuracy;
    if(n==1000) return four(right?".0% ":" 100");
    unsigned t=number(' ',n);
    if(right) return FOUR('.',t>>24,'%',' ');
    return FOUR(' ',' ',n<100?' ':(t>>8)&255,(t>>16)&255);
}
// Two words per results column. Convert bounded elapsed time without
// division, multiplication or a compiler runtime on RV32I.
unsigned stat_word(const Scene *s,unsigned col,unsigned part){
    if(col==0)return part?digits(s->shots):four("    ");
    if(col==1)return percent(s,part);
    if(col==2){
        if(!part)return FOUR(' ',' ',' ',s->score<0?'-':'+');
        return digits(s->score<0?(unsigned)-s->score:(unsigned)s->score);
    }
    if(col==3){
        unsigned ms=s->elapsed_ms;
        if(ms>=6000000u)ms=5999999u;
        unsigned a='0',b='0',d='0',e='0';
        while(ms>=600000){ms-=600000;a++;}
        while(ms>=60000){ms-=60000;b++;}
        if(!part)return FOUR(' ',a,b,':');
        while(ms>=10000){ms-=10000;d++;}
        while(ms>=1000){ms-=1000;e++;}
        return FOUR(d,e,' ',' ');
    }
    return part?four("    "):FOUR(' ',' ',0,0)|(pair(s->best)<<16);
}
#include "finale.inc"
static int title(Command *c,const Scene *s,unsigned j){
    int ready=s->mode==READY;
    const char *t=ready?"  REED RUN  ":" GAME OVER  ";
    const char *why=s->fault?"   INPUT RESET   RETRY  ":ready?" 3 WAVES  GOAL 28  HP 3 ":"    NO LIVES LEFT       ";
    const char *go=s->mouse?(ready?"LEFT START  RIGHT DESK  ":"LEFT READY  RIGHT DESK  "):
                   (ready?"ENTER START   ESC DESK  ":"ENTER READY   ESC READY ");
    if(j==0)return rect(c,20,32,120,45,0);
    if(j==1 || j==2)return rect(c,20,j==1?32:76,120,1,11);
    if(j<6)return word(c,32+32*(j-3),38,four(t+4*(j-3)),G_ZOOM|COLOR(ready?10:8,0));
    if(j<12)return word(c,32+16*(j-6),53,four(why+4*(j-6)),COLOR(7,0));
    if(j<18)return word(c,32+16*(j-12),65,four(go+4*(j-12)),COLOR(0,15));
    if(j==18 || j==19)return tile(c,j==18?27:121,39,10,8,j==18?G_EAST:G_WEST+1);
    if(ready || j>=40)return -1;
    if(j>=30)return word(c,16*(j-30),78,four(" SHOTS    ACC    SCORE   TIME    BEST   "+4*(j-30)),COLOR(6,0));
    j-=20;
    return word(c,16*j,85,centered(s,j/2,j&1),COLOR(10,0));
}
static int hud(Command *c,const Scene *s,unsigned j){
    if(j==0)return rect(c,29,1,130,16,0);
    unsigned a=s->ammo,k=s->kills;
    static const char names[][13]={"READY       ","LIVE        ","PAUSED      ","NEXT WAVE   ","VICTORY     ","GAME OVER   "};
    const char *state=s->mode==PLAYING?(s->reload?"RELOADING   ":!a?"EMPTY       ":
        s->notice==ARMOR?"ARMOR HIT   ":s->notice==HIT?"DOWN        ":s->notice==ESCAPED?"ESCAPE      ":
        s->notice==MISS?"MISS -2     ":names[1]):names[s->mode];
    unsigned v;
    switch(j){
      case 1:v=FOUR('W','0'+s->wave,' ','K');break;
      case 2:v=pair(k)|('/'<<16)|('2'<<24);break;
      case 3:v=FOUR('8',' ','H','0'+s->lives);break;
      case 4:v=FOUR(' ','A',pair(a)&255,pair(a)>>8);break;
      case 5:v=four("/30 ");break;
      case 6:v=FOUR('P','T','S',s->score<0?'-':'+');break;
      case 7:v=stat_word(s,2,1);break;
      case 8:v=FOUR(' ','X',pair(s->streak)&255,pair(s->streak)>>8);break;
      case 9:case 10:case 11:v=four(state+4*(j-9));break;
      case 12:v=four(" HIT");break;
      case 13:v=number(' ',s->target_hits);break;
      case 14:v=four(" ESC");break;
      case 15:v=number(' ',s->escapes);break;
      default:v=s->active?FOUR(' ',pair(s->next_escape)&255,pair(s->next_escape)>>8,'S'):four(" --S");
    }
    return word(c,30+16*((j-1)&7),3+7*((j-1)>>3),v,COLOR(j<=3?7:j<=5?15:j<=8?10:j<12?9:6,0));
}
static int compass(Command *c,const Scene *s,unsigned j){
    if(j==0)return rect(c,1,1,27,27,0);
    if(j==1)return rect(c,3,3,23,23,37);
    if(j==2)return rect(c,13,2,3,1,7);
    if(j==3)return rect(c,12,14,5,1,11);
    if(j==4)return rect(c,14,12,1,5,11);
    const Sprite *b=&s->slot[j-5];
    return b->live?rect(c,b->radar.x-1,b->radar.y-1,3,3,224):0;
}
int compose(Painter *p,Page *back,Command *c){
    (void)back;
    const Scene *s=&p->view;
    unsigned k=p->next++;
    if(s->mode==WON && s->ending>=ENTRANCE)return finale(c,s,k);
    if(!k){
        *c=(Command){G_RING,PACK(((s->camera.x+128)>>8)&1023,288-((s->camera.y+128)>>8)),0,0};return 1;
    }
    if(k<=3){
        const Sprite *a=&s->slot[k-1];
        if(!a->visible)return 0;
        unsigned scale=(2048+a->size/2)/a->size;
        *c=(Command){G_BIRD,PACK(a->pos.x,a->pos.y),PACK(a->size,a->size),
            0xff0000u|(a->frame<<8)|scale|(a->flip<<27)|((a->flash?5:a->kind)<<24)};
        return 1;
    }
    if(k<=7){
        unsigned j=k-4;
        return tile(c,126+16*(j&1),98+16*(j>>1),16,j<2?16:4,G_GUN+4*p->pose+j);
    }
    if(k<=15)return compass(c,s,k-8);
    if(k<=32)return hud(c,s,k-16);
    if(k<=40){
        const char *hint=s->mouse?(s->mode==PAUSED?"MID RESUME   RIGHT READY        ":"MOUSE L FIRE R LOAD MID PAUSE   "):
            "KEYS SPACE FIRE R LOAD P ESC    ";
        return word(c,(k-33)*16,113,four(hint+4*(k-33)),COLOR(7,0));
    }
    if(s->mode==READY || s->mode==OVER)return title(c,s,k-41);
    unsigned color=s->selected<3?8:7;
    if(k==41 || k==42)return rect(c,k==41?73:83,59,4,2,0);
    if(k==43 || k==44)return rect(c,79,k==43?53:63,2,4,0);
    if(k==45 || k==46)return rect(c,k==45?74:83,59,3,1,color);
    if(k==47 || k==48)return rect(c,79,k==47?54:63,1,3,color);
    if(k==49)return rect(c,79,59,2,2,color);
    if(k<53 && (s->mode==PAUSED || s->mode==WAVE_BREAK))
        return word(c,56+16*(k-50),39,four((s->mode==PAUSED?"   PAUSED   ":" NEXT WAVE  ")+4*(k-50)),COLOR(0,10));
    return -1;
}
