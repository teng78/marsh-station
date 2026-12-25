.section .text.start,"ax"
.globl _start
_start:
    lui sp,0x120
    call boot
1:  j 1b
    .org 48,0
