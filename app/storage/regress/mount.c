#include "core.h"
#include "vfs.h"
void flash_boot(void){ramfs_format();vfs_mount(&ramfs,0);}
unsigned flash_command(int mode){(void)mode;return 1;}
