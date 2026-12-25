.section .text.start
.globl _start
_start:
    la sp,H1_SRAM_END
    call boot_main
1:  j 1b
