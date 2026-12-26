#!/usr/bin/env bash
set -euo pipefail
source=$(cd "$(dirname "$0")" && pwd)
out=$(realpath -m "$1")
mkdir -p "$out"
python3 "$source/make_tiles.py" "$out/tiles.chr" "$out/title.nam"
cd "$out"
"${CA65:-ca65}" -I "$out" --bin-include-dir "$out" "$source/treasure.s" -o treasure.o
"${LD65:-ld65}" -C "$source/nes.cfg" treasure.o -o r36sx_treasure_trail.nes \
    -m memory.map -Ln symbols.lbl
sha256sum r36sx_treasure_trail.nes memory.map symbols.lbl > SHA256SUMS
