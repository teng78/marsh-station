/* Same manifest parser for tests and Boot ROM. Little endian RV32I. */
#include <stdint.h>
typedef uint32_t u32;
typedef struct {u32 offset,addr,file,mem,flags,crc,pad0,pad1;} Segment;
typedef struct {u32 magic,version,count,total,entry,build,crc,reserved;Segment s[7];} Header;
_Static_assert(sizeof(Header)==256,"ABI");
static const u32 table[16]={0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
 0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c};
static u32 crc(volatile const u32 *src,u32 size){
    u32 x=~0u;
    for(;size;size-=4){
        x^=*src++;
        for(unsigned j=0;j<8;j++)x=(x>>4)^table[x&15];
    }
    return ~x;
}
static int inside(u32 p,u32 n,u32 start,u32 end){return p>=start && p<end && n<=end-p;}
int validate(Header *h,u32 available){
    if(available<256 || h->magic!=0x31335848 || h->version!=1 || h->reserved)return 1;
    if(h->count==0 || h->count>7 || h->total>available || (h->total&15) || h->total<256)return 2;
    u32 expected=h->crc;h->crc=0;
    u32 actual=crc((u32*)h,256);h->crc=expected;
    if(expected!=actual)return 3;
    unsigned good=0;
    u32 next=256;
    for(u32 i=0;i<h->count;++i){
        Segment *s=h->s+i;
        if(s->pad0 || s->pad1 || (s->offset|s->file|s->mem|s->addr)&15 ||
           s->offset!=next || !s->file || s->file>s->mem || s->file>h->total-next)return 4;
        next+=s->file;
        if(s->flags==5){
            if(!inside(s->addr,s->mem,0x80000000,0x80200000))return 5;
            if(!(h->entry&15) && h->entry>=s->addr && h->entry-s->addr<s->file)good=1;
        }else if(s->flags==6){
            if(!inside(s->addr,s->mem,0x80200000,0x803f0000))return 6;
        }else if(s->flags==4){
            if(!inside(s->addr,s->mem,0x80a00000,0x81000000))return 7;
        }else return 8;
        for(u32 j=0;j<i;++j){
            Segment *q=h->s+j;
            if(s->addr<q->addr+q->mem && q->addr<s->addr+s->mem)return 9;
        }
    }
    if(next!=h->total || !good)return 10;
    return 0;
}
#ifdef HOST
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv){
    if(argc!=2)return 90;
    static u32 buf[32768];
    FILE *f=fopen(argv[1],"rb");
    if(!f)return 91;
    u32 size=fread(buf,1,sizeof buf,f);fclose(f);
    Header *h=(Header*)buf;int e=validate(h,size);
    if(e)return e;
    for(u32 i=0;i<h->count;i++)
        if(crc(buf+h->s[i].offset/4,h->s[i].file)!=h->s[i].crc)return 13;
    return 0;
}
#else
#define REG(a) (*(volatile u32*)(a))
#define LED REG(0x400008)
#define CAL REG(0x801000)
#define TICKS REG(0x803000)
#define PAGE REG(0x802000)
#define LIMIT REG(0x802004)
#define SEAL REG(0x802008)
#define PAGE_DATA ((volatile u32*)0x802100)
static void fail(u32 code){LED=0xd0+code;for(;;){}}
static void copy(volatile u32 *to,u32 offset,u32 size){
    while(size){
        PAGE=offset>>8;
        u32 start=TICKS;
        while(PAGE&1)if(TICKS-start>5000000)fail(12);
        if(PAGE&2)fail(12);
        u32 p=(offset&255)>>2;
        while(p<64 && size){*to++=PAGE_DATA[p++];offset+=4;size-=4;}
    }
}
void boot_main(void){
    u32 start=TICKS;
    LED=0x30;
    while(!CAL)if(TICKS-start>150000000)fail(11);
    Header header;
    copy((u32*)&header,0,256);
    int e=validate(&header,LIMIT);
    if(e)fail(e);
    LED=0x31;
    for(u32 i=0;i<header.count;i++){
        Segment *s=&header.s[i];
        volatile u32 *dst=(volatile u32*)s->addr;
        copy(dst,s->offset,s->file);
        for(u32 p=s->file/4;p<s->mem/4;++p)dst[p]=0;
        __asm__ volatile("fence":::"memory");
        if(crc(dst,s->file)!=s->crc)fail(13);
        for(u32 p=s->file/4;p<s->mem/4;++p)if(dst[p])fail(14);
    }
    SEAL=0x42544f4b;
    LED=0x32;
    __asm__ volatile("fence\njr %0"::"r"(header.entry):"memory");
    __builtin_unreachable();
}
#endif
