OUTPUT_ARCH(riscv)
ENTRY(_start)
MEMORY { TCM(rw) : ORIGIN = 0x00100000, LENGTH = 32K
         CODE(rx) : ORIGIN = 0x80000000, LENGTH = 2M
         DATA(rw) : ORIGIN = 0x80200000, LENGTH = 1984K
         POOL(rw) : ORIGIN = 0x80400000, LENGTH = 64K }
SECTIONS {
 .text : {
   KEEP(*(.text.start))
   __game_code = .; g_*.o(.text*) __game_limit = .;
   __menu_code = .; bridge.o(.text*) __menu_limit = .;
   __shell_code = .; *console.o(.text*) *flash.o(.text*) *libc_min.o(.text*) *codec.o(.text*) *shell.o(.text*) *vfs.o(.text*) __s4_code = .; *(.text*) . = ALIGN(4); KEEP(*(.programs)) __rom_end = .;
 } > CODE
 .rodata : { *(.rodata*) *(.srodata*) } > DATA
 .data : { *(.data*) *(.sdata*) } > DATA
 .viz (NOLOAD) : { __viz_start = .; KEEP(*(.viz)) . = ALIGN(64); __viz_end = .; } > TCM
 .classic 0x80210000 (NOLOAD) : { run.o(.bss* .sbss* COMMON) hello.o(.bss* .sbss* COMMON) . = ALIGN(4); __classic_end = .; } > DATA
 .vfs 0x80216000 (NOLOAD) : {
    __vfs_start = .; vfs.o(.bss* .sbss* COMMON) . = ALIGN(4); __vfs_end = .;
 } > DATA
 ASSERT(__vfs_end<=0x80217000,"Private VFS overflow")
 .game_bss 0x80218000 (NOLOAD) : {
    __game_start = .; g_*.o(.bss* .sbss* COMMON) . = ALIGN(4); __game_end = .;
 } > DATA
 __app_start = 0x80204000;
 OVERLAY 0x80204000 : NOCROSSREFS {

    .desktop { *(.bss.desk) . = ALIGN(4); __desktop_end = .; }

    .shell_bss { *(.bss* .sbss* COMMON) . = ALIGN(4); __shell_end = .; }
 } > DATA
 .pool (NOLOAD) : { __pool_start = .; *(.pool) . = ALIGN(4); __pool_end = .; } > POOL
 __demo_end = 0x80204000;
 ASSERT(SIZEOF(.game_bss)>0 && SIZEOF(.classic)==16,"Overlay ownership")
 ASSERT(__classic_end<=0x80213fc0 && __viz_end<=0x108000,"Private state overflow")
 __demo_floor = 0x80213fc0;
 __demo_top = 0x80215000;
 __guard = 0x803fbf00;
 __stack_base = 0x803fc000;
 __stack_top = 0x80400000;
 ASSERT(SIZEOF(.data)==0,"No mutable initializer")
 ASSERT(SIZEOF(.rodata)<=16384 && __shell_end<=0x80210000 && __game_end<=0x8021c000 && __game_start>=__vfs_end,"App overflow")
 ASSERT(__rom_end<0x80200000 && _start==0x80000000,"Code overflow")
 /DISCARD/ : { *(.comment*) *(.eh_frame*) }
}
