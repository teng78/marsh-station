#define main oldframes
#include "frames.c"
#undef main
int main(void){
 Game g;Fx f={0};
 for(int i=0;i<4;++i){
   game_ready(&g,0);g.accel=i;g.mouse=i&1;start("acc",i);scene(&g,&f);
   game_start(&g,SEED);g.accel=i;g.score=-1289;g.streak=8;g.shots=27;g.ammo=3;g.target_hits=16;
   start("aim",i);scene(&g,&f);
 }
 game_ready(&g,1);start("fault",0);scene(&g,&f);
 game_start(&g,SEED);g.mode=WAVE_BREAK;g.accel=2;start("wave",0);scene(&g,&f);
 g.mode=OVER;g.ammo=0;g.shots=179;g.target_hits=49;g.score=-256;g.elapsed_ms=678500;g.ending=192;g.best=8;
 start("negative",0);scene(&g,&f);
 if(out)fclose(out);
 return 0;
}
