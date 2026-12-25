#include "io.h"
#include "nav.h"
#include "lab_paint.h"
#define TICKS IO(0x803000)
#define FRAME IO(G_BASE+G_FRAME)
typedef struct {
    unsigned char visited,launch;
    unsigned focus;
    int x,y;
    unsigned low[16];
    Saved s;
    Editor e;
    Model m;
    unsigned high[16];
} Workspace;
static Workspace work __attribute__((section(".viz"),aligned(64)));
_Static_assert(sizeof(Workspace)<=32768,"TCM");
extern volatile unsigned __demo_floor[];
static int clamp(int a,int max){return a<0?0:a>max?max:a;}
void lab_setup(void){
    work.visited=work.launch=0;work.focus=0;work.x=220;work.y=130;
    init_saved(&work.s);
    for(unsigned j=0;j<16;j++)work.low[j]=work.high[j]=0x43505200u+j;
}
static unsigned safe(const Model *m,const Ui *u){
    if(u->focus>TESTS || u->speed>2 || u->row>2 || m->id>STARS || m->errors)return 0;
    for(unsigned j=0;j<16;j++)
        if(work.low[j]!=0x43505200u+j || work.high[j]!=0x43505200u+j ||
           (u->mode<TOUR_LAB && __demo_floor[j]!=0x4c414200u+j))return 0;
    return 1;
}
static int point(Ui *u,unsigned b){
    int x=u->px,y=u->py;
    if(b&2)return ESC;
    if(u->mode==MENU){
        if(x>=30 && x<374)
            for(int i=0;i<7;i++)if((unsigned)(y-90-i*62)<56)return b&1?'1'+i:150+i;
        if((b&1) && x>=395 && x<770 && y>=90 && y<518)return ENTER;
        return -1;
    }
    if(u->mode==RUN && (b&4))return 'r';
    if(!(b&1))return -1;
    if(u->mode==EDIT){
        for(int i=0;i<16;i++)
            if((unsigned)(x-35-185*(i%4))<175 && (unsigned)(y-304-57*(i/4))<50){
                if(u->focus==FIB && (i==11 || i==12))return -1;
                return keymap[i];
            }
        return -1;
    }
    if(y>=540 && y<588 && x>=32 && x<767 && (x-32)%186<177){
        int i=(x-32)/186;
        return !i?' ':i==1?'r':i==3?ESC:u->focus>=FIRE?'t':u->focus==HELLO?K_RIGHT:'e';
    }
    if(u->focus>=FIRE && x>=35 && x<765){
        for(int i=0;i<3;i++)if((unsigned)(y-365-i*47)<42){
            u->row=i;
            return x>=504 && x<565?'-':x>=699 && x<760?'+':-1;
        }
        if(x>=144 && x<656 && y>=88 && y<344){
            if(u->focus==WATER)return 'd';
            if(u->focus==FIRE)return x<400?'a':'d';
        }
    }else if(u->focus<=HELLO && y>=110 && y<500)return K_RIGHT;
    if(u->focus<=HELLO && y>=500 && y<535 && x>=160 && x<350)return 'v';
    return -1;
}
static int lab_input(Ui *u,unsigned *motion){
    *motion=0;
    if(!u->mouse)return read_key();
    HID=1;
    unsigned d=MOTION,b=(HID>>4)&7;
    u->px=clamp(u->px+2*(short)d,790);
    u->py=clamp(u->py-2*(short)(d>>16),590);
    *motion=d!=0 || b!=0;
    return *motion?point(u,b):-1;
}
static void adjust(Ui *u,int k){
    unsigned f=u->focus;
    if(k==K_UP||k=='w')u->row=u->row?u->row-1:2;
    if(k==K_DOWN||k=='s')u->row=u->row<2?u->row+1:0;
    if(f==FIRE && (k=='a'||k=='d')){u->row=0;k=k=='a'?'-':'+';}
    if(f==WATER && k=='d')work.m.pulse=1;
    int *v=work.s.param[f-FIRE].v+u->row;
    const Spec *p=&knobs[f-FIRE][u->row];
    if((k==K_LEFT||k=='-') && *v>p->lo)*v-=p->inc;
    if((k==K_RIGHT||k=='+'||k=='=') && *v<p->hi)*v+=p->inc;
}
static unsigned sat(unsigned cycles,unsigned max){
    unsigned n=cycles>>10;
    return n>max?max:n;
}
static unsigned period(const Ui *u){
    if(u->mode==MENU)return u->focus>=FIRE?4:7;
    if(u->focus>=FIRE)return 2;
    return (u->focus==HELLO?16u:12u)>>u->speed;
}
/* A file launch bypasses the picker once. The next normal entry keeps its
 * previous menu focus, pointer and intro. Parameters still belong to the lab. */
