#include "core.h"
#include "vfs.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
static char data[3][65536];static unsigned pos[3],clears;
void console_clear(void){clears++;}
void console_putc(char c,int e){assert(pos[e]<65535);data[e][pos[e]++]=c;}
void console_poll(void){}
void shell_ready(void){}
static void run(const char *p,unsigned code,const char *want,const char *err){
    memset(data,0,sizeof data);memset(pos,0,sizeof pos);
    for(const char *q=p;*q;q++)shell_key((unsigned char)*q);
    shell_key('\n');
    if(shell_status()!=code || (want && strcmp(data[0],want)) || strcmp(data[1],err)){
        fprintf(stderr,"failed [%s] %u stdout=[%s] stderr=[%s]\n",p,shell_status(),data[0],data[1]);
        assert(0);
    }
    assert(strstr(data[2],"s2> "));
}
#define GOOD(cmd,w) run(cmd,0,w,"")
#define BAD(cmd,c,e) run(cmd,c,"","error: " e "\n")
int main(void){
    shell_init();
    GOOD("   ","");GOOD("  echo  abc   xyz   ","abc xyz\n");
    GOOD("\b\bex\bcho -n hey","hey");GOOD("pwd","/\n");GOOD("cd ..","");
    BAD("missing",127,"unknown command");run("",127,"","");
    GOOD("echo $?","127\n");BAD("pwd test",2,"usage: help");
    BAD("echo 'bad",2,"unsupported syntax");BAD("echo a\\b",2,"unsupported syntax");
    BAD("echo hi && echo",2,"unsupported syntax");
    BAD("echo a b c d e f g h i j k l",3,"too many arguments");
    GOOD("export Name_2=123","");GOOD("echo $Name_2/$UNSET","123/\n");
    GOOD("env","Name_2=123\n");GOOD("unset Name_2","");GOOD("env","");
    BAD("export 9=bad",2,"bad name");BAD("echo $",2,"bad expansion");
    char b[160]="echo ";memset(b+5,'a',96);b[101]=0;
    BAD(b,3,"word too long");memset(b+5,' ',123);b[128]=0;
    BAD(b,3,"line discarded");b[127]=0;GOOD(b,"\n");
    GOOD("clear","");assert(clears==2);GOOD("help",NULL);assert(strstr(data[0],"echo"));
    for(int i=0;i<9;i++)GOOD("echo ok","ok\n");
    GOOD("history","1 echo ok\n2 echo ok\n3 echo ok\n4 echo ok\n5 echo ok\n6 echo ok\n7 echo ok\n8 history\n");
    shell_key('x');shell_fault();BAD("pwd",3,"line discarded");GOOD("pwd","/\n");
    GOOD("mkdir work","");GOOD("cd //work","");GOOD("pwd","/work\n");
    GOOD("touch f","");GOOD("cat f","");GOOD("stat f","file 0 f\n");
    GOOD("cp f g","");BAD("cp f g",1,"exists");GOOD("mv g moved","");
    BAD("cd moved",1,"not directory");GOOD("pwd","/work\n");
    GOOD("ls","f\nmoved\n");GOOD("ls -l f","file 0 f\n");
    BAD("rm /work",1,"busy");GOOD("cd","");BAD("rm work",1,"not empty");
    GOOD("df","RAMFS free 65536/65536 bytes, 60/64 nodes\n");
    GOOD("rm work/moved","");GOOD("rm work/f","");GOOD("rm /work","");
    BAD("cat missing",1,"not found");BAD("touch",2,"usage: help");
    GOOD("echo hello>note","");GOOD("echo world >> note","");GOOD("cat <note","hello\nworld\n");
    GOOD("cat < note > copy","");GOOD("cat copy note","hello\nworld\nhello\nworld\n");
    GOOD("echo -n safe>note","");BAD("cat < missing >note",1,"not found");
    BAD("wrong >note",127,"unknown command");GOOD("cat note","safe");
    BAD("echo x >note >x",2,"duplicate output");BAD("cat <note <copy",2,"duplicate input");
    BAD("echo >",2,"missing operand");BAD("cat note < note",2,"input requires cat");
    GOOD("cat note >>note","");GOOD("cat note","safesafe");
    GOOD("echo -n >empty","");GOOD("stat empty","file 0 empty\n");
    GOOD("echo abc|cat | cat^cat","abc\n");GOOD("cat<copy^cat >dup","");GOOD("cat dup","hello\nworld\n");
    GOOD("cat empty |cat","");GOOD("ls -l copy | cat","file 12 copy\n");
    BAD("echo x |cat|cat|cat|cat",3,"too many stages");
    BAD("echo a || cat",2,"missing operand");BAD("echo b ^",2,"missing operand");
    BAD("echo a|echo x",2,"input requires cat");BAD("echo x >note ^cat",2,"stream conflict");
    BAD("echo hi |cat <copy",2,"stream conflict");BAD("cat missing|cat >note",1,"not found");
    static char block[4097];memset(block,'x',4096);
    assert(!vfs_store("big",block,4096,0));
    GOOD("cat big^cat^cat^cat",block);
    BAD("cat big note^cat>note",4,"stream exceeds 4096");
    GOOD("cat note","safesafe");BAD("echo y>>big",1,"file too large");GOOD("cat big",block);
    assert(!vfs_unmount() && !vfs_mount(&ramfs,1));
    BAD("echo test>note",1,"read only");GOOD("cat note","safesafe");
    assert(ramfs_check());
    extern unsigned shell_leaving(void);
    for(const char *q="exit\n";*q;q++)shell_key(*q);
    assert(shell_leaving());
    puts("PASS shell editor, spaces, expansion, limits, history and recovery");
}
