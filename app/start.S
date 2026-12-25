.section .text.start,"ax"
.globl _start
_start:
    la sp,__stack_top
    call load_art
    call boot
1:  j 1b
