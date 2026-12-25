#include "scene.h"
#include "sound.h"
#include "tour.h"
#include "attract12.h"
#include <stddef.h>
/* RV32I bare-metal aggregate initialization. No C runtime is linked. */
void *memset(void *dst,int value,size_t n) {
    unsigned char *p=dst;
    while(n--) *p++=(unsigned char)value;
    return dst;
}
#define IO(a) (*(volatile unsigned *)(a))
#define MSEC IO(0x00400000u)
#define LED IO(0x00400008u)
#define HEAD IO(0x00300000u)
#define TAIL IO(0x00300004u)
void sound_command(unsigned cmd){IO(A_BASE+A_CMD)=cmd;}
static Input keys;
static Game game;
static Clock clock_ms;
static Fx fx;
extern unsigned play_options(void);
extern void set_play_options(unsigned);
void *memcpy(void *dst,const void *src,size_t n) {
    unsigned char *a=dst;const unsigned char *b=src;
    while(n--)*a++=*b++;
    return dst;
}
static void stop_session(void){
    sound_command(A_STOP);
    unsigned t=MSEC;
    while((IO(G_BASE)&G_BUSY) && MSEC-t<100){}
    gpu(G_ABORT,G_CANCEL);
}
static void run_session(unsigned tour) {
    clock_ms.sync=1;
    unsigned previous=0,began=MSEC,deadline=began;
    Pilot12 pilot={0};
    InputFrame automatic;
    game_ready(&game,0);
    if(!tour)game.profile=play_options();
    input_begin(&keys);
    for(;;) {
        const InputFrame *f=input_tick(&keys);
        if(tour){
            /* In owner 1 the normal ASCII FIFO is disabled. Drain real
             * events here solely for cancellation. Never feed them to AI. */
            for(unsigned i=0;i<f->count;i++)
                if(f->edge[i]==BACK || (f->mouse && f->edge[i]==RELOAD))tour_cancel();
            if(tour_poll())break;
            unsigned ms=MSEC-began;
            if(ms>=TOUR_PLAY_MS){
                if(!pilot.reloading || game.reload || game.kills<3)tour_fail();
                break;
            }
            steer12(&pilot,&game,ms,&automatic);
            f=&automatic;
        }else{
            IO(0x00300068u)=1;keys.now.board=IO(0x00300068u);
        }
        unsigned prev=game.mode,loading=game.reload,now=MSEC;
        if(loading)clock_ms.remaining=IO(A_BASE+A_REMAIN);
        unsigned prior=game.profile;
        unsigned flags=game_service(&game,&clock_ms,now,f);
        if(!tour && prior!=game.profile)set_play_options(game.profile);
        if(prev!=game.mode && (game.mode==READY || prev==READY)){
            fx=(Fx){0};previous=0;
        }
        if(game.mode==READY)fx.t=IO(G_BASE+G_FRAME)>>1;
        else if(game.mode!=PAUSED && previous!=game.ticks+game.ending){
            previous=game.ticks+game.ending;advance_fx(&fx,&game);
        }
        if(flags&SHOT_EVENT)shot(&fx,&game);
        sound_events(&game,prev,loading,flags);
        if(flags&EXIT_ROUND) {
            unsigned desk=f->mouse && f->count && f->edge[0]==RELOAD;
            input_stop(&keys);
            if(prev==READY || (desk && (prev==WON || prev==OVER))) {
                stop_session();
                return;
            }
            input_begin(&keys);
        } else if(f->fault==INPUT_OFF) input_begin(&keys);
        HEAD=TAIL;
        unsigned boundary=(!!game.reload!=!!loading) || (game.reload && game.mode!=prev);
        if(!tour && (prev!=game.mode || boundary))input_begin(&keys);
        unsigned status=IO(G_BASE);
        if(tour && ((status&G_ERROR) || now-deadline>180)){tour_fail();break;}
        if(!(status&G_BUSY)){
            scene(&game,&fx);deadline=now;
        }
        LED=(status&G_ERROR) || now-deadline>120?0x1f00u:0x1000u|(game.fault?0x800u:0u)|(game.mode<<8)|
            (game.reload?0x80u:0u)|(game.wave<<5)|game.kills|(game.shots<<16)|(game.ammo<<27);
    }
    input_stop(&keys);
    stop_session();
}
void game_run(void){run_session(0);}
void game_tour(void){run_session(1);}
