# ENH-UI-01 test candidate

This candidate uses the existing Enhanced setting and the native 640×480 RGB565 frontend. The test overlay replaces only `cubegm/cores/frogui_libretro.so`.

## What to check

1. On an independent test card running TreeFrogUI Enhanced, shut down the console and back up `cubegm/cores/frogui_libretro.so` to your PC. Record its SHA-256 with `Get-FileHash` or `sha256sum`.
2. Verify the candidate against `SHA256SUMS.txt`. Copy the matching file from `sd-overlay/cubegm/cores/` to the same path on the test card. Eject the card safely.
3. Enable Enhanced in Settings if it is disabled. Check portrait, landscape, square, transparent and missing covers. Test the first and last item, quick reversals and Reduced Motion.
4. Open a game in Details. Verify its CSV display title, metadata from Studio and long-description scrolling. Try a ROM with no export. Hold R2 or press it once to open Actions. Press Left, Right or L2 while the overlay is open and confirm that the selected game remains in place. Close with B or R2 and confirm the previous details scroll position is restored. Try the file information and Settings actions.
5. With the overlay closed, use L2 on a game with achievements. Check badges, existing progress, gallery return, and a normal launch. Keep the same test card and player when comparing progress.
6. Check Home with a Studio-selected profile and exported avatar, then with the profile present and the avatar absent. Confirm the diagnostic count stays distinct from the local trophy count and check the device battery display.
7. Check Favorites, Recents, Ports and Apps. Recents uses the same cover ribbon and retains A to play and X for Details. Launch a known Port and return. Turn Enhanced off and verify Classic browsing and controls.
8. Note the card layout, game and theme used, plus any input latency or visual clipping. A keymap that explicitly leaves R2 unmapped continues to respect that choice. The R36SX test mapping uses R2 at raw bit 9 and L2 at raw bit 8.

## Rollback

Turn the console off and restore the backed up `frogui_libretro.so` to `cubegm/cores/` on the test card from your PC. Verify that the restored SHA-256 matches the backup. Eject safely before booting. The overlay carries no configuration, ROMs, artwork, profiles, progress, or emulator changes.

## Implementation notes

Enhanced crops fully transparent outer cover margins in memory and downsamples the visible RGBA area before conversion to RGB565. Original images and opaque borders are preserved. The shared seven-slot cache is bounded to 250 pixels per edge and up to 1,312,500 bytes for RGB565 plus alpha. Classic uses its existing scaler, and theme icons and badges keep their existing decoding paths. Recents replaces its selected screenshot panel with the shared ribbon. The screenshot picker and capture files remain available through their existing mechanisms.

Details accepts Studio's basename, canonical platform, SHA-256 or null identity, plain metadata values and provider object. When Studio supplies a hash, the selected ROM must match. A null hash may supply presentation text for an unambiguous direct child of its platform. It establishes no content verification and has no bearing on launch or achievements. A matching legacy full-path record is still supported. JSON indexing and ROM hashing live on the existing Details worker. Enhanced reads the avatar through the existing verification for the Studio-selected profile and uses a profile silhouette when the avatar is absent.

Physical acceptance is pending.
