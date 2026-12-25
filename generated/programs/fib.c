// fib.c  |  RV32I  |  lab_steps.h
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
