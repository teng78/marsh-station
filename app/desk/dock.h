#pragma once
#include "field.h"
enum {FILES=5,EDIT_NOTE,CALC,STATS,PREFS,ALBUM,HOME=11};
typedef struct {unsigned wall,theme,level,contrast,still;} Options;
#ifdef FIELD_HOST
static Options host_options;
#define options host_options
#else
#define options (*(Options *)0x81000000u)
#endif
static const char *const apps[]={"FILES","EDITOR","CALC","MONITOR","SETTINGS","GALLERY"};
static unsigned accent(void){return options.theme==1?HONEY:options.theme==2?0xcaf:JADE;}
static unsigned stroke(void){return options.contrast?PEARL:0x578;}
static void wallpaper(unsigned t){
    if(options.still)t=0;
    unsigned sky=options.wall==0?NIGHT:options.wall==1?(SUNSET|(8<<20)):0;
    view(203+((t&1024)?2047-(t&2047):t&1023)/16,1197,(t&65535)|sky);
}
static void pointer(int x,int y,unsigned frame){
    unsigned z=3+(!options.still && (frame&32) ? 1:0);
    spark(x+10,y+12,4,DEEP,7,8);
    spark(x+8,y+10,z,PEARL,7,8);
    box(x+7,y+16,5,11,CORAL);
}
static inline int dock_at(int x,int y){
    int n=(x-19)/127;
    return (unsigned)(y-535)<54 && (unsigned)n<6 && (unsigned)(x-19-n*127)<122?n+FILES:0;
}
static void dock(int active){
    box(0,526,800,74,DEEP);
    box(0,526,800,2,stroke());
    for(int i=0;i<6;i++){
        int x=19+i*127,sel=i+FILES==active;
        unsigned panel=sel?accent():0x224,c=sel?DEEP:PEARL;
        box(x,535,122,54,panel);
        box(x+8,542,18,16,sel?PEARL:accent());
        char key[2]={(char)('0'+(i+5)%10),0};
        text(x+12,543,2,DEEP,key);
        center_text(x+61,567,2,c,apps[i]);
        x+=52;
        // Draw the six task icons with native rectangles.
        switch(i){
        case 0:box(x,544,9,4,c);box(x,547,20,11,c);break;
        case 1:box(x+3,542,14,16,c);box(x+6,547,8,2,panel);box(x+6,552,6,2,panel);break;
        case 2:box(x+2,545,16,3,c);box(x+2,552,16,3,c);break;
        case 3:for(int j=0;j<3;j++)box(x+j*7,550-j*4,5,8+j*4,c);break;
        case 4:for(int j=0;j<2;j++){box(x,545+8*j,20,2,c);box(x+3+9*j,543+8*j,5,6,c);}break;
        default:box(x,543,20,15,c);box(x+3,546,14,9,panel);box(x+11,548,4,4,c);
        }
    }
}
