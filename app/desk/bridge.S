/* Keep the S3 reset vector and reviewed STORE sites. */
.section .text.bridge,"ax"
.org 0x78
.globl boot
boot:
    j desktop_start
.org 0x240
.globl select_owner
select_owner:
    lui t0,0x400
    lui t1,0x53330
    or a0,a0,t1
    nop
.globl enter_store
enter_store:
    sw a0,16(t0)
    ret
.org 0x260
.globl leave_owner
leave_owner:
    lui t0,0x400
    lui t1,0x53330
.globl leave_store
leave_store:
    sw t1,16(t0)
    ret
.org 0x280
.globl lab_mode
lab_mode:
    lui t0,0x400
    lui t1,0x53330
    or a0,a0,t1
.globl lab_store
lab_store:
    sw a0,16(t0)
    ret
.org 0x2c0
