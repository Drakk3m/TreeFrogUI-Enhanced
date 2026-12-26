#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
mkdir -p "$scratch/roms/ports/.ra-kernel-stock"
cat > "$scratch/roms/ports/.ra-kernel-stock/run.sh" <<'SH'
#!/bin/sh
printf 'kernel fixture\n'
for i in 1 2 3 4 5 6 7 8 9 10 11 12 13; do printf 'line %s\n' "$i"; done
printf 'Contract v1 profile=missing or invalid\n'
exit 1
SH
printf '#!/bin/sh\nsleep 30\n' > "$scratch/hang.sh"
chmod +x "$scratch/roms/ports/.ra-kernel-stock/run.sh" "$scratch/hang.sh"
${CC:-cc} -g -O1 -Wall -fsanitize=address,undefined -no-pie -pthread -I. \
    "-DCARD=\"$scratch\"" tests/test_ra_diagnostics.c -o "$scratch/ui-test"
UBSAN_OPTIONS=halt_on_error=1 "$scratch/ui-test"
