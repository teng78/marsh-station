#include "runtime.h"
#include "letter.h"
static Letter *target;
extern void console_put(const char *);
void hello_bind(Letter *page){target=page;}
void c_putstr(const char *s){
    if(!target){console_put(s);return;}
    while(*s && target->n<18){
        target->printed[target->n++]=*s++;
        target->printed[target->n]=0;
    }
}
/* In text mode drain the source. In graphics mode consume exactly one
 * character, saving the word and byte offset across VBlanks. */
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
