#ifndef INPUT_PORT_H
#define INPUT_PORT_H
/* Link exactly one backend, either the MMIO port or a host test device. */
enum { READY=1, ENABLED=16, POP=1, REARM=2, DISABLE=4 };
#define HEAD_VALID 0x80000000u
#define KEY_DOWN   0x200u
#define KEY_ID     0x1ffu
unsigned port_status(void);
unsigned port_peek(void);
unsigned port_directions(void);
void port_command(unsigned command);
#endif
