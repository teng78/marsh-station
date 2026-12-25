/* No writable globals. All application calls return to this stack frame. */
#ifdef MENU_TEST
#include "menu_test.h"
#else
#define R(a) (*(volatile unsigned *)(a))
#define W(a,v) (R(a)=(v))
extern unsigned __app_start[],__game_end[],__shell_end[],__pool_end[],__guard[];
static void prepare(unsigned app){
    volatile unsigned *p=__app_start;
    unsigned *end=app==1?__game_end:__pool_end;
    while(p<end)*p++=0;
    for(unsigned i=0;i<64;i++)__guard[i]=0xc01db000u+i;
}
static void verify(void){
    for(unsigned i=0;i<64;i++)if(__guard[i]!=0xc01db000u+i){
        W(0x400008,0x1fff);for(;;){}
    }
}
#endif
enum {MODE=0x400010,LED=0x400008,HEAD=0x300000,TAIL=0x300004,VRAM=0x200000};
extern void game_run(void);
extern void shell_run(void);
static void row(unsigned r,const char *s){
    unsigned a=VRAM+128*r+8;
    while(*s){
        unsigned v=0;
        for(unsigned k=0;k<32 && *s;k+=8)v|=(unsigned)(unsigned char)*s++<<k;
        W(a,v);a+=4;
    }
}
static void clear_screen(void){
    W(0x201000,0);W(0x201004,4095);
    for(unsigned a=VRAM;a<VRAM+4096;a+=4)W(a,0);
}
static unsigned menu(void){
    clear_screen();
    row(3, "LAB12     /     RV32I COMPUTER                    S3   B13");
    row(5, "==========================================================");
    row(8, ">  1    REED RUN                         [ ENTER DEFAULT ]");
    row(10,"        Enter starts a round. Esc goes back to READY.");
    row(11,"        Press Esc at READY to return here.");
    row(14,"   2    S2 SHELL                               [ RAMFS ]");
    row(16,"        Restore the latest valid A/B snapshot.");
    row(17,"        save writes flash. exit discards unsaved changes.");
    row(20,"----------------------------------------------------------");
    row(22,"Select 1 or 2. Enter selects the game. BTNC resets to menu.");
    row(24,"Only files saved in the Shell survive a restart.");
    W(HEAD,R(TAIL)); W(LED,0x0313);
    for(;;){
        unsigned h=R(HEAD);
        if(h==R(TAIL))continue;
        unsigned ch=R(0x300100+4*h);
        W(HEAD,(h+1)&31);
        if(ch=='1'||ch==10)return 1;
        if(ch=='2')return 2;
    }
}
static void dispatch(void){
    unsigned app=menu();
    clear_screen();
    prepare(app);
    W(MODE,0x53330000u|app);
    if(app==1)game_run();else shell_run();
    W(MODE,0x53330000u);
    verify();
}
void boot(void){
    for(;;)dispatch();
}
