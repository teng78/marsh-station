OUTPUT_ARCH(riscv)
ENTRY(_start)
INCLUDE generated/h1_map.ld
MEMORY { DDR (rx) : ORIGIN = H1_CODE_BASE, LENGTH = H1_CODE_SIZE }
SECTIONS {
 .text : { KEEP(*(.text.start)) *(.text*) *(.rodata*) } > DDR
 /DISCARD/ : { *(.comment) *(.riscv.attributes) }
}
