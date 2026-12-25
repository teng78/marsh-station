#define _GNU_SOURCE 1
#include <stdio.h>
#include <stdint.h>
#include <assert.h>
#include <sys/mman.h>
#include <string.h>
#include "io.h"
#include "dock.h"
#include "disk9.h"
#include "tour.h"
static int active,tests,starts,launches,expected=-1;
static unsigned t0,limit,last_led,leds,stop_at;
volatile unsigned __guard[64];
static char buf[4096];
void gpu(unsigned reg,unsigned val){(void)reg;(void)val;assert(0);}
void flash_boot(void){
    starts++;assert(!active);ramfs_format();assert(!vfs_mount(&ramfs,0));
    assert(!vfs_mkdir("work"));
    assert(!vfs_store("work/note","hello\nworld\nthird\n",18,0));
}
unsigned flash_command(int save){assert(!active && !save);return 0;}
int tour_active(void){return active;}
void tour_fail(void){assert(0);}
int tour_poll(void){
    assert(active && MSEC-t0<=limit);
    if(LED!=last_led){
        assert(LED>=0xc10 && LED<=0xc15);
        if(last_led)assert(LED==last_led+1);
        last_led=LED;leds++;
    }
    if(MSEC-t0==stop_at){assert(HEAD==0 && TAIL==1);HEAD=1;return 1;}
    MSEC++;
    return 0;
}
void launch_program(unsigned i){
    assert(!active && i==(unsigned)expected);launches++;expected=-1;
    unsigned oldtop=IO(0x201000),oldcursor=IO(0x201004);
    IO(0x201000)=IO(0x201004)=0;
    console_resumed();
    assert(IO(0x201000)==oldtop && IO(0x201004)==oldcursor);
}
static char* screen(void){
    char *s=buf;
    for(int i=0;i<30;i++){
        unsigned y=(i+IO(0x201000))&31;
        char* p=s;
        for(int j=0;j<80;j++){
            int b=((volatile unsigned char*)WORDS)[y*128+j];
            *s++=b?b:' ';
        }
        while(s>p && s[-1]==' ')s--;
        *s++='\n';
    }
    *s=0;return buf;
}
static void cmd(const char *s,int rc,const char *expect){
    const char *p=s;
    while(*p)shell_key(*p++);
    shell_key('\n');
    tests++;
    if(shell_status()!=(unsigned)rc || (expect && !strstr(screen(),expect))){
        fprintf(stderr,"ERROR %s -> %d expected %d (%s)\n%s",s,shell_status(),rc,expect,screen());
        assert(0);
    }
    assert(expected==-1 && ramfs_check());
}
static void go(const char* s,int i){expected=i;cmd(s,0,0);}
int main(void){
    for(int i=2;i<=4;i++){
        void *p=(void*)((uintptr_t)i<<20);
        assert(mmap(p,0x2000,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)==p);
    }
    for(unsigned i=0;i<64;i++)__guard[i]=0xc01db000u+i;
    workspace_init();
    shell_init();
    cmd("ls",0,"programs/\nwork/\n");
    cmd("ls /programs",0,"sort.c\nfib.c\nhello.c\nfire.c\nwater.c\nstars.c\n");
    cmd("mkdir temp",0,0);
    cmd("echo hi^cat^cat^cat>temp/f",0,0);
    cmd("cat work/note",0,"hello\nworld\nthird\n");
    cmd("cat programs/sort.c",0,"fingerprint_sort(m);");
    go("run sort.c",0);go("run sort",0);go("run /programs/sort.c",0);
    go("run game",6);go("game",6);go("stars.c",5);
    cmd("cd programs",0,0);cmd("pwd",0,"\n/programs\n");
    cmd("ls",0,"sort.c\nfib.c\n");
    for(int i=0;i<6;i++){
        char tmp[64];
        sprintf(tmp,"./%s",program_name(i));go(tmp,i);
        sprintf(tmp,"cat %s > /temp/p",program_name(i));cmd(tmp,0,0);
        char a[4096];
        int fd=vfs_open("/temp/p",RD);
        assert(fd>=0);int n=vfs_read(fd,a,4095);
        assert(n>0 && n<4096);a[n]=0;
        assert(!strcmp(a,program_source(i)) && !vfs_close(fd));
    }
    cmd("cat ./sort.c^cat>../temp/other",0,0);
    cmd("cat < ../temp/other",0,"fingerprint_sort(m);");
    cmd("cat ../work/note",0,"hello\nworld\nthird\n");
    cmd("stat ./sort.c",0," sort.c\n");
    cmd("cd ./sort.c",1,"not directory");
    cmd("cat lost.c",1,"not found");
    cmd("echo abc>sort.c",1,"read only");
    cmd("echo abc>>./new",1,"read only");
    cmd("echo abc>>../programs/./new",1,"read only");
    cmd("touch /programs/new",1,"read only");
    cmd("touch ../temp/../programs/new",1,"read only");
    cmd("mkdir foo",1,"read only");
    cmd("mv ../temp/f sort.c",1,"read only");
    cmd("mv sort.c /temp/s",1,"read only");
    cmd("cp ../temp/f foo",1,"read only");
    cmd("cp ./sort.c ../temp/s",0,0);
    cmd("rm sort.c",1,"read only");
    cmd("run fire.c > /temp/s",2,"usage: run name");
    cmd("run water.c^cat",2,"usage: run name");
    cmd("game < /temp/s",2,"input requires cat");
    cmd("echo a|game",2,"input requires cat");
    cmd("run /tmp/sort.c",1,"no program");
    cmd("run /programs/typo.c",1,"no program");
    cmd("run",2,"usage: run name");
    cmd("run game abc",2,"usage: run name");
    cmd("cd ..",0,0);cmd("pwd",0,"\n/\n");
    cmd("cat temp/f",0,"\nhi\n");
    cmd("cd temp",0,0);
    cmd("mkdir programs",0,0);cmd("touch programs/sort.c",0,0);
    cmd("run programs/sort.c",1,"no program");
    cmd("cd ../programs/./",0,0);cmd("pwd",0,"\n/programs\n");
    cmd("cd /programs/../work",0,0);cmd("pwd",0,"\n/work\n");
    cmd("export x=ok",0,0);go("run fire",3);cmd("echo $x",0,"\nok\n");
    cmd("pwd",0,"\n/work\n");cmd("cat note",0,"hello\nworld\nthird\n");
    cmd("save",2,"H6 read-only");
    assert(!vfs_unmount());active=1;
    for(unsigned j=0;j<5;j++){
        stop_at=(unsigned[]){0,700,7400,15250,20000}[j];
        MSEC=t0=0xfffffff0;limit=17000;
        HEAD=0;TAIL=1;last_led=leds=0;
        shell_tour();
        if(j<4){assert(HEAD==1 && MSEC-t0==stop_at);continue;}
        assert(starts==1 && HEAD==0 && TAIL==1 && leds==6 && LED==0xc15);
        assert(strstr(screen(),"LIVE TOUR") && strstr(screen(),"cat note\nRV32I online\ns2>"));
        assert(!strstr(screen(),"hello\nworld\nthird"));
        printf("%s\n",screen());
    }
    printf("PASS %d commands, %d launches, 6 exact sources, 4 exits, demo=%u ms, mount count=%d\n",tests,launches,MSEC-t0,starts);
}
