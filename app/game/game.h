#pragma once
#include "actions.h"
#include "duration.h"
enum {PER_WAVE=10,WAVES=3,SLOTS=3,NO_TARGET=3,GOAL=28,SEED=0x248,MAGAZINE=30,LIVES=3,
      TURN=1024*256,LIMIT=170*256,FADE_TICKS=24,ENTRANCE=27,STATS_HOLD=204};
enum Mode {READY,PLAYING,PAUSED,WAVE_BREAK,WON,OVER};
enum Kind {COMMON,TINY,TOUGH,SWIFT,GOLDEN};
enum Result {NONE,HIT,ESCAPED,MISS,ARMOR};
enum {CHANGED=1,EXIT_ROUND=2,LOAD_EVENT=4,ESCAPE_EVENT=8,SHOT_EVENT=16};
typedef struct {int x,y;} Point;
typedef struct {
    Point pos;
    int dx,dy;
    unsigned live,age,kind,hp,depth,size,flash,limit;
} Target;
typedef struct {
    unsigned mode,wave,bird,shots,target_hits,kills,escapes;
    int score;
    unsigned ticks,seed;
    Point camera;
    unsigned active,delay,notice,fault,dirs,blocked,resume,accel;
    Target slot[SLOTS];
    unsigned ammo,lives,reload,streak,flash_ms,load_phase;
    unsigned elapsed_ms,best,ending,mouse,cool,feedback,hit_kind;
    /* Low pair = normal, easy, hard. Next pair = 100%, 50%, 150%. */
    unsigned profile;
    int drag_x,drag_y;
} Game;
static inline unsigned quota(const Game *g){
    unsigned d=g->profile&3;
    return d==1?6:d==2?14:PER_WAVE;
}
static inline unsigned goal(const Game *g){return WAVES*quota(g)-(LIVES-1);}
typedef struct {unsigned prev,phase,sync,remaining;} Clock;
typedef struct {Point pos,radar;unsigned live,visible,kind,flip,size,frame,flash,depth;} Sprite;
typedef struct {
    Point camera;
    Sprite slot[SLOTS];
    unsigned selected,mode,wave,bird,shots,target_hits,kills,escapes;
    int score;
    unsigned next_escape,accuracy,active,notice,fault,dirs,ammo,lives,reload,streak;
    unsigned elapsed_ms,best,ending,mouse,feedback;
} Scene;
unsigned weapon_pose(const Game *g);
unsigned accuracy10(unsigned hits,unsigned shots);
void game_ready(Game *g,unsigned fault);
void game_start(Game *g,unsigned seed);
unsigned selected_target(const Game *g);
void game_scene(const Game *g,Scene *v);
unsigned game_service(Game *g,Clock *c,unsigned now,const InputFrame *f);
int delta_angle(int a,int b);
Point radar(int angle);
