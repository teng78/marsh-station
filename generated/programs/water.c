// water.c  |  RV32I  |  lab_model.h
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
