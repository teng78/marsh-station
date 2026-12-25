// Drive only VGA observer inputs, recover bytes exclusively from the 2 Mbaud pin.
#include "Vmirror_stream.h"
#include "verilated.h"
#include <fstream>
#include <iostream>
#include <cassert>
using namespace std;
static unsigned aux(unsigned f,unsigned i) {
    const unsigned count=(f==0 || f==18 || f==19)?256:(f==10?0:(f>=4 && f<=8?3:12));
    const unsigned head=(count<<23) | ((f&2047)<<12);
    if(i<1024){
        if(i/4>=count)return 0;
        switch(i&3) {
        case 0: return head | ((i/4==2 && f<12)?2:0);
        case 1: return (i==1?f:0) | (i<<16 & 0x7ff0000);
        case 2: return 7 | (7u<<16);
        default:return (i/4==2 && f<12)?47:0;
        }
    }
    if(i==1024)return 0x4e580000u+f;
    if(i==1025)return 0x62000000u | f;
    if(i==1026)return head | (f<12 && count?1u:0u) | (f%2?2u:0u);
    if(i==1027)return 0x3856524e;
    return (0xdee40000u+i)^((i==1028 || i==2179)?f:0u);
}
int main(int argc,char**argv){
    Verilated::commandArgs(argc,argv);
    Vmirror_stream m;
    ofstream serial("out/wire8.bin",ios::binary), truth("out/wire8.aux",ios::binary);
    m.reset=1;m.ce=0;m.part=0;m.owner=0;m.status=0x38;m.dim=16;
    auto edge=[&](){m.clk=0;m.eval();m.clk=1;m.eval();};
    for(int j=0;j<8;j++)edge();
    m.reset=0;
    const int frame=1056*628;
    int until=-1,bit=0,data=0;
    for(int t=0;t<49*frame;t++){
       unsigned f=t/frame,h=t%1056,v=t%frame/1056;
       m.leds=f;m.owner=f>=28&&f<34?1:0;m.status=0x28+(!(f&1)<<4);
       m.part=f>=34 && f<39?51:f>=39 && f<43?1:0;
       m.h=h;m.v=v;m.ce=h<1024;m.ui_word=aux(f,v*100+h/8);
       m.pixel=(v/5+h/100)&255;
       m.graph_sample=h<800 && v<600 && (m.part==1?v<24:h%5==2 && v%5==2);
       if(!h && !v)for(unsigned i=0;i<2180;i++){unsigned w=aux(f,i);truth.write((char*)&w,4);}
       edge();
       if(until<0 && !m.tx){until=t+30;bit=0;data=0;}
       if(t==until){
           if(bit==8){assert(m.tx);serial.put(char(data));until=-1;}
           else{data|=m.tx<<bit++;until+=20;}
       }
    }
    cout<<"PASS UART stop bits in 49 frames, "<<serial.tellp()<<" bytes\n";
}
