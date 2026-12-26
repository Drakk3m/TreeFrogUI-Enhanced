#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
out=$(realpath -m "$1")
: "${TOOLCHAIN:?set the SF3000 SDK path}"
: "${RA_V1_PICOARCH:?set paired PicoArch source}"
: "${RA_V1_RCHEEVOS:?set pinned rcheevos v12.3.0 source}"
sys="$TOOLCHAIN/mipsel-buildroot-linux-gnu/sysroot"
cc="$TOOLCHAIN/opt/ext-toolchain/bin/mips-mti-linux-gnu-gcc"
flags=(-march=mips32r2 -mabi=32 -mfp32 -mhard-float -EL "--sysroot=$sys" -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections)
mkdir -p "$out"
"$cc" "${flags[@]}" -fPIC -shared -I"$root" "$here/stock_app.c" -pthread -o "$out/stock-app"
"$cc" "${flags[@]}" "$RA_V1_PICOARCH/tools/ra_seal_diag.c" -o "$out/ra-seal-diag"
"$cc" "${flags[@]}" -DRA_V1_FRONTEND -I"$RA_V1_PICOARCH" -I"$root/common" -I"$RA_V1_RCHEEVOS/include" -I"$RA_V1_RCHEEVOS/src/rcheevos" \
    "$here/stock_probe.c" "$RA_V1_PICOARCH/ra_v1_launch.c" "$RA_V1_PICOARCH/ra_v1_progress.c" "$RA_V1_PICOARCH/ra_v1_nes.c" \
    "$RA_V1_PICOARCH/third-party/utf8proc/utf8proc.c" "$RA_V1_RCHEEVOS"/src/rcheevos/*.c \
    "$RA_V1_RCHEEVOS/src/rc_compat.c" "$RA_V1_RCHEEVOS/src/rc_util.c" "$RA_V1_RCHEEVOS/src/rhash/md5.c" \
    "$sys/usr/lib/libcrypto.a" -lpng16 -lz -lm -ldl -pthread -o "$out/stock-probe"
