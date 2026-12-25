#include "actions.h"
#include "port.h"

/* Set 2 mapping. No scan-code constants are needed by consumers. */
enum { K_UP=0x175, K_DOWN=0x172, K_LEFT=0x16b, K_RIGHT=0x174 };
_Static_assert((K_UP>>5)==11 && (K_DOWN>>5)==11 && (K_LEFT>>5)==11 &&
               (K_RIGHT>>5)==11, "direction keys must share HELD[11]");
static unsigned directions(unsigned word) {
    return ((word >> (K_UP    & 31)) & 1u) * DIR_UP    |
           ((word >> (K_DOWN  & 31)) & 1u) * DIR_DOWN  |
           ((word >> (K_LEFT  & 31)) & 1u) * DIR_LEFT  |
           ((word >> (K_RIGHT & 31)) & 1u) * DIR_RIGHT;
}
static unsigned action(unsigned key) {
    switch (key) {
    case 0x029: return FIRE;
    case 0x02d: return RELOAD;
    case 0x04d: return PAUSE;
    case 0x05a: return CONFIRM;
    case 0x076: return BACK;
    default:    return ACTIONS;
    }
}

static void cancel(Input *s,unsigned reason) {
    s->down=0;
    s->now.dirs=0;s->now.held=0;s->now.turn_x=s->now.turn_y=0;
    s->now.count=0;
    s->now.fault=reason;
    for(unsigned i=0;i<INPUT_CAPACITY;i++) s->now.edge[i]=0;
}
void input_begin(Input *s) {
    cancel(s,0);
    port_command(REARM);
}
void input_stop(Input *s) {
    cancel(s,INPUT_OFF);
    port_command(DISABLE);
}
static unsigned count_bits(unsigned bits) {
    /* At most four directions plus five action identities. */
    unsigned n=0;
    for(unsigned i=0;i<9;i++) n+=(bits>>i)&1u;
    return n;
}

const InputFrame *input_tick(Input *s) {
    /* No callback or application-visible edge until the final status read. */
#ifdef __riscv
    volatile unsigned *p=(volatile unsigned *)0x300060;
    unsigned id=*p&7;
    s->now.mouse=id==2 || id==5;
    if(s->now.mouse){
        *p=1;
        unsigned snap=*p>>4,d=p[1];
        cancel(s,(snap&64)?INPUT_PROTOCOL:0);
        s->now.held=(snap>>3)&7u;
        s->now.turn_x=(short)d;s->now.turn_y=(short)(d>>16);
        for(unsigned a=0;a<3;a++)if(snap&(1u<<a))s->now.edge[s->now.count++]=a;
        return &s->now;
    }
#endif
    unsigned n=0, down=s->down, kinds=0;
    unsigned char pending[INPUT_CAPACITY];
    unsigned status=port_status();
    const unsigned bad=INPUT_OVERFLOW|INPUT_PROTOCOL|INPUT_RESYNC;
    if ((status&bad) || !(status&ENABLED)) goto abort_tick;
    for (unsigned i=0; i<INPUT_CAPACITY && (status&READY); ++i) {
        unsigned head=port_peek();
        s->stats.peeks++;
        status=port_status();
        if ((status&bad) || !(status&ENABLED)) goto abort_tick;
        /* An invalid/vanished head is impossible for a sole healthy reader. */
        if (!(head&HEAD_VALID) || !(status&READY)) {
            status|=INPUT_INVALID;
            goto abort_tick;
        }
        unsigned id=action(head&KEY_ID);
        if (id<ACTIONS) {
            unsigned b=1u<<id;
            if (!(head&KEY_DOWN)) down&=~b;
            else if (!(down&b)) {
                down|=b;
                kinds|=b;
                pending[n++]=(unsigned char)id;
            }
        }
        /* Unmapped makes, breaks, direction edges and duplicates drain too. */
        port_command(POP);
        s->stats.pops++;
        status=port_status();
        if ((status&bad) || !(status&ENABLED)) goto abort_tick;
    }
    unsigned dirs=directions(port_directions());
    status=port_status();
    if ((status&bad) || !(status&ENABLED)) goto abort_tick;
    s->down=down;s->now.held=down;
    s->now.dirs=dirs;
    s->now.fault=0;
    s->now.count=n;
    for (unsigned i=0;i<n;i++) {
        s->now.edge[i]=pending[i];
        s->stats.presses[pending[i]]++;
    }
    return &s->now;

abort_tick:
    /* Count distinct cancellations, not the unobservable depth of a
     * quarantined queue. Count uncommitted pulses separately. */
    s->stats.cleared+=count_bits((s->now.dirs<<5)|s->down|kinds);
    s->stats.discarded+=n;
    if (!(status&ENABLED) && !(status&bad)) {
        cancel(s,INPUT_OFF);
        return &s->now;
    }
    if (status&INPUT_OVERFLOW) s->stats.overflow++;
    if (status&INPUT_PROTOCOL) s->stats.protocol++;
    s->stats.resync++;
    cancel(s,(status&(bad|INPUT_INVALID))|INPUT_RESYNC);
    port_command(REARM);
    return &s->now;
}
