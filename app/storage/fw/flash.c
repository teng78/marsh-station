#include "core.h"
#include "vfs.h"
#include "codec.h"
#include "mmio.h"

#ifdef HOST
extern unsigned bus_get(unsigned a);
extern void bus_put(unsigned a,unsigned x);
#else
static unsigned bus_get(unsigned a){return *(volatile unsigned *)a;}
static void bus_put(unsigned a,unsigned x){*(volatile unsigned *)a=x;}
#endif
extern void mute_start(void);
extern unsigned mute_stop(void);
enum { MSEC=0x400000, INVALID_SLOT=2 };
static unsigned failed,active_target,interrupted,pages;
static void text(const char *p){while(*p)console_putc(*p++,0);}
static void num(unsigned v){char b[16];text(decimal(v,b+16));}
static void hex(unsigned x){
    const char *tab="0123456789ABCDEF";
    for(int j=28;j>=0;j-=4)console_putc(tab[(x>>j)&15],0);
}
static void letter(unsigned s){console_putc('A'+s,0);}
static void image(const char *prefix,const Image *m){
    text(prefix);letter(m->slot);text(" g");num(m->gen);
    text(" bytes ");num(m->bytes);text(" crc ");hex(m->crc);text("\n");
}
static void summary(const Scan *s){
    for(unsigned j=0;j<2;j++){
        if(!s->rc[j])image("valid ",s->image+j);
        else{letter(j);text(" ");text(snap_reason(s->rc[j]));text("\n");}
    }
    text("selected ");if(s->newest>=0)letter((unsigned)s->newest);else text("none");text("\n");
}
static int fail(unsigned e){failed=e?e:0xff;return 1;}
static int ready(unsigned limit){
    unsigned start=bus_get(MSEC);
    for(unsigned i=0;i<200000;i++){
        unsigned st=bus_get(S2_STATUS);
        if(st&12)return fail(st);
        if(st==2 || (st&15)==2){console_poll();return 0;}
        console_poll();
        if(bus_get(MSEC)-start>=limit)break;
    }
    return fail(0x10000001);
}
static int fetch(unsigned cmd,unsigned p){
    if(failed || cmd>7 || p>65535)return 1;
    bus_put(S2_CONTROL,(cmd<<16)|p);
    return ready(20);
}
static unsigned datum(unsigned n){return bus_get(S2_DATA+4*n)&255;}
static int identify(void){
    unsigned t=bus_get(MSEC);
    for(int j=0;j<4096;j++){
        if(fetch(1,0))return 1;
        unsigned st=datum(0);
        if(st&0xfc)return fail(0x20000000|st);
        if(!(st&1)){if(st)return fail(0x20000000|st);break;}
        if(bus_get(MSEC)-t>=1400 || j==4095)return fail(0x20000001);
    }
    if(fetch(0,0))return 1;
    static const Byte id[]={1,32,24,77,1,128,48,48};
    for(unsigned i=0;i<8;i++)if(datum(i)!=id[i])return fail(0x30000000+i);
    if(datum(16)!='Q' || datum(17)!='R' || datum(18)!='Y' || datum(39)!=24 ||
       datum(42)!=8 || datum(44)!=2)return fail(0x30000010);
    if(fetch(4,0) || datum(0)!=2)return fail(0x40000000);
    if(fetch(5,0) || datum(0)!=0)return fail(0x50000000);
    for(unsigned p=0xfa00;p<0xfe00;p+=256){
        if(fetch(6,p) || datum(0)!=255)return fail(0x60000000+p);
        if(fetch(7,p) || datum(0)!=255)return fail(0x70000000+p);
    }
    return 0;
}
static int readpage(unsigned slot,unsigned p,Byte *out){
    if(slot>=2 || p>=512 || !out || failed)return 1;
    unsigned address=(slot?0xfc00:0xfa00)+p;
    if(address<0xfa00 || address>=0xfe00 || fetch(3,address))return 1;
    for(unsigned j=0;j<256;j++){
        out[j]=datum(j);
        if(!(j&15))console_poll();
    }
    return 0;
}
static int write_cmd(unsigned slot,unsigned p,const Byte *src){
    if(failed || slot!=active_target || slot>=2 || p>=512 || (!src && (p&255)))return 1;
    console_poll();bus_put(S2_ARM,0x5332a65c);
    if(src)for(unsigned j=0;j<256;j++){
        bus_put(S2_TX+4*j,src[j]);if(!(j&15))console_poll();
    }
    if(bus_get(S2_STATUS)&13)return fail(0x80000001);
    bus_put(S2_ACTION,(src?0xac510000:0xac520000)|(slot<<9)|p);
    if(ready(src?100:1500))return 1;
    console_poll();return 0;
}
static int erase_slot(unsigned s){
    for(unsigned j=0;j<2;j++){
        text("erase ");letter(s);text(" sector ");num(j);text("\n");
        if(write_cmd(s,j<<8,0))return 1;
    }
    return 0;
}
static int program(unsigned s,unsigned p,const Byte *src){
    if(!src)return 1;
    if(p==0)text("header and verify\n");
    if(p==1){
#ifdef FIXTURE
        if(interrupted==1 && s==1){interrupted=2;return 1;}
#endif
        text("commit and verify\n");
    }
    if(p==2 || (p>2 && !(p&15))){text("payload page ");num(p);text("\n");}
    if(write_cmd(s,p,src))return 1;
    pages++;return 0;
}
static const Storage storage={readpage,program,erase_slot};
static void report_error(int e){
    text("error: ");text(snap_reason(e));
    if(failed){text(" lock ");hex(failed);}text("\n");
}
void flash_boot(void){
    active_target=INVALID_SLOT;
    Scan scan;
    mute_start();
    ramfs_format();
    if(identify()){text("flash unavailable. RAM only\n");report_error(SNAP_IO);}
    else{
        int rc=boot_snapshot(&storage,&scan);
        summary(&scan);
        if(!rc)image("restored ",scan.image+scan.newest);
        else if(scan.rc[0]==SNAP_EMPTY && scan.rc[1]==SNAP_EMPTY)text("empty RAMFS\n");
        else text("no valid snapshot. empty RAMFS\n");
    }
    vfs_mount(&ramfs,0);
    mute_stop();
}
#ifdef FIXTURE
/* No arguments, no raw writes. Dedicated one-page first-use proof. */
static int proof(void){
    static Byte pattern[256],b[256];
    for(unsigned i=0;i<256;i++)pattern[i]=(Byte)(i^0xa5);
    if(readpage(0,256,b))return SNAP_IO;
    for(unsigned i=0;i<256;i++)if(b[i]!=255)return SNAP_CONFLICT;
    text("trial FB0000\n");
    if(write_cmd(0,256,0) || write_cmd(0,256,pattern) || readpage(0,256,b))return SNAP_IO;
    for(unsigned i=0;i<256;i++)if(pattern[i]!=b[i])return SNAP_WRITE;
    text("trial verified ");hex(crc32_ieee(b,256));text("\n");return 0;
}
#endif
unsigned flash_command(int action){
    mute_start();
    Scan st;Image result;
    int e=SNAP_IO;
    interrupted=pages=0;
    if(failed || identify())goto finish;
    e=scan_slots(&storage,&st);
    if(!action){summary(&st);goto finish;}
    if(e)goto finish;
    active_target=st.newest==0?1:0;
    if(st.newest<0 && (st.rc[0]!=SNAP_EMPTY || st.rc[1]!=SNAP_EMPTY)){e=SNAP_CONFLICT;goto finish;}
#ifdef FIXTURE
    if(action==2){e=st.newest<0?proof():SNAP_CONFLICT;goto finish;}
    if(action==3){
        if(st.newest!=0 || st.rc[1] || st.image[0].gen!=3 || st.image[1].gen!=2){e=SNAP_CONFLICT;goto finish;}
        interrupted=1;
    }
#endif
    text("Saving ");letter(active_target);text(" - input ignored\n");
    e=save_snapshot(&storage,&result);
    if(!e)image("saved ",&result);
finish:
    active_target=INVALID_SLOT;
    if(interrupted==2 && !failed)text("TEST interrupted before commit B4\n");
    else if(e){report_error(e);if(e==SNAP_WRITE)failed=0x90000000;}
    unsigned discarded=mute_stop();
    if(action){
        text("ticks ");num(bus_get(S2_ELAPSED));text(" gap ");num(bus_get(S2_PEAK));
        text(" dropped ");num(discarded);text(" pages ");num(pages);text("\n");
    }
    return e?1:0;
}
