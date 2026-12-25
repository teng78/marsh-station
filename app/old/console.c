#include "core.h"
#include "mmio.h"
#include "tour.h"
static unsigned mute,discarded;
#define IO(a) (*(volatile unsigned *)(a))
#define VRAM ((volatile unsigned char *)0x00200000)
#define START IO(0x00201000)
#define CURSOR IO(0x00201004)
#define HEAD IO(0x00300000)
#define TAIL IO(0x00300004)
#define FAULT IO(0x00300008)
#define KEY(i) IO(0x00300100+((i)<<2))
#define MSEC IO(0x00400000)
#define LED IO(0x00400008)
#define SEG IO(0x0040000c)
extern volatile unsigned __guard[];
static unsigned row,col,top;
static unsigned char queue[256];
static unsigned head,tail,seen,lost,prior;
volatile unsigned max_gap_ms,polls;
void console_poll(void){
    if(tour_active())return; // tour_poll owns the input queue and exit key.
    if(mute)IO(S2_SERVICE)=2;
    unsigned t=MSEC,h=HEAD,end=TAIL;
    if(polls && t-prior>max_gap_ms)max_gap_ms=t-prior;
    prior=t;++polls;
    while(h!=end){
        int c=KEY(h);h=(h+1)&31;HEAD=h;
        if(mute){discarded++;continue;}
        unsigned next=(tail+1)&255;
        if(next==head)lost=1;
        else {queue[tail]=c;tail=next;}
    }
    unsigned e=FAULT;
    if(e!=seen || lost){seen=e;lost=0;head=tail;shell_fault();}
}
void mute_start(void){
    mute=1;discarded=(tail-head)&255;head=tail;IO(S2_SERVICE)=1;console_poll();
}
unsigned mute_stop(void){
    console_poll();head=tail;IO(S2_SERVICE)=0;mute=0;return discarded;
}
static int console_getc(void){
    console_poll();
    if(head==tail)return -1;
    int c=queue[head];head=(head+1)&255;
    return c;
}
static void wipe(unsigned r){
    volatile unsigned *p=(volatile unsigned *)(0x00200000u+(r<<7));
    for(int j=0;j<32;j++)p[j]=0;
}
void console_resumed(void){
    START=top;CURSOR=(row<<7)+col;head=tail;
}
void console_clear(void){
    for(int j=0;j<32;j++)wipe(j);
    top=row=col=0;START=0;CURSOR=0;
}
void console_putc(char c,int err){
    (void)err;
    if(c==8){
        if(!col){row=(row-1)&31;col=80;}
        --col;VRAM[(row<<7)+col]=0;
    }else{
        if(c!='\n'){VRAM[(row<<7)+col]=(unsigned char)c;col++;}
        if(c=='\n' || col==80){
            if(((row-top)&31)==29){top=(top+1)&31;START=top;}
            col=0;row=(row+1)&31;wipe(row);
        }
    }
    CURSOR=(row<<7)+col;
    if(!(col&15))console_poll();
}
void shell_ready(void){
    for(unsigned i=0;i<64;i++)if(__guard[i]!=(0xc01db000u+i)){
        LED=0x1fff;for(;;){}
    }
    SEG=max_gap_ms;
    LED=0x1000|shell_status();
}
extern unsigned shell_leaving(void);
void shell_run(void){
    shell_init();
    while(!shell_leaving()){int c=console_getc();if(c>=0)shell_key(c);}
}
