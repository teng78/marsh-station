#include "scene.h"
#include "sound.h"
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
void *memcpy(void *dst,const void *src,size_t n) {
    unsigned char *a=dst;const unsigned char *b=src;
    while(n--)*a++=*b++;
    return dst;
}
void game_run(void) {
    clock_ms.sync=1;
    unsigned previous=0,deadline=0;
    game_ready(&game,0);
    input_begin(&keys);
    for(;;) {
        const InputFrame *f=input_tick(&keys);
        IO(0x00300068u)=1;keys.now.board=IO(0x00300068u);
        unsigned prev=game.mode,loading=game.reload,now=MSEC;
        if(loading)clock_ms.remaining=IO(A_BASE+A_REMAIN);
        unsigned flags=game_service(&game,&clock_ms,now,f);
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
                sound_command(A_STOP);
                unsigned t=MSEC;
                while((IO(G_BASE)&G_BUSY) && MSEC-t<100){}
                gpu(G_ABORT,G_CANCEL);
                return;
            }
            input_begin(&keys);
        } else if(f->fault==INPUT_OFF) input_begin(&keys);
        HEAD=TAIL;
        unsigned boundary=(!!game.reload!=!!loading) || (game.reload && game.mode!=prev);
        if(prev!=game.mode || boundary)input_begin(&keys);
        unsigned status=IO(G_BASE);
        if(!(status&G_BUSY)){
            scene(&game,&fx);deadline=now;
        }
        LED=(status&G_ERROR) || now-deadline>120?0x1f00u:0x1000u|(game.fault?0x800u:0u)|(game.mode<<8)|
            (game.reload?0x80u:0u)|(game.wave<<5)|game.kills|(game.shots<<16)|(game.ammo<<27);
    }
}
