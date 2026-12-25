#include "io.h"
#include "nav.h"
#include "catalog.h"
#include "gfx_map.h"
extern unsigned __app_start[],__shell_end[],__pool_start[],__stack_base[],__pool_end[],__game_end[],__guard[],__desktop_end[],__demo_end[];
extern unsigned __game_start[];
extern void select_owner(unsigned);
extern void leave_owner(void);
extern void game_run(void);
extern void shell_run(void);
extern void programs(unsigned);
extern void recovered(unsigned);
#include "station.h"
extern void workspace_init(void),workspace_run(unsigned,int,int);
extern unsigned __vfs_start[],__vfs_end[];
static void settle(void){
    unsigned t=MSEC;
    while((IO(G_BASE+G_STATUS)&G_BUSY) && MSEC-t<90){}
}
extern void lab_setup(void);
extern void reset_classic(void);
static void guard_init(void);
static unsigned intact(void);
static unsigned desktop(unsigned focus,unsigned animate,int *x_saved,int *y_saved){
    Nav n={focus,animate?0:4,IO(G_BASE+G_FRAME)};
    int px=84+148*(focus&1),py=72+86*(focus>>1);
    if(focus==2){px=*x_saved;py=*y_saved;}
    unsigned stamp=0x313;
    unsigned wait=0,up=TOUR_UP;

    LED=0x313;
    for(;;){

        unsigned action=0,id=HID&7;

        if(mouse_id(id)){
            HID=1;
            unsigned d=MOTION,b=(HID>>4)&7;
            px+=(short)d;py-=(short)(d>>16);
            px=px<0?0:px>315?315:px;py=py<0?0:py>235?235:py;
            int x=px>>1,y=py>>1;
            navigate(&n,b?SKIP:-1,IO(G_BASE+G_FRAME));
            unsigned hover=4;
            for(int i=0;i<4;i++)if((unsigned)(x-9-74*(i&1))<68 && (unsigned)(y-18-43*(i>>1))<37)hover=i;
            n.focus=(b&2)?4:hover;
            if((b&3)==1)action=demo_hit(px*5/2,py*5/2)?TOUR_ONCE:
                hover<4?hover+1:(unsigned)dock_at(px*5/2,py*5/2);

        }else{
            if(n.focus>3)n.focus=0;
            int k=read_key();
            action=navigate(&n,k,IO(G_BASE+G_FRAME));
            if(k>='5' && k<='9')action=k-'0';
            if(k=='0')action=ALBUM;
            if(k=='t'||k=='T')action=TOUR_ONCE;
            if(k=='l'||k=='L')action=TOUR_LOOP;
        }
        unsigned count=TOUR_UP;
        if(count!=up)action=TOUR_ONCE;
        if(action==TOUR_ONCE || action==TOUR_LOOP){
            settle();guard_init();
            show_tour(count,action==TOUR_LOOP);
            if(!intact())recovered(0xffffffffu);
            up=TOUR_UP;wait=0;n.shown=4;
            continue;
        }
        unsigned status=IO(G_BASE+G_STATUS);
        if(status&G_ERROR){LED=0x1e00;continue;}
        if(action){
            settle();
            if(action==3 || action>=FILES){*x_saved=px;*y_saved=py;return action;}
            desk_paint(action-1,4,id,px*5/2,py*5/2,IO(G_BASE+G_FRAME),1);
            settle();
            return action;
        }
        if(status&G_BUSY)continue;
        if(wait)LED=stamp;
        desk_paint(n.focus,n.shown,id,px*5/2,py*5/2,IO(G_BASE+G_FRAME),0);
        wait=1;stamp=0x300+(n.shown<<4)+n.focus;
    }
}
static void zero_to(unsigned *end){
    for(volatile unsigned *p=__app_start;p<end;p++)*p=0;
}
static void guard_init(void){
    for(unsigned i=0;i<64;i++)__guard[i]=0xc01db000u+i;
}
static unsigned intact(void){
    for(unsigned i=0;i<64;i++)if(((volatile unsigned *)__guard)[i]!=0xc01db000u+i)return 0;
    return 1;
}
// A launch changes only the foreground execution context. The terminal
// keeps its original mount, text cells, scroll position, history and cwd.
unsigned play_options(void){return IO(0x81000014u);}
void set_play_options(unsigned v){IO(0x81000014u)=v;}
static void clear_game(void){
    for(volatile unsigned *p=__game_start;p<__game_end;p++)*p=0;
}
void launch_program(unsigned i){
    if(i>GAME_FILE || tour_active())return;
    unsigned shell=IO(0x400010)==2;
    if(!shell && i==GAME_FILE)return;
    settle();
    leave_owner(); // flush the key that opened the file
    if(i==GAME_FILE)clear_game();
    select_owner(i==GAME_FILE?1:7);
    if(i==GAME_FILE)game_run();
    else run_file_lab(i);
    settle();
    leave_owner();
    select_owner(shell?2:7);
    if(shell)console_resumed();
}
void desktop_start(void){
    int saved_x=84,saved_y=158;
    tour_init();
    workspace_init();set_play_options(0);
    lab_setup();reset_classic();
    unsigned focus=0,animate=1;
    clear_text();
    unsigned reason=TRAP;
    if(reason){recovered(reason);animate=0;}
    for(;;){
        zero_to(__desktop_end);
        unsigned app=desktop(focus,animate,&saved_x,&saved_y);
        animate=0; if(app<FILES)focus=app-1;
        if(app!=3)clear_text();
        if(app==1)clear_game();
        else zero_to(app==2?__shell_end:__demo_end);
        /* Clear unused stack below this live frame before the next call. */
        unsigned *floor;
        __asm__ volatile("mv %0, sp":"=r"(floor)::"memory");
        for(volatile unsigned *p=__stack_base;p<floor;p++)*p=0;
        guard_init();
        unsigned help=app==2 && mouse_id(HID&7);
        if(app>=FILES || app==2)
            for(volatile unsigned *p=__vfs_start;p<__vfs_end;p++)*p=0;
        select_owner(app==3 || app>=FILES?7:app>2 || help?3:app);
        if(app==1)game_run();
        else if(help)programs(2);
        else if(app==2){
            for(volatile unsigned *p=__pool_start;p<__pool_end;p++)*p=0;
            shell_run();
        }
        else if(app>=FILES)workspace_run(app,saved_x,saved_y);
        else programs(app);
        if(app!=3)clear_text();
        leave_owner();
        if(!intact())recovered(0xffffffffu);
    }
}
