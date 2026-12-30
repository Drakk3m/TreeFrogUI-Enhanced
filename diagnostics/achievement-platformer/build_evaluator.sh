#!/usr/bin/env bash
set -euo pipefail
rc=$(realpath "$1")
output=$2
cc -O2 -shared -fPIC -Wall -Wextra -I"$rc/include" "$(dirname "$0")/eval_trace.c" \
   "$rc"/src/rcheevos/*.c "$rc"/src/rc_compat.c "$rc"/src/rc_util.c \
   "$rc"/src/rhash/md5.c -lm -o "$output"
