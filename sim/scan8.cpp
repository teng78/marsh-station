// NXV3. Independent consumer of the actual VGA pins, row DMA and serial wire.
#include "Vscanout.h"
#include "verilated.h"
#include <fstream>
#include <iostream>
#include <deque>
#include <vector>
#include <cassert>
#include <cstdint>
#include <cstring>
using namespace std;
struct Burst {unsigned a,n;};
int main(int argc,char **argv){
    Verilated::commandArgs(argc,argv);
    Vscanout v;
    string name=argv[1];
    vector<uint16_t> p(480000);
    ifstream raw(name+".raw",ios::binary),meta(name+".aux",ios::binary);
    assert(raw.read((char*)p.data(),960000));
    for(int j=0;j<8720;j++){
        int m=meta.get();assert(m!=-1);
        p[2*j]|=(m&15)<<12;p[2*j+1]|=(m&240)<<8;
    }
    int font[4096];ifstream rom("rtl/display_font.hex");
    for(int &b:font)assert(rom>>hex>>b);
    deque<Burst> q;
    ofstream serial(argc>2?argv[2]:"out/scan8.bin",ios::binary);
    int until=-1,bit=0,data=0,unique=0;
    v.report_ok=1;v.panel_valid=0;v.text_valid=0;v.valid=0;v.accept=0;
    v.rstn=0;v.ticket=48;v.ticket_valid=0;
    auto edge=[&](){v.pix=0;v.eval();v.pix=1;v.eval();};
    for(int i=0;i<6;i++)edge();
    v.rstn=1;
    auto cell=[](int which,int address)->int{
        if(address==0)return which==1?'H':'Z';
        if(address==79)return '!';
        if(address==5)return 0;
        return 32+(which*23+address)%95;
    };
    int last=0,ph=0,pv=0;
    const int frame=1056*628;
    for(int t=0;t<34*frame;t++){
        int a=t%frame,h=a%1056,y=a/1056,f=t/frame;
        v.ticket_valid=(f==0 || f==30);
        v.text_valid=0;
        auto text=[&](uint64_t w){v.text_data=w;v.text_valid=1;};
        if(f==4 || f==11){
            int k=a-180000;
            if(k==-1)text((1ull<<49)|(f==4?2:3));
            if(k>=0 && k<1024){
                uint64_t w=uint64_t(k*4)<<36 | (15ull<<32);
                for(int l=0;l<4;l++){
                    int pos=4*k+l;
                    w|=uint64_t(pos==5?1:cell(f==4?1:2,pos))<<(8*l);
                }
                text(w);
            }
            // Cancel the partly completed copy; row wraps through 31 -> 0.
            if(k==18700)text((0x1000ull<<36)|(1ull<<32)|(f==4?0:31));
            if(k==18701)text((0x1004ull<<36)|(3ull<<32)|79);
        }
        if(f==29 && a==80000)text((1ull<<49)|1);
        v.accept=(t%7!=3);v.valid=!q.empty() && t%11!=7;
        if(v.valid){
            auto &b=q.front();assert(b.a+8<=480000);
            memcpy(&v.reply[0],p.data()+b.a,16);v.reply[4]=b.n==1?4:0;
        }
        v.pix=0;v.eval();
        if(v.valid && v.take){
            auto &b=q.front();b.a+=8;if(!--b.n)q.pop_front();
        }
        if(v.req && v.accept){
            unsigned addr=(v.cmd[4]>>16)|(v.cmd[5]<<16);
            assert(addr>=0x80900000 && addr<0x80900000+960000 && !(addr&15));
            q.push_back({(addr-0x80900000)/2,1+(v.cmd[5]>>16&15)});
        }
        v.pix=1;v.eval();
        int actual=(v.VGA_R<<8)+(v.VGA_G<<4)+v.VGA_B;
        if(actual!=last || v.VGA_HS!=ph || v.VGA_VS!=pv){
            cerr<<"scan mismatch at "<<f<<" "<<h<<" "<<y<<" rgb "<<hex<<actual<<" expected "<<last<<endl;return 1;
        }
        assert(!(v.stats[0]&0xffff0008));
        ph=h>=840 && h<968;pv=y>=601 && y<605;last=0;
        if(h<800 && y<600){
            if(f>=5 && f<31){
                if(h>=80 && h<720 && y>=60 && y<540 && (h&7)<7 && ((y-60)&15)<15){
                    int row=(((y-60)/16)+(f<12?0:31))&31;
                    int address=row*128+(h-80)/8,gy=(y-60)&15;
                    int glyph=font[2048+cell(f<12?1:2,address)*16+gy];
                    bool blink=(((f-1)*frame+600*1056)>>24)&1;
                    if((glyph&(128>>(h&7))) || (address==79 && gy>=13 && blink))last=0xbfc;
                }
            } else if(f>0)last=p[y*800+h]&4095;
        }
        if(until<0 && !v.uart_tx){until=t+30;bit=0;data=0;}
        if(t==until){
            if(bit==8){assert(v.uart_tx);serial.put(char(data));until=-1;unique++;}
            else{data|=v.uart_tx<<bit++;until+=20;}
        }
    }
    cout<<"PASS scanout 34 frames, 16320000 active RGB pixels plus porch/sync, interrupted copy, two owners, first/last glyph, wrap, blink, return. UART bytes "<<unique<<endl;
}
