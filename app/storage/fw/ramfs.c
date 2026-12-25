#include "core.h"
#include "vfs.h"

typedef struct {
    Info meta;
    unsigned parent;
    unsigned char blocks[FILE_MAX_S1/BLOCK];
} Node;
static Node node[NODES];
static unsigned char allocated[BLOCKS];
static Space free_space;
/* Never expose data beyond the current size. No holes or need to clear 64 KiB on reset. */
#ifndef HOST
__attribute__((section(".pool"),aligned(256)))
#endif
static unsigned char pool[BLOCKS][BLOCK];

static unsigned count(unsigned size){return (size+BLOCK-1)/BLOCK;}
static const Info *info(unsigned id){return &node[id].meta;}
static unsigned parent(unsigned id){return node[id].parent;}
static void move(unsigned id,unsigned p,const char *name){
    node[id].parent=p;assign(node[id].meta.name,name);
}
static int create(unsigned p,const char *name,unsigned type){
    for(unsigned i=0;i<NODES;i++)if(!node[i].meta.type){
        zero(&node[i],sizeof node[i]);
        node[i].meta.type=type;node[i].meta.id=i;move(i,p,name);
        free_space.free_nodes--;return (int)i;
    }
    return NO_SPACE;
}
void ramfs_format(void){
    for(unsigned j=0;j<NODES;j++){zero(node+j,sizeof(Node));console_poll();}
    zero(allocated,sizeof allocated);
    free_space.free_nodes=NODES;free_space.free_blocks=BLOCKS;
    create(0,"/",DIRECTORY);
}
static void resize(Node *f,unsigned size){
    unsigned old=count(f->meta.size),need=count(size);
    while(old>need){allocated[f->blocks[--old]]=0;free_space.free_blocks++;}
    for(unsigned i=0;old<need;i++)if(!allocated[i]){
        f->blocks[old++]=i;allocated[i]=1;free_space.free_blocks--;
    }
    f->meta.size=size;
}
static void remove_node(unsigned id){
    resize(&node[id],0);node[id].meta.type=0;free_space.free_nodes++;
}
static void transfer(Node *f,unsigned off,void *dst,const void *src,unsigned n){
    unsigned at=0;
    while(at<n){
        unsigned k=off%BLOCK,m=BLOCK-k;
        if(m>n-at)m=n-at;
        unsigned char *p=pool[f->blocks[off/BLOCK]]+k;
        if(dst)copy((unsigned char *)dst+at,p,m);
        else copy(p,(const unsigned char *)src+at,m);
        at+=m;off+=m;
    }
}
static int read_data(unsigned id,unsigned off,void *dst,unsigned n){
    Node *f=&node[id];
    if(off>=f->meta.size)return 0;
    if(n>f->meta.size-off)n=f->meta.size-off;
    transfer(f,off,dst,0,n);return (int)n;
}
static int write_data(unsigned id,unsigned off,const void *src,unsigned n,int replace){
    Node *f=&node[id];
    if(off>f->meta.size)return INVALID;
    if(n>FILE_MAX_S1-off)return TOO_BIG;
    unsigned size=off+n;
    if(!replace && size<f->meta.size)size=f->meta.size;
    if(count(size)>count(f->meta.size)+free_space.free_blocks)return NO_SPACE;
    resize(f,size);
    transfer(f,off,0,src,n);return (int)n;
}
static void space(Space *s){*s=free_space;}
const Backend ramfs={info,parent,create,remove_node,move,read_data,write_data,space};
int ramfs_check(void){
    unsigned char seen[BLOCKS]={0};unsigned nodes=0,blocks=0;
    for(unsigned i=0;i<NODES;i++)if(node[i].meta.type){
        console_poll();nodes++;
        if(node[i].meta.id!=i || node[i].meta.size>FILE_MAX_S1)return 0;
        if(node[i].meta.type==DIRECTORY && node[i].meta.size)return 0;
        unsigned p=i;
        for(int j=0;p;j++){
            if(j==NODES || node[p].parent>=NODES)return 0;
            if(!(j&7))console_poll();
            p=node[p].parent;
            if(node[p].meta.type!=DIRECTORY)return 0;
        }
        for(unsigned j=0;j<count(node[i].meta.size);j++){
            unsigned b=node[i].blocks[j];if(seen[b]++)return 0;
            blocks++;
        }
    }
    for(unsigned i=0;i<BLOCKS;i++)if(allocated[i]!=seen[i])return 0;
    return blocks+free_space.free_blocks==BLOCKS && nodes+free_space.free_nodes==NODES;
}
