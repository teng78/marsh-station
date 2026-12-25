#pragma once
#include "game.h"
#include "gfx_map.h"
#include <stdint.h>

typedef struct { unsigned op,xy,wh,ink; } Command;
typedef struct {
    unsigned valid;
    Scene placed;
    unsigned words[50], inks[50];
} Page;
typedef struct {
    Scene view;
    Page page[2];
    unsigned next,dirty,building,waiting,back,start,issued,last_error;
    unsigned fault,complete,coalesced,skipped,pose;
} Painter;
enum { SEGMENTS=50 };
unsigned gfx_read(void);
void gfx_write(unsigned offset,unsigned value);
unsigned stat_word(const Scene *s,unsigned column,unsigned part);
int compose(Painter *p,Page *back,Command *out);
void service_paint(Painter *p,const Game *game,unsigned changed,unsigned cancel,unsigned now);
