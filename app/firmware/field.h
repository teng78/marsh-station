#pragma once
#include "gfx_map.h"
#ifdef FIELD_HOST
void gpu(unsigned reg,unsigned val);
#else
static inline void gpu(unsigned reg,unsigned val){*(volatile unsigned*)(G_BASE+reg)=val;}
#endif
enum {NIGHT=1<<16,SUNSET=1<<17,NAVY=0x123,DEEP=0x112,JADE=0x5db,FOAM=0xcef,
      PEARL=0xffe,HONEY=0xfd8,CORAL=0xf86,SLATE=0x347};
static inline void view(unsigned a,unsigned y,unsigned t){
    gpu(48,(a&4095u)|((y&4095u)<<16));gpu(52,t);
}
#ifdef TOUR_RUNTIME
#include "tour.h"
#endif
static inline void swap(void){
#ifdef TOUR_RUNTIME
    if(tour_active())tour_overlay();
#endif
    gpu(G_CMD,4);
}
static inline void draw(int x,int y,unsigned w,unsigned h,unsigned c,unsigned arg,unsigned op){
    if(x>=800 || y>=600 || x+(int)w<=0 || y+(int)h<=0 || !w || !h)return;
    gpu(4,((unsigned)y<<16)|(x&65535u));gpu(8,w|((c&63)<<10)|(h<<16)|((c>>6)<<26));gpu(12,arg);gpu(56,op);
}
static inline void box(int x,int y,int w,int h,unsigned c){draw(x,y,w,h,c,0,0);}
static inline void edge(int x,int y,int w,int h,unsigned c){
    box(x+3,y,w-6,2,c);box(x+3,y+h-2,w-6,2,c);box(x,y+2,2,h-4,c);box(x+w-2,y+2,2,h-4,c);
}
static inline void text(int x,int y,int z,unsigned c,const char *s){
    unsigned dx=(256+z/2)/z;
    while(*s){
        unsigned arg=0,n=0;
        while(n!=4 && *s){unsigned ch=(unsigned char)*s++;arg|=(ch>=32 && ch<=126?ch:63u)<<(8*n);n++;}
        draw(x,y,n*6*z,7*z,c,arg,1|(dx<<2));
        x+=24*z;
    }
}
static inline void center_text(int x,int y,int z,unsigned c,const char *s){
    int n=0;while(s[n])n++;
    text(x-(6*n-1)*z/2,y,z,c,s);
}
static inline void image(int x,int y,unsigned id,unsigned width,unsigned rows,unsigned flip,unsigned tone){
    // Q8 step, all boxes sample the 64-pixel atlas pitch.
    unsigned rate=16384u/width;
    draw(x,y,width,(width*rows)>>6,0,id|(flip<<6)|(tone<<7),2|(rate<<2));
}
static inline void spark(int x,int y,int z,unsigned c,unsigned type,unsigned alpha){
    draw(x-3*z,y-3*z,7*z,7*z,c,(alpha<<4)|type,3|(((256+z-1)/z)<<2));
}
