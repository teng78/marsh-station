#include "Vnative_gpu.h"
#include "verilated.h"
#include <deque>
#include <cassert>
#include <fstream>
#include <cstring>
#include <iostream>
using namespace std;
struct Msg {unsigned when,addr,left;};
int main(int argc,char**argv) {
 Verilated::commandArgs(argc,argv);
 Vnative_gpu v;
 unsigned t=0,r=1,reads=0,writes=0,pixels[240000],rom[385024/4];
 ifstream("generated/atlas.bin",ios::binary).read((char*)rom,sizeof rom);
 deque<Msg> pending;
 v.clk=0;v.reset=1;v.store=0;v.mask=15;v.music=0;v.sent=1;v.frame=0;v.presented=0;
 auto cycle=[&](){
    v.clk=0;r^=r<<13;r^=r>>17;r^=r<<5;
    v.ack=pending.size()<12 && (r&7);v.ret=0;
    if(!pending.empty() && pending.front().when<=t && (r&12)){
       auto &p=pending.front();
       v.ret=1;v.reply[4]=p.left==1?4:0;
       if(p.addr){memcpy(&v.reply[0],rom+p.addr-1,16);p.addr+=4;}
       if(!--p.left)pending.pop_front();
    }
    v.eval();
    if(v.req && v.ack){
       unsigned a=(v.cmd[4]>>16)|(v.cmd[5]<<16),n=1+((v.cmd[5]>>16)&15);
       assert(!(a&15) && (a&4095)+n*16<=4096);
       if(v.cmd[5]&(1<<20)){
          assert(n==1 && a==0x80900000+writes*16 && writes<60000 && (v.cmd[4]&65535)==65535);
          memcpy(pixels+4*writes++,&v.cmd[0],16);
          pending.push_back({t+16+(r&7),0,1});
       }else{
          assert(a>=0x80a00000 && a+n*16<=0x80a00000+385024 && n==8 && (a&127)==0);
          reads++;pending.push_back({t+24+(r&15),1+(a-0x80a00000)/4,n});
       }
    }
    v.clk=1;v.eval();++t;assert(!v.fault && !(v.q&4 && v.off==0));
 };
 cycle();cycle();v.reset=0;cycle();
 ifstream cmds(argv[1],ios::binary);
 unsigned a,d,n=0,xy=0,wh=0,ink=0,env=0,expected[2180]={},aux[2180]={},col=0,wet=0,plane=0;
 int h[4608]={};
 while(cmds.read((char*)&a,4)){
   cmds.read((char*)&d,4);if(a==4)xy=d;
   if(a==8)wh=d;
   if(a==12)ink=d;
   if(a==52)env=d;
   if(a==48)expected[1024]=d;
   if(a==72){wet=d&1;col=0;}
   if(a==76){
     for(int j=0;j<2;j++){
        assert(col<4608);
        int c=h[col]=(short)(d>>(j*16)),l=col%96?h[col-1]:c,u=col>=96?h[col-96]:c;
        unsigned light=wet?min(255,max(0,80+((c+4*(c-l)+3*(c-u))>>3))):c&255;
        expected[1028+col/4]|=light<<(8*(col%4));++col;
     }
   }
   if(a==56){
     if((d&3)==2 && (ink&63)==47)plane=1;
     assert(n<256);
     expected[n*4]=d&4095;expected[n*4+1]=xy&0x07ff07ff;
     expected[n*4+2]=wh;expected[n*4+3]=ink;
   }
   v.off=a;v.data=d;v.store=1;cycle();v.store=0;v.off=0;cycle();n+=a==56;
 }
 while(!v.send && t<3000000)cycle();
 if(!v.send || writes!=60000 || !pending.empty()){cerr<<"timed out cursor "<<writes<<endl;return 1;}
 assert(v.ticket==48);cycle();assert(v.flips==0);v.presented=1;cycle();assert(v.flips==1);
 for(unsigned i=0;i<n;i++){
    expected[4*i]|=n<<23;
    if((env&0x4fff0000)==0x41120000)expected[4*i+1]|=2048;
 }
 expected[1025]=env;expected[1026]=(n<<23)|(plane?1+2*wet:0);expected[1027]=0x3856524e;
 if(plane)assert(col==4608);else memset(expected+1028,0,4608);
 for(unsigned i=0;i<60000;i++){
    unsigned m=0;
    for(unsigned j=0;j<4;j++){
       unsigned &z=pixels[i*4+j];
       m|=(((z>>12)&15)|((z>>24)&240))<<(8*j);
       z&=0x0fff0fff;
    }
    if(i<2180)aux[i]=m;
    if(m!=(i<2180?expected[i]:0)){cerr<<argv[1]<<" mismatch "<<i<<hex<<" "<<m<<" != "<<(i<2180?expected[i]:0)<<endl;return 2;}
 }
 ofstream(string(argv[1])+".aux",ios::binary).write((char*)aux,sizeof aux);
 ofstream(string(argv[1])+".meta",ios::binary).write((char*)expected,n?16*n:4);
 cout<<argv[1]<<","<<n<<","<<reads*128<<","<<writes*16<<","<<t<<endl;
 ofstream(string(argv[1])+".raw",ios::binary).write((char*)pixels,sizeof pixels);
}
