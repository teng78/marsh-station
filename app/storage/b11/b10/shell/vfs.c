#include "core.h"
#include "vfs.h"
typedef struct {unsigned id,at,flags;} File;
static File files[FDS];
static unsigned cwd;
static const Backend *fs;
static int readonly;
typedef struct {unsigned id,parent;char name[NAME_MAX_S1+1];} Path;
int vfs_mount(const Backend *dev,int ro){
    if(fs)return BUSY;
    if(!dev || !dev->info || !dev->parent || !dev->read || !dev->space ||
       (!ro && (!dev->write || !dev->create || !dev->remove || !dev->move)) ||
       dev->info(0)->type!=DIRECTORY)return INVALID;
    fs=dev;readonly=ro;cwd=0;zero(files,sizeof files);return 0;
}
int vfs_unmount(void){
    if(!fs)return NO_MOUNT;
    for(unsigned i=0;i<FDS;i++)if(files[i].flags)return BUSY;
    fs=0;return 0;
}
static unsigned depth(unsigned id){
    unsigned n=0;
    while(id){n+=len(fs->info(id)->name)+1;id=fs->parent(id);}
    return n;
}
static int below(unsigned id,unsigned ancestor){
    while(id && id!=ancestor)id=fs->parent(id);
    return id==ancestor;
}
static unsigned children(unsigned p){
    unsigned n=0;
    for(unsigned i=1;i<NODES;i++)if(fs->info(i)->type && fs->parent(i)==p)n++;
    return n;
}
/* Missing final leaf is distinct from an absent intermediate directory. */
static int walk(const char *p,Path *r,int create,unsigned dir){
    if(!fs)return NO_MOUNT;
    if(!p || !*p)return INVALID;
    if(len(p)>PATH_MAX_S1)return TOO_LONG;
    unsigned id=*p=='/'?0:cwd;
    while(*p){
        if(fs->info(id)->type!=DIRECTORY)return NOT_DIR;
        while(*p=='/')p++;
        if(!*p)break;
        unsigned n=0;
        while(*p && *p!='/'){
            if((unsigned char)*p<32 || (unsigned char)*p>126)return INVALID;
            if(n==NAME_MAX_S1)return TOO_LONG;
            r->name[n++]=*p++;
        }
        r->name[n]=0;
        if(same(r->name,"."))continue;
        if(same(r->name,"..")){id=fs->parent(id);continue;}
        unsigned i;
        for(i=1;i<NODES;i++){
            const Info *v=fs->info(i);
            if(v->type && fs->parent(i)==id && same(v->name,r->name))break;
        }
        if(i==NODES){
            if(!create)return MISSING;
            if(*p && !dir)return MISSING;
            while(*p=='/')p++;
            if(*p)return MISSING;
            if(depth(id)+1+n>PATH_MAX_S1)return TOO_LONG;
            r->parent=id;return 1;
        }
        id=i;
    }
    r->id=id;return 0;
}
static int make(const Path *r,unsigned kind){
    if(readonly)return READ_ONLY;
    if(children(r->parent)==CHILDREN)return DIR_FULL;
    return fs->create(r->parent,r->name,kind);
}
int vfs_mkdir(const char *p){
    Path r;int e=walk(p,&r,1,1);
    if(e!=1)return e?e:EXISTS;
    e=make(&r,DIRECTORY);return e<0?e:0;
}
int vfs_chdir(const char *p){
    Path r;int e=walk(p,&r,0,0);if(e)return e;
    if(fs->info(r.id)->type!=DIRECTORY)return NOT_DIR;
    cwd=r.id;return 0;
}
int vfs_pwd(char *buf,unsigned n){
    if(!fs)return NO_MOUNT;
    if(!buf)return INVALID;
    unsigned end=cwd?depth(cwd):1;
    if(end>=n)return TOO_LONG;
    buf[end]=0;
    if(!cwd)buf[0]='/';
    for(unsigned id=cwd;id;id=fs->parent(id)){
        const char *s=fs->info(id)->name;unsigned m=len(s);end-=m;
        copy(buf+end,s,m);buf[--end]='/';
    }
    return 0;
}
int vfs_stat(const char *p,Info *v){
    if(!v)return INVALID;
    Path r;int e=walk(p,&r,0,0);if(e)return e;
    *v=*fs->info(r.id);return 0;
}
int vfs_space(Space *v){
    if(!fs)return NO_MOUNT;
    if(!v)return INVALID;
    fs->space(v);return 0;
}
int vfs_readdir(const char *p,int index,Info *v){
    if(!v || index<0)return INVALID;
    Path r;int e=walk(p,&r,0,0);if(e)return e;
    if(fs->info(r.id)->type!=DIRECTORY)return NOT_DIR;
    for(unsigned i=1;i<NODES;i++){
        const Info *a=fs->info(i);
        if(a->type && fs->parent(i)==r.id && !index--){*v=*a;return 1;}
    }
    return 0;
}
static File *lookup(int fd){
    return (unsigned)fd<FDS && files[fd].flags?files+fd:0;
}
int vfs_open(const char *p,unsigned flags){
    if(!(flags&(RD|WR)) || (flags&~63u) || ((flags&(CREATE|APPEND|TRUNC)) && !(flags&WR)) ||
       ((flags&TRUNC) && (flags&APPEND)) || ((flags&EXCL) && !(flags&CREATE)))return INVALID;
    if(!fs)return NO_MOUNT;
    if(readonly && (flags&WR))return READ_ONLY;
    unsigned fd=0;while(fd<FDS && files[fd].flags)fd++;
    if(fd==FDS)return FD_FULL;
    Path r;int e=walk(p,&r,flags&CREATE,0);
    if(e<0)return e;
    if(e==1){
        e=make(&r,REGULAR);if(e<0)return e;
        r.id=e;
    }else{
        if(flags&EXCL)return EXISTS;
        if(fs->info(r.id)->type!=REGULAR)return IS_DIR;
        if(flags&TRUNC){e=fs->write(r.id,0,0,0,1);if(e<0)return e;}
    }
    files[fd]=(File){r.id,0,flags};return fd;
}
int vfs_close(int fd){
    File *f=lookup(fd);if(!f)return BAD_FD;
    f->flags=0;return 0;
}
int vfs_lseek(int fd,int off,int from){
    File *f=lookup(fd);if(!f)return BAD_FD;
    int end=fs->info(f->id)->size;
    if((unsigned)from>FROM_END)return INVALID;
    int base=from==FROM_START?0:from==FROM_HERE?(int)f->at:end;
    if(off < -base || off>end-base)return INVALID;
    f->at=base+off;return (int)f->at;
}
int vfs_read(int fd,void *dst,unsigned n){
    File *f=lookup(fd);if(!f)return BAD_FD;
    if(!(f->flags&RD))return NO_ACCESS;
    if(n && !dst)return INVALID;
    int e=fs->read(f->id,f->at,dst,n);if(e>0)f->at+=e;return e;
}
int vfs_write(int fd,const void *src,unsigned n){
    File *f=lookup(fd);if(!f)return BAD_FD;
    if(!(f->flags&WR))return NO_ACCESS;
    if(n && !src)return INVALID;
    unsigned at=f->flags&APPEND?fs->info(f->id)->size:f->at;
    int e=fs->write(f->id,at,src,n,0);
    if(e>0)f->at=at+e;
    return e;
}
int vfs_unlink(const char *p){
    Path r;int e=walk(p,&r,0,0);if(e)return e;
    if(readonly)return READ_ONLY;
    if(below(cwd,r.id))return BUSY;
    for(int i=0;i<FDS;i++)if(files[i].flags && files[i].id==r.id)return BUSY;
    if(fs->info(r.id)->type==DIRECTORY && children(r.id))return NOT_EMPTY;
    fs->remove(r.id);return 0;
}
int vfs_rename(const char *old,const char *dest){
    Path a,b;int e=walk(old,&a,0,0);if(e)return e;
    if(readonly)return READ_ONLY;
    if(!a.id)return BUSY;
    e=walk(dest,&b,1,fs->info(a.id)->type==DIRECTORY);
    if(e!=1)return e?e:EXISTS;
    if(below(b.parent,a.id))return INVALID;
    if(fs->parent(a.id)!=b.parent && children(b.parent)==CHILDREN)return DIR_FULL;
    unsigned oldlen=depth(a.id),newlen=depth(b.parent)+1+len(b.name);
    if(newlen>oldlen)for(unsigned i=1;i<NODES;i++)
        if(fs->info(i)->type && below(i,a.id) && depth(i)+newlen-oldlen>PATH_MAX_S1)return TOO_LONG;
    fs->move(a.id,b.parent,b.name);return 0;
}
/* Commit a complete stream after successful command execution. */
int vfs_store(const char *p,const void *src,unsigned n,int append){
    if(n>FILE_MAX_S1)return TOO_BIG;
    if(n && !src)return INVALID;
    Path r;int e=walk(p,&r,1,0);if(e<0)return e;
    int newfile=e==1;
    int fd=vfs_open(p,WR|CREATE|(append?APPEND:0));if(fd<0)return fd;
    e=append?vfs_write(fd,src,n):fs->write(files[fd].id,0,src,n,1);
    vfs_close(fd);
    if(e<0 && newfile)vfs_unlink(p);
    return e<0?e:0;
}
const char *vfs_reason(int e){
    static const char *const msg[]={"ok","not found","exists","not directory","is directory",
        "not empty","invalid","no space","read only","bad fd","busy","fd full","path too long",
        "file too large","directory full","not mounted","access denied"};
    return e<=0 && e>=NO_ACCESS?msg[-e]:"I/O";
}
