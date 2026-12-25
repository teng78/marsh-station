// hello.c  |  RV32I  |  hello.c
unsigned hello(void){
    static const char *const words[]={"hello","from","RV32I","C"};
    Letter local={0},*p=target?target:&local;
    while(p->word<4){
        char c=words[p->word][p->offset];
        if(c)p->offset++;
        else {p->word++;p->offset=0;if(p->word==4)break;c=' ';}
        char token[]={c,0};
        c_putstr(token);
        if(!target)p->n++;
        if(!words[p->word][p->offset] && p->word==3)p->word=4;
        if(target)break;
    }
    if(!target)c_newline();
    return p->word==4 && p->n==18;
}
