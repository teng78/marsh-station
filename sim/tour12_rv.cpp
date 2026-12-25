// Execute the linked RV32I application without patching any instructions.
// Ideal memory, MMIO level inputs, synthetic wall clock, GPU busy and audio.
// This measures control flow and safety, not hardware fps or analog signals.
#include "Vrv32_core.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
using namespace std;
using U=uint32_t;
using Q=uint64_t;
static Vrv32_core cpu;
static U ram[0x8000000/4],tcm[8192],textbuf[1024],fifo[32];
static U head,tail,up=255,id=3,owner,led,stage,flips,signature,peak,probes,retired;
static U runptr,code_end,tcm_end,game_end,main_min=0x80400000,private_min=0x80215000;
static U moved,button,button_sample,load_time,last_sound,shots,reloads,hits,kills;
static bool enabled,escape_event,done;
static Q ce,busy_until;
static constexpr U per_ms=4096;
static U now(){return U(ce/per_ms);}
static U frames(){return U(ce*40000ull/(1056ull*628*per_ms));}
static const char *name[]={"BTNU_full","T_game_escape","L_wrap_BTNU","t_cpu_escape","mouse_right","Files","Terminal"};
static U test,started_at,phase_at,cancel_at,rounds,intro_bits,charts,checks;
static U gphase,private_calls,game_clears;
static map<string,U> syms;
static U control_store;
static set<U> service_stores;
static set<U> fire,water,stars,prefs;
static U shell_end,vfs_end,cmd_idx,prog,active,cli,game_entered,screen0;
static U finished,menu,classic,shell_steps,views,albums,note_len,calc,flash_reads,reader;
static bool shell_lent;
static vector<U> shell_snapshot;
static string lasttext;
static const char *programs[]={"sort.c","fib.c","hello.c","fire.c","water.c","stars.c"};
// Minimum per-page residence in synthetic ms, except interrupted pages.
static const U duration[]={0,6500,7000,16120,9000,9000,7500,5000,9000,7000,7000,7000,7000,7000,11000,9000,12000,16000,12600};
static const U expected_steps[]={28,24,18}, expected_hash[]={0xf34943e2,0x18430cc8,0x108bd78b};
static vector<U> cmds;
static FILE *csv;
static const U owner_for[]={0,0,3,2,7,7,7,7,7,7,7,7,7,7,3,7,7,1,7};
[[noreturn]] static void fail(const char *s,int line,U addr=0){
    fprintf(stderr,"FAIL line=%d %s test=%u stage=%u ms=%u pc=%08x addr=%08x owner=%u led=%08x ce=%llu\n",
        line,s,test,stage,now(),cpu.pc,addr,owner,led,(unsigned long long)ce);
    exit(1);
}
#define CHECK(v) do{if(!(v))fail(#v,__LINE__);}while(0)
#define ADDR(v) do{if(!(v))fail(#v,__LINE__,a);}while(0)
static U &at(U a){return ram[(a-0x80000000)/4];}
static U &mem(U a,bool wr){
    if(a>=0x100000 && a<0x108000){
        ADDR(a<tcm_end);
        return tcm[(a-0x100000)/4];
    }
    ADDR(a>=0x80000000 && a<0x88000000);
    ADDR(!wr || a>=0x80204000);
    if(a>=0x80204000 && a<0x803fbf00){
        if(a<shell_end)ADDR(owner==2 || (!owner && wr));
        else if(a>=0x80210000 && a<0x80210010)ADDR(!owner || owner==3 || owner==7);
        else if(a>=0x80213fc0 && a<0x80215000)ADDR(owner==3 || owner==7 || !owner);
        else if(a>=0x80216000 && a<vfs_end)ADDR(owner==2 || owner==7 || (!owner && wr));
        else if(a>=0x80218000 && a<game_end){
            ADDR(owner==1 || (!owner && wr));
            if(!owner)game_clears++;
        }else fail("outside linked overlays",__LINE__,a);
    }
    if(a>=0x803fbf00 && a<0x803fc000)ADDR(wr?!owner && !stage:!owner || owner==2);
    if(a>=0x80400000 && a<0x81000000)ADDR(owner==2 && a<0x80410000);
    // The user files, directory entries and probe status may not change.
    if(wr && started_at && a>=0x81000000){
        ADDR((a<0x81000014 && (!owner || owner==7)) ||
             (a>=0x81002000 && a<0x81003000 && owner==7));
    }
    return at(a);
}
static void guards(){
    for(U i=0;i<64;i++)CHECK(at(0x803fbf00+4*i)==0xc01db000u+i);
    if(private_calls)for(U i=0;i<16;i++)CHECK(at(0x80213fc0+4*i)==0x4c414200u+i);
    for(U i=0;i<16;i++){
        CHECK(tcm[4+i]==0x43505200u+i);
        CHECK(tcm[(19264-64)/4+i]==0x43505200u+i);
    }
}
static void key(U k){CHECK(((tail+1)&31)!=head && owner!=1);fifo[tail]=k;tail=(tail+1)&31;}
static void type(const string &s){CHECK(head==tail);for(unsigned char c:s)key(c);}
static string screen(){return string((char*)textbuf,sizeof textbuf);}
static void capture_text(){
    if(test)return;
    ofstream out("out/tour12_rv/act"+to_string(stage)+".txt");
    for(U r=0;r<30;r++){
        string line=screen().substr(((r+screen0)&31)*128,80);
        replace(line.begin(),line.end(),'\0',' ');out<<line<<"\n";
    }
    CHECK(out.good());
}
static void note(const char *what){
    printf("%s,%s,%u,%u,%u,%04x,%08x,%u,%u,%u,%u,%u,%llu\n",name[test],what,now(),stage,owner,
        led&65535,signature,flips,peak,shots,reloads,kills,(unsigned long long)ce);
    fflush(stdout);
}
static void enter_stage(U n){
    if(n==stage)return;
    CHECK(n<=18 && !owner && ce>=busy_until && cmds.empty());
    guards();
    if(stage && !cancel_at){
        U elapsed=now()-phase_at;
        CHECK(elapsed+1>=duration[stage] && elapsed<=duration[stage]+1000);
        switch(stage){
        case 1:CHECK(intro_bits==31);break;
        case 2:CHECK(checks==7);break;
        case 3:CHECK(shell_steps==6);break;
        case 4:CHECK(views==3);break;
        case 5:CHECK(note_len==strlen("Marsh Station\nRV32I + DDR2\nWelcome to the demo."));break;
        case 6:CHECK(calc==4096);break;
        case 7:CHECK(menu==127);break;
        case 8:case 9:case 10:CHECK(finished==stage-7 && signature==expected_hash[stage-8]);break;
        case 11:CHECK(fire.size()>=24);break;
        case 12:CHECK(water.size()>=24);break;
        case 13:CHECK(stars.size()>=24);break;
        case 14:CHECK(classic==3);break;
        case 15:CHECK(prefs.size()>=3);break;
        case 16:CHECK(albums==7);break;
        case 17:CHECK(hits>=3 && kills>=3 && reloads==1 && shots>=3 && gphase==15);break;
        case 18:CHECK(charts==7);break;
        }
    }
    if(n){
        CHECK(started_at && (n==stage+1 || (stage==18 && n==1 && test==2)));
        if(n==1)rounds++;
    }else{
        CHECK(started_at && (cancel_at || test==0));
        if(test==0)CHECK(stage==18 && rounds==1);
        if(test==1)CHECK(stage==17 && reloads==1 && !escape_event);
        if(test==2)CHECK(stage==1 && rounds==2);
        if(test==3)CHECK(stage==2 && (checks&1));
        if(test==4)CHECK(stage==1);
    }
    stage=n;phase_at=now();note(n?"enter":"stop");
}
// Drive the real Files picker, C pages and S2 command parser via the keyboard FIFO.
static void app_led(U z){
    if(owner==7 && z==0x950){
        CHECK(test==5 && !active);
        if(!cli){CHECK(signature==3);key(129);key(129);key(10);cli=1;}
        else if(cli==1 && signature==6){
            CHECK(lasttext.find("ENTER  /  RUN")!=string::npos);
            for(auto p:programs)CHECK(lasttext.find(p)!=string::npos);
            key('v');key(129);key(27);key(10);cli=2;
        }else if(cli==2 && signature>6){
            CHECK(lasttext.find("READ ONLY")!=string::npos);
            if(!reader++)note("source");
        }else if(cli==3){
            CHECK(signature==6 && reader && lasttext.find("/programs")!=string::npos);
            note("files_restored");
            if(prog<6){key(129);key(10);cli=2;}
            else{key(27);cli=4;}
        }
    }else if(owner==7){
        CHECK(prog<6 && z==0x610+prog*16);
        if(!active){note(programs[prog]);active=1;}
        if(active==1 && (led>>16)>=2){key(27);active=2;note("lab_esc");}
    }else if(owner==1){
        CHECK(test==6 && z==0x1000 && prog==6);
        if(!game_entered){game_entered=1;note("game_ready");escape_event=true;}
    }else if(owner==2){
        CHECK(test==6 && z==0x1000 && !active);
        const char *commands[]={"echo keeper > note","cd /programs","ls","run sort.c","fib","hello.c",
            "run /programs/fire.c","water.c","run stars","game","pwd","cd ..","cat note","exit"};
        CHECK(cmd_idx<14);
        if(!cmd_idx)CHECK(screen().find("flash unavailable. RAM only")!=string::npos);
        if(cmd_idx==3)for(auto p:programs)CHECK(screen().find(p)!=string::npos);
        if(cmd_idx>=3 && cmd_idx<=9)CHECK(prog==cmd_idx-3);
        if(cmd_idx==10)CHECK(game_entered && !escape_event);
        if(cmd_idx==11)CHECK(screen().find("\0/programs"s)!=string::npos);
        if(cmd_idx==13)CHECK(screen().find("\0keeper"s)!=string::npos);
        note(commands[cmd_idx]);type(string(commands[cmd_idx++])+"\n");
    }
}
static void on_led(U value){
    led=value;U z=value&65535;
    CHECK(z!=0xb0f && z!=0x50f && z!=0x51f && z!=0x1f00 && z!=0x1e00 && z!=0x40f && z!=0x6ff && z!=0x1fff);
    if(!stage && z>=0x340 && z<=0x344){
        CHECK(!owner && now()>0 && at(0x81060000)==1 && probes==448);
        if(started_at){
            CHECK(!enabled && !escape_event && head==tail && !shell_lent && !active);
            CHECK(!at(0x81000000) && !at(0x81000004) && at(0x81000008)==4 && !at(0x8100000c) && !at(0x81000010));
            CHECK(!shots || last_sound==0);
            CHECK(!tcm[0] && !tcm[1] && tcm[2]==220 && tcm[3]==130);
            guards();note("desktop");
            if(cancel_at)CHECK(now()-cancel_at<=300);
            if(test==5)CHECK(prog==6 && cli==4 && reader);
            if(test==6)CHECK(prog==6 && game_entered && cmd_idx==14 && flash_reads==1);
            fprintf(stderr,"PASS %s duration=%u synthetic ms, exit=%u ms fire=%zu water=%zu stars=%zu shots=%u hits=%u kills=%u reloads=%u charts=%u launched=%u\n",
                name[test],now()-started_at,cancel_at?now()-cancel_at:0,fire.size(),water.size(),stars.size(),shots,hits,kills,reloads,charts,prog);
            fflush(stderr);
            if(++test==7){done=true;return;}
        }
        intro_bits=charts=checks=cancel_at=rounds=gphase=0;
        finished=menu=classic=shell_steps=views=albums=note_len=calc=prog=0;
        fire.clear();water.clear();stars.clear();prefs.clear();shots=hits=kills=reloads=0;started_at=now();
        if(test==0){up=(up+1)&255;CHECK(id==3 && up==0);}
        else if(test==4){id=5;moved=(62u<<16)|88u;button=1;}
        else{id=4;key(test==1?'T':test==2?'L':test==3?'t':test==5?'5':'2');}
        note("trigger");return;
    }
    if(!stage){if(test>=5 && owner)app_led(z);return;}
    CHECK(owner==owner_for[stage]);
    bool changed=false;
    if(stage==1){
        CHECK(z>=0xb00 && z<=0xb04);
        U bit=1u<<(z-0xb00);changed=!(intro_bits&bit);intro_bits|=bit;
        if(test==2 && rounds==2 && z==0xb02 && !cancel_at){up=(up+1)&255;cancel_at=now();note("BTNU");}
        if(test==4 && z==0xb01 && !cancel_at){button=2;cancel_at=now();note("right_click");}
    }else if(stage==2){
        changed=true;
        CHECK(screen().find("LIVE TOUR / ESC EXIT")==26*128+6);
        if(z==0x500)checks|=1;
        else if(z==0x508){
            checks|=2;
            if(test==3 && !cancel_at){key(27);cancel_at=now();note("ASCII_ESC");}
        }else{
            CHECK(z==0x501 && checks==3);
            CHECK(screen().find("Test mask   0000003F   PASS")!=string::npos && screen().find("03BC50AC    expected 03BC50AC")!=string::npos);
            guards();checks|=4;capture_text();
        }
    }else if(stage==3){
        if(z==0x1000)return;
        CHECK(z==0xc10+shell_steps && screen().find("TEMPORARY RAMFS")!=string::npos);
        if(z==0xc11)for(auto p:programs)CHECK(screen().find(p)!=string::npos);
        if(z==0xc15){CHECK(screen().find("\0RV32I online"s)!=string::npos);capture_text();}
        shell_steps++;changed=true;
    }else if(stage==4){
        CHECK(z==0x950 && (signature==3 || signature==6));
        U bit=signature==3?1:2;changed=!(views&bit);views|=bit;
    }else if(stage==5){CHECK(z==0x960);changed=note_len!=signature;note_len=signature;}
    else if(stage==6){CHECK(z==0x970);changed=calc!=signature;calc=signature;}
    else if(stage==7){
        CHECK(z>=0x600 && z<=0x606);
        U bit=1u<<(z-0x600);changed=!(menu&bit);menu|=bit;
    }else if(stage<=10){
        U i=stage-8,base=0x610+16*i;
        CHECK(z==base || z==base+2);
        if(z==base+2){
            CHECK((value>>16)==expected_steps[i] && signature==expected_hash[i]);
            changed=finished!=i+1;finished=i+1;
        }
    }else if(stage<=13){
        CHECK(z==0x640+16*(stage-11));
        auto &s=stage==11?fire:stage==12?water:stars;
        s.insert(signature);changed=s.size()==1;
        if((value>>16)==1 && stage==11)CHECK(signature==0x03f711ac);
    }else if(stage==14){
        CHECK(screen().find("LIVE TOUR / ESC EXIT")==26*128+6);changed=true;
        if(z!=0x400 && z!=0x408){
            CHECK(z==0x401+classic && screen().substr((9+4*classic)*128+46,4)=="PASS");
            guards();if(++classic==3)capture_text();
        }
    }else if(stage==15){CHECK(z==0x990);changed=prefs.insert(signature).second;}
    else if(stage==16){
        CHECK(z==0x9a0 && (signature==0 || signature==41 || signature==45));
        U bit=signature==0?1:signature==41?2:4;changed=!(albums&bit);albums|=bit;
    }else if(stage==17){
        CHECK((z&0x1800)==0x1000 && ((value>>16)&2047)==shots);
        U bit=z==0x1000?1:z&128?4:reloads?8:2;
        changed=!(gphase&bit);gphase|=bit;
        kills=max(kills,z&31);
        if(test==1 && bit==4 && !cancel_at){escape_event=true;cancel_at=now();note("SET2_ESC");}
    }else CHECK(z==0x980 && signature==1);
    if(changed)note("led");
}
static U read_word(U a){
    a&=~3u;
    if(a>=0x300100 && a<0x300180)return fifo[(a-0x300100)/4];
    if(a>=0x500080 && a<0x5000c0){
        const U ticks=U(ce*50000/per_ms);
        U regs[]={cpu.pc,retired+retired/4,retired,ticks,ticks/7,retired,retired/40,retired/3,retired/50,
                  ticks/11,ticks/30,574900,retired/7,retired/70,flips,4};
        return regs[(a-0x500080)/4];
    }
    switch(a){
        case 0x400000:return now()-12771; // force a wrap during the first tour
        case 0x400010:return owner&3;
        case 0x400014:return 0;
        case 0x300000:return head;
        case 0x300004:return tail;
        case 0x300008:ADDR(owner==2);return 0;
        case 0x300068:ADDR(owner==1 && test==6);return 0;
        case 0x700004:ADDR(owner==2 && test==6 && flash_reads==1);return 4;
        case 0x300010:ADDR(owner==1);return (enabled?16:0)|(escape_event?1:0);
        case 0x300014:ADDR(escape_event && owner==1);return 0x80000276;
        case 0x30004c:ADDR(owner==1);return 0;
        case 0x300060:return id|(button_sample<<4);
        case 0x300064:{U d=moved;moved=0;return d;}
        case 0x30006c:return up;
        case 0x500000:return ce<busy_until;
        case 0x500014:return frames()-513;
        case 0x600018:{
            ADDR(owner==1 && reloads);
            U count=(now()-load_time)*30/1000;
            return count>=21?0:21-count;
        }
        case 0x803000:return U(ce*50000/per_ms);
        default:return mem(a,false);
    }
}
static void mask_store(U &word,U v,U strb){
    for(int i=0;i<4;i++)if(strb&(1<<i)){
        U m=255u<<(i*8);word=(word&~m)|(v&m);
    }
}
static void gpu_write(U a,U v){
    static U n,xy,ink,loaded,wet;
    static string text,bar;
    if(a==0x500040){ADDR(owner==7);signature=v;return;}
    if(a==0x500044){ADDR(owner==7 && ce>=busy_until);return;}
    ADDR(ce>=busy_until && owner!=3);
    if(a==0x50001c){ADDR(owner==1 && v==0x52455354 && !n);return;}
    U offset=a-0x500000;
    cmds.push_back(offset);cmds.push_back(v);
    if(offset==4)xy=v;
    if(offset==12)ink=v;
    if(offset==72){wet=v;loaded=0;}
    if(offset==76)loaded++;
    if(offset==56){
        n++;CHECK(n<=256);
        if((v&3)==1)for(U k=ink;k;k>>=8){
            char c=k&255;
            text+=c;
            if((xy>>16)==574)bar+=c;
        }
    }
    if(offset!=16)return;
    CHECK(v==4 && n && (!stage || owner==owner_for[stage]));
    peak=max(peak,n);flips++;
    bool save=false;
    if(stage){
        CHECK(bar.find(test==2?"LOOP":"TOUR")==0);
        string number=(stage<10?"0":"")+to_string(stage)+"/18";
        CHECK(bar.find(number)!=string::npos && bar.find("KIPS")!=string::npos && bar.find("MB/S")!=string::npos && bar.find("FPS")!=string::npos);
        if(stage>=8 && stage<=10 && text.find("PASS")!=string::npos)save=finished==stage-8;
        if(stage==11 || stage==12){
            CHECK(loaded==2304 && wet==(stage==12));
            save=(stage==11?fire:water).size()==20;
        }
        if(stage==13)save=stars.size()==20;
        if(stage==17)save=reloads && last_sound==2 && now()-load_time<40;
        if(stage==18){
            U bit=text.find("1/3  LOAD")!=string::npos?1:text.find("2/3  CACHE")!=string::npos?2:text.find("3/3  FRAMES")!=string::npos?4:0;
            CHECK(bit && text.find("112 MIB PROBE OK")!=string::npos);
            if(!(charts&bit)){charts|=bit;note("chart");save=true;}
        }
        if(stage==1 && intro_bits==15 && now()-phase_at>2000)save=true;
        if((stage>=4 && stage<=7) || stage==15 || stage==16){
            static U saved;
            if(saved!=stage && now()-phase_at>=duration[stage]-1000){save=true;saved=stage;}
        }
    }else{CHECK(bar.find("KIPS")==string::npos);lasttext=text;}
    fprintf(csv,"%u,%u,%u,%u,%u,%u,%u,%s\n",test,now(),stage,owner,flips,n,loaded,bar.c_str());
    if(save && !test){
        ofstream file("out/tour12_rv/act"+to_string(stage)+"_"+to_string(flips)+".gpu",ios::binary);
        file.write((char*)cmds.data(),cmds.size()*4);CHECK(file.good());
    }
    cmds.clear();n=loaded=0;text.clear();bar.clear();
    busy_until=ce+per_ms*(12+flips%8);
}
static void write_word(U a,U v,U strb){
    a&=~3u;
    if(a>=0x80000000 || (a>=0x100000 && a<0x108000)){
        if(a>=0x81000000 && probes<448){
            ADDR(a==0x81000000u+((probes%224)>>1)*0x100000u+((probes&1)?0xffffc:0));
            ADDR(v==(a^(probes<224?0x5aa5c33cu:0xa55a3cc3u)) && strb==15);probes++;
        }
        if(a>=0x803fc000 && a<0x80400000 && (v || strb!=15))main_min=min(main_min,a);
        if(a>=0x80214000 && a<0x80215000 && (owner==3 || owner==7) && (v || strb!=15))private_min=min(private_min,a);
        U &word=mem(a,true);mask_store(word,v,strb);
        if(a==runptr)enter_stage(word);
        return;
    }
    if(a>=0x200000 && a<0x201000){
        ADDR(!owner || owner==3 || owner==2 || (owner==7 && test==5 && !active && v==0));mask_store(textbuf[(a-0x200000)/4],v,strb);return;
    }
    ADDR(strb==15);
    if(a==0x201000){screen0=v;return;}
    if(a==0x201004 || a==0x40000c)return;
    if(a==0x300068){ADDR(owner==1 && test==6 && v==1);return;}
    if(a==0x70001c){ADDR(owner==2 && test==6 && v<=2 && service_stores.count(cpu.pc));return;}
    if(a==0x700000){ADDR(owner==2 && test==6 && v==0x10000 && cpu.pc==control_store && flash_reads++==0);return;}
    if(a==0x300000){if(owner!=1)head=v;return;}
    if(a==0x300018){
        ADDR(owner==1);
        if(v==1){ADDR(escape_event);escape_event=false;}
        else{ADDR(v==2 || v==4);enabled=v==2;}
        return;
    }
    if(a==0x300060){button_sample=button;button=0;return;}
    if(a==0x400010){
        U next=v&7;
        ADDR((v>>3)==(0x53330000u>>3) && ce>=busy_until && cmds.empty());
        ADDR(cpu.pc==syms.at(owner?"leave_store":"enter_store")+4);
        if(stage)ADDR(owner?(!next && owner==owner_for[stage]):(next==owner_for[stage] && next));
        else{
            ADDR(test>=5 && (!next!=!owner));
            if(owner==2 && cmd_idx>=4 && cmd_idx<=10){
                CHECK(!shell_lent);shell_lent=true;
                shell_snapshot.assign(&at(0x80204000),&at(shell_end));
                shell_snapshot.insert(shell_snapshot.end(),textbuf,textbuf+1024);
                shell_snapshot.insert(shell_snapshot.end(),&at(0x80400000),&at(0x80410000));
            }
            if(next==2 && shell_lent){
                auto i=shell_snapshot.begin();CHECK(equal(&at(0x80204000),&at(shell_end),i));i+=(shell_end-0x80204000)/4;
                CHECK(equal(textbuf,textbuf+1024,i));i+=1024;
                CHECK(equal(&at(0x80400000),&at(0x80410000),i));
                shell_lent=false;note("shell_restored");
            }
            if(owner==7 && active){
                CHECK(active==2);guards();prog++;active=0;
                if(test==5)cli=3;
            }
        }
        if(next==1){
            ADDR(game_clears==(game_end-0x80218000)/4);game_clears=0;
            for(U p=0x80218000;p<game_end;p+=4)CHECK(!at(p));
        }
        if(owner==1)CHECK(!enabled && last_sound==0);
        owner=next;head=tail=button_sample=0;note(next?"acquire":"release");return;
    }
    if(a==0x400008){on_led(v);return;}
    if(a>=0x500000 && a<=0x50004c){gpu_write(a,v);return;}
    if(a==0x600004){
        ADDR(owner==1);last_sound=v;
        if(v==1)shots++;
        if(v==2){load_time=now();reloads++;note("reload");}
        if(v==9 || v==10)hits++;
        return;
    }
    fail("unexpected MMIO store",__LINE__,a);
}
int main(int argc,char **argv){
    if(argc==2 && string(argv[1])=="entries")test=5;
    ifstream nm("out/app/main.nm");string row;
    while(getline(nm,row)){
        istringstream r(row);string n,k;U a;
        if(r>>hex>>a>>k>>n)syms[n]=a;
    }
    ifstream stores("generated/stores.vh");
    while(getline(stores,row)){
        istringstream r(row);string tag,key,word;
        if(r>>tag>>key>>word && word.find("32'h")==0){
            U a=stoul(word.substr(4),nullptr,16);
            if(key=="READ_CTRL0")control_store=a;
            if(key.find("SERVICE")==0)service_stores.insert(a);
        }
    }
    CHECK(control_store && service_stores.size()==3);
    runptr=syms.at("run");code_end=syms.at("__rom_end");tcm_end=syms.at("__viz_end");game_end=syms.at("__game_end");
    shell_end=syms.at("__shell_end");vfs_end=syms.at("__vfs_end");
    CHECK(syms.at("work")==0x100000 && runptr==0x104b40 && tcm_end<=0x108000);
    CHECK(syms.at("_start")==0x80000000 && code_end<=0x80200000);
    ifstream code("out/app/code.bin",ios::binary);
    code.read((char*)ram,0x200000);CHECK(code.gcount()==code_end-0x80000000);
    ifstream data("out/app/data.bin",ios::binary);
    data.read((char*)&at(0x80200000),0x4000);CHECK(data.gcount()>0);
    csv=fopen("outputs/tour12_rv/frames.csv","w");CHECK(csv);
    fprintf(csv,"trial,synthetic_ms,stage,owner,submission,draws,grid_words,overlay_text\n");
    fprintf(stderr,"Real RV32I RTL + linked HX31 sections, ideal RAM, synthetic clocks/metrics/GPU busy/audio countdown and input registers. No board timing claim.\n");
    puts("trial,event,synthetic_ms,stage,owner,led,signature,submission,peak,shots,reloads,kills,ce");
    cpu.clk=0;cpu.ce=1;cpu.reset=1;cpu.eval();cpu.clk=1;cpu.eval();cpu.reset=0;
    const U isolated=syms.at("call_isolated");
    for(ce=1;!done && now()<(test<5?540000u:started_at+9000u);ce++){
        if(cpu.debug_state==0){
            U p=cpu.pc;
            if(p==0)cpu.insn=0x800002b7;
            else if(p==4)cpu.insn=0x00028067;
            else{
                CHECK(p>=0x80000000 && p<code_end);
                if(p==isolated){CHECK((owner==3 && (stage==2 || stage==14)) || (owner==7 && test>=5));private_calls++;}
                cpu.insn=at(p);
            }
        }else if(cpu.debug_state==1)retired++;
        else if(cpu.debug_state==2)cpu.rdata=read_word(cpu.addr);
        else if(cpu.debug_state==4)write_word(cpu.addr,cpu.wdata,cpu.wstrb);
        cpu.clk=0;cpu.eval();cpu.clk=1;cpu.eval();CHECK(!cpu.fault);
    }
    CHECK(done && test==7 && private_calls==(argc==1?28u:12u) && private_min<0x80215000 && main_min<0x80400000);
    CHECK(!fclose(csv));cpu.final();
    if(argc==1)fprintf(stderr,"PASS 18 stages, complete tour + loop rollover + ASCII and Set2 ESC + BTNU wrap and cancel + mouse launch and cancel.\n");
    fprintf(stderr,"PASS Files source and six labs, Terminal six labs + game, ESC restores original shell state and cwd, RAM-only Flash failure simulated. Submissions=%u peak=%u private_calls=%u main_low_nonzero_or_partial=%08x private_low_nonzero_or_partial=%08x. TCM, stack guards, owner STORE PCs, shell pool, no Flash during tour OK.\n",
            flips,peak,private_calls,main_min,private_min);
}