void lab_direct(unsigned id){work.launch=id+1;}
/* Poll the shared input FIFO even while a frame is being rasterized.
 * Publish a page's telemetry only after the actual swap. No catch-up. */
unsigned visual(void){
    Ui u={work.x,work.y,work.focus,mouse_id(HID&7),MENU,0,0,1,work.visited?0:4,0,0,1};
    Model *m=&work.m;
    Editor *e=&work.e;Saved *s=&work.s;
    unsigned direct=work.launch;
    work.launch=0;
    if(direct){u.focus=direct-1;u.mode=RUN;u.intro=0;}
    else work.visited=1;
    unsigned last=FRAME,tick=last,dirty=1,reset=1,request=0,single=0;
    unsigned stamp=0,pending=0,start=0,cost=0,submit=0,signature=0,ms=MSEC;
    for(;;){
        unsigned motion,now=FRAME;
        int k=lab_input(&u,&motion);
        if(k>='A' && k<='Z')k+=32;
        if(!request && (k>=0 || motion)){
            last=now;dirty=1;
            if(u.idle){u.idle=0;reset=1;}
            u.intro=0;
            if(u.mode==MENU){
                unsigned old=u.focus;
                if(k==ESC)request=1;
                if(k==K_UP||k==K_LEFT||k=='w'||k=='a')u.focus=old?old-1:TESTS;
                if(k==K_DOWN||k==K_RIGHT||k=='s'||k=='d')u.focus=old==TESTS?0:old+1;
                if(k>=150 && k<157)u.focus=k-150;
                if(k>='1' && k<='7'){u.focus=k-'1';k=ENTER;}
                if(u.focus!=old)reset=1;
                if(k==ENTER){
                    if(u.focus==TESTS)request=2;
                    else{
                        reset=1;u.speed=1;u.row=0;
                        u.mode=u.focus<=FIB?EDIT:RUN;
                        if(u.mode==EDIT)load_edit(e,u.focus,s);
                    }
                }
            }else if(k==ESC){
                if(direct)request=1;
                else{u.mode=MENU;u.paused=single=0;reset=1;}
            }else if(u.mode==EDIT){
                if(k==ENTER){
                    if(commit_edit(e,u.focus,s)){u.mode=RUN;reset=1;u.paused=0;}
                }else edit_key(e,u.focus,k);
            }else if(k==' ' && !m->done){
                u.paused^=1;tick=now;ms=MSEC;
            }else if(k=='r'||(k=='t' && u.focus>=FIRE)){
                if(k=='t')defaults(s->param+u.focus-FIRE,u.focus);
                reset=1;u.paused=single=0;
            }else if(u.focus>=FIRE)adjust(&u,k);
            else if(k=='e' && u.focus<=FIB){
                load_edit(e,u.focus,s);u.mode=EDIT;u.paused=single=0;
            }else if(k==K_RIGHT && !m->done){u.paused=1;if(single<32)single++;}
            else if(k=='v')u.speed=(u.speed+1)%3;
            else if(k=='+'||k=='='){if(u.speed<2)u.speed++;}
            else if(k=='-'){if(u.speed)u.speed--;}
        }
        unsigned status=IO(G_BASE+G_STATUS);
        if(status&G_ERROR)return 2;
        /* A submitted surface is a complete copy in GPU RAM. While that
         * surface waits for vertical blanking, the CPU can advance Water
         * in TCM on its normal second frame. Keep old page metadata intact
         * until the flip. Never queue more than one step or touch the GPU
         * command list while it is owned by the renderer. */
        unsigned overlap=(status&G_BUSY) && pending && !reset && !request &&
            u.mode==RUN && u.focus==WATER && m->id==WATER && !u.paused &&
            now-tick>=period(&u);
        unsigned ahead=0;
        if(status&G_BUSY){
            if(!overlap)continue;
            unsigned begin=TICKS;
            m->p=s->param[WATER-FIRE];
            u.elapsed+=MSEC-ms;ms=MSEC;advance_model(m);tick=now;
            ahead=TICKS-begin;
            do{
                status=IO(G_BASE+G_STATUS);
                if((status&G_ERROR) || TICKS-start>5000000u)return 2;
            }while(status&G_BUSY);
        }
        if(pending){
            unsigned wait=TICKS-start;
            gpu(64,signature);
            gpu(68,(sat(cost,2047)<<21)|(sat(submit,1023)<<11)|sat(wait,2047));
            LED=stamp;pending=0;
        }
        if(request){
            if(!direct){work.focus=u.focus;work.x=u.px;work.y=u.py;}
            for(unsigned j=0;j<sizeof(*m)/4;j++)((volatile unsigned*)m)[j]=0;
            return request-1;
        }
        if(u.mode==MENU && u.focus<TESTS && !u.idle && now-last>=90){u.idle=1;tick=now;dirty=1;}
        unsigned go=(u.mode==RUN || u.idle) && !u.paused && now-tick>=period(&u);
        if(u.mode==RUN && u.focus==HELLO && !m->done && !u.paused && u.blink!=((now>>2)&1)){
            u.blink^=1;dirty=1;
        }
        if(!overlap && !reset && !dirty && !single && (!go || (m->done && !u.idle)))continue;
        unsigned t=TICKS;
        if(reset || (m->done && u.idle && go)){
            reset_model(m,u.focus<TESTS?u.focus:SORT,s);reset=0;tick=now;ms=MSEC;u.elapsed=0;
        }else if(single || go){
            if(m->id>=FIRE)m->p=s->param[m->id-FIRE];
            if(!u.paused && !m->done)u.elapsed+=MSEC-ms;
            ms=MSEC;advance_model(m);tick=now;
            if(single)single--;
            if(m->done){u.paused=0;single=0;}
        }
        cost=overlap?ahead:TICKS-t;
        if(!safe(m,&u))return 2;
        t=TICKS;
        paint(m,&u,e,s);
        start=TICKS;submit=start-t;
        signature=m->signature;
        stamp=(m->step<<16)|(u.mode==RUN?0x610+16*u.focus+u.paused+2*m->done:
              u.intro?0x6a0+u.intro:0x600+u.focus+0x90*u.idle);
        if(u.mode==EDIT){
            stamp=(e->len<<16)|(0x670+16*u.focus+(e->error?8:0));signature=e->error;
            for(unsigned i=0;i<e->len;i++)signature=mix(signature,(unsigned)e->text[i]);
        }
        pending=1;dirty=u.intro>0;
        if(u.intro)u.intro--;
    }
}

