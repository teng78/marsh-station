/* The CPU owns the complete show. All deadlines use the free-running
 * millisecond register. No UART commands, video files or reset between acts. */
#include "io.h"
#include "tour.h"
#include "station.h"
extern void select_owner(unsigned), leave_owner(void);
extern unsigned __app_start[], __shell_end[], __game_start[], __game_end[];
extern unsigned __pool_start[], __pool_end[], __vfs_start[], __vfs_end[];
enum { DESK=1, ISA, TERMINAL, BROWSE, NOTE, MATH, MENU_LAB, SORTING, FIB_DEMO,
       HELLO_DEMO, FLAME_DEMO, RIPPLE, STARS_DEMO, CLASSIC, PREF, GALLERY, PLAY, GRAPHS };
static const unsigned lengths[]={0,6500,7000,16120,9000,9000,7500,5000,
                                 9000,7000,7000,7000,7000,7000,11000,9000,12000,16000,12600};
static void wipe(volatile unsigned *p,unsigned *end){while(p<end)*p++=0;}
typedef struct {
    unsigned stage,button,repeat,stop,start,last,ins,beats,flips,valid,kips,mb,fps;
} Tour;
static Tour run __attribute__((section(".viz"),aligned(64)));

void tour_init(void){run=(Tour){0};}
int tour_active(void){return run.stage;}
void tour_fail(void){run.stop=2;}
void tour_cancel(void){if(!run.stop)run.stop=1;}
int tour_poll(void){
    if(run.button!=TOUR_UP)tour_cancel();
    // Owner 1 uses the keyboard event port, including its own escape path.
    if(run.stage!=PLAY && read_key()==27)tour_cancel();
    if(MSEC-run.start>lengths[run.stage]+2500)tour_fail();
    return run.stop;
}
static void metrics(unsigned now,unsigned first){
    unsigned delta=now-run.last;
    if(!first && delta<250)return;
    unsigned ins=IO(0x500088),beats=IO(0x5000a4)+IO(0x5000a8),flips=IO(0x5000b8);
    if(!first){
        run.kips=(ins-run.ins)/delta;
        run.mb=((beats-run.beats)/delta)*16/1000;
        run.fps=(flips-run.flips)*1000/delta;
        run.valid=1;
    }
    run.last=now;run.ins=ins;run.beats=beats;run.flips=flips;
}
static void number12(int x,unsigned n){
    char s[11],*p=s+10;*p=0;
    if(!run.valid){text(x,574,2,PEARL,"--");return;}
    do{*--p='0'+n%10;n/=10;}while(n);
    text(x,574,2,PEARL,p);
}
void tour_overlay(void){
    unsigned now=MSEC,t=now-run.start,duration=lengths[run.stage];
    metrics(now,0);
    unsigned color=run.repeat?HONEY:JADE;
    box(0,558,800,42,DEEP);
    box(0,558,800,3,0x345);
    box(0,558,t>=duration?800:800*t/duration,3,color);
    text(16,574,2,color,run.repeat?"LOOP":"TOUR");
    char idx[6]={'0'+run.stage/10,'0'+run.stage%10,'/','1','8',0};
    text(73,574,2,color,idx);
    text(151,574,2,FOAM,"CPU");number12(198,run.kips);text(265,574,2,FOAM,"KIPS");
    text(348,574,2,FOAM,"DDR");number12(395,run.mb);text(452,574,2,FOAM,"MB/S");
    text(538,574,2,FOAM,"FPS");number12(586,run.fps);
    text(655,574,2,HONEY,mouse_id(HID&7)?"RIGHT EXIT":"ESC / BTNU");
}
static int drained(void){
    unsigned t=MSEC;
    while((IO(G_BASE)&G_BUSY) && MSEC-t<150){}
    unsigned status=IO(G_BASE);
    if(!(status&(G_BUSY|G_ERROR)))return 1;
    if(!(status&G_BUSY))gpu(G_ABORT,G_CANCEL);
    tour_fail();return 0;
}
static void intro(void){
    while(!tour_poll()){
        unsigned t=MSEC-run.start;
        if(t>=lengths[DESK])break;
        unsigned status=IO(G_BASE);
        if(status&G_ERROR){tour_fail();break;}
        if(status&G_BUSY)continue;
        unsigned shown=t<2000?t/500:4;
        unsigned focus=t<2000?(shown?shown-1:0):(t-2000)/1125;
        desk_paint(focus,shown,0,0,0,IO(G_BASE+G_FRAME),0);
        LED=0xb00+shown;
    }
}
void show_tour(unsigned button,unsigned loop){
    unsigned motion=options.still;
    options.still=0;
    tour_init();
    run.button=button;run.repeat=loop;
    HEAD=TAIL;
    do{
        for(unsigned n=DESK;n<=GRAPHS && !run.stop;n++){
            run.stage=n;
            // Never enter a new app with a half-built frame, stale game
            // state or a borrowed file-system mount.
            unsigned owner=(n==ISA || n==CLASSIC)?3:n==TERMINAL?2:n==PLAY?1:7;
            if(n==PLAY)wipe(__game_start,__game_end);
            if(n==TERMINAL)wipe(__app_start,__shell_end);
            if(n==BROWSE || n==TERMINAL)wipe(__vfs_start,__vfs_end);
            if(n!=DESK)select_owner(owner);
            // Hardware allows the pool only under the shell owner.
            if(n==TERMINAL)wipe(__pool_start,__pool_end);
            run.start=MSEC;run.valid=0;metrics(run.start,1);
            switch(n){
            case DESK:intro();break;
            case ISA:cpu_tour();break;
            case TERMINAL:shell_tour();break;
            case BROWSE:tools_tour(FILES);break;
            case NOTE:tools_tour(EDIT_NOTE);break;
            case MATH:tools_tour(CALC);break;
            case MENU_LAB:menu_tour();break;
            case CLASSIC:classic_tour();break;
            case PREF:tools_tour(PREFS);break;
            case GALLERY:tools_tour(ALBUM);break;
            case PLAY:game_tour();break;
            case GRAPHS:monitor_tour();break;
            default:lab_tour(n-SORTING);break;
            }
            drained();
            if(n!=DESK)leave_owner();
            if(owner==2 || owner==3)clear_text();
        }
    }while(!run.stop && loop);
    if(run.stop==2 && !(IO(G_BASE)&G_BUSY)){
        run.stage=0;
        view(0,0,0x40000000u|(DEEP<<16));
        center_text(400,252,4,CORAL,"TOUR CHECK FAILED");
        center_text(400,326,2,PEARL,"RETURNING TO DESKTOP");
        swap();LED=0xb0f;
        unsigned start=MSEC;
        while(MSEC-start<2200 && read_key()!=27){}
        drained();
    }
    options.still=motion;
    HEAD=TAIL;
    tour_init();
}
