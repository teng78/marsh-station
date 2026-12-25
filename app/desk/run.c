#include "runtime.h"
#include "io.h"
#include "nav.h"
#include "tour.h"
static unsigned pos;
#include "letter.h"
static unsigned escape,classic_focus;
extern unsigned visual(void);
extern void lab_direct(unsigned);
extern void lab_mode(unsigned);
void reset_classic(void){hello_bind(0);classic_focus=0;}
static void at(unsigned y,unsigned x){pos=y*128+x;}
static void ch(char c){((volatile char *)WORDS)[pos++]=c;}
void console_put(const char *s){while(*s)ch(*s++);}
void c_newline(void){at((pos>>7)+1,6);}
void c_putint(int value){
    const unsigned base[]={1000000000,100000000,10000000,1000000,100000,10000,1000,100,10,1};
    if(value<0)ch('-');
    unsigned n=value<0?0u-(unsigned)value:(unsigned)value,started=0;
    for(unsigned i=0;i<10;i++){
        unsigned digit=0;
        while(n>=base[i]){n-=base[i];digit++;}
        if(digit||started||i==9){ch('0'+digit);started=1;}
    }
}
void c_hex(unsigned v){
    for(int shift=28;shift>=0;shift-=4) ch("0123456789ABCDEF"[(v>>shift)&15]);
}
void c_poll(void){
    // During the bounded ISA and CRC calls leave input queued for tour_poll.
    if(tour_active())return;
    unsigned n=0;
    while(n++<31){
        int k=read_key();
        if(k<0)break;
        if(k==ESC)escape=1;
    }
}
static void line(unsigned y,const char *s){at(y,6);c_putstr(s);}
static void title(const char *name){
    clear_text();
    line(2,"LAB12   /   ");c_putstr(name);
    line(3,"==================================================================");
}
extern volatile unsigned __demo_floor[],__demo_top[];
static unsigned bench(void){return crc_repeat(128);}
static unsigned invoke(unsigned (*fn)(void),unsigned *dt,unsigned *safe){
    // Clear the private 4 KiB stack plus its low canary before each call.
    for(volatile unsigned *p=__demo_floor;p<__demo_top;p++)*p=0;
    for(unsigned i=0;i<16;i++)__demo_floor[i]=0x4c414200u+i;
    if(fn!=visual)c_poll();
    unsigned t=MSEC,r=call_isolated(fn);
    *dt=MSEC-t;
    *safe=1;
    for(unsigned i=0;i<16;i++)if(__demo_floor[i]!=0x4c414200u+i)*safe=0;
    if(fn!=visual)c_poll();
    return r;
}
static void elapsed(unsigned t){c_putstr("   ");c_putint(t);c_putstr(" ms");}
static void demos(unsigned tour){
    static const char *const names[]={"HELLO C     / Strings and function calls","FIBONACCI   / Integer recurrence","SORT        / Signed insertion sort"};
    static unsigned (*const fn[])(void)={hello,fibonacci,sorting};
    unsigned selected=tour?0:classic_focus;
    title("C PROGRAMS   /   TESTS                          RV32I");
    line(5,tour?"Each call checks the private stack guard.":mouse_id(HID&7)?"Move Y Select   Left Run   Middle Run all   Right Back":"1-3 Run   W/S Select   Enter Run again   R Run all   Esc Back");
    for(unsigned i=0;i<3;i++){
        at(8+4*i,8);ch('1'+i);c_putstr("   ");c_putstr(names[i]);
    }
    line(25,"Timing includes VGA output. 0 ms means below timer resolution.");
    line(26,tour?"LIVE TOUR / ESC EXIT":"PASS includes private stack guard.   Esc returns to LAB.");
    at(8+4*selected,6);ch('>');
    if(!tour)lab_mode(3);
    LED=0x400;
    unsigned start=MSEC,count=0;
    for(;;){
        int k;
        if(tour){
            if(tour_poll())return;
            unsigned dt=MSEC-start;
            if(dt>=11000)return;
            if(count==3 || dt<1300+2800*count)continue;
            k='1'+count++;
        }else k=read_key();
        if(k<0)continue;
        if(k==ESC){classic_focus=selected;return;}
        unsigned all=(k=='r'||k=='R'),id=choice(selected,k);
        if(!all && (!id || id>3)){
            unsigned prev=selected;
            if((k==K_UP||k=='w'||k=='W') && selected)selected--;
            if((k==K_DOWN||k=='s'||k=='S') && selected<2)selected++;
            at(8+4*prev,6);ch(' '); at(8+4*selected,6);ch('>');continue;
        }
        LED=0x408;
        unsigned failed=0;
        for(unsigned i=all?0:id-1;i<(all?3:id);i++){
            unsigned safe,t,y=8+4*i;
            at(8+4*selected,6);ch(' '); selected=i; at(y,6);ch('>');
            at(y+1,10);for(unsigned j=0;j<61;j++)ch(' ');
            at(y+1,12);
            unsigned ok=invoke(fn[i],&t,&safe);
            at(y+1,46);c_putstr(!safe?"FAIL STACK":ok?"PASS":"FAIL");elapsed(t);
            failed|=!safe||!ok;
            if(escape||!safe)break;
        }
        LED=failed?0x40f:0x401+selected;
        if(tour && failed){tour_fail();return;}
        if(escape){classic_focus=selected;return;}
    }
}
void classic_tour(void){
    hello_bind(0);escape=0;
    demos(1);
}
static void system_header(void){
    title("SYSTEM / CPU                                    RV32I");
    line(5,"CORE      Custom multi-cycle RV32I | in order, no pipeline or M");
    line(6,"CLOCK     50 MHz system | CPU CE up to 25 MHz, stalls on waits");
    line(7,"CACHE     8 KiB I + 8 KiB D | direct mapped | write-through");
    line(8,"MEMORY    128 MiB DDR2 | MIG 81.25 MHz UI | 128-bit AXI");
    line(9,"VIDEO     DDR x2 | 800x600 RGB444 | VGA 800x600 40 MHz");
    line(10,"BOOT      16 KiB ROM | JTAG SPI model to DDR | CRC + FENCE");
    line(11,"INPUT     PS/2 keyboard + USB UART | PWM audio in REED RUN");
    line(12,"SHELL     64 KiB RAMFS | real QSPI A/B read-only");
    line(13,"------------------------------------------------------------------");
}
static unsigned isa_result(unsigned *safe){
    unsigned t,mask=invoke(check_isa,&t,safe);
    unsigned pass=mask==63 && *safe;
    line(17,"ALU  BRANCH  SHIFT  STACK/LOAD/STORE  JAL/JALR  MMIO");
    line(18,"Test mask   ");c_hex(mask);c_putstr(pass?"   PASS      ":*safe?"   FAIL      ":"   FAIL STACK");
    return pass;
}
static unsigned crc_result(unsigned pass,unsigned safe){
    unsigned t=0;
    unsigned hash=safe?invoke(bench,&t,&safe):0;
    pass&=safe && hash==0x03bc50acu;
    line(20,"CRC32  1152 bytes    ");c_hex(hash);c_putstr("    expected 03BC50AC");
    line(21,"Elapsed ");c_putstr("                ");at(21,14);elapsed(t);
    at(21,34);c_putstr(pass?"PASS      ":safe?"FAIL      ":"FAIL STACK");
    LED=pass?0x501:0x50f;
    return pass;
}
void cpu_tour(void){
    escape=0;
    hello_bind(0);
    system_header();
    line(15,"01 / 02   CHECKING RV32I INSTRUCTIONS");
    line(24,"CPU KIPS              DDR MB/S");
    line(26,"LIVE TOUR / ESC EXIT");
    LED=0x500;
    unsigned start=MSEC,last=start,phase=0,safe=0,pass=0;
    unsigned insn=IO(0x500088),beats=IO(0x5000a4)+IO(0x5000a8);
    for(;;){
        if(tour_poll())break;
        unsigned now=MSEC,dt=now-start,ms=now-last;
        if(!phase && dt>=1300){
            LED=0x508;
            pass=isa_result(&safe);
            phase=1;
        }else if(phase==1 && dt>=3000){
            line(15,"02 / 02   CRC32 AND PRIVATE STACK     ");
            pass=crc_result(pass,safe);
            phase=2;
        }
        if(ms>=250){
            unsigned i=IO(0x500088),b=IO(0x5000a4)+IO(0x5000a8);
            at(24,16);c_putint((i-insn)/ms);c_putstr("     ");
            at(24,38);c_putint((b-beats)/ms*16/1000);c_putstr("     ");
            insn=i;beats=b;last=now;
        }
        if(phase==2 && dt>=7000)break;
    }
    if(phase && !pass)tour_fail();
}
static void system_info(void){
    system_header();
    line(15,mouse_id(HID&7)?"Left   CPU checks and benchmark             Right   Back":"B or Enter   Run CPU checks and CRC benchmark       Esc   Back");
    line(24,"MSEC is elapsed time in milliseconds, not a cycle count.");
    line(25,"CRC includes timer call overhead and bounded keyboard polling.");
    LED=0x500;
    for(;;){
        int k=read_key();
        if(k==ESC)return;
        if(k!='b' && k!='B' && k!=ENTER)continue;
        LED=0x508;
        unsigned safe,pass=isa_result(&safe);
        crc_result(pass,safe);
        if(escape)return;
    }
}
/* Caller already owns the graphics channel and restores its own screen. */
void run_file_lab(unsigned id){
    if(id>=6)return;
    unsigned safe,t;
    lab_direct(id);
    unsigned error=invoke(visual,&t,&safe);
    if(!safe || error){
        lab_mode(3);title("LAB GUARD / GPU FAILURE");LED=0x6ff;
        while(read_key()!=ESC){}
        lab_mode(7);
    }
    HEAD=TAIL;
}
void programs(unsigned app){
    escape=0;
    if(app==2){
        title("S2 SHELL / KEYBOARD REQUIRED");
        line(9,"Text input requires a keyboard. Reset with keyboard connected.");
        line(12,"RIGHT CLICK   Back to desktop");
        LED=0x520;
        while(read_key()!=ESC){}
    }else if(app==3){
        for(;;){
            unsigned safe,t;
            unsigned action=invoke(visual,&t,&safe);
            if(!safe || action==2){lab_mode(3);title("LAB GUARD / GPU FAILURE");LED=0x6ff;while(read_key()!=ESC){}break;}
            if(!action)break;
            // Unwind the visual call before reusing its isolated stack.
            escape=0;demos(0);escape=0;lab_mode(7);
        }
    }else system_info();
    HEAD=TAIL;
}
void recovered(unsigned fault){
    title("DIAGNOSTICS");
    line(8,fault==~0u?"FAIL   Main stack guard":"FAIL   CPU fault at PC ");
    if(fault!=~0u)c_hex(fault&0x7fffffffu);
    line(12,"Esc   Return to desktop"); LED=0x51f;
    while(read_key()!=ESC){}
    clear_text();
}
