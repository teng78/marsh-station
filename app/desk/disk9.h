#pragma once
#include "core.h"
#include "vfs.h"
#include "catalog.h"
#include "../../generated/catalog.inc"
enum { PROGRAMS_DIR=3, PROGRAM_FIRST=4 };
static int packaged(unsigned id){return id>=PROGRAM_FIRST && id<PROGRAM_FIRST+PROGRAM_COUNT;}
const char *program_name(unsigned i){return i<PROGRAM_COUNT?program_names[i]:"";}
int program_id(const char *base){
    for(unsigned i=0;i<PROGRAM_COUNT;i++){
        const char *a=base,*b=program_names[i];
        while(*a && *a==*b){a++;b++;}
        if(!*a && (!*b || same(b,".c")))return i;
    }
    return -1;
}
// Desktop RAMFS. A fixed 4 KiB slot per node makes Replace atomic with
// respect to capacity failures. S2's snapshot memory and mounts stay separate.
typedef struct {Info info;unsigned parent;} Node9;
#ifdef FIELD_HOST
static Node9 nodes[NODES];
static char contents[NODES][FILE_MAX_S1],scratch[FILE_MAX_S1];
static unsigned ddr_status,probe[224],inject_alias;
#else
#define nodes ((Node9 *)0x81001000u)
#define scratch ((char *)0x81002000u)
#define contents ((char (*)[FILE_MAX_S1])0x81010000u)
#define ddr_status IO(0x81060000u)
#endif
const char *program_source(unsigned i){
    return i<PROGRAM_COUNT?contents[PROGRAM_FIRST+i]:"";
}
static const Info *lookup9(unsigned i){return &nodes[i].info;}
static unsigned parent9(unsigned i){return nodes[i].parent;}
static void rename9(unsigned i,unsigned p,const char *name){
    nodes[i].parent=p;
    assign(nodes[i].info.name,name);
}
static int create9(unsigned p,const char *name,unsigned type){
    if(p==PROGRAMS_DIR)return READ_ONLY;
    for(int i=1;i<NODES;i++)if(!nodes[i].info.type){
        nodes[i].info.type=type;
        nodes[i].info.size=0;
        nodes[i].info.id=i;
        rename9(i,p,name);
        return i;
    }
    return NO_SPACE;
}
static int get9(unsigned i,unsigned at,void *to,unsigned n){
    unsigned size=nodes[i].info.size;
    if(at>=size)return 0;
    if(n>size-at)n=size-at;
    copy(to,contents[i]+at,n);
    return n;
}
static int put9(unsigned i,unsigned at,const void *from,unsigned n,int replace){
    if(packaged(i))return READ_ONLY;
    if(at>FILE_MAX_S1 || n>FILE_MAX_S1-at)return TOO_BIG;
    copy(contents[i]+at,from,n);
    if(replace || nodes[i].info.size<at+n)nodes[i].info.size=at+n;
    return n;
}
static void erase9(unsigned i){nodes[i].info.type=0;}
static void space9(Space *s){
    unsigned count=0;
    for(int i=1;i<NODES;i++)count+=!nodes[i].info.type;
    s->free_nodes=count;s->free_blocks=count*(FILE_MAX_S1/BLOCK);
}
static const Backend disk9={lookup9,parent9,create9,erase9,rename9,get9,put9,space9};

static unsigned check9(void){
    // 224 distinct words per pass, first and last word of every 1 MiB.
    // Use the same CPU/cache/fabric path as the applications.
    unsigned errors=0;
    for(unsigned inverse=0;inverse<=1;inverse++)
        for(unsigned read=0;read<=1;read++){
            for(unsigned b=0x81000000;b<0x88000000;b+=0x100000)
                for(unsigned offset=0;offset<=0xffffc;offset+=0xffffc){
                    unsigned address=b+offset;
                    unsigned pattern=address^(inverse?0xa55a3cc3u:0x5aa5c33cu);
#ifdef FIELD_HOST
                    unsigned slot=((b-0x81000000)>>19)+(offset!=0);
                    volatile unsigned *p=&probe[inject_alias && slot==223?0:slot];
#else
                    volatile unsigned *p=(volatile unsigned *)address;
#endif
                    if(read)errors+=*p!=pattern;
                    else *p=pattern;
                }
#ifndef FIELD_HOST
            __asm__ volatile("fence rw,rw":::"memory");
#endif
        }
    return errors;
}
void workspace_init(void){
    // Do not run again on a window transition.
    ddr_status=check9()?0:1;
    options=(Options){.level=4};
    zero(nodes,sizeof(Node9)*NODES);
    nodes[0].info.type=DIRECTORY;
    static const char intro[]=
      "Welcome to Marsh Station.\n\n"
      "Files live in DDR2 until reset or power off.\n"
      "Use arrows to move, Enter to insert a line.\n"
      "Press Esc for Save, Discard or Resume.\n\n"
      "Your S2 snapshots stay separate and read only.";
    int i=create9(0,"Welcome.txt",REGULAR);
    put9(i,0,intro,sizeof intro-1,1);
    create9(0,"Notes",DIRECTORY);
    // Stable, reserved nodes. An ordinary user file named sort.c is text.
    create9(0,"programs",DIRECTORY);
    for(unsigned j=0;j<PROGRAM_COUNT;j++){
        unsigned k=create9(0,program_names[j],REGULAR);
        nodes[k].parent=PROGRAMS_DIR;
        nodes[k].info.size=len(sources[j]);
        copy(contents[k],sources[j],nodes[k].info.size+1);
    }
}
