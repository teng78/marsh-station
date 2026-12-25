#pragma once
static void calculate9(Maths *m,int k){
    if(k=='c' || k=='C'){*m=(Maths){0};return;}
    if(m->error)return;
    if(k>='0' && k<='9'){
        if(m->fresh){m->value=0;m->fresh=0;}
        m->value=m->value*10+(k-'0');
        return;
    }
    if(k==8){m->value=(int)m->value/10;return;}
    if(k=='n' || k=='N'){m->value=0u-m->value;return;}
    if(k==ENTER)k='=';
    if(k!='+' && k!='-' && k!='*' && k!='/' && k!='=')return;
    if(!m->fresh){
        switch(m->op){
        case '+':m->value=m->left+m->value;break;
        case '-':m->value=m->left-m->value;break;
        case '*':m->value=m->left*m->value;break;
        case '/':if(!m->value){m->error=1;return;}
                 if(m->left==0x80000000u && m->value==0xffffffffu)m->value=m->left;
                 else m->value=(int)m->left/(int)m->value;
                 break;
        }
    }
    m->op=k=='='?0:k;m->fresh=1;m->left=m->value;
}
static void calc9(Ui9 *u){
    Maths *m=&u->math;
    char op[2]={(char)m->op,0};
    unsigned a=m->value;
    box(67,100,666,139,DEEP);
    text(91,120,2,accent(),"DEC");
    if(m->error)text(155,118,3,CORAL,"DIVIDE BY ZERO");
    else{
        if((int)a<0)text(150,111,4,PEARL,"-");
        num9(178,111,4,PEARL,(int)a<0?0u-a:a);
        text(636,112,4,HONEY,op);
    }
    text(91,162,2,accent(),"HEX");bits9(161,162,a,4);
    text(91,201,2,accent(),"BIN");bits9(161,201,a,1);
    static const char keys[]="789/C456*B123-N0=+";
    for(int j=0;j<18;j++){
        int k=keys[j];
        char s[2]={(char)k,0};
        button9(u,68+134*(j%5),253+52*(j/5),126,46,k=='B'?8:k,
           k=='B'?"DEL":k=='N'?"+/- N":k=='C'?"CLEAR C":s,k=='=');
    }
    footer9("SIGNED 32 BIT  /  WRAP  /  LEFT TO RIGHT");
}
#ifdef FIELD_HOST
static unsigned perf[16];
#define STAT(i) perf[i]
#define NOW perf[15]
#else
#define STAT(i) IO(0x500080u+4*(i))
#define NOW MSEC
#endif
static unsigned percent(unsigned a,unsigned b){
    while(b>40000000){a>>=1;b>>=1;}
    return b?a*100/b:0;
}
static void sample9(Metrics *m){
    unsigned now=NOW,ms=now-m->now;
    if(ms<250 && m->now)return;
    unsigned d[15];
    for(int i=0;i<15;i++){
        unsigned v=STAT(i);
        d[i]=v-m->was[i];m->was[i]=v;
    }
    if(!m->now){m->now=now;return;}
    m->now=now;
    unsigned *s=m->sample;
    s[0]=d[2]/ms;
    s[1]=((d[9]+d[10])/ms)*16/1000;
    s[2]=m->was[11]/50000;
    s[3]=percent(d[5],d[5]+d[6]);
    s[4]=percent(d[7],d[7]+d[8]);
    s[5]=percent(d[12],d[12]+d[13]);
    s[6]=d[14]*1000/ms;
    s[7]=percent(2*d[4],d[3]);
    s[8]=d[1]/ms;
    // Record all nine traces at once. Changing panels never drops a sample.
    // Heights in pixels, with zero reserved for a missing or zero sample.
    for(int i=0;i<9;i++){
        unsigned v=s[i];
        unsigned h=i==0 || i==8 ? v/64 : i==1 ? v/2 : i==2 ? v*2 :
                   i==6 ? v*7/5 : v*86/100;
        m->history[i][m->cursor]=h>86?86:h;
    }
    m->cursor=(m->cursor+1)&31;
}
static void monitor9(Ui9 *u){
    Metrics *m=&u->monitor;sample9(m);
    text(72,103,2,0xacf,"PC");bits9(111,103,m->was[0],4);
    text(251,103,2,0xacf,"RETIRED");num9(350,103,2,PEARL,m->was[2]);
    text(510,103,2,ddr_status?JADE:CORAL,ddr_status?"112 MIB PROBE OK":"DDR PROBE FAILED");
    static const char *const name[]={"CPU KIPS","DDR MB/S","GPU MS","I HIT %","D HIT %","TEX HIT %","FLIPS/S","STALL %","ISSUE K/S"};
    static const unsigned color[]={JADE,HONEY,0xcaf};
    for(int i=0;i<9;i++){
        int metric=i+3*u->selected;
        if(metric>=9)metric-=9;
        int x=68+224*(i%3),y=i<3?140:313+(i/3-1)*70;
        box(x,y,216,i<3?164:63,DEEP);
        text(x+12,y+11,2,0xacf,name[metric]);
        num9(x+12,y+33,3,color[i%3],m->sample[metric]);
        if(i<3)for(int j=0;j<32;j++){
            int h=m->history[metric][(m->cursor+j)&31];
            box(x+12+j*6,y+153-(h?h:1),5,h?h:1,h?color[i]:0x235);
        }
    }
    const char *const info[]={"1/3  LOAD    /  32 X ~250 MS","2/3  CACHE   /  32 X ~250 MS","3/3  FRAMES  /  32 X ~250 MS"};
    footer9(info[u->selected]);
#ifdef TOUR_RUNTIME
    if(tour_active())text(480,481,2,JADE,"LIVE   /   AUTO");
    else
#endif
    button9(u,466,464,265,38,ENTER,"ENTER   NEXT CHARTS >",0);
}
static void change9(Ui9 *u,int k){
    if(k==K_UP || k==K_DOWN)u->selected=clamp9(u->selected+(k==K_UP?-1:1),0,4);
    if(k>=ROW && k<ROW+5){u->selected=k-ROW;k=ENTER;}
    if(k!=ENTER && k!=K_RIGHT && k!=K_LEFT)return;
    unsigned *v[]={&options.wall,&options.theme,&options.level,&options.contrast,&options.still};
    int i=u->selected;
    unsigned n=i<2?3:i==2?5:2;
    *v[i]=(*v[i]+(k==K_LEFT?n-1:1))%n;
    if(i==2)STAT(15)=options.level;
}
static void settings9(Ui9 *u){
    static const char *const labels[]={"WALLPAPER","ACCENT","VOLUME","DISPLAY","MOTION"};
    static const char *const walls[]={"MIDNIGHT","SUNSET","DAYLIGHT"};
    static const char *const themes[]={"MINT","HONEY","LILAC"};
    static const char *const levels[]={"MUTE","25%","50%","75%","100%"};
    const char *values[]={walls[options.wall],themes[options.theme],levels[options.level],
        options.contrast?"BRIGHT EDGES":"SOFT EDGES",options.still?"REDUCED":"FULL"};
    for(int i=0;i<5;i++){
        int y=111+i*70;
        box(67,y,666,60,DEEP);
        text(87,y+22,2,0xacf,labels[i]);
        button9(u,392,y+8,320,44,ROW+i,values[i],i==u->selected);
        hit(u,67,y,666,60,ROW+i);
    }
    footer9("UP DOWN SELECT   /   LEFT RIGHT CHANGE");
}
static void album_action(Ui9 *u,int k){
    if(k==K_LEFT || k==K_RIGHT)u->image=(u->image+(k==K_LEFT?46:1))%47;
    if(k==K_UP || k==K_DOWN || k==ENTER)u->zoom^=1;
    if(k=='f' || k=='F')u->mirror^=1;
}
static void gallery9(Ui9 *u){
    int i=u->image;
    int h=i<10?64:i<33?40:i<41?96:i<45?64:32;
    int w=u->zoom?(h==96?192:h==64?320:384):128;
    box(68,103,416,350,DEEP);
    image(276-w/2,278-(w*h>>7),i,w,h,u->mirror,0);
    text(510,117,2,accent(),"DDR2 ATLAS");
    num9(510,151,4,PEARL,i+1);
    text(576,159,2,0xacf,"/ 47");
    text(510,207,2,0xacf,"64 X");num9(575,207,2,PEARL,h);
    button9(u,510,253,100,51,K_LEFT,"<",0);
    button9(u,620,253,100,51,K_RIGHT,">",0);
    button9(u,510,318,210,51,ENTER,"ENTER ZOOM",u->zoom);
    button9(u,510,383,210,51,'f',"F FLIP",u->mirror);
    footer9("LEFT RIGHT BROWSE   /   ENTER ZOOM   /   F FLIP");
}
