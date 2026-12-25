// Drive the same sealed SPI model and bit-clocked page reader used on the board.
// Ignore only alignment padding beyond the HX31 manifest's declared image size.
#include "Vboot_port.h"
#include "verilated.h"
#include <fstream>
#include <iterator>
#include <vector>
#include <algorithm>
#include <cassert>
#include <cstdio>
using namespace std;
int main(int argc,char **argv){
    Verilated::commandArgs(argc,argv);
    Vboot_port m;
    ifstream src("boot/image.bin",ios::binary);
    vector<unsigned char> bytes((istreambuf_iterator<char>(src)),{});
    assert(bytes.size()>600000 && !(bytes.size()%16));
    m.wr=0;m.mask=15;m.cycles=0;m.rstn=0;m.addr=0;m.data=0;m.pc=0x100;
    auto clock=[&](){
       m.clk=0;m.eval();m.clk=1;m.eval();++m.cycles;
    };
    for(int i=0;i<10;i++)clock();
    m.rstn=1;
    for(int i=0;i<400;i++)clock();
    m.addr=0x802004;clock();
    unsigned pages=(bytes.size()+255)/256;
    assert(m.value==pages*256);
    auto load=[&](unsigned p){
        m.wr=1;m.addr=0x802000;m.data=p;clock();
        m.wr=0;clock();clock();
        unsigned start=m.cycles;
        while(m.value&1){assert(m.cycles-start<22000);clock();}
        assert(m.value==0 && m.cycles-start>=20000 && !m.sealed);
        for(unsigned i=0;i<64 && p*256+4*i<bytes.size();i++){
            m.addr=0x802100+i*4;clock();
            unsigned v;memcpy(&v,&bytes[p*256+4*i],4);
            if(v!=m.value){fprintf(stderr,"page %u word %u, expected %08x got %08x\n",p,i,v,m.value);abort();}
        }
    };
    for(unsigned p=0;p<pages;p++)load(p);
    for(unsigned i=0;i<64;++i)load((i*523+17)%pages);
    assert(m.reads==pages+64);
    m.addr=0x802008;m.data=0x42544f4b;m.wr=1;clock();
    assert(m.sealed);
    m.addr=0x802000;m.data=0;clock();m.wr=0;
    for(int i=0;i<24000;i++)clock();
    assert(m.sealed && m.reads==pages+64 && m.value==0);
    printf("PASS bit-clocked SPI reader, all %zu bytes %u pages + 64 non-sequential reads, seal and denied access, %u clocks\n",bytes.size(),pages,m.cycles);
}
