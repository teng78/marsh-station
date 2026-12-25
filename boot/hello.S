.section .text.start
.globl _start
_start:
    la sp,H1_STACK_END
    la t0,H1_DATA_BASE
    la s0,H1_GPIO_BASE
    lw t1,0(t0)
    li t2,0x6c6c6548
    bne t1,t2,fail
    lw t1,60(t0)
    bnez t1,fail
    li t2,0xa3
    sw t2,-4(sp)
    lw t1,-4(sp)
    bne t1,t2,fail
    sw t2,8(s0)
hold: j hold
fail:
    li t2,0xee
    sw t2,8(s0)
    j fail
