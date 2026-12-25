#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
gcc -std=c11 -O2 -Wall -Wextra -Werror -Iapp/input -Iapp/game sim/plan.c app/game/game.c -o out/plan
for m in 0 1;do out/plan $m >outputs/plan$m.txt;done
