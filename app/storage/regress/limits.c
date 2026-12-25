#include "core.h"
#include "vfs.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned ready,out_count,err_count;
static char out[8192];
void console_putc(char c,int channel){
    if(channel==1)err_count++;
    if(!channel && out_count<sizeof out-1)out[out_count++]=c;
}
void console_clear(void){}
void console_poll(void){}
void shell_ready(void){ready++;}
static unsigned input(const char *p){
    unsigned start=ready,previous=shell_status();out_count=err_count=0;
    while(*p)shell_key((unsigned char)*p++);
    shell_key(10);
    assert(ready==start+1);
    if(err_count)assert(shell_status()!=0);
    else if(shell_status())assert(shell_status()==previous && !out_count);
    out[out_count]=0;
    return shell_status();
}
static unsigned seed=0x1290000;
static unsigned next(void){seed^=seed<<13;seed^=seed>>17;return seed^=seed<<5;}
int main(void){
    shell_init();char line[180],value[65];memset(value,'x',64);value[64]=0;
    sprintf(line,"export ABC=%s",value);assert(input(line)==3);
    value[63]=0;sprintf(line,"export ABC=%s",value);assert(!input(line));
    assert(input("echo $ABC$ABC")==3 && !input("echo -n $ABC") && !strcmp(out,value));
    for(int i=0;i<11;i++){sprintf(line,"export n%d=%d",i,i);assert(!input(line));}
    assert(input("export full=42")==3 && !input("unset n3") && !input("export full=42"));
    assert(!input("export ABC=") && !input("echo $ABC/$full") && !strcmp(out,"/42\n"));
    assert(!input("echo -n first > keep"));
    char *invalid[]={"echo >keep ;","echo >keep &","cat a ^ ^cat >keep","cat < >keep","echo \"oops >keep",
        "echo foo >keep >>keep","echo foo >keep ^ cat","echo a >$nil","bad >keep","cat <no-file >keep","cat no-file >keep"};
    for(unsigned i=0;i<sizeof invalid/sizeof invalid[0];i++){
        assert(input(invalid[i]));assert(!input("cat keep") && !strcmp(out,"first"));
    }
    assert(!input("mkdir t") && !input("mkdir t/d") && !input("cd t/d"));
    assert(!input("mv /t /r") && !input("pwd") && !strcmp(out,"/r/d\n"));
    assert(input("mv /r /r/d/sub")==1 && input("rm /r")==1);
    assert(!input("cd /") && !input("rm r/d") && !input("rm r"));
    unsigned char payload[4096];memset(payload,13,sizeof payload);
    assert(!vfs_store("binary",payload,sizeof payload,0));
    assert(!input("cp binary binary2"));
    int fd=vfs_open("binary2",RD);
    assert(fd==0 && vfs_read(fd,out,sizeof out)==4096 && !memcmp(payload,out,4096));
    assert(!vfs_close(fd));
    for(int i=0;i<25000;i++){
        unsigned n=next()%170;
        static const char chars[]="echo a<>^|$=;&'\"/ .?\\0123456789Z_\b";
        for(unsigned j=0;j<n;j++)line[j]=chars[next()%(sizeof chars-1)];
        line[n]=0;input(line);
        assert(ramfs_check());
    }
    assert(!input("cat keep") && !strcmp(out,"first"));
    puts("PASS variable table and expansion, rollback, directory moves, binary copy, 25000 generated lines");
}
