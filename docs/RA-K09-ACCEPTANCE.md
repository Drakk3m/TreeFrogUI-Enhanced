# RA-K09 — Commercial offline runtime and reference distribution

Status: development candidate. RA-K07 (21/21 physical checks) remains the immutable accepted reference. RA-K09 commercial physical acceptance is pending. Studio PR #141 is the authorized revision-2 producer; Studio itself needs no changes for this candidate.

## Runtime and build

The integrated build restores the audited generalized runtime from FrogUI `8b3b8a4b0bccadcb16d75c2f85a8d55cc53e1e6a` and PicoArch `2fcabc3a30f0d767a8976770c06e33c86b3b36aa` on current integration sources. Compile FrogUI and PicoArch together with rcheevos `fd57e900758a9e3de343e7b0316b8a6059dce228` and the SF3000 SDK. PicoArch candidate `8d7323278f5c8494828f9d39da9c630567b2f7ec` admits Studio's `ra.official` revision >=2, `authorized` / `authorized-offline`, `rcheevos` provider declaration and exact service game/hash association. The accepted FCEUmm SHA-256 is `c318c4217bf8c0396161e9a896289d85aa92219e5ef6abf44e89161c2e4954d8`. Only the existing checked NES RAM provider can execute these sets. The complete set must pass native syntax and admission validation; direct bounded memory operands, modifiers, comparisons, flags, alternatives and hit counts are supported. Indirect addressing, arithmetic chains, floating point, unsupported memory and oversize definitions are rejected. Actual eligible commercial definitions must be reviewed before widening this policy. The v1 documents and snapshot format remain unchanged. SD declarations never expand memory permissions.

Set `TOOLCHAIN`, `RA_V1_PICOARCH`, `RA_V1_RCHEEVOS` and `RA_V1_ENHANCED_COMMON` to matching source paths. Build FrogUI with `bash build_libretro.sh`, and PicoArch with `bash build_sf3000.sh` and `bash build_picoarch_hi.sh`. The existing local bundle path passes those dependencies and calls `scripts/stage_ra_reference.sh` during assembly. The reference stage uses cc65 2.19-1 and Python 3, checks the original ROM and all nine data assets byte for byte, then builds the three MIPS diagnostic binaries. The complete release pipeline has not been run or published.

## Candidate instructions

1. Use an independent clone of an Enhanced SD; keep its entire backup and the RA-K07 reference archive. Verify SHA-256 of the update files against the accompanying manifest.
2. Merge `sd-overlay/` contents into the root of that clone. Back up each existing destination file first. Preserve the installed approved FCEUmm, configuration, Studio profile and runtime snapshots. No player, selection, progress or commercial content is included.
3. Export/select the existing canonical player through Studio. Open Apps → RA Diagnostics and retrieve the report from `RA-diagnostics-reports/`. The stock 4.4.186 kernel previously returned ENOSYS for memfd; the original seal verdict is expected FAIL, while private buffer protection is expected available. The diagnostic shows configured player, core digest, native checker and snapshot read/write permissions. The latter are observations; the diagnostic does not write to real achievement scopes or establish live memory compatibility.
4. Open NES/FC from Home and launch `r36sx_treasure_trail.nes` through its existing FCEUmm default. Follow the documented six-achievement gameplay route. Verify notifications, chime, badge/title presentation, gallery and separate diagnostic count; exit, restart, and ensure six durable events remain with no duplicate unlocks. Import using Studio and verify 36 diagnostic points and no official awards.
5. A commercial test requires an operator-owned raw NES ROM with exact RA match and a complete authorized definition exported by Studio. For `roms/nes`, select the approved FCEUmm through the existing exact per-ROM override. Verify the ROM SHA and full set admission, select a legitimate achievable condition, unlock through gameplay, exit, power-cycle, import, repeat import, and verify zero new events and unchanged official stats. No eligible commercial game is currently available in the inspected local cache, and the test SD is not connected. The selected ROM, condition and physical commercial result remain pending.
6. Roll back from the clone's backup by restoring the overwritten runtime binaries and files and removing only newly added files listed in the manifest. Preserve all runtime progress, Studio identity and ordinary ROMs/saves. The immutable RA-K07 archive remains available as a separate reference.

## Validation

- 19 launch cases through actual MIPS PicoArch content loader in QEMU, including accepted legacy, independent game, wrong ROM/core, invalid/ambiguous packages, synthetic Studio-shaped authorized v2 and unsupported/unapproved definition rejection.
- Native NES admission tests under ASan and UBSan; provider restrictions maintained.
- Integrated QEMU durable restart, storage-failure, two-slot recovery, same-generation conflict, discontinuity and independent-scope cases passed.
- Treasure Trail actual MIPS FCEUmm replay recorded all six durable events (24 coins, nine defeats, 100 HP), then recovered six with zero repeat events. QEMU storage timings 6–11 ms; physical timing is pending.
- Eleven FrogUI native snapshot-view cases passed under ASan/UBSan, including gameplay-generated progress, corruption and scope mismatch.
- Enhanced host graphical integration passed (Classic, Home, Settings, CoverFlow, Recents, Favorites, Details, RA and metadata).
- Cross-build FrogUI and both PicoArch variants succeeded. Physical hardware, actual commercial export and full production archive tests are deferred.
