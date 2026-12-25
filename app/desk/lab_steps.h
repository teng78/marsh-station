#pragma once
#include "lab_model.h"
static unsigned decimal_big(const Big *a,char *s){
    int j=23;while(j && !a->d[j])j--;
    unsigned n=0;do{s[n++]='0'+a->d[j];}while(j--);
    s[n]=0;return n;
}
static __attribute__((noinline)) void fib_step(Model *m){
    unsigned k=++m->step;
    Big *ring=m->data.terms,*z=ring+k%5;
    if(k==1)z->d[0]=1;
    else{
        const Big *x=ring+(k-2)%5,*y=ring+(k-1)%5;
        unsigned carry=0;
        for(unsigned i=0;i<24;i++){
            unsigned d=x->d[i]+y->d[i]+carry;
            carry=d>=10;
            z->d[i]=d-(carry?10:0);
        }
        m->errors+=carry;
    }
    unsigned h=k;
    for(int i=23;i>=0;i--)h=mix(h,z->d[i]);
    m->signature=h;m->done=k==m->n;
}
static void advance_model(Model *m){
    if(m->done)return;
    if(m->id==SORT){bubble(m);return;}
    if(m->id==FIB){fib_step(m);return;}
    if(m->id==HELLO){
        Letter *l=&m->data.page;
        hello_bind(l);unsigned ok=hello();hello_bind(0);
        if(l->n!=m->step+1 || l->n>18){m->errors++;return;}
        m->step=l->n;m->signature=mix(m->signature,(unsigned)l->printed[l->n-1]);
        m->done=l->n==18;m->errors+=ok!=m->done;
        return;
    }
    if(m->id==FIRE)fire_step(m);
    else if(m->id==WATER)water_step(m);
    else starlight(m);
    m->step++;

}
static void reset_model(Model *m,unsigned id,const Saved *s){
    for(unsigned i=0;i<sizeof(*m)/4;i++)((unsigned*)m)[i]=0;
    m->id=id;
    if(id==SORT){
        m->n=s->numbers.n;
        if(m->n<2 || m->n>BARS){m->errors++;return;}
        m->last=m->n-1;m->pair=BARS;
        m->lo=m->hi=s->numbers.a[0];
        for(unsigned j=0;j<m->n;j++){
            int v=m->a[j]=s->numbers.a[j];
            if(v<m->lo)m->lo=v;
            if(v>m->hi)m->hi=v;
        }
        fingerprint_sort(m);
    }else if(id==FIB){
        m->n=s->target;m->done=m->n==0;
    }else if(id>=FIRE && id<=STARS){
        m->p=s->param[id-FIRE];m->rng=0x6d2b79f5u^65537u;
        advance_model(m);
    }
}
static void init_saved(Saved *s){
    s->target=24;
    parse(initial[SORT],SORT,&s->numbers);
    for(unsigned i=FIRE;i<=STARS;i++)defaults(s->param+i-FIRE,i);
}
