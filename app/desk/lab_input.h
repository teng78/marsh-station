#pragma once
enum {SORT,FIB,HELLO,FIRE,WATER,STARS,TESTS,BARS=32,POINTS=128,W=96,H=48,CAP=159};
enum {OK,EMPTY,BAD_SIGN,BAD_CHAR,EMPTY_ITEM,TOO_FEW,TOO_MANY,BAD_VALUE,BAD_TARGET,TOO_LONG};
typedef struct {int a[BARS];unsigned n;} Numbers;
typedef struct {int v[3];} Params;
typedef struct {const char *name;int lo,def,hi,inc;} Spec;
static const Spec knobs[3][3]={
 {{"WIND",-1,0,1,1},{"FUEL",1,5,9,1},{"COOLING",1,6,11,1}},
 {{"DAMPING",0,1,4,1},{"RAIN",0,2,4,1},{"POWER",1,5,7,1}},
 {{"SPEED",1,2,4,1},{"COUNT",32,96,128,16},{"SHIMMER",0,2,4,1}}
};
typedef struct {
    char text[CAP+1];
    unsigned len,error,selected;
    Numbers draft;
} Editor;
typedef struct {Numbers numbers;unsigned target;Params param[3];} Saved;
static const char *const initial[]={"12 -4 7 0 19 7 -9 3","24"};
static void defaults(Params *p,unsigned id){
    for(int i=0;i<3;i++)p->v[i]=knobs[id-FIRE][i].def;
}
static inline int digit(int k){return k>='0' && k<='9';}
static unsigned parse(const char *s,unsigned id,Numbers *out){
    out->n=0;
    if(!*s)return EMPTY;
    while(*s){
        if(out->n>=BARS)return TOO_MANY;
        if(*s==' '||*s==',')return EMPTY_ITEM;
        int neg=*s=='-';
        if(neg){if(id==FIB)return BAD_TARGET;if(!digit(*++s))return BAD_SIGN;}
        if(!digit(*s))return BAD_CHAR;
        int a=0;
        do {
            a=a*10+*s++-'0';
            if(a>(id==FIB?99:999))return id==FIB?BAD_TARGET:BAD_VALUE;
        }while(digit(*s));
        out->a[out->n++]=neg?-a:a;
        if(*s){
            if((*s!=' ' && *s!=',') || id==FIB)return BAD_CHAR;
            if(*s++==','){while(*s==' ')s++;}
            else while(*s==' ')s++;
            if(!*s)return EMPTY_ITEM;
        }
    }
    return id==SORT && out->n<2?TOO_FEW:OK;
}
static unsigned number(char *dst,int value){
    unsigned start=0,end=0;
    if(value<0){dst[end++]='-';value=-value;start++;}
    do {dst[end++]='0'+value%10;value/=10;}while(value);
    for(unsigned l=start,r=end-1;l<r;l++,r--){char c=dst[l];dst[l]=dst[r];dst[r]=c;}
    dst[end]=0;return end;
}
static void load_edit(Editor *e,unsigned id,const Saved *s){
    unsigned n=0;
    if(id==FIB)n=number(e->text,s->target);
    else for(unsigned i=0;i<s->numbers.n;i++){
        if(i)e->text[n++]=' ';
        n+=number(e->text+n,s->numbers.a[i]);
    }
    e->len=n;e->selected=1;e->error=parse(e->text,id,&e->draft);
}
static void edit_key(Editor *e,unsigned id,int k){
    if(k==8){if(e->len)e->len--;}
    else if(k=='c'||k=='C')e->len=0;
    else if(k=='t'||k=='T'){
        e->len=0;while(initial[id][e->len]){e->text[e->len]=initial[id][e->len];e->len++;}
    }else if(k>=32 && k<127){
        if(e->selected)e->len=0;
        if(e->len==CAP){e->error=TOO_LONG;return;}
        e->text[e->len++]=(char)k;
    }else return;
    e->text[e->len]=0;e->selected=0;
    e->error=parse(e->text,id,&e->draft);
}
static unsigned commit_edit(Editor *e,unsigned id,Saved *s){
    if(e->error==TOO_LONG)return 0;
    e->error=parse(e->text,id,&e->draft);
    if(e->error)return 0;
    if(id==FIB)s->target=e->draft.a[0];else s->numbers=e->draft;
    return 1;
}
