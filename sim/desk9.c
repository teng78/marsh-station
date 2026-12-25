#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "workspace.c"
#include "station.h"
static Ui9 u;
static unsigned launched;
void launch_program(unsigned i){assert(i<PROGRAM_COUNT);launched=i+1;}
static FILE *out;
static int n,peak;
static unsigned width,height,x,y;
void gpu(unsigned reg,unsigned d){
    if(out){fwrite(&reg,4,1,out);fwrite(&d,4,1,out);}
    if(reg==4){x=d&65535;y=d>>16;}
    if(reg==8){width=d&1023;height=d>>16&1023;}
    if(reg==56){
        n++;
        if((d&3)==1)assert(x+width<=800 && y+height<=600);
    }
    if(reg==G_CMD){
        if(n>peak)peak=n;
        if(n>256)fprintf(stderr,"OVERFLOW app %d modal %d commands %d\n",u.app,u.modal,n);
        assert(n<=256 && n>0);
        n=0;
    }
}
static void shot(const char *s){
    char name[128];snprintf(name,sizeof name,"out/desk9/%s.gpu",s);
    out=fopen(name,"wb");assert(out);
    if(u.app==0)desk_paint(0,4,4,0,0,33,0);
    else paint9(&u,0);
    fclose(out);out=0;
}
static void key(int k){event9(&u,k);}
static void click(int px,int py){
    u.mouse=1;u.mx=px;u.my=py;u.hot=-1;u.tap=1;
    paint9(&u,0);key(u.hot);u.tap=0;
}
static void type9(const char *s){while(*s)key(*s++);}
static void load9(int i){start9(&u,i);assert(!u.next && !u.modal);}
int main(void){
    inject_alias=1;assert(check9()==2);
    inject_alias=0;workspace_init();assert(ddr_status==1);
    assert(!vfs_mount(&disk9,0));
    shot("desktop");
    for(int i=0;i<5;i++)for(int j=0;j<6;j++)desk_paint(i,4,j,610,435,12,0);
    for(int i=FILES;i<=ALBUM;i++)assert(dock_at(50+(i-FILES)*127,540)==i);
    load9(FILES);assert(u.nfiles==3);shot("files");
    key(K_DOWN);key(K_DOWN);key('d');assert(!u.modal && u.message);key(ENTER);
    assert(u.nfiles==6 && same(u.path,"/programs"));shot("programs");
    for(unsigned i=0;i<6;i++){
        Info *r=&u.rows[u.selected];
        assert(packaged(r->id) && same(r->name,program_name(i)));
        assert(program_id(r->name)==(int)i && same(program_source(i),sources[i]));
        assert(r->size==strlen(sources[i]) && r->size>0);
        type9("cmdn");assert(!u.modal && u.message);
        key('v');assert(u.reader && !u.dirty);
        if(!i)shot("source");
        for(int j=0;j<80;j++){key(K_DOWN);paint9(&u,0);}
        key('z');key(SAVE_NOTE);assert(!u.dirty && u.reader);
        key(ESC);key(ENTER);assert(!u.reader && !u.next && launched==i+1);
        key(K_DOWN);
    }
    assert(vfs_store("X","Z",1,0)==READ_ONLY);
    assert(vfs_store("sort.c","Z",1,0)==READ_ONLY);
    key(8);assert(u.nfiles==3 && u.selected==0);
    printf("PASS R12 6 C files, source view, run handoffs and write protection\n");
    
    key(ENTER);assert(u.next==EDIT_NOTE);load9(u.next);shot("welcome");
    assert(!memcmp(scratch,"Welcome",7));
    key(ESC);assert(u.next==HOME);load9(FILES);
    type9("mProjects\n");assert(u.nfiles==4);
    key(ENTER);assert(u.nfiles==0 && !strcmp(u.path,"/Projects"));
    type9("na.txt\n");assert(u.nfiles==1);key(ENTER);load9(u.next);
    type9("abcdef\nxzy");key(K_LEFT);key(8);key(K_RIGHT);key('z');
    assert(!memcmp(scratch,"abcdef\nxyz",10));
    key(K_UP);assert(u.caret==3);key(K_DOWN);assert(u.caret==10);
    key(ESC);shot("save");key(ESC);assert(u.dirty && !u.next);key(ESC);key(ENTER);
    assert(!u.dirty && u.next==HOME);load9(FILES);assert(u.rows[0].size==10);
    type9("cb.txt\n");assert(u.nfiles==2);key(ENTER);load9(u.next);
    assert(!memcmp(scratch,"abcdef\nxyz",10));key('X');key(ESC);key('d');load9(FILES);
    type9("ca.txt\n");assert(u.modal==DUPLICATE && u.message);
    key(ESC);key('d');key(ESC);assert(u.nfiles==2);
    key('d');key(ENTER);assert(u.nfiles==1);key(8);
    assert(u.nfiles==4 && !strcmp(u.path,"/"));
    key(K_DOWN);key(K_DOWN);key(K_DOWN);key('d');key(ENTER);assert(u.nfiles==4 && u.message);
    load9(EDIT_NOTE);type9("Hello\nworld");key(ESC);key(ENTER);assert(u.modal==NAME_NOTE);
    type9("Welcome.txt\n");assert(u.modal==NAME_NOTE && u.message);
    key(ESC);assert(!u.next && u.dirty);
    key(ESC);key(ENTER);type9("hello.txt\n");
    assert(!u.modal && !u.dirty && u.next==HOME);
    assert(!vfs_unmount());assert(!vfs_mount(&disk9,0));load9(FILES);assert(u.nfiles==5);
    click(578,285);assert(u.modal==NEWFILE);shot("filename");
    click(84,381);click(700,448);assert(!u.modal && u.nfiles==6);
    click(550,437);assert(u.next==EDIT_NOTE);load9(u.next);
    click(84,381);click(84,381);click(84,381);assert(!memcmp(scratch,"qqq",3));
    click(671,110);assert(!u.dirty);shot("mouse_edit");
    for(int i=0;i<FILE_MAX_S1+1;i++)key('x');
    assert(u.note_len==FILE_MAX_S1 && u.message);
    shot("full");
    memset(u.name,'A',NAME_MAX_S1);u.name[NAME_MAX_S1]=0;
    u.message="file too large";u.caret=1000;u.first=0;paint9(&u,0);u.caret=FILE_MAX_S1;
    for(int i=0;i<90;i++){key(K_UP);paint9(&u,0);}
    for(int i=0;i<90;i++){key(K_DOWN);paint9(&u,0);}
    key(ESC);key('d');load9(CALC);
    type9("10+6*2=");assert(u.math.value==32);type9("n/2=");assert((int)u.math.value==-16);
    type9("/0=");assert(u.math.error);type9("c2147483648/1=");assert(u.math.value==0x80000000u);
    type9("c12*24=");assert(u.math.value==288);shot("calc");
    click(620,273);click(100,270);assert(u.math.value==7);
    load9(PREFS);key(K_RIGHT);key(K_DOWN);key(K_LEFT);key(K_DOWN);key(K_LEFT);
    assert(options.wall==1 && options.theme==2 && perf[15]==3);shot("settings");
    load9(STATS);perf[0]=0x8000054c;
    for(int i=0;i<42;i++){
        perf[15]+=250;perf[3]+=12500000;perf[4]+=2500000;perf[1]+=350000;perf[2]+=320000+(i%5)*30000;
        perf[5]+=900;perf[6]+=100;perf[7]+=350;perf[8]+=150;
        perf[9]+=1000000;perf[10]+=400000+(i%8)*200000;perf[11]=730000+(i%9)*50000;
        perf[12]+=170;perf[13]+=30;perf[14]+=12;
        sample9(&u.monitor);
    }
    assert(u.monitor.sample[7]==40 && u.monitor.sample[3]==90 && u.monitor.sample[4]==70 && u.monitor.sample[5]==85);
    shot("monitor");
    int last=(u.monitor.cursor+31)&31;
    assert(u.monitor.history[3][last]==77 && u.monitor.history[4][last]==60 && u.monitor.history[5][last]==73);
    assert(u.monitor.history[0][last]==u.monitor.sample[0]/64 && u.monitor.history[8][last]==u.monitor.sample[8]/64);
    assert(u.monitor.history[6][last]==67 && u.monitor.history[7][last]==34);
    Metrics prev=u.monitor;
    key(K_RIGHT);assert(u.selected==1);shot("cache");
    key(ENTER);assert(u.selected==2);shot("frames");
    click(520,480);assert(!u.selected);key(K_LEFT);assert(u.selected==2);
    assert(!memcmp(&prev,&u.monitor,sizeof prev));
    for(int i=0;i<9;i++)u.monitor.sample[i]=i==0 || i==8 ? 25000 : i==1 ? 2600 : i==2 ? 335 : 100;
    for(int i=0;i<3;i++){paint9(&u,0);key(ENTER);}
    load9(ALBUM);key(ENTER);key('f');shot("gallery");
    for(int i=0;i<47;i++){paint9(&u,0);key(K_RIGHT);}
    assert(!u.image);key(K_LEFT);assert(u.image==46);
    printf("PASS desktop 6 shortcuts, DDR alias injection, VFS, edit 4 KiB, pointer, math, monitor, settings, 47 images, peak %d/256\n",peak);
    return 0;
}
