#pragma once
#include "field.h"
#include "lab_steps.h"

enum {INK=0x112,PANEL=0x124,TILE=0x235,MINT=0x6ed,MUTED=0xace,GOLD=0xfc6,ALERT=0xf76};
enum {MENU,EDIT,RUN,TOUR_LAB,TOUR_MENU};
typedef struct {
    int px,py;
    unsigned focus,mouse,mode,idle,paused,speed,intro,row,elapsed,blink;
} Ui;
static const char *const titles[]={"SORT LAB","FIBONACCI","HELLO","FIRE","WATER","STARS","TESTS"};
static const char *const notes[]={"SIGNED ARRAY  /  2-32","EXACT TERMS  /  0-99","TYPE 18 CHARACTERS","WIND  FUEL  COOLING","RAIN  POWER  DAMPING","SPEED  COUNT  SHIMMER","RUN THREE C CHECKS"};
static const unsigned accents[]={MINT,GOLD,0xfad,0xf85,0x6cf,0xcaf,0xadf};
static const char *const reasons[]={"READY","EMPTY INPUT","MINUS NEEDS DIGITS","INVALID CHARACTER","EMPTY ITEM","NEED TWO VALUES","MAX 32 VALUES","USE -999 TO 999","USE 0 TO 99","BUFFER FULL / DELETE"};
static const char *const caps[]={"7","8","9","DEL","4","5","6","CLEAR","1","2","3","NEXT","-","0","DEMO","RUN"};
static const char keymap[]="789\b456c123,-0t\n";
static void num(int x,int y,int z,unsigned c,int n){
    char a[14];number(a,n);text(x,y,z,c,a);
}
static void button(int x,int y,int w,int h,unsigned c,unsigned ink,const char *s,int z){
    box(x,y,w,h,c);center_text(x+w/2,y+(h-7*z)/2,z,ink,s);
}
static void surface(const Model *m,int x,int y,unsigned width){
    unsigned wet=m->id==WATER;
    const Pair *plane=(const Pair*)m->data.grid[wet?(m->step&1):0];
    gpu(72,wet);
    for(unsigned i=0;i<W*H/2;i++)gpu(76,plane[i]);
    draw(x,y,width,width/2,0,47|(wet<<7),2|((24576/width)<<2));
}
static unsigned bar_color(const Model *m,unsigned i){
    if(m->done)return m->errors?ALERT:GOLD;
    if(i==m->pair || i==m->pair+1)return m->exchanged?0xf75:0xfe7;
    if(i>m->last)return 0x6f9;
    return i&1?0x69e:0x8bf;
}
static void bars(const Model *m,unsigned small){
    int base=small?285:238,half=small?75:97,w=small?320:704;
    int span=m->hi> -m->lo?m->hi:-m->lo;
    if(!span)span=1;
    int pitch=w/(int)m->n;
    int x=(small?582:400)-pitch*(int)m->n/2;
    box(x,base,pitch*m->n,2,0x79b);
    for(unsigned i=0;i<m->n;i++){
        int v=m->a[i],h=(v<0?-v:v)*(half-3)/span;
        if(v)h+=3;else h=2;
        int top=v>0?base-h:v<0?base+2:base;
        box(x+2,top,pitch-4,h,bar_color(m,i));
        if(!small && m->n<=10){
            char s[8];number(s,v);
            center_text(x+pitch/2,v>0?top-19:top+h+5,2,PEARL,s);
        }
        x+=pitch;
    }
}
static void plot(const Model *m,unsigned small){
    int x=small?422:144,y=small?205:88;
    if(m->id==SORT)bars(m,small);
    else if(m->id==STARS){
        for(unsigned i=0;i<m->active;i++){
            const Star *s=m->data.star+i;
            unsigned z=small?36:22;
            int u=x+(int)(s->x/z),v=y+(int)(s->y/z);
            unsigned half=(s->x%z>=z/2)|((s->y%z>=z/2)<<1);
            draw(u-5,v-5,11,11,0,0x100|(s->glow<<4)|half,3|(256<<2));
        }
    }else surface(m,x,y,small?320:512);
}
static void lab_menu(const Model *m,const Ui *u){
    unsigned f=u->focus,c=accents[f];
    text(30,21,5,PEARL,"C PROGRAMS");text(350,21,5,MINT,"/ LAB");
    text(628,35,3,MUTED,u->mode==TOUR_MENU?"TOUR":"S4  04");
    box(30,75,740,3,0x457);
    for(unsigned i=0;i<7;i++){
        int y=90+i*62,on=f==i;
        box(30,y,344,56,on?PEARL:PANEL);
        box(42,y+10,35,35,on?INK:accents[i]);
        num(51,y+17,3,on?MINT:INK,i+1);
        text(91,y+5,4,on?INK:PEARL,titles[i]);
        text(92,y+36,2,on?0x346:MUTED,notes[i]);
    }
    box(395,90,375,428,PANEL);box(395,90,375,4,c);
    text(419,130,4,c,f==TESTS?"SELF CHECK":u->idle?"LIVE PREVIEW":"LAB PREVIEW");
    box(412,185,340,200,INK);
    if(f==TESTS){
        text(441,224,3,PEARL,"HELLO   FIB   SORT");
        text(441,285,3,GOLD,"RUN ALL   /   R");
        text(441,337,2,MUTED,"TIMING AND STACK GUARD");
    }else if(f==HELLO){
        text(425,269,3,c,m->data.page.printed);if(!m->done)box(425+18*m->step,294,13,4,c);
    }else if(f==FIB){
        char s[25];decimal_big(&m->data.terms[m->step%5],s);
        text(442,218,3,MUTED,"TERM");num(544,218,3,c,m->step);
        center_text(582,286,2,PEARL,s);
    }else plot(m,1);
    text(420,419,3,c,f==SORT?"EDIT ARRAY":f==FIB?"CHOOSE TARGET":f==HELLO?"WORD BY WORD":f==TESTS?"C / DIAGNOSTICS":"LIVE CONTROLS");
    text(420,466,2,MUTED,f==TESTS?"ENTER TO OPEN TESTS":f<=FIB?"PREVIEW USES SAVED INPUT":f==HELLO?"SPACE PAUSES PLAYBACK":"T RESTORES DEFAULTS");
    box(30,535,740,2,TILE);
    if(u->mode==TOUR_MENU)return;
    text(35,555,3,PEARL,u->mouse?"LEFT OPEN     RIGHT DESKTOP":"1-7 OPEN    ENTER RUN    ESC DESKTOP");
    if(u->intro){
        int x=800-(int)u->intro*160;
        box(x,0,800-x,600,INK);box(x,0,5,600,MINT);
    }
}
static void editor(const Ui *u,const Editor *e){
    unsigned f=u->focus,c=accents[f];
    text(35,20,5,c,titles[f]);text(475,32,3,MUTED,"INPUT / EDIT");
    text(38,78,3,PEARL,f==FIB?"TARGET N   0 TO 99":"2-32 INTEGERS    -999 TO 999");
    box(32,116,736,130,PANEL);
    box(32,116,5,130,e->error?ALERT:c);
    for(unsigned i=0;i<=e->len;i+=40){
        char line[41];unsigned j=0;
        while(j<40 && i+j<e->len){line[j]=e->text[i+j];j++;}
        line[j]=0;
        text(43,127+29*(i/40),3,e->selected?GOLD:PEARL,line);
    }
    box(43+18*(e->len%40),150+29*(e->len/40),13,3,c);
    text(38,260,3,e->error?ALERT:c,reasons[e->error]);
    if(f==SORT){text(435,260,3,MUTED,"N");num(466,260,3,PEARL,e->draft.n);}
    text(538,260,3,MUTED,"SIZE");num(640,260,3,PEARL,e->len);
    for(int i=0;i<16;i++){
        int x=35+185*(i%4),y=304+57*(i/4);
        unsigned off=f==FIB && (i==11 || i==12);
        unsigned on=!off && u->mouse && (unsigned)(u->px-x)<175 && (unsigned)(u->py-y)<50;
        button(x,y,175,50,off?INK:on?PEARL:i==15?c:i%4==3?0x345:TILE,
            off?0x457:on || i==15?INK:PEARL,off?"":caps[i],i%4==3 || i==14?3:4);
    }
    text(38,552,2,MUTED,u->mouse?"LEFT TYPE    NEXT SEPARATES    RIGHT CANCEL":"ENTER RUN    C CLEAR    T DEMO    ESC CANCEL");
    text(38,575,2,e->selected?GOLD:MUTED,e->selected?"TYPE TO REPLACE  /  DEL TO EDIT":f==SORT?"SPACE OR COMMA BETWEEN VALUES":"UNSIGNED DECIMAL");
}
static void sort_card(const Model *m,const Saved *s){
    text(38,78,3,MUTED,"N");num(71,78,3,PEARL,m->n);
    text(150,78,3,MUTED,"CMP");num(220,78,3,PEARL,m->step);
    text(322,78,3,MUTED,"SWAP");num(410,78,3,GOLD,m->swaps);
    if(m->step){
        num(550,78,3,PEARL,m->left);text(638,78,3,MUTED,"/");num(676,78,3,PEARL,m->right);
    }
    bars(m,0);
    box(34,364,732,2,TILE);
    text(39,375,2,MINT,"INPUT");text(184,375,2,MUTED,"MIN");num(239,375,2,PEARL,m->lo);
    text(410,375,2,GOLD,m->done?"SORTED / PASS":"WORKING");text(594,375,2,MUTED,"MAX");num(647,375,2,PEARL,m->hi);
    for(unsigned i=0;i<m->n;i++){
        int x=39+(i%6)*59,y=397+(i/6)*18;
        num(x,y,2,MUTED,s->numbers.a[i]);num(x+371,y,2,PEARL,m->a[i]);
    }
}
static void fib_card(const Model *m){
    unsigned k=m->step,start=k>4?k-4:0;
    char s[25];
    text(36,78,3,MUTED,"TARGET");num(167,78,3,GOLD,m->n);
    text(267,78,3,MUTED,"STEP");num(362,78,3,PEARL,k);
    text(482,78,3,MINT,m->done?"PASS  NO OVERFLOW":"A + B = NEXT");
    for(unsigned i=start;i<=k;i++){
        unsigned age=k-i;int y=121+(i-start)*62;
        unsigned c=age==0?GOLD:age==1?MINT:age==2?0x9cf:MUTED;
        box(35,y,730,55,age==0?0x432:PANEL);
        box(35,y,6,55,c);
        text(55,y+17,3,c,"F");num(82,y+17,3,c,i);
        if(k>=2 && age<3)text(138,y+17,3,c,age==2?"A":age==1?"B":"NEXT");
        decimal_big(&m->data.terms[i%5],s);text(239,y+13,4,c,s);
    }
    unsigned len=decimal_big(&m->data.terms[k%5],s);
    text(40,453,3,MUTED,"DIGITS");num(178,453,3,PEARL,len);
    if(k>=2){
        num(310,453,3,0x9cf,k-2);text(369,453,3,PEARL,"+");num(420,453,3,MINT,k-1);
        text(495,453,3,PEARL,">");num(549,453,3,GOLD,k);
        text(615,453,2,MUTED,"INDICES");
    }
}
static void hello_card(const Model *m,const Ui *u){
    const Letter *l=&m->data.page;
    box(48,131,704,265,PANEL);box(48,131,704,6,0xfad);
    text(87,173,3,MUTED,"RV32I  /  OUTPUT STREAM");
    text(85,252,6,PEARL,l->printed);
    if(!m->done && u->blink)box(85+36*l->n,300,26,6,0xfad);
    box(86,344,630,5,TILE);box(86,344,35*l->n,5,MINT);
    num(86,441,4,PEARL,l->n);
    text(155,441,4,MUTED,m->done?"CHARS / PASS":"/ 18 CHARS");
    if(!m->done){text(520,447,3,MUTED,"WORD");num(619,447,3,0xfad,l->word+1);}
}
static void controls(const Ui *u,const Saved *s){
    const Params *p=&s->param[u->focus-FIRE];
    for(unsigned i=0;i<3;i++){
        const Spec *k=&knobs[u->focus-FIRE][i];
        int y=365+47*i;
        unsigned c=i==u->row?accents[u->focus]:MUTED;
        box(35,y,730,42,i==u->row?TILE:PANEL);
        text(51,y+10,3,c,k->name);
        text(208,y+13,2,MUTED,"MIN");num(256,y+13,2,PEARL,k->lo);
        text(302,y+13,2,MUTED,"MAX");num(350,y+13,2,PEARL,k->hi);
        text(400,y+13,2,MUTED,"DEF");num(449,y+13,2,PEARL,k->def);
        if(u->mode==TOUR_LAB){
            int w=145*(p->v[i]-k->lo)/(k->hi-k->lo);
            box(513,y+15,145,12,INK);box(513,y+15,w,12,c);
            num(682,y+7,4,PEARL,p->v[i]);
        }else{
            button(504,y,61,42,c,INK,"-",4);num(589,y+7,4,PEARL,p->v[i]);
            button(699,y,61,42,c,INK,"+",4);
        }
    }
}
static void paint(const Model *m,const Ui *u,const Editor *e,const Saved *s){
    unsigned f=u->focus;
    view(0,0,0x40000000u|(INK<<16));
    if(u->mode==MENU || u->mode==TOUR_MENU)lab_menu(m,u);
    else if(u->mode==EDIT)editor(u,e);
    else{
        text(35,19,5,accents[f],f==SORT?"BUBBLE SORT":titles[f]);
        text(520,19,5,m->done?MINT:u->paused?GOLD:PEARL,m->done?"PASS":u->paused?"PAUSED":"LIVE");
        if(f==SORT)sort_card(m,s);
        if(f==FIB)fib_card(m);
        if(f==HELLO)hello_card(m,u);
        if(f>=FIRE){
            edge(136,80,528,272,TILE);
            plot(m,0);controls(u,s);
        }
        if(f<=HELLO){
            num(36,507,2,MUTED,u->elapsed%1000000);text(121,507,2,MUTED,"MS");
            if(u->mode==TOUR_LAB){
                text(194,507,2,MUTED,notes[f]);
                if(f==SORT)text(492,507,2,GOLD,m->done?"ASCENDING VERIFIED":"ADJACENT COMPARE");
            }else{
                text(194,507,2,MUTED,"RATE");num(268,507,2,GOLD,u->speed+1);
                text(391,507,2,MUTED,"+/- SPEED    RIGHT STEP");
            }
        }
        if(u->mode!=TOUR_LAB){
            button(32,540,177,48,accents[f],INK,m->done?"DONE":u->paused?"PLAY":"PAUSE",3);
            button(218,540,177,48,TILE,PEARL,"R REPLAY",3);
            const char *key=f>=FIRE?"T DEFAULT":f==HELLO?"STEP":"E EDIT";
            button(404,540,177,48,TILE,PEARL,key,3);
            button(590,540,177,48,TILE,PEARL,"ESC BACK",3);
        }
    }
    if(u->mouse){
        spark(u->px,u->py,4,INK,7,8);spark(u->px,u->py,3,PEARL,7,8);
        box(u->px-7,u->py+9,5,8,CORAL);
    }
    swap();
}
