#include "core.h"
extern unsigned flash_command(int save);
extern void flash_boot(void);
#include "vfs.h"

typedef struct {unsigned n; char *v[ARGS],*input,*output;int append;} Stage;
typedef struct {char name[16],value[64];} Env;
static Env env[VARS];
static char history[HISTORY][LINE+1],line[LINE+1],arena[2048];
static unsigned status,used,broken,hnext,hcount;
static Stage cmd[STAGES];

static void text(const char *p,int channel){while(*p)console_putc(*p++,channel);}
static void ui(const char *p){text(p,2);}
static unsigned error(unsigned code,const char *why){
    text("error: ",1);text(why,1);text("\n",1);
    return code;
}
static unsigned char stream[2][PIPE];
static unsigned char *sink;
static const unsigned char *source;
static unsigned nout,nin;
static int overflow;
static void emit(char c){
    if(!sink){console_putc(c,0);return;}
    if(nout==PIPE){overflow=1;return;}
    sink[nout++]=c;
    if(!(nout&127))console_poll();
}
static void out(const char *p){while(*p)emit(*p++);}
static void num(unsigned n){char b[12];out(decimal(n,b+sizeof b));}
static int alpha(char c){return (c>='a'&&c<='z') || (c>='A'&&c<='Z') || c=='_';}
static int ident(char c){return alpha(c)||(c>='0'&&c<='9');}
static int find(const char *s){
    for(int i=0;i<VARS;i++)if(same(s,env[i].name))return i;
    return -1;
}
static unsigned variable(char *s,int del){
    unsigned k=0;
    if(!alpha(s[0]))return error(SYNTAX,"bad name");
    while(ident(s[k]))k++;
    if(k>15 || (del?s[k]!=0:s[k]!='='))return error(SYNTAX,"bad assignment");
    s[k]=0;
    int i=find(s);
    if(del){if(i>=0)env[i].name[0]=0;return 0;}
    if(len(s+k+1)>63)return error(CAPACITY,"value too long");
    if(i<0)i=find("");
    if(i<0)return error(CAPACITY,"env full");
    assign(env[i].name,s);assign(env[i].value,s+k+1);return 0;
}
static unsigned char filebuf[FILE_MAX_S1];
static int file_read(const char *name){
    int f=vfs_open(name,RD);if(f<0)return f;
    int n=vfs_read(f,filebuf,sizeof filebuf);
    vfs_close(f);return n;
}
static void print_entry(const Info *m,int detail){
    if(detail){out(m->type==DIRECTORY?"dir ":"file ");num(m->size);emit(' ');}
    out(m->name);if(m->type==DIRECTORY && m->id)emit('/');emit('\n');
}
static int file_commands(unsigned n,char **v){
    const char *c=v[0],*a=n>1?v[1]:0;
    Info m;int r;
    if(same(c,"ls")){
        int detail=a && same(a,"-l");
        unsigned j=1+detail;
        if(n>j+1)return 2;
        const char *p=j<n?v[j]:".";
        r=vfs_stat(p,&m);if(r)return r;
        if(m.type==REGULAR){print_entry(&m,detail);return 0;}
        for(int k=0;(r=vfs_readdir(p,k,&m))>0;k++){
            print_entry(&m,detail);console_poll();
        }
        return r;
    }
    if(same(c,"stat")){
        if(n!=2)return 2;
        r=vfs_stat(a,&m);if(!r)print_entry(&m,1);return r;
    }
    if(same(c,"df")){
        if(n!=1)return 2;
        Space s;r=vfs_space(&s);if(r)return r;
        out("RAMFS free ");num(s.free_blocks*BLOCK);out("/65536 bytes, ");
        num(s.free_nodes);out("/64 nodes\n");return 0;
    }
    if(same(c,"cat")){
        if(n==1){
            if(!source)return 2;
            for(unsigned k=0;k<nin;k++)emit(source[k]);
            return 0;
        }
        for(unsigned j=1;j<n;j++){
            r=file_read(v[j]);if(r<0)return r;
            for(int k=0;k<r;k++)emit(filebuf[k]);
        }
        return 0;
    }
    if(same(c,"mkdir"))return n==2?vfs_mkdir(a):2;
    if(same(c,"rm"))return n==2?vfs_unlink(a):2;
    if(same(c,"touch")){
        if(n!=2)return 2;
        int f=vfs_open(a,WR|CREATE);return f<0?f:vfs_close(f);
    }
    if(same(c,"mv"))return n==3?vfs_rename(a,v[2]):2;
    if(same(c,"cp")){
        if(n!=3)return 2;
        r=file_read(a);if(r<0)return r;
        if(!vfs_stat(v[2],&m))return EXISTS;
        return vfs_store(v[2],filebuf,r,0);
    }
    return UNKNOWN;
}
static unsigned command(Stage *s){
    char **v=s->v,*c=v[0];
    unsigned n=s->n;
#ifdef FIXTURE
    if(same(c,"probeone") || same(c,"cutnext")){
        if(n!=1 || sink || source)return error(SYNTAX,"test usage");
        return flash_command(same(c,"probeone")?2:3);
    }
#endif
    if(same(c,"snap") || same(c,"save")){
        if(n!=1 || sink || source)return error(SYNTAX,"usage: help");
        return flash_command(same(c,"save"));
    }
    if(same(c,"echo")){
        unsigned first=n>1 && same(v[1],"-n")?2:1;
        for(unsigned i=first;i<n;i++){if(i>first)emit(' ');out(v[i]);}
        if(first==1)emit('\n');
        return 0;
    }
    if(same(c,"export") && n==2)return variable(v[1],0);
    if(same(c,"unset") && n==2)return variable(v[1],1);
    if(same(c,"cd") && n<=2){
        int e=vfs_chdir(n==1?"/":v[1]);
        return e?error(FILE_ERR,vfs_reason(e)):0;
    }
    if(n==1 && same(c,"pwd")){
        char path[PATH_MAX_S1+1];int e=vfs_pwd(path,sizeof path);
        if(e)return error(FILE_ERR,vfs_reason(e));
        out(path);emit('\n');return 0;
    }
    if(n==1 && same(c,"clear")){console_clear();return 0;}
    if(n==1 && same(c,"env")){
        for(unsigned i=0;i<VARS;i++)if(*env[i].name){
            out(env[i].name);emit('=');out(env[i].value);emit('\n');
        }
        return 0;
    }
    if(n==1 && same(c,"history")){
        for(unsigned j=0;j<hcount;j++){
            num(j+1);emit(' ');out(history[(hnext-hcount+j)&7]);emit('\n');
        }
        return 0;
    }
    if(n==1 && same(c,"exit")){
        out("No OS. BTNC restores the last valid save.\n");return 0;
    }
    if(n==1 && same(c,"help")){
        out("snap: inspect A/B. save: commit RAMFS to flash. Input ignored during save.\n"
            "Unsaved changes vanish on reset. Only files and directories persist.\n"
            "help  echo [-n] ...  pwd  cd [dir]  clear  history  env  exit\n"
            "export NAME=value  unset NAME  $NAME  $?  BTNC resets\n"
            "ls [-l] [path]  cat file...  stat path  df  mkdir dir\n"
            "touch file  rm path  cp src dst  mv src dst\n"
            "cat < file   output > file or >> file (4096 limit)\n"
            "Pipe: ^ (Shift+6), PC also |. 2-4 stages, downstream cat only.\n"
            "4096 bytes/link, 8192 buffer, 12288 total. Overflow status 4.\n"
            "Status: 0 ok 1 file 2 syntax 3 limit 4 stream 127 unknown\n"
            "127 chars, 12 words, 95 bytes/word. No quotes or escapes.\n");
        return 0;
    }
    if(same(c,"exit") || same(c,"help") || same(c,"clear") || same(c,"pwd") || same(c,"env") ||
       same(c,"history") || same(c,"cd") || same(c,"export") || same(c,"unset"))
        return error(SYNTAX,"usage: help");
    int r=file_commands(n,v);
    if(r<0)return error(FILE_ERR,vfs_reason(r));
    if(r==2)return error(SYNTAX,"usage: help");
    if(!r)return 0;
    return error(UNKNOWN,"unknown command");
}
static unsigned execute(unsigned count){
    for(unsigned j=0;j<count;j++){
        Stage *s=&cmd[j];
        char *c=s->v[0];
        if(!s->n || !*c)return error(SYNTAX,"missing command");
        if((j && s->input) || (j+1<count && s->output))return error(SYNTAX,"stream conflict");
        if((j || s->input) && (!same(c,"cat") || s->n!=1))return error(SYNTAX,"input requires cat");
        if((count>1 || s->output) && (same(c,"clear") || same(c,"cd") || same(c,"export") ||
            same(c,"unset") || same(c,"mkdir") || same(c,"touch") || same(c,"rm") ||
            same(c,"mv") || same(c,"cp")))return error(SYNTAX,"output command required");
    }
    nin=0;source=0;
    for(unsigned j=0;j<count;j++){
        Stage *s=&cmd[j];
        if(s->input){
            int bytes=file_read(s->input);if(bytes<0)return error(FILE_ERR,vfs_reason(bytes));
            source=filebuf;nin=(unsigned)bytes;
        }
        nout=0;overflow=0;
        sink=(j+1<count || s->output)?stream[j&1]:0;
        unsigned r=command(s);
        if(r)return r;
        if(overflow)return error(PIPE_ERR,"stream exceeds 4096");
        if(s->output){
            int e=vfs_store(s->output,sink,nout,s->append);
            if(e<0)return error(FILE_ERR,vfs_reason(e));
        }
        source=sink;nin=nout;
    }
    return 0;
}
static int symbol(char c){
    return c=='<' || c=='>' || c=='|' || c=='^';
}
static int illegal(char c){
    return c<32 || c>126 || c=='"' || c=='\'' || c=='\\' || c=='&' ||
           c==';' || c=='`' || c=='(' || c==')';
}
/* Expansion is a single pass into the current word, never syntax. */
static unsigned parse(char *p){
    unsigned at=0;
    zero(cmd,sizeof cmd);
    Stage *s=cmd;
    int pending=0;unsigned count=1;
    while(*p){
        if(*p==' '){p++;continue;}
        if(symbol(*p)){
            if(pending || !s->n)return error(SYNTAX,"missing operand");
            if(*p=='|' || *p=='^'){
                if(count==STAGES)return error(CAPACITY,"too many stages");
                s=&cmd[count++];p++;continue;
            }
            if(*p++=='<'){
                if(s->input)return error(SYNTAX,"duplicate input");
                pending=1;
            }else{
                if(s->output)return error(SYNTAX,"duplicate output");
                if(*p=='>'){s->append=1;p++;}
                pending=2;
            }
            continue;
        }
        if(!pending && s->n==ARGS)return error(CAPACITY,"too many arguments");
        unsigned start=at;
        if(pending==1)s->input=arena+at;
        else if(pending==2)s->output=arena+at;
        else s->v[s->n++]=arena+at;
        pending=0;
        while(*p && *p!=' ' && !symbol(*p)){
            if(illegal(*p))return error(SYNTAX,"unsupported syntax");
            char buf[16],one[2]={*p++,0};
            const char *v=one;
            if(one[0]=='$'){
                if(*p=='?'){p++;v=decimal(status,buf+sizeof buf);}
                else {
                    if(!alpha(*p))return error(SYNTAX,"bad expansion");
                    unsigned j=0;
                    while(ident(*p)){
                        if(j==15)return error(CAPACITY,"name too long");
                        buf[j++]=*p++;
                    }
                    buf[j]=0;int i=find(buf);v=i<0?"":env[i].value;
                }
            }
            while(*v){
                if(at-start==TOKEN_LIMIT || at+1>=sizeof arena)return error(CAPACITY,"word too long");
                arena[at++]=*v++;
            }
        }
        if(at==sizeof arena)return error(CAPACITY,"expansion full");
        arena[at++]=0;
    }
    if(pending || !s->n)return error(SYNTAX,"missing operand");
    return execute(count);
}
unsigned shell_status(void){return status;}
void shell_fault(void){broken=1;}
static void prompt(void){ui("s2> ");shell_ready();}
void shell_init(void){
    status=used=broken=hnext=hcount=0;
    zero(env,sizeof env);
    console_clear();ui("S2 persistent A/B. save writes flash. snap checks both slots.\n");
    flash_boot();prompt();
}
void shell_key(int c){
    if(c=='\n'){
        ui("\n");line[used]=0;
        unsigned discard=broken;broken=0;
        if(discard)status=error(CAPACITY,"line discarded");
        else {
            char *p=line;while(*p==' ')p++;
            if(*p){
                assign(history[hnext],p);hnext=(hnext+1)&7;
                if(hcount<HISTORY)hcount++;
                status=parse(p);
            }
        }
        used=0;prompt();
    }else if(!broken){
        if(c==8){if(used){used--;ui("\b");}}
        else if(c<32 || c>126 || used==LINE)broken=1;
        else {line[used++]=c;console_putc((char)c,2);}
    }
}
