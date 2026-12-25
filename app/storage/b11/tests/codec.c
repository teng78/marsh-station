#include "codec.h"
#include "vfs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Byte media[2][SLOT_BYTES],baseline[2][SLOT_BYTES],shadow[SLOT_BYTES],value[4096],tmp[4096];
static int steps,cut=-1,off,readbad=-1,corrupt,polls,limit=SLOT_BYTES;
static unsigned rng=90370;
static unsigned rand32(void){rng=rng*1664525u+1013904223u;return rng;}
void console_poll(void){polls++;}
static int readpage(unsigned slot,unsigned p,Byte *buf){
    assert(slot<2 && p<512);
    if((int)slot==readbad || 256*(int)(p+1)>limit)return 1;
    memcpy(buf,media[slot]+p*256,256);return 0;
}
static int program(unsigned slot,unsigned p,const Byte *buf){
    assert(slot<2 && p<512);
    int power=steps++==cut;
    Byte *dst=media[slot]+p*256;
    for(int j=0;j<(power?off:256);j++){
        assert(dst[j]==255);dst[j]&=buf[j];
    }
    if(corrupt){dst[0]^=1;corrupt=0;}
    return power;
}
static int erase(unsigned slot){
    assert(slot<2);
    for(int i=0;i<2;i++){
        int power=steps++==cut;
        memset(media[slot]+65536*i,255,power?off*257:65536);
        if(power)return 1;
    }
    return 0;
}
static const Storage disk={readpage,program,erase};
static unsigned u32(Byte *p){return p[0]+(p[1]<<8)+(p[2]<<16)+((unsigned)p[3]<<24);}
static void put32(Byte *p,unsigned v){for(int i=0;i<4;i++){p[i]=v;v>>=8;}}
static void repair(Byte *p,int data){
    if(data)put32(p+20,crc32_ieee(p+512,u32(p+12)));
    put32(p+24,~u32(p+8));put32(p+252,crc32_ieee(p,252));
    memcpy(p+260,p+8,4);memcpy(p+264,p+252,4);memcpy(p+268,p+20,4);
    put32(p+508,crc32_ieee(p+256,252));
}
static void readfile(const char *path,unsigned n,const Byte *b){
    int f=vfs_open(path,RD);
    assert(f>=0 && vfs_read(f,tmp,4096)==(int)n && !memcmp(b,tmp,n));
    assert(!vfs_read(f,tmp,1) && !vfs_close(f));
}
static void savefile(const char *name,Byte *p){
    FILE *f=fopen(name,"wb");assert(f && fwrite(p,1,SLOT_BYTES,f)==SLOT_BYTES && !fclose(f));
}
static void init(void){
    memset(media,255,sizeof media);ramfs_format();assert(!vfs_mount(&ramfs,0));
}
static void reboot(int expected,unsigned gen){
    assert(!vfs_unmount());ramfs_format();
    Scan s;assert(!boot_snapshot(&disk,&s) && s.newest==expected && s.image[expected].gen==gen);
    assert(ramfs_check());assert(!vfs_mount(&ramfs,0));
}
static void mutate(unsigned where,unsigned val,int body){
    Byte *p=media[1];memcpy(p,shadow,SLOT_BYTES);p[where]=val;repair(p,body);
    Image t;assert(inspect(&disk,1,&t)!=0);
    Scan s;assert(scan_slots(&disk,&s)==0 && s.newest==0);
}
static void boundaries(void){
    init();Image m;Scan s;
    assert(boot_snapshot(&disk,&s)==SNAP_BUSY);
    assert(!scan_slots(&disk,&s) && s.newest==-1);
    assert(!save_snapshot(&disk,&m) && m.gen==1 && m.nodes==1 && !m.blocks);
    reboot(0,1);
    for(int i=0;i<4096;i++)value[i]=(Byte)i;
    assert(!vfs_mkdir("/a") && !vfs_mkdir("/a/b"));
    assert(!vfs_store("/a/b/abcdefghijklmnopqrstuvw",value,4095,0));
    assert(!vfs_store("/a/empty",NULL,0,0));
    assert(!vfs_store("/t",value,256,0) && !vfs_unlink("/t"));
    assert(!vfs_store("/f",(const Byte*)"XY",2,0));
    assert(!save_snapshot(&disk,&m) && m.nodes==6 && m.blocks==17 && m.bytes==4864);
    reboot(1,2);readfile("/a/b/abcdefghijklmnopqrstuvw",4095,value);
    readfile("/f",2,(const Byte*)"XY");readfile("/a/empty",0,value);
    memcpy(shadow,media[1],SLOT_BYTES);savefile("example.s2",shadow);
    /* Mutate every byte in header, commit, metadata, content and slack. */
    for(unsigned j=0;j<512+4864;j++){
        media[1][j]^=1;assert(inspect(&disk,1,&m)!=0);media[1][j]^=1;
    }
    for(limit=0;limit<5376;limit++)assert(inspect(&disk,1,&m)!=0);
    limit=SLOT_BYTES;
    mutate(0,'X',0);mutate(4,2,0);mutate(5,0,0);mutate(15,255,0);mutate(16,65,0);
    mutate(19,2,0);mutate(8,0,0);mutate(256,'Z',0);mutate(512,8,1);
    mutate(576,64,1);mutate(577,2,1);mutate(577,3,1);mutate(577,255,1);
    mutate(578,4,1);mutate(579,24,1);mutate(584,'/',1);mutate(584,'.',1);
    mutate(580,1,1);mutate(640,1,1);mutate(704+5,17,1);
    mutate(704+33,1,1);mutate(704+34,0,1);mutate(704+6,1,1);
    mutate(832+8,'a',1);mutate(832+32,0,1);mutate(1024+4095,77,1);
    mutate(1024+4096+3,88,1);mutate(960,1,1);
    memcpy(media[1],shadow,SLOT_BYTES);
    put32(media[0]+8,0xffffffffu);repair(media[0],0);
    put32(media[1]+8,1);repair(media[1],0);assert(!scan_slots(&disk,&s)&&s.newest==1);
    put32(media[1]+8,0x7fffffffu);repair(media[1],0);assert(scan_slots(&disk,&s)==SNAP_CONFLICT);
    put32(media[1]+8,0xffffffffu);repair(media[1],0);assert(save_snapshot(&disk,&m)==SNAP_CONFLICT);
    media[1][0]=0;assert(!save_snapshot(&disk,&m) && m.gen==1 && m.slot==1);
    media[1][0]=0;media[0][0]=0;assert(save_snapshot(&disk,&m)==SNAP_CONFLICT);
    assert(!vfs_unmount() && boot_snapshot(&disk,&s)==SNAP_EMPTY && ramfs_check());
    assert(!vfs_mount(&ramfs,0));Info info;assert(vfs_stat("/a",&info)==MISSING);
    assert(!vfs_unmount());
    puts("PASS empty, binary, reuse, 5376 byte flips + 5376 truncations, repaired CRC corruptions, wrap and conflicts");
}
static Byte expected[16][4096];
static void capacity(void){
    init();Image m;char name[100],path[96];
    for(int i=0;i<3;i++){sprintf(name,"/d%d",i);assert(!vfs_mkdir(name));}
    for(int i=0;i<60;i++){
        sprintf(name,"/d%d/file%d",i%3,i);
        for(int j=0;j<4096;j++)value[j]=(Byte)(j+i);
        if(i<16)memcpy(expected[i],value,4096);
        assert(!vfs_store(name,value,i<16?4096:0,0));
    }
    assert(!save_snapshot(&disk,&m) && m.bytes==69632 && m.nodes==64 && m.blocks==256);
    savefile("full.s2",media[0]);reboot(0,1);
    for(int i=0;i<60;i++){
        sprintf(name,"/d%d/file%d",i%3,i);
        readfile(name,i<16?4096:0,expected[i%16]);
    }
    Space a;assert(!vfs_space(&a) && !a.free_blocks && !a.free_nodes);
    assert(!vfs_unmount());init();
    for(int i=0;i<46;i++){path[i*2]='/';path[i*2+1]='d';path[2*i+2]=0;assert(!vfs_mkdir(path));}
    strcat(path,"/xy");assert(strlen(path)==95 && !vfs_store(path,value,4096,0));
    assert(!save_snapshot(&disk,&m));reboot(0,1);readfile(path,4096,value);
    assert(!vfs_unmount());puts("PASS 64 nodes, 256 blocks, 4096 bytes, depth 46, 95-byte path");
}
static void cuts(void){
    init();Image m;Scan s;
    for(int i=0;i<2;i++){value[0]=i;assert(!vfs_store("f",value,511,0) && !save_snapshot(&disk,&m));}
    memcpy(baseline,media,sizeof media);value[0]=2;assert(!vfs_store("f",value,511,0));
    steps=0;assert(!save_snapshot(&disk,&m));int total=steps;
    for(int j=0;j<total;j++)for(off=0;off<256;off++){
        memcpy(media,baseline,sizeof media);cut=j;steps=0;
        assert(save_snapshot(&disk,&m)!=0 && !memcmp(baseline[1],media[1],SLOT_BYTES));
        assert(!scan_slots(&disk,&s) && s.newest==1);
    }
    cut=-1;
    for(int j=0;j<2;j++){
        readbad=j;steps=0;assert(save_snapshot(&disk,&m)==SNAP_IO && steps==0);
    }
    readbad=-1;corrupt=1;assert(save_snapshot(&disk,&m)==SNAP_WRITE);
    assert(!scan_slots(&disk,&s) && s.newest==1);
    readfile("f",511,value);
    printf("PASS %d power cuts at erase/payload/header/commit, wrong readback, I/O refusal\n",total*256);
    assert(!vfs_unmount());
}
static void state_model(void){
    init();Image m;unsigned epoch=0,sz[16]={0},exists[16]={0};char n[16];
    assert(!save_snapshot(&disk,&m));epoch=1;
    for(unsigned turn=0;turn<1000;turn++){
        unsigned i=rand32()>>28,count=(rand32()>>16)%4097;
        sprintf(n,"f%u",i);
        for(unsigned j=0;j<count;j++)value[j]=rand32()>>24;
        int del=exists[i] && (rand32()>>30)==0;
        if(del)assert(!vfs_unlink(n));else assert(!vfs_store(n,value,count,0));
        unsigned latest=(epoch-1)&1;
        memcpy(shadow,media[latest],SLOT_BYTES);
        cut=(rand32()>>31)?-1:(int)((rand32()>>24)%100);steps=0;off=rand32()>>24;
        int rc=save_snapshot(&disk,&m);
        assert(!memcmp(shadow,media[latest],SLOT_BYTES));
        if(!rc){
            epoch++;exists[i]=!del;sz[i]=count;memcpy(expected[i],value,count);
            assert(m.gen==epoch && m.slot!=latest);
        }else assert(steps==cut+1);
        reboot((epoch-1)&1,epoch);
        for(unsigned k=0;k<16;k++){
            sprintf(n,"f%u",k);Info st;
            if(!exists[k])assert(vfs_stat(n,&st)==MISSING);
            else{assert(!vfs_stat(n,&st) && st.size==sz[k]);readfile(n,sz[k],expected[k]);}
        }
    }
    printf("PASS 1000 randomized saves + boots and external byte model, %u generations\n",epoch);
    assert(!vfs_unmount());
}
int main(void){
    assert(crc32_ieee((const Byte*)"123456789",9)==0xcbf43926u);
    boundaries();capacity();cuts();state_model();
    printf("PASS codec, input service calls %d\n",polls);return 0;
}
