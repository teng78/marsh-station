#pragma once
#define IO(a) (*(volatile unsigned *)(a))
#define MSEC IO(0x400000)
#define LED IO(0x400008)
#define HEAD IO(0x300000)
#define TAIL IO(0x300004)
#define TRAP IO(0x400014)
#define WORDS ((volatile unsigned *)0x200000)
#define HID IO(0x300060)
#define MOTION IO(0x300064)
static inline unsigned mouse_id(unsigned id){return id==2 || id==5;}
static inline int read_key(void){
    if(mouse_id(HID&7)){
        HID=1;
        unsigned btn=(HID>>4)&7;
        int y=(short)(MOTION>>16);
        return btn&2?27:btn&1?10:btn&4?'r':y>0?128:y<0?129:-1;
    }
    unsigned h=HEAD;
    if(h==TAIL)return -1;
    unsigned key=IO(0x300100+4*h);
    HEAD=(h+1)&31;
    return (int)key;
}
static inline void clear_text(void){
    IO(0x201000)=0; IO(0x201004)=4095;
    for(unsigned i=0;i<1024;i++)WORDS[i]=0;
}
