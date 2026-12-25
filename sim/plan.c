/* Offline controller using only timestamped input reports. No memory reads or writes on the board. */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
static int near(int n,int step){return (n+(n<0?-step/2:step/2))/step;}
int main(int argc,char **argv){
    int mouse=argc>1 && atoi(argv[1]);
    int tilt=argc>2?atoi(argv[2]):0;
    Game g;Clock c={0};game_start(&g,SEED);
    int last=-500,track=-500;
    unsigned dirs=0;
    for(int ms=1;ms<98000 && g.mode!=WON && g.mode!=OVER;ms++){
        InputFrame in={.mouse=mouse};int fire=0;
        if(g.mode==PLAYING && c.phase>=480 && c.phase<510){
            unsigned next=0,old=0;
            Target *b=NULL;
            for(unsigned i=0;i<3;i++)if(g.slot[i].live && (!b || g.slot[i].age>old)){b=g.slot+i;old=b->age;}
            if(b){
                int dx=delta_angle(b->pos.x,g.camera.x),dy=b->pos.y-g.camera.y;
                if(mouse){
                    in.turn_x=near(dx,128);in.turn_y=near(dy,104);
                    if(in.turn_x>190)in.turn_x=190;
                    if(in.turn_x< -190)in.turn_x=-190;
                    if(in.turn_y>190)in.turn_y=190;
                    if(in.turn_y< -190)in.turn_y=-190;
                    fire=(abs(dx)<6*256 && abs(dy)<5*256 && ms-last>=125 && b->age>=4);
                }else{
                    int ax=dx+b->dx*2,ay=dy+b->dy;
                    next=(ax>1280?8:ax< -1280?4:0)|(ay>896?1:ay< -896?2:0);
                    if(abs(dx)<(b->size==10?760:1190) && abs(dy)<(b->size==10?650:880)
                       && selected_target(&g)<3 && ms-last>=125 && ms-track>=30 && b->age>=4){
                        fire=1;next=0;
                    }
                }
            }
            if(fire){in.count=1;in.edge[0]=FIRE;last=ms;}
            if(dirs!=next || fire || in.turn_x || in.turn_y)
                printf("%d %u %u %d %d %d %u %u %d\n",ms,dirs,next,in.turn_x,in.turn_y,fire,g.wave,g.kills,b?(int)b->kind:-1);
            if(dirs!=next)track=ms;
            dirs=next;
        }
        in.dirs=dirs;
        if(tilt){
            /* Replay the controller as quantised stick rates and BTNU.
             * In mixed mode a direction key is balanced against tilt. */
            int x=(dirs&8?192:dirs&4?-192:0);
            int y=(dirs&1?192:dirs&2?-192:0);
            in.dirs=tilt==2?dirs:0;
            if(tilt==2){
                // Same commanded velocity via a direction key minus opposing tilt.
                if(x)x=x>0?-128:128;
                if(y)y=y>0?-166:166;
            }
            in.board=512u|((x&1023u)<<10)|((y&1023u)<<20)|(fire?9:0);
            if(tilt==1 || !fire)in.count=0;
        }
        game_service(&g,&c,ms,&in);
        if(g.mode!=PLAYING && dirs){printf("%d %u 0 0 0 0 0 0 -1\n",ms+6,dirs);dirs=0;}
    }
    if(tilt)fprintf(stderr,"ACC simulation mode %d ",tilt);
    fprintf(stderr,"Input replay mouse=%d mode=%u kills=%u shots=%u hits=%u score=%d t=%u\n",mouse,g.mode,g.kills,g.shots,g.target_hits,g.score,g.elapsed_ms);
    assert(g.mode==WON && g.kills==30 && g.shots==40 && g.score==590);
}
