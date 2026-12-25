#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "runtime.h"
#include "lab.c"
volatile unsigned __demo_floor[16];
void console_put(const char*s){(void)s;}
void c_newline(void){}
void c_poll(void){}
void c_hex(unsigned a){(void)a;}
void c_putint(int a){(void)a;}
static Model m;
static Saved s;
static Editor e;
static Ui u;
static FILE *stream;
static unsigned entries,max_entries,frames;
void gpu(unsigned a,unsigned d){
    if(a==56)entries++;
    if(stream){fwrite(&a,4,1,stream);fwrite(&d,4,1,stream);}
}
static void render(const char *fmt,...){
    char name[128],path[160];va_list args;
    va_start(args,fmt);vsnprintf(name,sizeof name,fmt,args);va_end(args);
    snprintf(path,sizeof path,"out/viz/%s.gpu",name);
    stream=fopen(path,"wb");assert(stream);
    entries=0;paint(&m,&u,&e,&s);fclose(stream);stream=NULL;
    if(entries>max_entries)max_entries=entries;
    frames++;assert(entries<=256 && !m.errors);
}
static void start(unsigned f){
    u=(Ui){.focus=f,.speed=1,.mode=RUN,.blink=1};
    reset_model(&m,f==TESTS?0:f,&s);
}
static void next(void){advance_model(&m);assert(!m.errors);u.elapsed+=period(&u)*1000/60;}
static void type(unsigned id,const char* v){
    load_edit(&e,id,&s);edit_key(&e,id,'c');
    while(*v)edit_key(&e,id,*v++);
    assert(e.len<=CAP && !e.text[e.len]);
}
static void invalid(unsigned id,const char *str,unsigned err){
    Saved prev=s;type(id,str);
    assert(!commit_edit(&e,id,&s) && e.error==err && !memcmp(&s,&prev,sizeof s));
    u.focus=id;u.mode=EDIT;render("err%u_%u%s",id,err,!strcmp(str,"-1")?"neg":!strcmp(str,"1,")?"tail":"");
    printf("reject %u %s -> %s\n",id,str,reasons[e.error]);
}
static void inputs(void){
    for(unsigned id=0;id<2;id++){
        start(id);u.mode=EDIT;load_edit(&e,id,&s);render("edit%u",id);
        invalid(id,"",EMPTY);invalid(id,"7a",BAD_CHAR);
        for(int i=0;i<16;i++){
            u.px=35+(i%4)*185;u.py=304+(i/4)*57;
            assert(point(&u,1)==(id && (i==11||i==12)?-1:keymap[i]));
            assert(point(&u,2)==ESC && point(&u,0)==-1);
            u.px+=175;assert(point(&u,1)==-1);
        }
    }
    invalid(1,"-1",BAD_TARGET);invalid(1,"100",BAD_TARGET);
    edit_key(&e,1,8);assert(commit_edit(&e,1,&s) && s.target==10);
    invalid(0,"1",TOO_FEW);invalid(0,"2,-",BAD_SIGN);invalid(0,"1,,2",EMPTY_ITEM);
    invalid(0,"-1000,1",BAD_VALUE);invalid(0,"1,",EMPTY_ITEM);
    char buf[170];for(int i=0;i<33;i++)sprintf(buf+2*i,"%s",i==32?"1":"1 ");
    invalid(0,buf,TOO_MANY);
    for(int i=0;i<32;i++)sprintf(buf+5*i,"%s",i==31?"-999":"-999 ");
    type(0,buf);assert(e.len==CAP && commit_edit(&e,0,&s));u.mouse=1;render("maxedit");
    strcat(buf,"0");invalid(0,buf,TOO_LONG);
    edit_key(&e,0,8);assert(commit_edit(&e,0,&s) && s.numbers.a[31]==-99);
    init_saved(&s);
}
int main(int argc,char **argv){
    init_saved(&s);
    if(argc==7){
        unsigned id=atoi(argv[1]),step=atoi(argv[3]);
        if(id<=FIB){type(id,argv[2]);assert(commit_edit(&e,id,&s));}
        else if(id>=FIRE){int *p=s.param[id-FIRE].v;assert(sscanf(argv[2],"%d,%d,%d",p,p+1,p+2)==3);}
        start(id);while(!m.done && m.step<step)next();
        u.paused=atoi(argv[4]);u.speed=atoi(argv[5]);render("%s",argv[6]);
        printf("%u %08x\n",m.step,m.signature);return 0;
    }
    assert(hello() && sorting() && fibonacci() && crc_demo());
    printf("PASS four internal C regressions, benchmark %08x\n",crc_repeat(128));
    inputs();
    for(unsigned i=0;i<=TESTS;i++){
        start(i);u.mode=MENU;render("menu%u",i);
        if(i==TESTS)break;
        if(i==STARS){m.p.v[1]=128;u.mouse=1;u.px=110;u.py=415;}
        for(unsigned j=0;j<12;j++)next();
        u.idle=1;render("idle%u",i);
    }
    FILE *ev=fopen("outputs/events.csv","w");assert(ev);
    fprintf(ev,"case,step,signature,pair,left,right,exchange,last,swaps,values...\n");
    FILE *file=fopen("outputs/arrays.txt","r");assert(file);
    char line[200];unsigned test=0;
    while(fgets(line,sizeof line,file)){
        line[strcspn(line,"\r\n")]=0;
        type(SORT,line);assert(commit_edit(&e,SORT,&s));
        Numbers original=s.numbers;
        start(SORT);
        for(;;){
            fprintf(ev,"%u,%u,%08x,%u,%d,%d,%u,%u,%u",test,m.step,m.signature,m.pair,m.left,m.right,m.exchanged,m.last,m.swaps);
            for(unsigned k=0;k<m.n;k++)fprintf(ev,",%d",m.a[k]);
            fputc('\n',ev);
            if(test<6)render("sort%u_%03u",test,m.step);
            if(m.done)break;
            next();
        }
        assert(!memcmp(&original,&s.numbers,sizeof original));test++;
    }
    assert(test>=108);fclose(file);fclose(ev);
    ev=fopen("outputs/fib.csv","w");assert(ev);
    for(unsigned n=0;n<=99;n++){
        snprintf(line,sizeof line,"%u",n);type(FIB,line);assert(commit_edit(&e,FIB,&s));start(FIB);
        for(;;){
            fprintf(ev,"%u,%u,%08x",n,m.step,m.signature);
            for(unsigned i=m.step>4?m.step-4:0;i<=m.step;i++){
                char t[25];decimal_big(m.data.terms+i%5,t);fprintf(ev,",%s",t);
            }
            fputc('\n',ev);
            if(n<3||n==10||n==24||n==46||n==47||n==99)render("fib%u_%02u",n,m.step);
            if(m.done)break;
            next();
        }
        assert(m.step==n);
    }
    fclose(ev);ev=fopen("outputs/letters.csv","w");assert(ev);start(HELLO);
    for(;;){
        Letter *l=&m.data.page;
        fprintf(ev,"%u,%08x,%u,%u,%s\n",m.step,m.signature,l->word,l->offset,l->printed);
        render("hello%02u",m.step);
        if(m.done)break;
        next();
    }
    fclose(ev);
    ev=fopen("outputs/fields.csv","w");assert(ev);
    for(unsigned id=FIRE;id<=STARS;id++)for(int j=0;j<3;j++)for(int a=0;a<3;a++){
        init_saved(&s);
        const Spec *p=&knobs[id-FIRE][j];
        int med=p->lo+(p->hi-p->lo)/(2*p->inc)*p->inc;
        s.param[id-FIRE].v[j]=a==0?p->lo:a==1?med:p->hi;
        start(id);u.row=j;
        for(;;){
            fprintf(ev,"%u,%d,%d,%d,%d,%d,%u,%08x,%u\n",id,j,a,m.p.v[0],m.p.v[1],m.p.v[2],m.step,m.signature,m.rng);
            if(m.step==80)break;
            next();
        }
        render("gen%u_%d_%d",id,j,a);
    }
    fclose(ev);
    for(unsigned id=FIRE;id<=STARS;id++){
        init_saved(&s);start(id);
        for(;m.step<=104;next())if(m.step>=57)render("anim%u_%03u",id,m.step);
    }
    init_saved(&s);start(STARS);
    for(unsigned j=0;j<40;j++){
        m.p.v[1]=j%2?32:128;next();assert(m.active==(unsigned)m.p.v[1]);
        Star empty={0};for(unsigned k=m.active;k<128;k++)assert(!memcmp(&empty,m.data.star+k,sizeof empty));
    }
    printf("PASS cases=%u frames=%u max_commands=%u model=%zu workspace=%zu editor=%zu\n",test,frames,max_entries,sizeof m,sizeof work,sizeof e);
    return 0;
}
