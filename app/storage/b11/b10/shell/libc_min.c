#include "core.h"
int same(const char *a,const char *b){
    while(*a && *a==*b){a++;b++;}
    return *a==*b;
}
unsigned len(const char *p){const char *q=p;while(*q)q++;return q-p;}
void copy(void *to,const void *from,unsigned n){
    unsigned char *d=to;const unsigned char *s=from;
    while(n--)*d++=*s++;
}
void assign(char *to,const char *from){do{*to++=*from;}while(*from++);}
void zero(void *to,unsigned n){unsigned char *p=to;while(n--)*p++=0;}
char *decimal(unsigned v,char *end){
    *--end=0;
    do{
        unsigned q=0,r=0;
        for(int i=31;i>=0;i--){
            r=2*r+((v>>i)&1);
            if(r>=10){q|=1u<<i;r-=10;}
        }
        *--end='0'+r;v=q;
    }while(v);
    return end;
}
#ifndef HOST
void *memcpy(void *d,const void *s,unsigned n){copy(d,s,n);return d;}
void *memset(void *d,int a,unsigned n){unsigned char *p=d;while(n--)*p++=a;return d;}
unsigned __mulsi3(unsigned a,unsigned b){
    unsigned r=0;
    while(b){if(b&1)r+=a;b>>=1;a<<=1;}
    return r;
}
#endif
