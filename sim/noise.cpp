// Replay observed idle XYZ into the shipping filter with enable asserted in simulation.
#include "Vtilt_filter.h"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <algorithm>
#include <string>
#include <iostream>
int main(){
  Vtilt_filter v;
  auto clock=[&](){v.clk=0;v.eval();v.clk=1;v.eval();};
  v.reset=1;v.enable=0;v.valid=0;v.online=0;clock();clock();
  v.reset=0;v.online=1;v.enable=1;
  std::string line;std::getline(std::cin,line);
  int seen=0,taken=0,zero=0,peak=0,first=0;
  uint16_t old=0;
  while(std::getline(std::cin,line)){
    unsigned id,flags,xy,nz;
    if(sscanf(line.c_str(),"%*f,%x,%x,%x,%x,",&id,&flags,&xy,&nz)!=4)return 1;
    assert(id==0xa5ad1df2 && flags==0x14120001);
    ++seen;
    uint16_t index=nz>>16;
    if(taken && index==old)continue;
    if(taken)assert(uint16_t(index-old)==1);
    old=index;++taken;
    v.x=uint16_t(xy);v.y=xy>>16;v.z=uint16_t(nz);
    v.valid=1;clock();v.valid=0;clock();clock();
    assert(!v.yaw_rate && !v.pitch_rate);
    if(v.calibrated){
      if(!first)first=taken;
      ++zero;
      peak=std::max({peak,std::abs(int16_t(v.fx)-int16_t(v.bx)),std::abs(int16_t(v.fy)-int16_t(v.by))});
    }
  }
  assert(first==33 && taken>160000 && zero==taken-32);
  printf("PASS idle bench XYZ -> simulated enable, %d records, %d distinct updates, neutral %d %d %d, peak XY offset %d counts, %d zero-rate updates after calibration\n",
     seen,taken,int16_t(v.bx),int16_t(v.by),int16_t(v.bz),peak,zero);
  v.enable=0;clock();assert(!v.calibrated && !v.yaw_rate && !v.pitch_rate);
  v.final();
}
