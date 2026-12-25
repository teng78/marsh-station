#include "port.h"
_Static_assert(sizeof(unsigned)==4, "requires 32-bit register accesses");
#define REG32(a) (*(volatile unsigned *)(a))
unsigned port_status(void)     { return REG32(0x00300010u); }
unsigned port_peek(void)       { return REG32(0x00300014u); }
unsigned port_directions(void) { return REG32(0x0030004cu); }
void port_command(unsigned c)  { REG32(0x00300018u)=c; }
