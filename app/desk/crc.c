#include "runtime.h"
/* CRC-32/ISO-HDLC of a continuous stream. The compiler must read each byte. */
unsigned crc_repeat(unsigned count) {
    const volatile unsigned char *p=(const volatile unsigned char *)"123456789";
    unsigned crc=~0u;
    for(unsigned i=0;i<count;i++) {
        for(unsigned j=0;j<9;j++) {
            crc^=p[j];
            for(unsigned bit=0;bit<8;bit++)
                crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);
        }
        c_poll();
    }
    return ~crc;
}
unsigned crc_demo(void) {
    unsigned crc=crc_repeat(1);
    c_putstr("CRC32 = "); c_hex(crc); c_newline();
    return crc==0xcbf43926u;
}
