OUTPUT_ARCH(riscv)
ENTRY(_start)
INCLUDE generated/h1_map.ld
MEMORY {
  ROM (rx) : ORIGIN = H1_BOOT_BASE, LENGTH = H1_BOOT_SIZE
  SRAM (rw) : ORIGIN = H1_SRAM_BASE, LENGTH = H1_SRAM_SIZE
}
SECTIONS {
 .text : { KEEP(*(.text.start)) *(.text*) *(.rodata*) } > ROM
 .bss (NOLOAD) : { *(.bss* .sbss* COMMON) } > SRAM
 /DISCARD/ : { *(.comment) *(.riscv.attributes) }
}
