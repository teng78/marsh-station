#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
gcc -std=c11 -g -O1 -Wall -Wextra -Werror -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Iapp/input -Iapp/game -Iapp/firmware sim/host.c app/game/game.c app/firmware/compose.c -lm -o out/test
stdbuf --version >/dev/null
out/test
