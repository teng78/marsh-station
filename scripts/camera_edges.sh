#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
gcc -std=c11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Iapp/input -Iapp/game sim/camera_edges.c app/game/game.c -o out/camera_edges
out/camera_edges <out/sim_tilt12/poses.csv | tee outputs/camera_edges.log
