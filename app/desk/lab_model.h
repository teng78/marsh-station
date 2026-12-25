#pragma once
#include "lab_input.h"
#include "letter.h"
typedef struct {unsigned char d[24];} Big;
typedef struct {unsigned x,y,v,life,glow;} Star;
typedef struct {
    unsigned id,rng,step,signature,errors,done;
    unsigned n,i,last,pair,exchanged,swaps;
    int a[BARS],lo,hi,left,right;
    Params p;
    unsigned pulse,active;
    union {
        short grid[2][W*H];
        Star star[POINTS];
        Big terms[5];
        Letter page;
    } data;

} Model;
_Static_assert(sizeof(unsigned)==4 && sizeof(short)==2 && W*H==4608,"surface ABI");
static inline unsigned rand32(Model *m){
    unsigned x=m->rng;
    x^=x<<13;x^=x>>17;x^=x<<5;
    return m->rng=x;
}
static inline unsigned mix(unsigned h,unsigned v){return ((h<<5)|(h>>27))^v;}
static void fingerprint_sort(Model *m){
    unsigned hash=m->swaps;
    for(unsigned j=0;j<m->n;j++)hash=mix(hash,m->a[j]+j*64u);
    m->signature=hash;
}
static __attribute__((noinline,optimize("O2"))) void bubble(Model *m){
    if(m->done)return;
    unsigned i=m->i;
    if(i>=m->last || m->last>=m->n || m->n>BARS){m->errors++;m->done=1;return;}
    int a=m->a[i],b=m->a[i+1];
    m->left=a;m->right=b;
    m->pair=i;m->exchanged=a>b;
    if(a>b){m->a[i]=b;m->a[i+1]=a;m->swaps++;}
    m->step++;
    if(++m->i==m->last){
        m->i=0;
        if(--m->last==0){
            for(i=1;i<m->n;i++)m->errors+=m->a[i-1]>m->a[i];
            m->done=1;
        }
    }
    fingerprint_sort(m);
}
static void birth(Model *m,Star *s,unsigned first){
    unsigned r=rand32(m);
    s->x=first?((r&1023)*11):11263;
    s->y=((r>>10)&511)*11;
    s->v=12+((r>>19)&63);
    s->life=112+(r>>25);s->glow=0;
}
static __attribute__((noinline,optimize("O2"))) void starlight(Model *m){
    unsigned hash=0;
    unsigned count=m->p.v[1];
    if(count>POINTS || count<32){m->errors++;return;}
    while(m->active<count)birth(m,m->data.star+m->active++,1);
    while(m->active>count){
        Star *z=m->data.star+(--m->active);
        z->x=z->y=z->v=z->life=z->glow=0;
    }
    for(unsigned j=0;j<count;j++){
        Star *s=m->data.star+j;
        unsigned dx=(s->v*(unsigned)m->p.v[0])>>1;
        if(s->x<dx || !--s->life)birth(m,s,0);
        else{
            s->x-=dx;
            s->y+=dx>>2;
            if(s->y>=5632)s->y-=5632;
        }
        unsigned wave=s->life&31;
        if(wave>15)wave=31-wave;
        s->glow=(s->v+wave*(unsigned)m->p.v[2])>>3;
        if(s->glow>15)s->glow=15;
        hash=mix(hash,(s->x<<16)|s->y);
        hash=mix(hash,(s->glow<<16)|(s->life<<8)|s->v);
    }
    m->signature=hash;
}
typedef unsigned __attribute__((may_alias)) Pair;
/* Consecutive unsigned temperatures in bits 0..7,16..23.
   The maximum weighted sum in either half is 1020. */
static __attribute__((noinline,optimize("O3"))) void fire_step(Model *m){
    short *p=m->data.grid[0];
    unsigned hash=0;
    int fuel=m->p.v[1],t=m->step&127;
    short *bed=p+(H-1)*W;
    for(int x=0;x<W;x++)bed[x]=0;
    // Six local maxima. A cool gap can close as neighbouring sources drift.
    for(int i=0;i<6;i++){
        unsigned r=rand32(m);
        int phase=((t<<(i&1))+i*47)&127;
        int wave=phase<64?phase:127-phase;
        int sway=(t*3+i*23)&127;
        int x0=8+16*i+((sway<64?sway:127-sway)>>3)-4+(int)(r&1);
        int peak=19+22*fuel+2*wave+(int)((r>>4)&31);
        int slope=39-2*fuel;
        for(int dx=-12;dx<=12;dx++){
            int x=x0+dx;
            if((unsigned)x>=W)continue;
            int edge=(dx<0?-dx:dx)-(fuel>>1);
            int value=peak-(edge>0?edge*slope:0);
            if(value>bed[x])bed[x]=value>255?255:value;
        }
    }
    int wind=m->p.v[0];

    for(unsigned y=0;y<H-1;y++){
        unsigned cool=((m->p.v[2]+(y&1))>>1)*0x10001u;
        Pair *out=(Pair *)(p+y*W),*src=out+W/2;
        unsigned prev=src[W/2-1],mid=src[0],noise=rand32(m);
        for(unsigned i=0;i<W/2;i++){
            unsigned next=src[i+1==W/2?0:i+1];
            unsigned left=(prev>>16)|(mid<<16),right=(mid>>16)|(next<<16);
            unsigned sum=wind>0?prev+2*left+mid:wind<0?mid+2*right+next:left+2*mid+right;
            unsigned avg=(sum>>2)&0xff00ffu;
            unsigned d=(avg|0x1000100u)-cool-(noise&0x30003u);
            unsigned ok=d&0x1000100u;
            unsigned pair=d&(ok-(ok>>8));
            out[i]=pair;
            hash=mix(hash,pair);
            noise=(noise<<5)|(noise>>27);
            prev=mid;mid=next;
        }
    }
    for(unsigned i=0;i<W/2;i++)hash=mix(hash,((Pair*)(p+(H-1)*W))[i]);
    m->signature=hash;
}
/* Pinned rim. Read the previous height before overwriting it.
   Fixed point four-neighbour leapfrog with symmetric loss. */
static __attribute__((noinline,optimize("O3"))) void water_step(Model *m){
    short *restrict p=m->data.grid[m->step&1],*restrict q=m->data.grid[1-(m->step&1)];
    unsigned mask=(1u<<(6-m->p.v[1]))-1,shift=6-m->p.v[0];
    if(!(m->step&mask) || m->pulse){
        unsigned r=rand32(m);
        short *spot=p+(7+((r>>8)&31))*W+8+(r&63)+((r>>16)&15);
        for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++){
            int w=9-i*i-j*j;
            spot[j*W+i]=m->p.v[2]*w*28;
        }
        m->pulse=0;
    }
    unsigned hash=0;
    int bias=(1<<shift)-1;
    for(unsigned y=1;y<H-1;y++){
        short *a=p+y*W,*b=q+y*W;
        int left=0,mid=a[1];
        for(int x=1;x<W-1;x++){
            int right=a[x+1];
            int z=((left+right+a[x-W]+a[x+W])>>1)-b[x];
            int v=z-((z+(z<0?0:bias))>>shift);
            if((unsigned)(v+2047)>4094)v=v<0?-2047:2047;
            b[x]=v;hash=mix(hash,(unsigned)v);
            left=mid;mid=right;
        }
    }
    m->signature=hash;
}
