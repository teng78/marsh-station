/* Play the actual FPGA SPI-test snapshots through the C input service at 30Hz.
   Freeze one target to check the on-screen direction, including the yaw seam. */
#include <assert.h>
#include <stdio.h>
#include "game.h"

static int sign(int n){return (n>0)-(n<0);}
static void check(int pose,int h,int v,unsigned word){
    static const int horizontal[]={0,0,0,-1,1,0,1,-1,0,1,0,0,-1,0,0,0,-1,0};
    static const int vertical[]={0,-1,1,0,0,0,-1,1,0,0,0,0,0,-1,0,1,0,0};
    assert(pose>=0 && pose<18);
    assert(sign(h)==horizontal[pose] && sign(v)==vertical[pose]);
    assert((word&1023)==512 && !(word>>30));
    Game g;Clock c={0};InputFrame f={.board=word};
    game_start(&g,SEED);
    g.slot[0].dx=g.slot[0].dy=0;
    g.slot[0].pos=(Point){0,0};
    Scene a,b;
    game_scene(&g,&a);
    for(unsigned j=1;j<=6;j++){
        assert(game_service(&g,&c,34*j,&f)==CHANGED);
        assert(g.ticks==j && !g.shots && g.mode==PLAYING);
        assert(delta_angle(g.camera.x,0)==8*h*(int)j && g.camera.y==5*v*(int)j);
    }
    game_scene(&g,&b);
    int dx=b.slot[0].pos.x-a.slot[0].pos.x,dy=b.slot[0].pos.y-a.slot[0].pos.y;
    assert(sign(dx)==-horizontal[pose] && sign(dy)==vertical[pose]);
    printf("pose %2d  camera %6d %6d  target motion (screen X right / Y down) %+4d %+4d\n",
        pose,delta_angle(b.camera.x,0),b.camera.y,dx,dy);
    f.board=0;Point end=g.camera;
    game_service(&g,&c,238,&f);
    assert(g.camera.x==end.x && g.camera.y==end.y);
}
int main(void){
    char header[128];
    assert(fgets(header,sizeof header,stdin));
    int n=0,id,x,y,z,h,v;
    unsigned a;
    while(scanf("%d,%d,%d,%d,%d,%d,%x",&id,&x,&y,&z,&h,&v,&a)==7){
        assert(n++==id);
        check(id,h,v,a);
    }
    assert(n==18 && feof(stdin));
    puts("PASS 18 SPI snapshots -> game_service -> projected stationary target, return to rest");
    return 0;
}
