OUTPUT_ARCH(riscv)
ENTRY(_start)
MEMORY { ROM(rx) : ORIGIN = 0, LENGTH = 64K
         RAM(rwx) : ORIGIN = 0x00100000, LENGTH = 128K }
SECTIONS {
 .text : {
   KEEP(*(.text.start))
   __game_code = .; g_*.o(.text*) __game_limit = .;
   __menu_code = .; menu.o(.text*) __menu_limit = .;
   __shell_code = .; *(.text*) __rom_end = .;
 } > ROM
 .rodata : { *(.rodata*) *(.srodata*) } > RAM
 .data : { *(.data*) *(.sdata*) } > RAM
 __app_start = 0x102000;
 OVERLAY 0x102000 : NOCROSSREFS {
    .game_bss { g_*.o(.bss* .sbss* COMMON) . = ALIGN(4); __game_end = .; }
    .shell_bss { *(.bss* .sbss* COMMON) . = ALIGN(4); __shell_end = .; }
 } > RAM
 .pool (NOLOAD) : { . = ALIGN(256); __pool_start = .; *(.pool) . = ALIGN(4); __pool_end = .; } > RAM
 __guard = 0x0011bf00;
 __stack_base = 0x11c000;
 __stack_top = 0x120000;
 ASSERT(SIZEOF(.data)==0,"Mutable initial data requires a copy stub")
 ASSERT(SIZEOF(.rodata)<=8192,"Constants overflow")
 ASSERT(__game_end<=__pool_start && __shell_end<=__pool_start,"Application overlaps pool")
 ASSERT(__pool_end<=__guard,"Data overlaps stack guard")
 ASSERT(__rom_end<=65536 && _start==0 && __game_code==48,"Code layout")
 ASSERT(__guard + 256==__stack_base && __stack_top - __stack_base==16384,"Stack")
 /DISCARD/ : { *(.comment*) *(.eh_frame*) }
}
