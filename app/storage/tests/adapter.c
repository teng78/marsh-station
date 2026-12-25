/* Native test for the same C firmware used by both bitstreams. */
#include "core.h"
#include "vfs.h"
#include "codec.h"
#include "mmio.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
extern void flash_boot(void);
extern unsigned flash_command(int);
static Byte slots[2][SLOT_BYTES],rx[256],tx[256],previous[SLOT_BYTES];
static unsigned count,armed,status=2,mode,tick,busy,polls,changes,fail_next,muted;
static char transcript[32768];
static unsigned used;
void console_putc(char c,int e){(void)e;assert(used<sizeof transcript-1);transcript[used++]=c;}
void console_poll(void){polls++;}
void mute_start(void){assert(!muted);muted=1;}
unsigned mute_stop(void){assert(muted);muted=0;return 0;}
static void lines(void){used=0;transcript[0]=0;}
static int has(const char *s){transcript[used]=0;return strstr(transcript,s)!=0;}
unsigned bus_get(unsigned a){
    if(a==0x400000)return tick++;
    if(a==S2_STATUS){if(busy){busy--;return 1;}return status;}
    if(a==S2_ELAPSED || a==S2_PEAK)return 0;
    assert(a>=S2_DATA && a<S2_DATA+1024 && !(a&3));return rx[(a-S2_DATA)>>2];
}
void bus_put(unsigned a,unsigned v){
    assert(muted);
    if(a==S2_CONTROL){
        unsigned k=v>>16,p=v&65535;
        memset(rx,0,sizeof rx);
        status=2;
        if(!k){
            Byte id[]={1,32,24,77,1,128,48,48};
            memcpy(rx,id,8);memcpy(rx+16,"QRY",3);rx[39]=24;rx[42]=8;rx[44]=2;
        }else if(k==1){if(mode==1)rx[0]=4;}
        else if(k==3){
            assert(p>=0xfa00 && p<0xfe00);
            memcpy(rx,slots[(p-0xfa00)>>9]+(p&511)*256,256);
            if(fail_next){rx[0]^=1;fail_next=0;}
        }else if(k==4)rx[0]=2;
        else if(k==5)rx[0]=mode==9?128:0;
        else if(k>=6 && k<=7)rx[0]=mode==2?0:255;
        else assert(0);
    }else if(a==S2_ARM){assert(!armed && v==0x5332a65c);armed=1;status=0;count=0;}
    else if(a==S2_ACTION){
        assert(armed);armed=0;status=2;
        unsigned s=(v>>9)&1,p=v&511;
        if(mode)assert(s==1);
        if(mode==3){status=0xa08;return;}
        if((v&~1023u)==0xac520000u){
            assert(!count && (p==0 || p==256));
            if(mode==4){busy=5000;return;}
            if(mode==5){status=0xb08;return;}
            memset(slots[s]+p*256,255,65536);changes++;
        }else{
            assert(count==256 && (v&~1023u)==0xac510000u);
            if(mode==6){busy=4000;return;}
            Byte *q=slots[s]+p*256;
            for(unsigned j=0;j<256;j++){assert(q[j]==255);if(mode!=7 || j<101)q[j]&=tx[j];}
            changes++;
            if(mode==7)status=0xb08;
            if(mode==8 || (mode==10 && p==1))fail_next=1;
        }
    }else{
        assert(a==S2_TX+4*count && armed && count<256 && v<256);
        tx[count++]=v;
    }
}
int main(int argc,char **argv){
    assert(argc==2);memset(slots,255,sizeof slots);flash_boot();assert(has("empty RAMFS"));
    assert(!vfs_mkdir("work") && !vfs_store("work/data","hello\n",6,0));
    assert(!flash_command(1) && has("saved A g1") && changes==6);
    assert(!vfs_unmount());lines();flash_boot();assert(has("restored A g1"));
    memcpy(previous,slots[0],SLOT_BYTES);
    assert(!vfs_store("work/data","world\n",6,1));
    mode=(unsigned)(argv[1][0]-'0');if(argv[1][1])mode=10;
    unsigned old=changes;lines();int rc=flash_command(1);
    assert(!memcmp(previous,slots[0],SLOT_BYTES) && !muted);
    if(mode){
        assert(rc==1 && has("error:") && !has("saved "));
        if(mode<=5 || mode==9)assert(old==changes);
        unsigned now=changes;
        assert(flash_command(1)==1 && changes==now);
    }else assert(!rc && has("saved B g2"));
    int fd=vfs_open("work/data",RD);char b[20];
    assert(fd>=0 && vfs_read(fd,b,20)==12 && !memcmp(b,"hello\nworld\n",12) && !vfs_close(fd));
    /* A second scan bypasses the sticky physical error only in this model. */
    assert(!vfs_unmount());mode=0;busy=0;status=2;fail_next=0;
    FILE *out=fopen("last.bin","wb");assert(out);
    assert(fwrite(slots,1,sizeof slots,out)==sizeof slots && !fclose(out));
    printf("PASS adapter case %s changes=%u polls=%u\n",argv[1],changes,polls);
    return 0;
}
