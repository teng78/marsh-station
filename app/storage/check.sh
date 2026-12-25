#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bash scripts/host.sh
s=b11/b10/shell
for n in fs shell limits;do
    files=()
    if [[ "$n" != fs ]];then files+=(../desk/shell.c regress/mount.c);fi
    gcc -std=c11 -O1 -g -Wall -Wextra -Werror -DHOST -I$s -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -no-pie "${files[@]}" "$s"/{libc_min,vfs,ramfs}.c regress/$n.c -o out/$n
    out/$n | tee evidence/$n.log
done
