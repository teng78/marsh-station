#pragma once
#include "game.h"
#include "audio_map.h"
void sound_command(unsigned cmd);
/* At most one accepted bullet in a service interval. */
static inline void sound_events(const Game *g,unsigned before,unsigned loading,unsigned flags){
    if(flags&SHOT_EVENT){sound_command(A_FIRE);if(g->notice==HIT || g->notice==ARMOR)sound_command(g->notice==ARMOR?10:9);}
    if(flags&LOAD_EVENT)sound_command(A_LOAD);
    if(g->mode==WON && before!=WON)sound_command(A_WIN);
    else if(g->mode==OVER && before!=OVER)sound_command(A_LOSS);
    else if(g->mode==READY && flags) sound_command(A_STOP);
    else if(before!=g->mode && g->mode==PLAYING && (before==READY || before==WON || before==OVER))sound_command(A_STOP);
    else if((loading || (flags&LOAD_EVENT)) && !g->reload)sound_command(A_STOP);
    else if(before!=PAUSED && g->mode==PAUSED)sound_command(g->reload?A_PAUSE:A_STOP);
    else if(before==PAUSED && g->mode==PLAYING && g->reload)sound_command(A_RESUME);
    else if((flags&ESCAPE_EVENT) && flags<SHOT_EVENT && !(flags&LOAD_EVENT))sound_command(A_CUE);
}
