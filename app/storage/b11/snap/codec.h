#pragma once
/* Page-oriented interface. No hardware or raw SPI opcodes in this module. */
enum { PAGE_BYTES=256, SLOT_PAGES=512, MAX_PAYLOAD=69632, SLOT_BYTES=131072 };
enum { SNAP_OK=0, SNAP_EMPTY=1, SNAP_HEADER=2, SNAP_COMMIT=3, SNAP_CRC=4,
       SNAP_TREE=5, SNAP_IO=6, SNAP_CONFLICT=7, SNAP_BUSY=8, SNAP_WRITE=9 };
typedef unsigned char Byte;
typedef struct {unsigned slot,gen,nodes,blocks,bytes,crc,headcrc;} Image;
typedef struct {Image image[2];int rc[2];int newest;} Scan;
typedef struct {
    int (*read)(unsigned slot,unsigned page,Byte *out);
    int (*program)(unsigned slot,unsigned page,const Byte *in);
    int (*erase)(unsigned slot);
} Storage;
/* Each callback must transfer a full page or report nonzero. Boot owns unmounted RAM. */
unsigned crc32_ieee(const Byte *p,unsigned n);
int inspect(const Storage *s,unsigned slot,Image *out);
int scan_slots(const Storage *s,Scan *result);
int boot_snapshot(const Storage *s,Scan *result);
int save_snapshot(const Storage *s,Image *result);
const char *snap_reason(int rc);
