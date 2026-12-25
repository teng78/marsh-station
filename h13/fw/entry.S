# Phase 3: JTAG-initialized ROM supplies the program. No physical SPI driver.
.section .text.start
.globl _start
_start:
    la sp,H1_SRAM_END
    la s0,H1_GPIO_BASE
    la s1,H1_MEMCTL_BASE
    li t0,0x1301
    sw t0,8(s0)
1:  lw t0,0(s1)
    beqz t0,1b
    la t0,image
    la t1,image_end
    la t2,H1_CODE_BASE
2:  lw t3,0(t0)
    sw t3,0(t2)
    addi t0,t0,4
    addi t2,t2,4
    bne t0,t1,2b
    fence
    la t0,H1_CODE_BASE
    jr t0
.balign 32
image:
.incbin "out/h13fw/app.bin"
image_end:
