#include "io.h"
#include "nav.h"
#include "dock.h"
#include "disk9.h"
enum {PLAIN,NEWFILE,MKDIR,DUPLICATE,DELETE_FILE,NAME_NOTE,CONFIRM};
enum {SHIFT=200,SAVE_NOTE,POINT,ROW=300,TAB=400};
typedef struct {
    unsigned now,was[15],sample[9],cursor;
    unsigned char history[9][32];
} Metrics;
typedef struct { unsigned left,value,fresh,op,error; } Maths;
typedef struct {
    int app,next,modal,pending,mx,my,mouse,tap,hot;
    int selected,nfiles,origin,shift,note_len,caret,dirty,first,keep_file,reader;
    unsigned frame;
    const char *message;
    char path[PATH_MAX_S1+1],name[NAME_MAX_S1+1],input[NAME_MAX_S1+1];
    Info rows[CHILDREN];
    int image,zoom,mirror;
    Maths math;
    Metrics monitor;
} Ui9;
static int clamp9(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static void hit(Ui9 *u,int x,int y,int w,int h,int key){
    if(u->tap && (unsigned)(u->mx-x)<(unsigned)w && (unsigned)(u->my-y)<(unsigned)h)u->hot=key;
}
static void button9(Ui9 *u,int x,int y,int w,int h,int key,const char *s,unsigned on){
    hit(u,x,y,w,h,key);
    if(u->mouse && (unsigned)(u->mx-x)<(unsigned)w && (unsigned)(u->my-y)<(unsigned)h)on=1;
    box(x,y,w,h,on?accent():0x235);
    center_text(x+w/2,y+(h-14)/2,2,on?DEEP:PEARL,s);
}
static void num9(int x,int y,unsigned z,unsigned color,unsigned n){
    char b[12];text(x,y,z,color,decimal(n,b+sizeof b));
}
static void bits9(int x,int y,unsigned n,unsigned shift){
    char buf[33];int count=32/shift;
    for(int j=0;j<count;j++){
        buf[count-1-j]="0123456789ABCDEF"[n&((1u<<shift)-1)];
        n>>=shift;
    }
    buf[count]=0;text(x,y,2,PEARL,buf);
}
static void footer9(const char *s){text(73,481,2,0xacf,s);}
static void go(Ui9 *u,int app){
    if(u->dirty){
        u->pending=app;
        u->modal=CONFIRM;
    }else u->next=app;
}
#include "notes9.h"
#include "widgets9.h"

static void start9(Ui9 *u,int app){
    u->app=app;u->next=0;u->modal=0;u->pending=0;
    u->message=0;u->reader=0;u->selected=0;u->origin=0;u->shift=0;
    if(app==FILES)refresh9(u);
    if(app==EDIT_NOTE){
        u->first=u->caret=u->dirty=0;
        if(!u->keep_file){if(same(u->path,"/programs"))vfs_chdir("/");u->name[0]=0;u->note_len=0;}
        u->keep_file=0;
    }
    if(app==STATS)zero(&u->monitor,sizeof u->monitor);
}
static void paint9(Ui9 *u,int stage){
    unsigned t=u->frame;
    wallpaper(t);
    int dx=stage*55,dy=stage*44;
    box(50+dx,33+dy,716-2*dx,486-2*dy,DEEP);
    box(42+dx,25+dy,716-2*dx,486-2*dy,NAVY);
    edge(42+dx,25+dy,716-2*dx,486-2*dy,stroke());
    box(46+dx,29+dy,708-2*dx,52,DEEP);
    box(63+dx,43+dy,5,23,accent());
    text(83+dx,44+dy,3,PEARL,apps[u->app-FILES]);
    if(!stage){
        text(475,48,2,accent(),"R12 / MARSH");
        button9(u,640,39,98,32,ESC,u->mouse?"BACK":"ESC X",0);
        if(u->modal)prompt9(u);
        else switch(u->app){
        case FILES:if(u->reader)note9(u);else files9(u);break;
        case EDIT_NOTE:note9(u);break;
        case CALC:calc9(u);break;
        case STATS:monitor9(u);break;
        case PREFS:settings9(u);break;
        case ALBUM:gallery9(u);break;
        }
    }
    if(u->message)center_text(390,49,2,HONEY,u->message);
#ifdef TOUR_RUNTIME
    if(tour_active()){swap();return;}
#endif
    dock(u->app);
    if(u->mouse)pointer(u->mx,u->my,t);
    swap();
}
static void event9(Ui9 *u,int k){
    if(k<0 || k==SKIP)return;
    u->message=0;
    if(u->modal){answer9(u,k);return;}
    if(k>=TAB && k<TAB+HOME){if(k-TAB!=u->app)go(u,k-TAB);return;}
    if(u->reader){
        if(k==ESC)u->reader=0;
        else if(k==K_UP || k==K_DOWN || k==K_LEFT || k==K_RIGHT || k==POINT)note_action(u,k);
        return;
    }
    if(k==ESC){go(u,HOME);return;}
    switch(u->app){
    case FILES:file_action(u,k);break;
    case EDIT_NOTE:note_action(u,k);break;
    case CALC:calculate9(&u->math,k);break;
    case STATS:
        if(k==K_LEFT || k==K_RIGHT || k==ENTER)
            u->selected=(u->selected+(k==K_LEFT?2:1))%3;
        break;
    case PREFS:change9(u,k);break;
    case ALBUM:album_action(u,k);break;
    }
}
#ifndef FIELD_HOST
static unsigned diagnostics9(const Ui9 *u){
    switch(u->app){
    case FILES:return u->reader?u->note_len:u->nfiles;
    case EDIT_NOTE:return u->note_len;
    case CALC:return u->math.value;
    case STATS:return ddr_status;
    case PREFS:return options.level|(options.wall<<4)|(options.theme<<8)|
                      (options.contrast<<12)|(options.still<<16);
    default:return u->image;
    }
}
static void ready9(void){
    unsigned status;
    do status=IO(G_BASE+G_STATUS);while(status&G_BUSY);
    if(status&G_ERROR)gpu(G_ABORT,G_CANCEL);
}
static void animate9(Ui9 *u,int opening){
    if(!options.still)for(int i=1;i<=4;i++){
        ready9();u->frame=IO(G_BASE+G_FRAME);
        paint9(u,opening?5-i:i);
    }
}
#ifdef TOUR_RUNTIME
void tools_tour(unsigned app){
    Options saved=options;
    Ui9 u={0};
    if(app==FILES && vfs_mount(&disk9,1)){tour_fail();return;}
    start9(&u,app);
    const char *seq=app==EDIT_NOTE?"Marsh Station\nRV32I + DDR2\nWelcome to the demo.":"128*32=";
    unsigned steps=0,limit=app==CALC?7500:app==ALBUM?12000:9000;
    unsigned start=MSEC;
    while(!tour_poll()){
        unsigned t=MSEC-start;
        if(t>=limit)break;
        unsigned status=IO(G_BASE+G_STATUS);
        if(status&G_ERROR){tour_fail();break;}
        if(status&G_BUSY)continue;
        u.frame=IO(G_BASE+G_FRAME);
        if(app==FILES){
            if(t<3000)u.selected=2;
            else{
                if(!steps){
                    if(vfs_chdir("/programs")){tour_fail();break;}
                    refresh9(&u);
                    if(u.nfiles!=PROGRAM_COUNT){tour_fail();break;}
                    steps=1;
                }
                u.selected=t<6000?0:3;
            }
        }else if(app==EDIT_NOTE || app==CALC){
            while(seq[steps] && t>=600+steps*(app==CALC?600:100)){
                event9(&u,seq[steps]);steps++;
            }
            if(app==CALC && !seq[steps] && u.math.value!=4096){tour_fail();break;}
        }else if(app==PREFS){
            u.selected=t>=4500;
            if(steps==0 && t>=2000){change9(&u,K_RIGHT);steps++;}
            if(steps==1 && t>=6100){change9(&u,K_RIGHT);steps++;}
        }else{
            u.image=t<4000?0:t<8000?41:45;
            u.zoom=t>=1800;
        }
        paint9(&u,0);gpu(64,diagnostics9(&u));
        LED=0x900+app*16;
    }
    if(app==FILES && vfs_unmount())tour_fail();
    options=saved;
}
void monitor_tour(void){
    Ui9 u={0};
    start9(&u,STATS);
    unsigned start=MSEC;
    while(!tour_poll()){
        unsigned elapsed=MSEC-start;
        if(elapsed>=12600)break;
        unsigned status=IO(G_BASE+G_STATUS);
        if(status&G_ERROR){tour_fail();break;}
        if(status&G_BUSY)continue;
        u.frame=IO(G_BASE+G_FRAME);
        u.selected=elapsed/4200;
        paint9(&u,0);
        gpu(64,ddr_status);
        LED=0x980;
    }
}
#endif
void workspace_run(unsigned app,int x,int y){
    Ui9 state={0},*u=&state;
    if(vfs_mount(&disk9,0))return;
    u->next=app;
    while(u->next!=HOME){
        start9(u,u->next);
        u->mouse=mouse_id(HID&7);
        u->mx=x*5/2;u->my=y*5/2;
        animate9(u,1);
        while(!u->next){
            ready9();
            u->frame=IO(G_BASE+G_FRAME);
            u->tap=0;u->hot=-1;
            int k=-1;
            u->mouse=mouse_id(HID&7);
            if(u->mouse){
                HID=1;
                unsigned d=MOTION,b=(HID>>4)&7;
                x=clamp9(x+(short)d,0,315);
                y=clamp9(y-(short)(d>>16),0,235);
                u->mx=x*5/2;u->my=y*5/2;
                if(b&2)k=ESC;
                else if(b&1){
                    int a=dock_at(u->mx,u->my);
                    if(a)k=TAB+a;
                    else u->tap=1;
                }
            }else k=read_key();
            paint9(u,0);
            gpu(64,diagnostics9(u));
            LED=0x900+u->app*16+u->modal;
            event9(u,k<0?u->hot:k);
        }
        animate9(u,0);
    }
    ready9();
    vfs_unmount();
}
#endif
