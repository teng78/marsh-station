#include "runtime.h"
unsigned fibonacci(void) {
    volatile unsigned limit=24;
    unsigned a=0,b=1;
    for(unsigned i=0;i<limit;i++) {
        unsigned next=a+b;
        a=b; b=next;
    }
    c_putstr("F(24) = "); c_putint((int)a); c_newline();
    return a==46368;
}
