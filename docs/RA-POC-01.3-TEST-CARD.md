# RA-POC-01.3 operator test card

Use a separate clone of the working TreeFrogUI v1.8.0_u R36SX installation. This is an overlay for that installation. The contract revision is e0c5a49f391759974315fcde426c9ad666fadd5a.

## Installation

1. Extract the ZIP and run sha256sum -c SHA256SUMS from the extraction directory. On Windows use Get-FileHash -Algorithm SHA256 -LiteralPath with each file and compare to SHA256SUMS.
2. From the test SD root, verify cubegm/cores/fceumm_libretro.so. Required SHA-256 is c318c4217bf8c0396161e9a896289d85aa92219e5ef6abf44e89161c2e4954d8. The overlay uses the installed approved FCEUmm binary. If it differs, stop the generalized test and locate the verified installation.
3. With operator approval, copy diagnostic/ra-seal-diag to an executable location on the test installation. Use the existing supported console shell to run chmod +x ra-seal-diag and then ./ra-seal-diag. Expect F_GET_SEALS result=15, successful /proc/self/fd reopen, and EPERM for mutation, shrink and growth. Both sample sizes must report PASS. A failure blocks generalized physical acceptance.
4. Back up cubegm/picoarch, cubegm/cores/frogui_libretro.so, frogui/core_overrides.txt if present, and every existing package path that overlaps sd-overlay/. Keep backups away from the card. Resolve different preexisting identities, profiles, definitions or assets separately before overwriting any test-card path.
5. Copy the contents of sd-overlay/ to the test SD root. Executable targets are cubegm/picoarch and cubegm/cores/frogui_libretro.so. Preserve permissions from the backed-up files if the filesystem supports them. The original ROM goes to roms/nes/r36sx_achievement_lab.nes. The local test profile and resources go under cubegm/enhanced/ra/. The overlay contains no progress files.
6. Merge the one exact line in core-override-line.txt into frogui/core_overrides.txt. Back up and replace only that key if it already exists. Other games in roms/nes keep their existing QuickNES default.
7. Verify the installed binary checksums, safely eject the test card and boot.

## Physical acceptance

- Verify sealed handoff, FCEUmm routing, directory locking and SD synchronization. Capture RA-V1 activation and durability diagnostics when supported.
- Open Game Details and press L2. Verify title, description, points, badge, Local status and unknown progress before an authoritative snapshot exists.
- In the laboratory use A for coins, START for levels, UP to defeat enemies, B to take damage and DOWN to heal. Quit after two unlocks first. Verify the slide-in/out notice, correct badge and title, PCM chime, and durable status.
- Reopen Details and Home. Verify two colored Local badges, gallery totals, and the separate test count. Complete all six, shut down normally and verify all six after power-on without repeat notices.
- Exercise Quick Resume, older save-state restoration, reset, rewind and fast-forward. Check control responsiveness, visual timing, SD write latency and memory with available diagnostics.
- Verify Classic navigation, ordinary QuickNES launch and the independently installed legacy FC laboratory. Test missing metadata or damaged slots only on disposable test data.
- To exercise the second identity, separately apply optional-second-identity/sd-overlay/. The ROM roms/FC/contract-second-game.nes uses the existing FC FCEUmm route and has its own local scope.

## Rollback

Power down. Restore the two saved binaries and restore the exact prior per-ROM override entry. Restore any backed-up package files and remove only package files that were newly installed. Preserve existing settings, unrelated ROMs, saves and all progress. The pristine clone provides an independent recovery option. Physical acceptance remains pending until the operator passes these checks.
