// stars.c  |  RV32I  |  lab_model.h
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
