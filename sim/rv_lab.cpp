// Execute the exact linked Lab functions on the project RV32I RTL.
// Ideal memory and a synthetic polling clock. No DDR, cache or FPGA fps claims.
#include "Vrv32_core.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <map>
#include <vector>
#include <string>
#include <algorithm>
#include <iostream>
using namespace std;
using U=uint32_t;
Vrv32_core cpu;
U rom[64],tcm[8192],ddr[0x220000/4];
U frame,head,tail,queue32[32],stamp,signature,buttons,delta,commands;
uint64_t cycles,previous,begin_input,input_ce,previous_input;
U times[5],slot;
uint64_t busy_until=0;
unsigned in_flight_steps=0;
bool stress=false;
bool mouse,started;
string name;
map<U,vector<int>> input;
map<string,U> address;
vector<U> list;
static U read_word(U a){
    a&=~3u;
    if(a<sizeof rom)return rom[a/4];
    if(a>=0x100000 && a<0x108000)return tcm[(a-0x100000)/4];
    if(a>=0x80000000 && a<0x80220000)return ddr[(a-0x80000000)/4];
    if(a>=0x300100 && a<0x300180)return queue32[(a-0x300100)/4];
    switch(a){
    case 0x400000:return frame*1056ull*628/40000;
    case 0x803000:if(stress)return 2*cycles;assert(slot<5);times[slot++]=cycles;return 2*cycles;
    case 0x300000:return head;
    case 0x300004:return tail;
    case 0x300060:return (mouse?5:4)|(buttons<<4);
    case 0x300064:return delta;
    case 0x500000:previous_input=input_ce;input_ce=cycles-begin_input;return cycles<busy_until;
    case 0x500014:{
        frame++;begin_input=cycles;buttons=delta=0;
        if(input.count(frame)){
            auto &e=input[frame];
            if(mouse){buttons=e[2];delta=U(e[1])<<16|U(e[0]&65535);}
            else {queue32[tail++]=e[0];tail%=32;assert(tail!=head);}
        }
        assert(frame<3000);return frame;
    }
    default:fprintf(stderr,"unexpected read %08x at %08x\n",a,cpu.pc);abort();
    }
}
static void store_word(U a,U v,U strb){
    a&=~3u;
    if(stress && cycles<busy_until && a>=0x100000 && a<0x108000)in_flight_steps++;
    if((a>=0x100000 && a<0x108000)||(a>=0x80210000 && a<0x80215000)){
        U &w=a<0x108000?tcm[(a-0x100000)/4]:ddr[(a-0x80000000)/4];
        for(int k=0;k<4;k++)if(strb&(1<<k))w=(w&~(255u<<(8*k)))|(v&(255u<<(8*k)));
        return;
    }
    assert(strb==15);
    if(a==0x300000){head=v;return;}
    if(a==0x300060)return;
    if(a>=0x500000 && a<0x501000){
        assert(cycles>=busy_until);
        U r=a-0x500000;
        if(stress && r==16 && ((frame>=20 && frame<80)||(frame>=110 && frame<138)))busy_until=cycles+310000;
        if(r==64){signature=v;return;}
        if(r==68)return;
        if(r==56)commands++;
        list.push_back(r);list.push_back(v);
        return;
    }
    if(a==0x400008){
        stamp=v;
        assert(commands>0 && commands<=256 && list.back()==4 && list[list.size()-2]==16);
        U led=v&65535,t=v>>16;
        assert(stress || slot==5);
        printf("%d,%04x,%d,%08x,%u,%llu,%llu,%llu,%u,%u\n",frame,led,t,signature,commands,(unsigned long long)cycles,(unsigned long long)(cycles-previous),(unsigned long long)previous_input,times[1]-times[0],times[3]-times[2]);
        slot=0;
        if(led==0x612 || led==0x622 || led==0x632 || led==0x641 || led==0x651 || led==0x661 || frame<100){
            string file="out/rv/"+name+"_"+to_string(frame)+".gpu";
            ofstream f(file,ios::binary);f.write((char*)list.data(),list.size()*4);
        }
        previous=cycles;commands=0;list.clear();return;
    }
    fprintf(stderr,"unexpected write %08x\n",a);abort();
}
static int countcode;
static void loadreg(unsigned rd,U a){
    rom[countcode++]=((a+2048)&~4095u)|(rd<<7)|0x37;
    rom[countcode++]=(a<<20)|(rd<<15)|(rd<<7)|0x13;
}
static void call(string fn){
    loadreg(5,address.at(fn));rom[countcode++]=0x000280e7;
}
int main(int argc,char**argv){
    assert(argc==3);name=argv[1];mouse=atoi(argv[2]);stress=name=="overlap";
    ifstream nm("out/app/main.nm");string row;
    while(getline(nm,row)){
        istringstream r(row);string n,k;U a;if(r>>hex>>a>>k>>n)address[n]=a;
    }
    // Both sections are byte-checked against the candidate boot image by rv_test.py.
    ifstream("out/app/code.bin",ios::binary).read((char*)ddr,0x200000);
    ifstream("out/app/data.bin",ios::binary).read((char*)&ddr[0x200000/4],0x4000);
    for(int i=0;i<16;i++)ddr[0x213fc0/4+i]=0x4c414200+i;
    loadreg(2,address.at("__demo_top"));call("lab_setup");call("visual");
    const U stop=countcode*4;rom[countcode]=0x6f;
    int t,x,y,b;
    while(cin>>t>>x>>y>>b)input[t]={x,y,b};
    cpu.clk=0;cpu.ce=1;cpu.reset=1;cpu.eval();cpu.clk=1;cpu.eval();cpu.reset=0;
    puts("poll,led,step,signature,commands,ce_cycles,delta_ce,input_ce,model_ce,draw_ce");
    for(cycles=1;cycles<2500000000ull;cycles++){
        if(cpu.debug_state==0 && cpu.pc==stop)break;
        if(cpu.debug_state==0)cpu.insn=read_word(cpu.pc);
        if(cpu.debug_state==2)cpu.rdata=read_word(cpu.addr);
        if(cpu.debug_state==4)store_word(cpu.addr,cpu.wdata,cpu.wstrb);
        cpu.clk=0;cpu.eval();cpu.clk=1;cpu.eval();assert(!cpu.fault);
    }
    assert(frame>=input.rbegin()->first && frame<input.rbegin()->first+4 && cycles<2500000000ull);
    for(int i=0;i<16;i++)assert(ddr[0x213fc0/4+i]==0x4c414200u+i);
    if(stress){
        assert(in_flight_steps>20000);
        fprintf(stderr,"PASS concurrent TCM writes %d, zero GPU stores during synthetic busy\n",in_flight_steps);
    }
    cpu.final();
}
