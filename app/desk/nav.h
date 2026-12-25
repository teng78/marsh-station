#pragma once
enum { ESC=27, ENTER=10, K_UP=128,K_DOWN,K_LEFT,K_RIGHT,SKIP };
static inline unsigned move(unsigned focus, int key){
    switch(key){
      case 'w':case 'W':case K_UP:return focus&1;
      case 's':case 'S':case K_DOWN:return focus|2;
      case 'a':case 'A':case K_LEFT:return focus&2;
      case 'd':case 'D':case K_RIGHT:return focus|1;
    }
    return focus;
}
static inline unsigned choice(unsigned focus,int key){
    if(key==ENTER)return focus+1;
    return key>='1' && key<='4'?(unsigned)(key-'0'):0;
}
typedef struct {unsigned focus,shown,frame;} Nav;
static inline unsigned navigate(Nav *n, int key,unsigned frame){
    if(key>=0) {
        n->shown=4;
        n->focus=move(n->focus,key);
        return choice(n->focus,key);
    }
    if(n->shown<4 && frame-n->frame>=8) {n->frame=frame;n->shown++;}
    return 0;
}
