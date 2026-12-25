#include "vfs.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static unsigned char ref[32][4096],data[4096],buf[4096];
static int size[32];static char paths[32][12];
static unsigned seed=5319;
static unsigned rnd(void){seed^=seed<<13;seed^=seed>>17;return seed^=seed<<5;}
static void reset(void){
    assert(!vfs_unmount());ramfs_format();assert(!vfs_mount(&ramfs,0));assert(ramfs_check());
}
static void fullcheck(void){
    unsigned free=256,nodes=61;
    Info m;Space s;
    for(int i=0;i<32;i++){
        if(size[i]<0){assert(vfs_stat(paths[i],&m)==MISSING);continue;}
        nodes--;free-=(size[i]+255)/256;
        assert(!vfs_stat(paths[i],&m) && m.size==(unsigned)size[i]);
        int f=vfs_open(paths[i],RD);assert(f==0);
        assert(vfs_read(f,buf,sizeof buf)==size[i] && !memcmp(buf,ref[i],size[i]));
        assert(!vfs_read(f,buf,1) && !vfs_close(f));
    }
    assert(!vfs_space(&s) && s.free_nodes==nodes && s.free_blocks==free && ramfs_check());
}
static void model(void){
    reset();assert(!vfs_mkdir("a") && !vfs_mkdir("b"));
    for(int i=0;i<32;i++){sprintf(paths[i],"/%c/f%d",i<16?'a':'b',i);size[i]=-1;}
    for(int k=0;k<40000;k++){
        unsigned i=rnd()%32,j=rnd()%32,op=rnd()%6;
        unsigned n=rnd()%4097;int old=size[i];
        const char *p=paths[i];
        if(op==0){assert(vfs_unlink(p)==(old<0?MISSING:0));size[i]=-1;}
        else if(op==1){
            int want=old<0?MISSING:size[j]>=0?EXISTS:0;
            assert(vfs_rename(p,paths[j])==want);
            if(!want){memcpy(ref[j],ref[i],old);size[j]=old;size[i]=-1;}
        }else{
            for(unsigned z=0;z<n;z++)data[z]=rnd();
            unsigned off=old<0?0:op==2?(unsigned)old:op==3?rnd()%(old+1):0;
            unsigned end=off+n;
            if(op==3 && old>=0 && end<(unsigned)old)end=old;
            Space s;assert(!vfs_space(&s));
            int expect=end>4096?TOO_BIG:(end+255)/256>s.free_blocks+(unsigned)(old+255)/256?NO_SPACE:0;
            if(op==3 && old>=0){
                int fd=vfs_open(p,RD|WR);assert(fd==0);
                assert(vfs_lseek(fd,off,FROM_START)==(int)off);
                assert(vfs_write(fd,data,n)==(expect?expect:(int)n));assert(!vfs_close(fd));
            }else assert(vfs_store(p,data,n,op==2)==expect);
            if(!expect){memcpy(ref[i]+off,data,n);size[i]=end;}
        }
        if(!(k%101))fullcheck();
    }
    fullcheck();
}
int main(void){
    Space s;Info m;char p[100];ramfs_format();
    assert(vfs_open("a",RD)==NO_MOUNT && !vfs_mount(&ramfs,0));
    assert(vfs_mount(&ramfs,0)==BUSY && vfs_mkdir("")==INVALID);
    assert(!vfs_mkdir("//x/") && !vfs_chdir("/../x/.") && !vfs_mkdir("d"));
    assert(vfs_mkdir("./d")==EXISTS && vfs_unlink("/x")==BUSY && vfs_unlink("/")==BUSY);
    assert(vfs_open("d",RD)==IS_DIR && vfs_open("q",TRUNC|RD)==INVALID);
    assert(vfs_open("miss/../r",WR|CREATE)==MISSING);
    int f=vfs_open("d/y",RD|WR|CREATE|EXCL);assert(!f);
    assert(vfs_open("d/y",WR|CREATE|EXCL)==EXISTS && vfs_unlink("d/y")==BUSY);
    assert(vfs_stat("d/y/",&m)==NOT_DIR && vfs_chdir("d/y")==NOT_DIR);
    assert(!vfs_pwd(p,sizeof p) && !strcmp(p,"/x"));
    assert(vfs_write(f,"abc",3)==3 && vfs_lseek(f,-1,FROM_END)==2);
    assert(vfs_read(f,buf,7)==1 && *buf=='c' && !vfs_read(f,buf,1));
    assert(vfs_lseek(f,INT_MAX,FROM_HERE)==INVALID && vfs_lseek(f,INT_MIN,FROM_END)==INVALID);
    assert(vfs_unmount()==BUSY && !vfs_rename("d/y","d/z"));
    assert(vfs_rename("d","d/sub")==INVALID && vfs_unlink("d")==NOT_EMPTY);
    assert(vfs_readdir("d",-1,&m)==INVALID && vfs_readdir("d",0,&m)==1 && !strcmp(m.name,"z"));
    assert(!vfs_readdir("d",1,&m) && !vfs_close(f) && vfs_close(f)==BAD_FD);
    assert(vfs_write(-1,"",0)==BAD_FD && vfs_read(8,buf,1)==BAD_FD);
    for(int i=0;i<8;i++)assert(vfs_open("d/z",RD)==i);
    assert(vfs_open("new",WR|CREATE)==FD_FULL && vfs_stat("new",&m)==MISSING);
    assert(vfs_write(0,"x",1)==NO_ACCESS);
    for(int i=0;i<8;i++)assert(!vfs_close(i));
    f=vfs_open("d/z",WR|TRUNC);assert(!f && vfs_read(f,buf,1)==NO_ACCESS && !vfs_close(f));
    assert(!vfs_stat("d/z",&m) && !m.size);
    assert(!vfs_unmount() && !vfs_mount(&ramfs,1));
    assert(vfs_mkdir("a")==READ_ONLY && vfs_store("/x/d/z","w",1,0)==READ_ONLY);
    assert(vfs_unlink("/x/d/z")==READ_ONLY && vfs_rename("/x","y")==READ_ONLY);
    reset();
    for(int i=0;i<16;i++){sprintf(p,"file%d",i);assert(!vfs_store(p,data,4096,0));}
    assert(!vfs_space(&s) && !s.free_blocks);
    assert(vfs_store("new",data,1,0)==NO_SPACE && vfs_stat("new",&m)==MISSING);
    assert(vfs_store("file2",data,1,1)==TOO_BIG);
    assert(!vfs_store("file0","Q",1,0) && !vfs_store("more",data,3840,0));
    assert(vfs_store("file0",data,257,0)==NO_SPACE);
    assert(vfs_open("file0",RD)==0 && vfs_read(0,buf,9)==1 && buf[0]=='Q' && !vfs_close(0));
    assert(!vfs_unlink("file5") && !vfs_store("new",data,4096,0) && ramfs_check());
    reset();
    for(int i=0;i<24;i++){sprintf(p,"d%d",i);assert(!vfs_mkdir(p));}
    assert(vfs_mkdir("full")==DIR_FULL);
    for(int i=0;i<39;i++){sprintf(p,"d%d/n%d",i%2,i);assert(!vfs_mkdir(p));}
    assert(vfs_mkdir("d2/last")==NO_SPACE && ramfs_check());
    reset();memset(p,'x',24);p[24]=0;assert(vfs_mkdir(p)==TOO_LONG);
    p[23]=0;
    for(int i=0;i<3;i++){assert(!vfs_mkdir(p));assert(!vfs_chdir(p));}
    assert(vfs_mkdir(p)==TOO_LONG);
    p[22]=0;assert(!vfs_mkdir(p) && !vfs_chdir(p));
    assert(!vfs_pwd(p,sizeof p) && strlen(p)==95);
    model();
    puts("PASS VFS flags, paths, 8 FD, 64 nodes, 24 children, 256 blocks, 40000 mirrored operations");
}
