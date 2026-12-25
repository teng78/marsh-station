/* Preserve the caller's real stack. t0 and t1 are caller saved. */
.text
.globl call_isolated
call_isolated:
    addi sp,sp,-16
    sw ra,12(sp)
    sw s0,8(sp)
    mv s0,sp
    la sp,__demo_top
    jalr ra,0(a0)
    mv sp,s0
    lw s0,8(sp)
    lw ra,12(sp)
    addi sp,sp,16
    ret

.globl check_isa
check_isa:
    addi sp,sp,-16
    sw ra,12(sp)
    li a0,0
    li t0,-13
    li t1,5
    add t2,t0,t1
    li t3,-8
    bne t2,t3,9f
    xor t4,t0,t1
    li t5,-10
    bne t4,t5,9f
    ori a0,a0,1
    slt t2,t0,t1
    beqz t2,9f
    bltu t0,t1,9f
    bge t0,t1,9f
    ori a0,a0,2
    srai t2,t0,2
    li t3,-4
    bne t2,t3,9f
    sll t2,t1,t1
    li t3,160
    bne t2,t3,9f
    srl t2,t2,t1
    bne t2,t1,9f
    ori a0,a0,4
    li t2,0x87654321
    sw t2,0(sp)
    lw t3,0(sp)
    bne t2,t3,9f
    li t3,-128
    sb t3,1(sp)
    lb t4,1(sp)
    bne t3,t4,9f
    lbu t4,1(sp)
    li t5,128
    bne t4,t5,9f
    sh t3,2(sp)
    lh t4,2(sp)
    bne t3,t4,9f
    lhu t4,2(sp)
    li t5,65408
    bne t4,t5,9f
    lw t4,0(sp)
    li t5,0xff808021
    bne t4,t5,9f
    ori a0,a0,8
    li t4,9
    jal ra,8f
    li t5,12
    bne t4,t5,9f
    ori a0,a0,16
    lui t0,0x400
    lw t3,16(t0)
    li t4,3
    bne t3,t4,9f
    lw t3,0(t0)
    lw t4,0(t0)
    sub t4,t4,t3
    li t5,1
    bltu t5,t4,9f
    ori a0,a0,32
    j 9f
8:  addi t4,t4,3
    jalr zero,0(ra)
9:  lw ra,12(sp)
    addi sp,sp,16
    ret
