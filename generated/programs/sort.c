// sort.c  |  RV32I  |  lab_model.h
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
