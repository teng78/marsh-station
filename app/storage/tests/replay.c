/* Same MMIO test double and same Shell objects as the fault tests. */
#define main adapter_fault_main
#define console_putc adapter_putc
#include "adapter.c"
#undef console_putc
#undef main
void console_clear(void){}
void shell_ready(void){}
static int active;
void console_putc(char c,int channel){
    if(active && channel<2)fputc(c,channel?stderr:stdout);
}
int main(void){
    memset(slots,255,sizeof slots);shell_init();active=1;
    for(int c;(c=getchar())!=EOF;)shell_key(c);
    assert(!changes);
    return shell_status();
}
