# RV32I self-test, linked to on-chip boot ROM.
.section .text.start
.globl _start
_start:
  li sp,0x104000
  la s0,H1_GPIO_BASE
  la s1,H1_MEMCTL_BASE
  la s2,H1_DATA_BASE
  la s3,H1_TIMER_BASE
  li t0,0x1210
  sw t0,8(s0)
  lw t1,8(s0)
  bne t0,t1,fail
  lw t2,0(s3)
  li t0,-1
  sw t0,-4(sp)
  sb zero,-3(sp)
  lw t1,-4(sp)
  li t0,0xffff00ff
  bne t1,t0,fail
  li t3,0x80000000
  srai t4,t3,31
  addi t4,t4,1
  bnez t4,fail
  slti t4,t3,1
  beqz t4,fail
  sltu t4,t3,t4
  bnez t4,fail
  jal ra,probe
  li t4,0x1234
  bne a0,t4,fail
  lw t1,0(s3)
  beq t1,t2,fail
wait_cal:
  lw t0,0(s1)
  beqz t0,wait_cal
  li t0,0x1220
  sw t0,8(s0)
  li t1,0x123456aa
  li t2,0x55
  li t3,0xabcd
  li t4,0xabcd55aa
  li s4,64
  mv t5,s2
writes:
  sw t1,0(t5)
  sb t2,1(t5)
  sh t3,2(t5)
  addi s4,s4,-1
  addi t5,t5,4
  bnez s4,writes
  fence
  li s4,64
  mv t5,s2
reads:
  lw a0,0(t5)
  bne a0,t4,fail
  lbu a1,1(t5)
  bne a1,t2,fail
  lhu a1,2(t5)
  bne a1,t3,fail
  lb a1,0(t5)
  li a2,-86
  bne a1,a2,fail
  lh a1,2(t5)
  li a2,-21555
  bne a1,a2,fail
  addi s4,s4,-1
  addi t5,t5,4
  bnez s4,reads
  la t0,H1_DDR_END
  li t1,0x1d0ffeed
  sw t1,-4(t0)
  lw t2,-4(t0)
  bne t1,t2,fail
  li t0,0x12aa
  sw t0,8(s0)
hold:
  j hold
fail:
  li t0,0x12ee
  sw t0,8(s0)
  j hold
probe:
  li a0,0x1234
  ret
