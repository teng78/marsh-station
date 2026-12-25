#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p out outputs/{wire8,rv,desk9,viz}
gcc -std=c11 -g -O1 -Wall -Wextra -Werror -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -DFIELD_HOST -Iapp/input -Iapp/game -Iapp/firmware sim/game12.c app/game/game.c -o out/game12
out/game12 | tee outputs/game12.log
gcc -std=c11 -g -O1 -Wall -Wextra -Werror -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -Iapp/input -Iapp/game sim/difficulty12.c app/game/game.c -o out/difficulty12
out/difficulty12 | tee outputs/difficulty12.log
bash scripts/camera_edges.sh
bash scripts/host.sh | tee outputs/host.log
bash scripts/plan.sh
bash scripts/render6.sh
bash scripts/mirror8.sh
bash scripts/scan8.sh
echo 'PASS render + host + transport'
