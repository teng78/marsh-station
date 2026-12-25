// Run the exact RV32I sections used by the boot image. Memory, clocks,
// keyboard, relative mouse and GPU busy are synthetic. No board fps claim.
#include "Vrv32_core.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <map>
#include <sstream>
#include <fstream>
#include <string>
#include <vector>
#include <set>
#include <cstring>
using namespace std;
using U=uint32_t;
Vrv32_core cpu;
U ddr[0x8000000/4],tcm[8192],fifo[32],head,tail,id=4,buttons,relative,pressed,motion;
U owner,flips,frame,signature,volume=4,n,peak,step,probe_count;
uint64_t cycles,busy_until;
int px=84,py=72;
map<string,U> symbols;
vector<U> commands,last_frame;
struct Instruction{U led,expected;string keys,name;int x,y,b;};
const U ANY=0xdeadbeef,H=0x340,F=0x950,E=0x960,C=0x970,M=0x980,S=0x990,G=0x9a0;
vector<Instruction> script={
    {H,ANY,"5","home"},{F,3,"m","files"},{F+2,3,"Data\n","mkdir"},{F,4,"\n","root"},
    {F,0,"n","empty"},{F+1,0,"T\n","touch"},{F,1,"\n","file"},
    {E,0,"hello\nworld","edit"},{E,11,"\033","typed"},{E+6,11,"\n","save"},
    {H,ANY,"5","back"},{F,4,"\201\201\201\n","reopen"},{F,1,"c","copysrc"},{F+3,1,"B\n","copyname"},
    {F,2,"\n","copydst"},{E,11,"\033","readback"},
    {H,ANY,"5","again"},{F,4,"\201\201\201\n","folder"},{F,2,"\201d","delete"},{F+4,2,"\n","remove"},
    {F,1,"\010","deleted"},{F,4,"\033","parent"},
    {H,ANY,"6","startnote"},{E,0,"R9","untitled"},{E,2,"\033","newnote"},{E+6,2,"\n","confirm"},{E+5,2,"N\n","saveas"},
    {H,ANY,"7","startcalc"},{C,0,"-3*4=","calc"},{C,0xfffffff4u,"\033","negative"},
    {H,ANY,"8","startstats"},{M,1,"\203","probe"},{M,1,"","waitcache"},{M,1,"\n","cache"},{M,1,"","waitframes"},{M,1,"\033","frames"},
    {H,ANY,"9","startsettings"},{S,4,"\203\201\202\201\202","setup"},{S,0x213,"\033","options"},
    {H,ANY,"0","startgallery"},{G,0,"\202\nf","gallery"},{G,46,"\203","last"},{G,0,"\033","first"},
    {H,ANY,"","mouse",335,560,1}
};
static void setup_pointer(){
    // Every desktop launch clears the tool state. Switch within the dock
    // to verify independent pointer hit tests and software keyboard input.
    vector<Instruction> pointer={
        {C,0,"","seven",115,276,1},{C,7,"","openprefs",580,560,1},
        {S,0x213,"","vol",525,274,1},{S,0x214,"","openedit",196,560,1},
        {E,0,"","q",82,381,1},{E,1,"","savepress",680,106,1},
        {E+5,1,"","nameq",83,381,1},{E+5,1,"","nameok",687,448,1},
        {E,1,"","clickfiles",61,560,1},{F,6,"","backclick",61,560,2},
        {H,ANY,"","done"}
    };
    script.insert(script.end(),pointer.begin(),pointer.end());
}
static U &memory(U a){
    if(a>=0x100000 && a<0x108000)return tcm[(a-0x100000)/4];
    if(a>=0x80000000 && a<0x88000000){
        assert(owner!=7 || a<0x80204000 || a>=0x80210000);
        assert(a<0x80400000 || a>=0x80410000);
        assert(a<0x80800000 || a>=0x81000000);
        return ddr[(a-0x80000000)/4];
    }
    fprintf(stderr,"unexpected memory %08x @%08x\n",a,cpu.pc);abort();
}
static U read_word(U a){
    a&=~3u;
    if(a==0)return 0x800002b7; // lui t0,0x80000
    if(a==4)return 0x00028067; // jr t0
    if(a>=0x300100 && a<0x300180)return fifo[(a-0x300100)/4];
    if(a>=0x500080 && a<0x5000c0)return (a==0x5000bc)?volume:a==0x500080?cpu.pc:cycles;
    switch(a){
        case 0x400000:return frame*17;
        case 0x400014:return 0;
        case 0x300000:return head;
        case 0x300004:return tail;
        case 0x300060:return id|(buttons<<4);
        case 0x300064:return relative;
        case 0x30006c:return 0;
        case 0x500000:return cycles<busy_until;
        case 0x500014:return ++frame;
        default:return memory(a);
    }
}
static void dispatch(U led){
    auto a=script[step];
    if(a.led==H?((led&0xff0)!=a.led):led!=a.led)return;
    if(a.expected!=ANY && a.expected!=signature)return;
    if(head!=tail || pressed)return;
    if(a.name=="mouse")id=5;
    if(a.b){
        int x=a.x*2/5,y=a.y*2/5;
        motion=(U(py-y)<<16)|U((x-px)&65535);px=x;py=y;pressed=a.b;
    }
    if(a.name=="readback")assert(!memcmp(&memory(0x81002000),"hello\nworld",11));
    for(unsigned char key:a.keys){
        fifo[tail]=key;tail=(tail+1)&31;assert(head!=tail);
    }
    if(a.led!=H && a.name.rfind("wait",0)!=0){
        assert(!last_frame.empty() && owner==7);
        ofstream f("out/desk9/rv_"+a.name+".gpu",ios::binary);f.write((char*)last_frame.data(),last_frame.size()*4);
    }
    printf("%d,%s,%03x,%08x,%u,%u,%llu\n",step,a.name.c_str(),led,signature,owner,flips,(unsigned long long)cycles);
    fflush(stdout);step++;
}
static void write_word(U a,U v,U strb){
    a&=~3u;
    if(a>=0x80000000 || (a>=0x100000 && a<0x108000)){
        assert(a<0x80000000 || a>=0x80204000);
        if(a>=0x81000000 && probe_count<448){
            assert(a==(0x81000000u+((probe_count%224)>>1)*0x100000u+((probe_count&1)?0xffffc:0)));
            assert(v==(a^(probe_count<224?0x5aa5c33cu:0xa55a3cc3u)));
            assert(strb==15);probe_count++;
        }
        U &w=memory(a);for(int k=0;k<4;k++)if(strb&(1<<k))w=(w&~(255u<<(8*k)))|(v&(255u<<(8*k)));
        return;
    }
    assert(strb==15);
    if(a>=0x200000 && a<=0x201004)return;
    if(a==0x300000){head=v;return;}
    if(a==0x300060){
        relative=motion;motion=0;
        buttons=pressed;pressed=0;return;
    }
    if(a==0x400010){
        assert(v==(0x53330000u|(owner?0:7)));
        assert(cpu.pc==symbols.at(owner?"leave_store":"enter_store")+4);
        owner=v&7;head=tail=buttons=signature=0;return;
    }
    if(a==0x400008){assert(!(v&0xe000));dispatch(v);return;}
    if(a==0x500040){signature=v;return;}
    if(a==0x5000bc){assert(owner==7 && v<=4);volume=v;return;}
    if(a>=0x500000 && a<0x500040){
        assert(cycles>=busy_until);
        commands.push_back(a-0x500000);commands.push_back(v);
        if(a==0x500038){n++;assert(n<=256);}
        if(a==0x500010){
            assert(v==4 && n>0);
            last_frame=commands;commands.clear();peak=max(peak,n);n=0;
            busy_until=cycles+3500;flips++;
        }
        return;
    }
    fprintf(stderr,"unexpected write %08x @%08x\n",a,cpu.pc);abort();
}
int main(){
    setup_pointer();
    ifstream nm("out/app/main.nm");string row;
    while(getline(nm,row)){istringstream r(row);string n,k;U a;if(r>>hex>>a>>k>>n)symbols[n]=a;}
    ifstream("out/app/code.bin",ios::binary).read((char*)ddr,0x200000);
    ifstream("out/app/data.bin",ios::binary).read((char*)&ddr[0x200000/4],0x4000);
    assert(symbols.at("_start")==0x80000000);
    cpu.clk=0;cpu.ce=1;cpu.reset=1;cpu.eval();cpu.clk=1;cpu.eval();cpu.reset=0;
    puts("index,stage,led,diagnostic,owner,flips,cycles");
    for(cycles=1;step<script.size() && cycles<50000000;cycles++){
        if(cpu.debug_state==0)cpu.insn=read_word(cpu.pc);
        if(cpu.debug_state==2)cpu.rdata=read_word(cpu.addr);
        if(cpu.debug_state==4)write_word(cpu.addr,cpu.wdata,cpu.wstrb);
        cpu.clk=0;cpu.eval();cpu.clk=1;cpu.eval();assert(!cpu.fault);
    }
    if(step!=script.size())fprintf(stderr,"timeout step %u, PC %08x signature %x\n",step,cpu.pc,signature);
    assert(step==script.size() && volume==4 && probe_count==448 && memory(0x81060000)==1);
    for(int i=0;i<64;i++)assert(memory(0x803fbf00+4*i)==0xc01db000u+i);
    fprintf(stderr,"PASS exact RV32I desktop firmware, %u transitions, %u GPU submissions, peak %u, 448 high DDR probe writes, owner and stack checks\n",step,flips,peak);
    cpu.final();
}
