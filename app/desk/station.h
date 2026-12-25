#pragma once
#include "dock.h"
static inline int demo_hit(int x,int y){
    return (unsigned)(x-344)<174 && (unsigned)(y-5)<39;
}
static void desk_paint(unsigned focus,unsigned shown,unsigned id,int px,int py,unsigned t,unsigned launch){
    const char *const names[]={"REED RUN","S2 SHELL","C PROGRAMS","SYSTEM / CPU"};
    const char *const sub[]={"WETLAND ARCADE","FILE CONSOLE","VISUAL LAB","DIAGNOSTICS"};
    const unsigned tones[]={HONEY,JADE,0x9cf,CORAL};
    wallpaper(t);
    if(options.still)t=0;
    box(0,0,800,49,DEEP);box(0,49,800,2,0x569);
    box(24,15,6,19,HONEY);box(34,10,6,24,JADE);box(44,20,6,14,0x8be);
    text(68,14,3,PEARL,"R12");text(136,18,2,0x9bd,"/ MARSH STATION");
    unsigned touring=0;
#ifdef TOUR_RUNTIME
    touring=tour_active();
#endif
    unsigned hot=(id==2 || id==5) && demo_hit(px,py);
    box(344,5,174,39,touring || hot?HONEY:accent());
    center_text(431,17,2,DEEP,touring?"LIVE DEMO":"T  LIVE TOUR");
    text(542,18,2,accent(),"RV32I");text(636,18,2,PEARL,"800 X 600");
    for(int i=0;i<3;i++)box(761+i*6,26-i*4,4,6+i*4,JADE);
    for(unsigned i=0;i<shown;i++){
       int x=51+(i&1)*370,y=102+(i>>1)*215;
       unsigned on=focus==i,accent=tones[i];
       unsigned fg=on?DEEP:PEARL;
       unsigned bg=on?(launch?0xfe9:0xfec):NAVY;
       int pulse=t&31;if(pulse>15)pulse=31-pulse;
       box(x+9,y+163,315,7,DEEP);box(x+318,y+10,6,153,DEEP);
       box(x+2,y+2,314,159,bg);
       edge(x,y,318,163,on?PEARL:stroke());
       box(x+10,y+10,298,3,on?0xe94:SLATE);
       box(x+10,y+10,on?78+pulse*3:42,3,on?0xd63:accent);
       box(x+18,y+28,87,88,on?0xffe:0x235);
       image(x+24,y+34-(on?pulse>>2:0),41+i,76,64,0,0);
       text(x+119,y+43, i==3?2:3,fg,names[i]);
       text(x+119,y+80,2,on?0x743:0xadc,sub[i]);
       box(x+20,y+131,23,21,on?DEEP:accent);
       char key[2]={(char)('1'+i),0};
       text(x+27,y+135,2,on?HONEY:DEEP,key);
       if(on){
           text(x+66,y+135,2,DEEP,launch?"OPENING":"OPEN");
           text(x+281,y+130,3,0xa53,">");
       }else box(x+281,y+140,15,3,accent);
    }
    if(touring){
        box(0,489,800,111,DEEP);
        center_text(400,510,3,PEARL,"RV32I   /   DDR2   /   GPU");
        swap();return;
    }
    box(18,489,765,33,DEEP);
    unsigned mouse=id==2 || id==5;
    const char *dev=id==4?"TEST KBD":id==5?"TEST MOUSE":id==1?"PS2 KBD":id==2?"PS2 MOUSE":id?"NO PS2":"DETECTING";
    text(34,499,2,accent(),dev);
    text(192,499,2,PEARL,shown!=4?"STARTING   /   ANY KEY TO SKIP":mouse?"LEFT OPEN   /   BTNU TOUR":
        id==3?"PRESS BTNU FOR LIVE TOUR":"1-4 APPS   5-0 TOOLS   BTNU TOUR   L LOOP");
    dock(mouse?dock_at(px,py):0);
    if(mouse)pointer(px,py,t);
    swap();
}
