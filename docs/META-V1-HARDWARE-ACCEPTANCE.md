# META-V1 Game Details acceptance

Enhanced reads the offline platform metadata exported by R36SX ROM Studio. Use a disposable card or a verified clone with an Enhanced-compatible installation and back up its existing `cubegm/cores/frogui_libretro.so` before installing the candidate. Apply the Studio export on the PC, then copy the candidate from the ZIP's sd-overlay directory to the clone and safely eject it. The optional Spanish locale in the ZIP contains the new labels. Back up the existing locale before copying it. Use the exact candidate SHA-256 from the PR. Restore the saved binary on the PC to roll back.

## Interoperability

The producer inspected for this implementation is Studio `be3418f994a8a4c9c799dcc67725ee17cd5dc1b7`, `studio/portable_metadata.py` and `studio/rom_content_identity.py`. Its `rom` is an SD-relative locator such as `FC/Game.nes` or `roms/nes/Game.nes`. It emits `identity.method` and `identity.digest`, with `sha256-full-v1` up to 4 MiB and `sha256-sampled-v1` for larger files. Sampling is a bounded change detector for the outer file. Each stored metadata field carries its `value` and `source`. The illustrative flat schema with a basename and nullable hash provides insufficient identity evidence for this producer.

Use Studio for metadata edits and migration of extended CSV fields. Existing CSV display titles and stock behavior remain available without JSON. The metadata reader never writes to the card. Game launch and RetroAchievements keep their existing paths.

## Resource limits and checks

The worker retains one platform file and a sorted 16-byte index entry per ROM, up to 100,000 entries. The platform file limit is 32 MiB, with a 128 KiB reusable record buffer and no whole-file copy in memory. A Details lookup reads only the matching record and, when its observed filesystem identity changes, verifies at most 4 MiB for a small ROM or 128 KiB of samples for a larger one. The active selection is rechecked every two seconds off the rendering thread. SHA-256 comes from the existing toolchain's static OpenSSL archive. The candidate has no dynamic OpenSSL dependency.

The reader is case-sensitive for exact ROM locators and validates both CubeGM and TreeFrogUI locators on mixed cards. Existing frontend scanning determines which games are visible. Legacy metadata blobs, unsupported versions, identity mismatches and oversized input leave ordinary browsing available.

## Hardware checklist

1. **TreeFrogUI layout.** In Studio, export two NES games under `roms/nes`. Confirm `cubegm/enhanced/metadata/FC.json` contains both locators. Open Game Details for each and verify the correct title, fields and providers, including Unicode and quotes. Confirm the existing filelist Display Title remains the heading.
2. **CubeGM layout.** Export equivalent games under the root-level `FC` folder. From a compatible Enhanced runtime that exposes those paths as game entries, verify Game Details resolves those records. Test the metadata layout independently of the runtime that boots the card. Stock CubeGM firmware alone cannot load the Enhanced frontend.
3. **Mixed layout.** Export two different ROMs with the same basename, one under `FC` and one under `roms/nes`. They should retain distinct metadata. Browse both locators from the compatible Enhanced runtime. Compare text and confirm each launch uses the selected ROM.
4. **Missing or changed data.** Test empty optional fields and a game with no JSON entry. Replace only one cloned ROM with different bytes under the same name. Its previous metadata should disappear. Re-export the correct data and confirm it becomes visible after refresh.
5. **Long information.** Use a description longer than one screen. Scroll with UP and DOWN. LEFT and RIGHT should change games, reset the information viewport and preserve cover navigation. B returns, A launches and L2 opens the existing gallery where available.
6. **Responsiveness.** Repeat with a large platform export. Time the first Details open and observe CoverFlow while paging rapidly and after returning. Change the export between runs and verify the new values load. Record card type, platform row count, file size, first-open latency and any visible stutter.
7. **Classic regression.** Repeat normal browsing, launch and return in Classic mode on the clone. Check that the portable JSON files are byte-for-byte unchanged after device use.

Hardware acceptance requires observed results from all applicable layouts. Record any CubeGM path that the installed Enhanced build cannot expose as a game entry separately from reader validation.

## Host reproduction

Build the focused reader test with `cc -std=c99 -Wall -Wextra -Werror tests/test_game_metadata.c game_metadata.c -lcrypto -o test_game_metadata`. Run the binary, then repeat with `-g -fsanitize=address,undefined -fno-omit-frame-pointer`. For the controller and frontend integration suite use `bash tests/run_graphical_home.sh` with the existing FreeType, HarfBuzz and SheenBidi setup and host OpenSSL development headers. The runner accepts CFLAGS and LDFLAGS for sanitizer builds.
