#!/usr/bin/env bash
# Build a headless adapter against the existing PicoArch runtime.
set -euo pipefail
pico=$(realpath "$1")
rc=$(realpath "$2")
sdk=$(realpath "$3")
work=$(realpath "$4")
source=$(cd "$(dirname "$0")" && pwd)
common=$(realpath "$source/../../common")
sys="$sdk/mipsel-buildroot-linux-gnu/sysroot"
tc="$sdk/opt/ext-toolchain/bin/mips-mti-linux-gnu-"
mkdir -p "$work/sd"
python3 - "$pico/tests/ra_v1_launch_host.c" "$source/replay_mips.c" "$work/replay.c" <<'PY'
import sys
from pathlib import Path
harness, replay, out = map(Path, sys.argv[1:])
out.write_text(harness.read_text().split("int main(", 1)[0] + replay.read_text())
PY
cd "$pico"
"$tc"gcc --sysroot="$sys" -march=mips32r2 -mabi=32 -mhard-float -EL \
  -D_GNU_SOURCE -DPLATFORM_SF3000 "-DRA_V1_SD_ROOT=\"$work/sd\"" \
  -I. -Ilibretro-common/include -I"$common" -I"$rc/include" -I"$rc/src/rcheevos" \
  -ffunction-sections -fdata-sections -Wl,--gc-sections -O1 \
  "$work/replay.c" core.c content.c util.c cheat.c patch.c unzip.c \
  ra_v1_launch.c ra_v1_snapshot.c ra_v1_buffer.c ra_v1_nes.c ra_lab.c ra_v1_progress.c ra_v1_slots.c ra_v1_worker.c \
  third-party/utf8proc/utf8proc.c \
  "$rc"/src/rcheevos/*.c "$rc"/src/rc_compat.c "$rc"/src/rc_util.c "$rc"/src/rhash/md5.c \
  "$sys/usr/lib/libcrypto.a" -Wl,--wrap=rc_runtime_do_frame -ldl -lm -lpthread -lz -lpng16 -o "$work/replay-mips"
