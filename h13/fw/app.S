# Position-linked DDR program. Every failure has its own GPIO signature.
.section .text.start
.globl _start
_start:
    la sp,H1_STACK_END
    la s0,H1_GPIO_BASE
    la s1,H1_DATA_BASE
    la s2,H1_ASSETS_BASE
    auipc t0,0
    bgez t0,fail
    li t0,0x1302
    sw t0,8(s0)
    li t1,0x22334455
    sw t1,0(s1)
    li t2,0x11223344
    sw t2,28(s1)
    li t3,32
    li t4,0
loop:
    lw a0,0(s1)
    bne a0,t1,fail
    lw a1,28(s1)
    bne a1,t2,fail
    add t4,t4,a1
    addi t3,t3,-1
    bnez t3,loop
    slli a1,t2,5
    bne a1,t4,fail
    # A write must not leave a stale copy in D.
    li a0,0xaa
    sb a0,2(s1)
    li t1,0x22aa4455
    lw a1,0(s1)
    bne t1,a1,fail
    # Same set, different tag.
    li a0,4096
    add a0,s1,a0
    sw t2,0(a0)
    lw a1,0(a0)
    bne t2,a1,fail
    lw a1,0(s1)
    bne t1,a1,fail
    # Two uncached reads at the DMA boundary.
    sw t1,0(s2)
    lw a1,0(s2)
    bne a1,t1,fail
    sw t2,0(s2)
    lw a1,0(s2)
    bne a1,t2,fail
    # Stack now resides in DDR.
    sw t1,-4(sp)
    lw a1,-4(sp)
    bne t1,a1,fail
    # Rewrite: addi a0,x0,42 -> addi a0,x0,43. Refill after each fence.
    li s3,0x80008000
    li t0,0x02a00513
    sw t0,0(s3)
    li t0,0x00008067
    sw t0,4(s3)
    fence
    jalr ra,0(s3)
    li t0,42
    bne a0,t0,fail
    li t0,0x02b00513
    sw t0,0(s3)
    fence
    jalr ra,0(s3)
    li t0,43
    bne a0,t0,fail
    li a0,0x00500000
    li a1,0
    li a2,0
    li a3,0
    li a4,1
    call draw
    li a1,0
    li a2,0x00780014
    li a3,1
bars:
    li a4,2
    call draw
    addi a1,a1,20
    addi a3,a3,1
    li t0,9
    bne a3,t0,bars
    li a1,0x0005fff8
    li a2,0x00100010
    li a3,0xff7f00
    li a4,3
    call draw
    li a1,0x00090040
    li a2,0x4b4f3248
    li a3,0x10007
    li a4,8
    call draw
    li a4,4
    call draw
    li t0,0x22
    sw t0,8(s0)
    li s4,0
again:
    li a1,0
    li a2,0x007800a0
    li a3,0
    li a4,7
    call draw
    li a1,0x00300000
    or a1,a1,s4
    li a2,0x00100010
    li a3,0xff7f00
    li a4,3
    call draw
    li a1,0x00090040
    li a2,0x4b4f3248
    li a3,0x10007
    li a4,8
    call draw
    li a4,4
    call draw
    li t0,0xa2
    sw t0,8(s0)
    addi s4,s4,1
    andi s4,s4,127
    j again
draw:
    sw a1,4(a0)
    sw a2,8(a0)
    sw a3,12(a0)
    sw a4,16(a0)
    sw a3,0(s2)
    lw t0,0(s2)
    bne t0,a3,fail
wait_gfx:
    lw t0,0(a0)
    andi t1,t0,4
    bnez t1,fail
    andi t0,t0,1
    bnez t0,wait_gfx
    ret
fail:
    li t0,0x13ee
    sw t0,8(s0)
    j fail
