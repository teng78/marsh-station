// Exercise production thresholds without reducing clock counts.
#include "Vstable_input.h"
#include <cassert>
#include <cstdio>
int main(){
  Vstable_input key;
  unsigned makes=0;
  auto clock=[&](unsigned n){
    while(n--){key.clk=0;key.eval();key.clk=1;key.eval();makes+=key.press;}
  };
  key.pin=0;key.reset=1;clock(4);key.reset=0;clock(4);
  for(int i=0;i<3;++i){
    key.pin=1;clock(999999);key.pin=0;clock(4);
    assert(!key.level && makes==0);
  }
  key.pin=1;clock(1000001);assert(key.synced && !key.level && !makes);
  clock(1);assert(key.level && key.press && makes==1);
  clock(1);assert(key.level && !key.press);
  clock(5000000);assert(key.level && makes==1);
  key.pin=0;clock(999999);key.pin=1;clock(1000004);
  assert(key.level && makes==1);
  key.pin=0;clock(1000001);assert(!key.synced && key.level);
  clock(1);assert(!key.level && makes==1);
  key.pin=1;clock(1000002);assert(key.level && makes==2);
  key.reset=1;clock(1);assert(!key.level && !key.press);
  key.final();
  puts("PASS production debounce at 50 MHz, 2 sync + 1000000 stable clocks both edges, reject 999999, 100 ms hold, exact rearm");
}
