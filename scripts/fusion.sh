#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
gcc -std=c11 -g -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Iapp/input -Iapp/game -Iapp/firmware sim/fusion.c app/game/game.c -o out/fusion
out/fusion | tee outputs/fusion.log
gcc -std=c11 -O2 -Wall -Wextra -Werror -Iapp/input -Iapp/game sim/plan.c app/game/game.c -o out/plan
for mode in 1 2;do
    out/plan 0 $mode >out/control$mode.txt 2>>outputs/fusion.log
done
tail -2 outputs/fusion.log
