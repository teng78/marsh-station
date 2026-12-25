#pragma once
enum { PATH_MAX_S1=95, NAME_MAX_S1=23, NODES=64, FDS=8, BLOCK=256,
       BLOCKS=256, FILE_MAX_S1=4096, CHILDREN=24 };
enum { RD=1, WR=2, CREATE=4, TRUNC=8, APPEND=16, EXCL=32 };
enum { FROM_START, FROM_HERE, FROM_END };
enum { REGULAR=1, DIRECTORY=2 };
enum { MISSING=-1, EXISTS=-2, NOT_DIR=-3, IS_DIR=-4, NOT_EMPTY=-5,
       INVALID=-6, NO_SPACE=-7, READ_ONLY=-8, BAD_FD=-9, BUSY=-10,
       FD_FULL=-11, TOO_LONG=-12, TOO_BIG=-13, DIR_FULL=-14, NO_MOUNT=-15,
       NO_ACCESS=-16 };
typedef struct {unsigned type,size,id;char name[NAME_MAX_S1+1];} Info;
typedef struct {unsigned free_blocks,free_nodes;} Space;
typedef struct {
    const Info *(*info)(unsigned node);
    unsigned (*parent)(unsigned node);
    int (*create)(unsigned parent,const char *name,unsigned type);
    void (*remove)(unsigned node);
    void (*move)(unsigned node,unsigned parent,const char *name);
    int (*read)(unsigned node,unsigned off,void *dst,unsigned n);
    int (*write)(unsigned node,unsigned off,const void *src,unsigned n,int replace);
    void (*space)(Space *out);
} Backend;
int vfs_mount(const Backend *dev,int ro);
int vfs_unmount(void);
int vfs_open(const char *path,unsigned flags);
int vfs_close(int fd);
int vfs_read(int fd,void *dst,unsigned n);
int vfs_write(int fd,const void *src,unsigned n);
int vfs_lseek(int fd,int off,int from);
int vfs_stat(const char *path,Info *info);
int vfs_readdir(const char *path,int index,Info *entry);
int vfs_mkdir(const char *path);
int vfs_unlink(const char *path);
int vfs_rename(const char *old,const char *dest);
int vfs_chdir(const char *path);
int vfs_pwd(char *buf,unsigned n);
int vfs_space(Space *out);
int vfs_store(const char *path,const void *src,unsigned n,int append);
const char *vfs_reason(int e);
extern const Backend ramfs;
void ramfs_format(void);
int ramfs_check(void);
