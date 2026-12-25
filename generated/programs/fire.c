// fire.c  |  RV32I  |  lab_model.h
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
