/* One translation unit gives the codec controlled access to the S1 RAMFS
   arrays without adding a public raw-block VFS API. Do not link ramfs.o twice. */
#include "ramfs.c"
#include "codec.h"

_Static_assert(sizeof(unsigned)==4 && NODES==64 && BLOCKS==256 && BLOCK==256,"format v1");
typedef struct { Byte rec[64]; } Record;
static Record records[NODES];
static Byte page[256],check[256],used[256],present[64],children_count[64];
static unsigned get16(const Byte *b){return b[0]|((unsigned)b[1]<<8);}
static unsigned get32(const Byte *b){return get16(b)|(get16(b+2)<<16);}
static void put16(Byte *b,unsigned v){b[0]=v;b[1]=v>>8;}
static void put32(Byte *b,unsigned v){put16(b,v);put16(b+2,v>>16);}
static int filled(const Byte *p,unsigned n,Byte v){
    for(unsigned i=0;i<n;i++)if(p[i]!=v)return 0;
    return 1;
}
static int equal(const Byte *p,const Byte *q,unsigned n){
    for(unsigned i=0;i<n;i++)if(p[i]!=q[i])return 0;
    return 1;
}
static unsigned update(unsigned x,const Byte *p,unsigned n){
    static const unsigned t[16]={
      0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
      0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c};
    for(unsigned i=0;i<n;i++){
        x^=p[i];x=(x>>4)^t[x&15];x=(x>>4)^t[x&15];
        if((i&31)==31)console_poll();
    }
    return x;
}
unsigned crc32_ieee(const Byte *p,unsigned n){return ~update(~0u,p,n);}
static unsigned meta_pages(const Image *m){return (m->nodes+3)/4;}
static unsigned payload_size(const Image *m){return 256*(meta_pages(m)+m->blocks);}
static void pack_header(Image *m){
    zero(page,256);
    copy(page,"S2FS",4);page[4]=1;page[5]=m->slot;
    put32(page+8,m->gen);put32(page+12,m->bytes);
    put16(page+16,m->nodes);put16(page+18,m->blocks);put32(page+20,m->crc);
    put32(page+24,~m->gen);
    m->headcrc=crc32_ieee(page,252);
    put32(page+252,m->headcrc);
}
static int parse_header(unsigned slot,Image *m){
    if(filled(page,256,255))return SNAP_EMPTY;
    if(!equal(page,(const Byte*)"S2FS",4) || page[4]!=1 || page[5]!=slot ||
        get16(page+6) || !filled(page+28,224,0) || crc32_ieee(page,252)!=get32(page+252))return SNAP_HEADER;
    m->slot=slot;m->gen=get32(page+8);m->bytes=get32(page+12);
    m->nodes=get16(page+16);m->blocks=get16(page+18);
    m->crc=get32(page+20);m->headcrc=get32(page+252);
    if(!m->gen || get32(page+24)!=~m->gen || !m->nodes || m->nodes>NODES ||
        m->blocks>BLOCKS || m->bytes>MAX_PAYLOAD || m->bytes!=payload_size(m))return SNAP_HEADER;
    return SNAP_OK;
}
static void pack_commit(const Image *m){
    zero(page,256);copy(page,"S2OK",4);put32(page+4,m->gen);put32(page+8,m->headcrc);
    put32(page+12,m->crc);put32(page+16,m->slot);put32(page+252,crc32_ieee(page,252));
}
static int validate_tree(const Image *m){
    zero(used,sizeof used);zero(present,sizeof present);zero(children_count,sizeof children_count);
    unsigned blocks=0;
    for(unsigned i=0;i<m->nodes;i++){
        const Byte *r=records[i].rec;
        unsigned id=r[0],parent_id=r[1],kind=r[2],n=r[3],size=get16(r+4);
        if(id>=NODES || parent_id>=NODES || (i && id<=records[i-1].rec[0]) ||
            (kind!=REGULAR && kind!=DIRECTORY) || !n || n>NAME_MAX_S1 || r[7] ||
            !filled(r+8+n,24-n,0) || size>FILE_MAX_S1 || (kind==DIRECTORY && size) ||
            r[6]!=count(size) || !filled(r+32+2*r[6],32-2*r[6],0))return 0;
        if(i==0){
            if(id || parent_id || kind!=DIRECTORY || n!=1 || r[8]!='/')return 0;
        }else{
            if(++children_count[parent_id]>CHILDREN || (n==1 && r[8]=='.') ||
               (n==2 && r[8]=='.' && r[9]=='.'))return 0;
            for(unsigned j=0;j<n;j++)if(r[8+j]<32 || r[8+j]>126 || r[8+j]=='/')return 0;
            for(unsigned j=1;j<i;j++){
                const Byte *a=records[j].rec;
                if(a[1]==parent_id && a[3]==n && equal(r+8,a+8,n))return 0;
                if((j&7)==0)console_poll();
            }
        }
        present[id]=i+1;
        for(unsigned j=0;j<r[6];j++){
            unsigned k=get16(r+32+j*2);
            if(k>=BLOCKS || used[k])return 0;
            used[k]=1;blocks++;
        }
        console_poll();
    }
    if(blocks!=m->blocks)return 0;
    for(unsigned i=1;i<m->nodes;i++){
        unsigned total=0,id=records[i].rec[0];
        for(unsigned depth=0;id;depth++){
            if(depth>=m->nodes || !present[id])return 0;
            const Byte *r=records[present[id]-1].rec;
            total+=1+r[3];id=r[1];
            if(total>PATH_MAX_S1 || !present[id] || records[present[id]-1].rec[2]!=DIRECTORY)return 0;
            if((depth&7)==0)console_poll();
        }
    }
    return 1;
}
static void make_records(Image *m){
    m->nodes=m->blocks=0;
    for(unsigned id=0;id<NODES;id++)if(node[id].meta.type){
        Node *f=node+id;Byte *r=records[m->nodes++].rec;zero(r,64);
        r[0]=id;r[1]=f->parent;r[2]=f->meta.type;r[3]=len(f->meta.name);
        put16(r+4,f->meta.size);r[6]=count(f->meta.size);m->blocks+=r[6];
        copy(r+8,f->meta.name,r[3]);
        for(unsigned j=0;j<r[6];j++)put16(r+32+2*j,f->blocks[j]);
        console_poll();
    }
    m->bytes=payload_size(m);
}
/* Data is ordered by node ID, then by logical file offset. Never export slack. */
static int emit_page(const Storage *s,unsigned slot,unsigned p){
    if(p>=SLOT_PAGES || s->program(slot,p,page) || s->read(slot,p,check))return SNAP_IO;
    return equal(check,page,256)?0:SNAP_WRITE;
}
enum { VERIFY, ENCODE, RESTORE };
static int payload(const Storage *s,Image *m,unsigned how){
    unsigned crc=~0u,pos=2;
    for(unsigned j=0;j<meta_pages(m);j++,pos++){
        unsigned n=m->nodes-j*4;if(n>4)n=4;
        if(how==ENCODE){
            zero(page,256);
            for(unsigned i=0;i<n;i++)copy(page+i*64,records[j*4+i].rec,64);
            int err=emit_page(s,m->slot,pos);if(err)return err;
        }else{
            if(s->read(m->slot,pos,page))return SNAP_IO;
            if(!filled(page+n*64,256-n*64,0))return SNAP_TREE;
            for(unsigned i=0;i<n;i++)copy(records[j*4+i].rec,page+i*64,64);
        }
        crc=update(crc,page,256);
    }
    if(!validate_tree(m))return SNAP_TREE;
    if(how==RESTORE)ramfs_format();
    for(unsigned i=0;i<m->nodes;i++){
        const Byte *r=records[i].rec;
        unsigned size=get16(r+4);
        Node *f=node+r[0];
        if(how==RESTORE){
            f->meta.id=r[0];f->parent=r[1];f->meta.type=r[2];f->meta.size=size;
            copy(f->meta.name,r+8,r[3]+1);
        }
        for(unsigned j=0;j<r[6];j++,pos++){
            unsigned id=get16(r+32+2*j),n=size-j*256;
            if(n>256)n=256;
            if(how==ENCODE){
                copy(page,pool[id],n);zero(page+n,256-n);
                int err=emit_page(s,m->slot,pos);if(err)return err;
            }else{
                if(s->read(m->slot,pos,page))return SNAP_IO;
                if(!filled(page+n,256-n,0))return SNAP_TREE;
                if(how==RESTORE){f->blocks[j]=id;allocated[id]=1;copy(pool[id],page,n);}
            }
            crc=update(crc,page,256);
        }
    }
    if((pos-2)*256!=m->bytes)return SNAP_TREE;
    if(how==RESTORE){free_space.free_blocks=BLOCKS-m->blocks;free_space.free_nodes=NODES-m->nodes;}
    if(how==ENCODE)m->crc=~crc;
    return m->crc==~crc?0:SNAP_CRC;
}
static int inspect_mode(const Storage *s,unsigned slot,Image *out,int committed){
    zero(out,sizeof *out);
    if(slot>=2 || s->read(slot,0,page))return SNAP_IO;
    int e=parse_header(slot,out);if(e)return e;
    if(s->read(slot,1,check))return SNAP_IO;
    pack_commit(out);
    if(committed?!equal(check,page,256):!filled(check,256,255))return SNAP_COMMIT;
    return payload(s,out,VERIFY);
}
int inspect(const Storage *s,unsigned slot,Image *out){return inspect_mode(s,slot,out,1);}
int scan_slots(const Storage *s,Scan *r){
    r->newest=-1;
    for(unsigned i=0;i<2;i++)r->rc[i]=inspect(s,i,r->image+i);
    if(!r->rc[0] && !r->rc[1]){
        unsigned d=r->image[1].gen-r->image[0].gen;
        if(!d || d==0x80000000u)return SNAP_CONFLICT;
        r->newest=d<0x80000000u?1:0;
    }else if(!r->rc[0])r->newest=0;
    else if(!r->rc[1])r->newest=1;
    if(r->rc[0]==SNAP_IO || r->rc[1]==SNAP_IO)return SNAP_IO;
    return 0;
}
static int matching(const Image *a,const Image *b){
    return a->slot==b->slot && a->gen==b->gen && a->headcrc==b->headcrc && a->crc==b->crc;
}
/* Only at cold boot, before mount. Never replace a live tree on load. */
int boot_snapshot(const Storage *s,Scan *result){
    Space tmp;
    if(vfs_space(&tmp)!=NO_MOUNT)return SNAP_BUSY;
    int err=scan_slots(s,result);
    if(result->newest<0){ramfs_format();return err?err:SNAP_EMPTY;}
    unsigned selected=result->newest;
    for(unsigned i=0;i<2;i++){
        unsigned k=selected^i;
        if(result->rc[k])continue;
        Image m=result->image[k];int e=payload(s,&m,RESTORE);
        if(!e && !ramfs_check())e=SNAP_TREE;
        if(!e){result->newest=(int)k;return 0;}
        result->rc[k]=e;
    }
    ramfs_format();result->newest=-1;return SNAP_IO;
}
int save_snapshot(const Storage *s,Image *out){
    Scan current;int e=scan_slots(s,&current);
    if(e)return e;
    if(!ramfs_check())return SNAP_TREE;
    if(!s->erase || !s->program)return SNAP_WRITE;
    if(current.newest<0 && (current.rc[0]!=SNAP_EMPTY || current.rc[1]!=SNAP_EMPTY))return SNAP_CONFLICT;
    Image m={0};
    m.slot=current.newest==0?1:0;
    m.gen=current.newest<0?1:current.image[current.newest].gen+1;
    if(!m.gen)m.gen=1;
    make_records(&m);
    if(!validate_tree(&m))return SNAP_TREE;
    if(s->erase(m.slot))return SNAP_IO;
    e=payload(s,&m,ENCODE);if(e)return e;
    pack_header(&m);e=emit_page(s,m.slot,0);if(e)return e;
    Image temp;
    e=inspect_mode(s,m.slot,&temp,0);if(e || !matching(&temp,&m))return e?e:SNAP_WRITE;
    pack_commit(&m);e=emit_page(s,m.slot,1);if(e)return e;
    e=inspect(s,m.slot,&temp);if(e || !matching(&temp,&m))return e?e:SNAP_WRITE;
    if(!ramfs_check())return SNAP_TREE;
    *out=m;return 0;
}
const char *snap_reason(int e){
    static const char *const reasons[]={"valid","empty","bad header","uncommitted","CRC failure",
      "invalid tree","I/O failure","ambiguous or damaged slots","mounted","verify failed"};
    return (unsigned)e<sizeof reasons/sizeof reasons[0]?reasons[e]:"error";
}
