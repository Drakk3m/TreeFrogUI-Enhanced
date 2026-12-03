# ST-03 — Exact core manifest v1

The Enhanced release builder generates `cubegm/enhanced/core-manifest/v1.json`
**after** copying binaries into `release/latest/release/`, before the FAT32
validation/checksum stage. It is not copied from a static list or guessed from
a console folder. The producer is
`scripts/generate_core_manifest_v1.py`, invoked by `build_release.sh`.

## Source of truth

- `frogui_libretro.c` `console_mappings` supplies physical folder defaults
  in **first case-insensitive match order**, exactly as the launcher does.
  An installed `.so` may still be incompatible with any particular game.
- The actual staged `cubegm/cores/*_libretro.so` files supply basename,
  SD-relative path, SHA-256 and selectability. The FrogUI menu itself is
  not a selectable emulation core. Core enumeration is independent of whether
  `roms/` contains games.
- The manifest separately reports conditional standalone intercepts for
  `roms/ps1`, `roms/psx`, `roms/PS` (PCSX4ALL) and `roms/psp`
  (PPSSPP) based on packaged executable presence; it never assumes that
  the corresponding libretro fallback is always used.
- Unknown/unresolved launcher mapping symbols are disclosed, not given
  a guessed core path. Missing binary defaults remain discoverable with
  `available=false`.
- `ra_capabilities` is intentionally an empty array. No static inventory
  certifies memory providers, rcheevos activation, the effective loaded ROM,
  sealed-kernel support or official achievement eligibility.

## Schema v1 and consumer validation

The object contains `schema_version=1`, launcher type, firmware ID,
source Git revision, SHA-256 of `frogui_libretro.c`, core directory,
`cores[]`, `folder_defaults[]`, `conditional_standalones[]`,
unresolved symbols and a conservative policy message.

Studio should accept only schema major 1 with a recognized launcher,
validate all relative paths against the selected SD (no symlink/traversal),
recheck each present core file's current SHA-256, and require exact firmware
revision when pairing it with an expected build. Use the manifest defaults
instead of a permanently duplicated Studio table where verified. **Fail
closed** for invalid manifests; do not silently reinterpret an invalid
file as authoritative. When the manifest is absent, clearly label the
version-pinned static launcher profile fallback.

Studio remains free to show installed `*_libretro.so` alternatives in
Game Details, but a per-ROM override is still required to use a nondefault
core. Core identifiers must never be stored as immutable game identity.

## Reproduce on a disposable package

```bash
python3 -m unittest discover -s tests -p 'test_core_manifest_v1.py' -v
python3 scripts/generate_core_manifest_v1.py \
  --staging /path/to/release/latest/release \
  --launcher-source frogui_libretro.c \
  --revision "$(git rev-parse HEAD)" \
  --firmware-id "treefrogui-$(git rev-parse --short=12 HEAD)"
```

No files are written to an SD by the host generator unless the user
explicitly points `--staging` to a physical SD. Production release
generation uses the private build staging root only. The physical
acceptance gate remains open until the generated packaged file is read by
Studio and tested on the actual installed firmware/console.
