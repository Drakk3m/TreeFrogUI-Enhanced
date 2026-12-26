#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath -m "$1")
build=$(realpath -m "$2")
game="$root/diagnostics/achievement-platformer"
mkdir -p "$build" "$out/roms/FC" "$out/roms/ports/.ra-kernel-stock" "$out/frogui/licenses"
# Original homebrew only. Generate the immutable metadata independently of
# player profiles and progress, and compare against the committed reference.
bash "$game/build.sh" "$build/trail"
cmp "$build/trail/r36sx_treasure_trail.nes" "$game/r36sx_treasure_trail.nes"
fixture=$(mktemp -d "$build/reference.XXXXXX")
rmdir "$fixture"
python3 "$game/make_fixture.py" --bundled "$build/trail/r36sx_treasure_trail.nes" "$fixture"
diff -r "$game/reference-data/cubegm" "$fixture/cubegm"
(
    cd "$fixture"
    sha256sum -c "$game/SHA256SUMS"
)
cp -a "$fixture/cubegm/." "$out/cubegm/"
install -m 0644 "$game/r36sx_treasure_trail.nes" "$out/roms/FC/r36sx_treasure_trail.nes"
bash "$root/apps/ra_diagnostics/build.sh" "$build/diagnostics"
for name in stock-app stock-probe ra-seal-diag; do
    install -m 0755 "$build/diagnostics/$name" "$out/roms/ports/.ra-kernel-stock/$name"
done
install -m 0755 "$root/apps/ra_diagnostics/run.sh" "$out/roms/ports/.ra-kernel-stock/run.sh"
install -m 0755 "$root/apps/ra_diagnostics/RA Diagnostics.sh" "$out/roms/ports/RA Diagnostics.sh"
install -m 0644 "$root/apps/ra_diagnostics/FONT-LICENSE.txt" "$out/frogui/licenses/ra-diagnostics-font.LICENSE"
install -m 0644 "$game/LICENSE.md" "$out/frogui/licenses/treasure-trail.LICENSE"

install -m 0644 "$RA_V1_RCHEEVOS/LICENSE" "$out/frogui/licenses/rcheevos.LICENSE"
install -m 0644 "$RA_V1_PICOARCH/third-party/utf8proc/LICENSE.md" "$out/frogui/licenses/utf8proc.LICENSE.md"
install -m 0644 "$root/docs/upstream/openssl-1.1.1k.LICENSE" "$out/frogui/licenses/openssl.LICENSE"
