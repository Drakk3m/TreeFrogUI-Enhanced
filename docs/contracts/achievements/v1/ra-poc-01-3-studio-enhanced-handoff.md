# RA-POC-01.3 — Frozen Studio ↔ Enhanced handoff

**Normative upstream:** `Drakk3m/TreeFrogUI-Enhanced`,
`docs/contracts/achievements/v1` at commit
`be4f3083e11561d0d03dd07399806732d25691ba` (schema v1).
The adjacent [handoff manifest](ra-poc-01-3-handoff.json) is an
**implementation receipt** for that revision, not a competing JSON schema or
license to distribute official achievement conditions.

## Ownership and permitted writes

Studio owns canonical SQLite game/variant/profile IDs, player selection,
authorized offline definitions and metadata. It prepares an immutable
Universal Apply plan for `cubegm/enhanced/ra/{identities,definitions,metadata,assets,players}`.
It **never** creates, resets, or copies `progress/v1` during export.
Installed original TreeFrogUI uses `roms/<physical-folder>`, not
`filelist.csv`; Enhanced extra data is written only when Enhanced mode is
enabled. CubeGM transport does not imply a generalized Enhanced runtime.

PicoArch owns verified effective ROM bytes, the exact installed core and
memory provider, rcheevos condition evaluation, two alternating progress
slots, durable event IDs and notifications. FrogUI reads the verified
profile/selection/slots for Home and Gallery. It does not award achievements,
adopt foreign profiles or submit local events to the official RA service.

The profile UUID in `players/v1/selected.json` comes from Studio only. An
unknown UUID presented by the SD is a candidate requiring Studio-side
explicit account linking or creation; the device cannot choose a player by
writing `selected.json`. A timestamp or filename/title alone never proves an
unlock. A foreign/invalid scope must not contaminate canonical SQLite.

## First runtime gate

Only the original physically accepted **NES Mapper 0** laboratory and
**FCEUmm** binary establish a baseline. Their exact SHA-256 values are
recorded in the manifest and in `docs/ra-poc-01-acceptance.md`. The accepted
provider is 2,048 bytes of NES system RAM and its measured conditions, with
`local-offline-v1` on stock firmware; a sealed-kernel path is preferred only
where genuinely available.

`roms/nes` normally routes to QuickNES. Generalized RA **must not** activate
by assuming that a canonical NES platform implies FCEUmm. Use the existing
verified, exact per-ROM override or the accepted original
`roms/FC` location. Check the effective ROM SHA-256, core binary SHA-256,
console ID 7, real provider memory and validated definition revision at
runtime. Unsupported core/provider means **game still launches normally**,
with RA disabled and a clear local status. Never globally change the core
default for other games.

## Minimum handoff verification

From the Enhanced repository:

```bash
python3 docs/contracts/achievements/v1/tools/test-handoff.py
python3 docs/contracts/achievements/v1/tools/test-platforms.py
# Run the existing fixture validator with the pinned rcheevos checker:
python3 docs/contracts/achievements/v1/tools/test-fixtures.py --checker /path/to/condition-check
```

Studio's Review must show the final exact SD-relative file names and
their verified hashes. Apply must stage immutable inputs before locator/pointer
publication, use journal/rollback and verify payloads after writing. The
runtime must read profile selection without changing it and **write only its
own alternate progress slots** after earned local events. On the return
path, Studio must union valid `a.json/b.json`, preserve earlier events across
cards, import idempotently, and quarantine unresolved associations without
granting official progress.

## Outstanding proof, not yet accepted

- Host cross-repo package/receipt test with an actual Studio-produced SD
  image, rather than only the reference fixture.
- PicoArch generalized v1 parser, pinned rcheevos and provider policy.
- FrogUI generalized compatibility reader and local progress presentation.
- Cold start, reset, rewind/load-state, multiple rapid unlocks, power cut and
  FAT32 durable write recovery on the **physical R36SX**.
- Core-identity manifest and multi-core capability registry.
- Official-condition public redistribution permission.

None of these may be marked physically passed based on a host fixture or
the older RA-K07 laboratory acceptance.
