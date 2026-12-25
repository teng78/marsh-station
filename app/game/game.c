#include "game.h"
#include "angles.h"
static const unsigned char order[3][14]={
    {0,1,0,2,0,3,0,4,1,0, 3,2,0,4},
    {0,2,1,3,0,4,2,0,1,0, 3,1,2,4},
    {1,0,2,3,0,4,1,2,0,3, 2,4,3,1}};
static const unsigned char award[]={10,15,30,20,50},width[]={16,10,18,16,16};
static const unsigned short speed[]={256,294,205,384,320};
static const unsigned gap[]={0,48,42,36};
int delta_angle(int a,int b){return ((a-b+TURN/2)&(TURN-1))-TURN/2;}
static int sn(unsigned a){
    unsigned i=a&255;
    int n=circle[(a&256)?256-i:i];
    return (a&512)?-n:n;
}
Point radar(int angle){
    unsigned a=((unsigned)angle+128)>>8;
    return (Point){14+sn(a),14-sn(a+256)};
}
static int screen(int a){
    unsigned i=((unsigned)(a<0?-a:a)+128)>>8;
    if(i>=128)return a<0?-512:512;
    return a<0?-slope[i]:slope[i];
}
static Point center(const Target *d,Point cam){
    return (Point){screen(delta_angle(d->pos.x,cam.x)),screen(cam.y-d->pos.y)};
}
unsigned selected_target(const Game *g){
    unsigned best=NO_TARGET,depth=~0u;
    for(unsigned i=0;i<SLOTS;i++){
        const Target *d=g->slot+i;
        if(!d->live || d->depth>=depth)continue;
        Point p=center(d,g->camera);
        // Central breast ellipse, in doubled pixel coordinates.
        int w=(int)d->size;
        if(p.x < -w || p.x>w || p.y < -w || p.y>w)continue;
        if(2*p.x*p.x+5*p.y*p.y<=w*w){best=i;depth=d->depth;}
    }
    return best;
}
unsigned accuracy10(unsigned hits,unsigned shots){return shots?(hits*1000u+shots/2)/shots:0;}
void game_scene(const Game *g,Scene *v){
    v->next_escape=99;v->camera=g->camera;v->selected=selected_target(g);
    for(unsigned i=0;i<SLOTS;i++){
        const Target *d=&g->slot[i];
        Sprite s={.live=d->live};
        if(d->live){
            int w=d->size;
            unsigned sec=(d->limit-d->age+29)/30;
            if(sec<v->next_escape)v->next_escape=sec;
            Point p=center(d,g->camera);
            s.radar=radar(delta_angle(d->pos.x,g->camera.x));
            s.pos=(Point){80+((p.x+1)>>1)-w/2,60+((p.y+1)>>1)-w/2};
            s.visible=s.pos.x<160 && s.pos.x>-w && s.pos.y<120 && s.pos.y>-w;
            s.kind=d->kind;s.flip=d->dx<0;s.size=w;s.frame=(d->age>>(d->kind==SWIFT?1:2))&1;
            s.flash=d->flash;s.depth=d->depth;
        }
        v->slot[i]=s;
    }
    for(unsigned i=1;i<3;i++)for(unsigned j=i;j && v->slot[j-1].depth<v->slot[j].depth;j--){
        Sprite a=v->slot[j-1];v->slot[j-1]=v->slot[j];v->slot[j]=a;
    }
    v->mode=g->mode;v->wave=g->wave;v->bird=g->bird;v->shots=g->shots;v->mouse=g->mouse;
    v->target_hits=g->target_hits;v->kills=g->kills;v->escapes=g->escapes;v->score=g->score;
    v->accuracy=accuracy10(g->target_hits,g->shots);v->active=g->active;v->notice=g->notice;
    v->fault=g->fault;v->dirs=g->dirs;v->ammo=g->ammo;v->lives=g->lives;v->reload=g->reload;
    v->streak=g->streak;v->elapsed_ms=g->elapsed_ms;v->best=g->best;v->ending=g->ending;v->feedback=g->feedback;
}
static void spawn(Game *g){
    unsigned r=g->seed;r^=r<<13;r^=r>>17;r^=r<<5;g->seed=r;
    unsigned i=!g->slot[0].live?0:!g->slot[1].live?1:2;
    unsigned kind=order[g->wave-1][g->bird];
    int dir=(r&1)?1:-1;
    int x=(int)((r>>5)&127)-64;
    if(g->bird==0)x=0;
    else if(g->bird==2 || g->bird==7)x+=512;
    else if(g->bird==4 || g->bird==8)x+=dir*230;
    int y=g->bird?((int)((r>>15)&63)-16):0;
    int rate=speed[kind]+((speed[kind]*(g->wave-1))>>3);
    g->slot[i]=(Target){.live=1,.kind=kind,.hp=kind==TOUGH?3:1,.age=0,.size=width[kind],
        .depth=1000+(r>>22),.pos={(x*256)&(TURN-1),y*256},.dx=dir*rate,
        .dy=(r&2?1:-1)*(int)(g->wave*13),.limit=540-30*g->wave};
    ++g->active;++g->bird;g->delay=gap[g->wave];
}
void game_ready(Game *g,unsigned fault){*g=(Game){.mode=READY,.ammo=30,.lives=3,.fault=fault};}
void game_start(Game *g,unsigned seed){
    game_ready(g,0);g->mode=PLAYING;g->wave=1;g->seed=seed?seed:SEED;spawn(g);
}
static void resolve(Game *g,unsigned i,int killed){
    Target *d=g->slot+i;d->live=0;--g->active;g->feedback=9;
    if(killed){
        g->notice=HIT;g->score+=award[d->kind];++g->kills;
        if(++g->streak>g->best)g->best=g->streak;
    }else{
        ++g->escapes;g->notice=ESCAPED;g->streak=0;
        if(!--g->lives){
            g->mode=OVER;
            for(unsigned j=0;j<3;j++)g->slot[j].live=0;
            g->active=0;
        }
    }
    if(g->mode==PLAYING && !g->active && g->bird==quota(g)){
        if(g->wave<3){g->mode=WAVE_BREAK;g->delay=39;g->ammo=30;}
        else g->mode=g->kills>=goal(g)?WON:OVER;
    }
    if(g->mode!=PLAYING){g->dirs=g->reload=g->cool=g->flash_ms=0;g->blocked=1;}
}
static void rotate(Game *g,int dx,int dy){
    unsigned gain=(g->profile>>2)&3;
    if(gain==1){dx/=2;dy/=2;}
    if(gain==2){dx+=dx/2;dy+=dy/2;}
    g->camera.x=(g->camera.x+dx)&(TURN-1);
    int y=g->camera.y+dy;
    g->camera.y=y>LIMIT?LIMIT:y< -LIMIT?-LIMIT:y;
}
static unsigned tick(Game *g,unsigned board){
    ++g->ticks;
    if(g->mode==WAVE_BREAK){
        if(!--g->delay){++g->wave;g->bird=0;g->mode=PLAYING;spawn(g);}
        return CHANGED;
    }
    if(g->feedback && !--g->feedback)g->notice=NONE;
    unsigned dirs=g->dirs;
    int yaw=g->accel==2?((int)(board<<12)>>22):0;
    int pitch=g->accel==2?((int)(board<<2)>>22):0;
    rotate(g,(!!(dirs&DIR_RIGHT)-!!(dirs&DIR_LEFT))*2560+yaw*8,
             (!!(dirs&DIR_UP)-!!(dirs&DIR_DOWN))*1792+pitch*5);
    if(g->delay)--g->delay;
    unsigned flags=CHANGED;
    for(unsigned i=0;i<3;i++){
        Target *d=g->slot+i;
        if(!d->live)continue;
        if(d->flash)--d->flash;
        d->pos.x=(d->pos.x+d->dx)&(TURN-1);d->pos.y+=d->dy;
        if(d->pos.y>52*256 || d->pos.y< -20*256)d->dy=-d->dy;
        if(++d->age>=d->limit){
            resolve(g,i,0);flags|=ESCAPE_EVENT;
            if(g->mode!=PLAYING)return flags;
        }
    }
    if(!g->delay && g->active<SLOTS && g->bird<quota(g))spawn(g);
    return flags;
}
unsigned weapon_pose(const Game *g){return g->reload?2+RELOAD_TICKS-g->reload:!!g->flash_ms;}
static unsigned sub(unsigned n,unsigned dt){return n>dt?n-dt:0;}
static unsigned adjust(unsigned v,unsigned less,unsigned more){
    if(!!less==!!more)return v;
    return less?(v==2?0:1):(v==1?0:2);
}
static void ready_controls(Game *g,const InputFrame *f){
    unsigned d=f->dirs&~g->dirs;
    if(f->mouse && (f->held&4)){
        /* One notch per deliberate middle drag. Ignore motion on release. */
        if(g->dirs)return;
        int x=g->drag_x+=f->turn_x,y=g->drag_y+=f->turn_y;
        int ax=x<0?-x:x,ay=y<0?-y:y;
        if(ax<24 && ay<24)return;
        d=ax>ay?(x<0?DIR_LEFT:DIR_RIGHT):(y<0?DIR_DOWN:DIR_UP);
        g->dirs=d;
    }else{
        g->drag_x=g->drag_y=0;
        g->dirs=f->dirs;
    }
    if(d)g->profile=adjust(g->profile&3,d&DIR_LEFT,d&DIR_RIGHT) |
                    (adjust((g->profile>>2)&3,d&DIR_DOWN,d&DIR_UP)<<2);
}
unsigned game_service(Game *g,Clock *c,unsigned now,const InputFrame *f){
    unsigned dt=now-c->prev;c->prev=now;
    g->mouse=f->mouse;
    if(g->mode==READY && !f->fault)ready_controls(g,f);
    unsigned profile=g->profile;
    if(f->fault){game_ready(g,f->fault);g->profile=profile;g->mouse=f->mouse;c->phase=0;return CHANGED;}
    g->accel=(f->board>>8)&3;
    unsigned held=(f->held|f->board)&1;
    unsigned fire=0,changed=0;
    if(!held)g->blocked=0;
    /* Keep PS/2 order. Only one transition may consume this window.
       A physical reload must never alias mouse BACK on another page. */
    unsigned n=f->count<INPUT_CAPACITY?f->count:INPUT_CAPACITY;
    for(unsigned i=0;i<n+3;i++){
        unsigned a;
        if(i<n)a=f->edge[i];
        else if(i==n && (f->board&32) && (g->mode==PLAYING || g->mode==PAUSED))a=PAUSE;
        else if(i==n+1 && (f->board&16) && g->mode==PLAYING)a=RELOAD;
        else if(i==n+2 && (f->board&8) && (g->mode==PLAYING || g->mode==READY))a=g->mode==READY?CONFIRM:FIRE;
        else continue;
        if(i<n && f->mouse && g->mode!=PLAYING){
            if(a==FIRE)a=CONFIRM;
            if(a==RELOAD)a=BACK;
        }
        if(a==BACK || (a==CONFIRM && (g->mode==WON || g->mode==OVER))){
            game_ready(g,0);g->profile=profile;g->mouse=f->mouse;c->phase=0;return EXIT_ROUND|CHANGED;
        }
        if(a==CONFIRM && g->mode==READY){
            game_start(g,SEED);g->profile=profile;g->mouse=f->mouse;g->blocked=!!held;c->phase=0;return CHANGED;
        }
        if(a==PAUSE && (g->mode==PLAYING || g->mode==PAUSED || g->mode==WAVE_BREAK)){
            if(g->mode==PAUSED)g->mode=g->resume;
            else {g->resume=g->mode;g->mode=PAUSED;}
            g->dirs=g->flash_ms=0;g->blocked=1;c->phase=0;return CHANGED;
        }
        if(a==RELOAD && g->mode==PLAYING && !g->reload && g->ammo<30){
            g->load_phase=g->flash_ms=g->cool=0;g->reload=21;g->blocked=1;
            return CHANGED|LOAD_EVENT;
        }
        if(a==FIRE)fire=1;
    }
    if((g->mode==WON || g->mode==OVER) && g->ending<STATS_HOLD){
        c->phase+=(dt>34?34:dt)*30;
        if(c->phase>=1000){c->phase-=1000;++g->ending;return CHANGED;}
        return 0;
    }
    if(g->mode!=PLAYING && g->mode!=WAVE_BREAK)return 0;
    g->elapsed_ms+=dt;
    g->dirs=f->dirs;
    if(g->mode==PLAYING && (f->turn_x || f->turn_y)){
        rotate(g,f->turn_x*128,f->turn_y*104);changed=CHANGED;
    }
    if(g->flash_ms){g->flash_ms=sub(g->flash_ms,dt);if(!g->flash_ms)changed=CHANGED;}

    g->cool=sub(g->cool,dt);
    c->phase+=(dt>34?34:dt)*GAME_HZ;
    if(c->phase>=1000){c->phase-=1000;changed|=tick(g,f->board);}
    if(g->mode!=PLAYING)return changed;
    if(g->reload){
        unsigned before=g->reload;
        if(c->sync)g->reload=c->remaining;
        else{
            g->load_phase+=dt*30;
            while(g->load_phase>=1000 && g->reload){g->load_phase-=1000;--g->reload;}
        }
        if(before!=g->reload)changed|=CHANGED;
        if(!g->reload){g->ammo=30;g->blocked=1;}
        return changed;
    }
    if((fire || held) && !g->blocked && !g->cool && g->ammo){
        --g->ammo;++g->shots;g->flash_ms=54;
        g->cool=FIRE_MS;
        changed|=CHANGED|SHOT_EVENT;
        unsigned j=selected_target(g);
        if(j==NO_TARGET){g->score-=2;g->notice=MISS;g->feedback=5;g->streak=0;}
        else{
            ++g->target_hits;g->hit_kind=g->slot[j].kind;
            if(!--g->slot[j].hp)resolve(g,j,1);
            else{g->slot[j].flash=2;g->notice=ARMOR;g->feedback=6;}
        }
        if(!g->ammo)g->blocked=1;
    }
    return changed;
}