#ifndef FIELD_HOST
#include "tour.h"
/* The show uses the main, guarded stack and a private input snapshot.
 * Only the scratch model is borrowed from the interactive lab in TCM. */
void lab_tour(unsigned id){
    if(id>TESTS){tour_fail();return;}
    Ui u={.focus=id,.mode=id==TESTS?TOUR_MENU:TOUR_LAB,.row=id==WATER,.blink=1};
    const unsigned duration=id==TESTS?5000:id==SORT?9000:7000;
    const unsigned period=id==SORT?14:id==FIB?12:id==HELLO?15:id==TESTS?6:2;
    Saved s;
    init_saved(&s);
    Model *m=&work.m;
    unsigned begin=MSEC,tick=FRAME,first=1,stop=0;
    unsigned stamp=0,signature=0,start=TICKS,cost=0,submit=0,prepared=0,next_cost=0;
    for(;;){
        if(!stop)stop=tour_poll();
        unsigned elapsed=MSEC-begin,now=FRAME;
        if(elapsed>=duration){
            if(!stop && id<=HELLO && !m->done)tour_fail();
            stop=1;
        }
        /* Previous surface data are already copied. As in visual(), allow
         * a single TCM step to overlap rasterization, never a GPU write. */
        if(!stop && !prepared && (first || now-tick>=period)){
            unsigned t=TICKS;
            tick=now;
            if(id==TESTS){
                unsigned pick=elapsed/720;
                if(first || u.focus!=pick){
                    u.focus=pick;first=0;
                    reset_model(m,pick==TESTS?SORT:pick,&s);
                }else if(pick<TESTS)advance_model(m);
            }else if(first){reset_model(m,id,&s);first=0;}
            else if(!m->done){
                if(id>=FIRE){
                    int phase=elapsed<2300?0:elapsed<4600?1:2;
                    const int setting[3][3]={{0,1,-1},{2,4,3},{2,4,1}};
                    m->p.v[u.row]=setting[id-FIRE][phase];
                    s.param[id-FIRE]=m->p;
                }
                u.elapsed=elapsed;
                advance_model(m);
            }
            if(!safe(m,&u)){tour_fail();stop=1;}
            next_cost=TICKS-t;prepared=1;
        }
        unsigned status=IO(G_BASE+G_STATUS);
        if((status&G_ERROR) || ((status&G_BUSY) && TICKS-start>5000000u)){
            tour_fail();return;
        }
        if(status&G_BUSY)continue;
        if(stamp){
            unsigned wait=TICKS-start;
            gpu(64,signature);
            gpu(68,(sat(cost,2047)<<21)|(sat(submit,1023)<<11)|sat(wait,2047));
            LED=stamp;stamp=0;
        }
        if(stop)return;
        if(!prepared)continue;
        prepared=0;
        unsigned t=TICKS;paint(m,&u,&work.e,&s);start=TICKS;
        cost=next_cost;submit=start-t;signature=m->signature;
        stamp=id==TESTS?0x600+u.focus:(m->step<<16)|(0x610+16*id+2*m->done);
    }
}
void menu_tour(void){lab_tour(TESTS);}
#endif
