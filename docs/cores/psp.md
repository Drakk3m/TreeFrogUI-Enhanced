# PSP / PPSSPP (experimental)

TreeFrogUI recognizes `roms/psp/` and uses the bundled `ppsspp_libretro.so`
when available. If the optional standalone binary `cubegm/ppsspp` is present,
the launcher prefers it for PSP entries.

The standalone port is the experimental [PPSSPP Data Frog SF3000 project](https://github.com/DevBobby-REP/PPSSPP-DATAFROGSF3000).
Clone it with `clone_cores.sh` when preparing a development checkout. The
project currently reports very low performance and does not publish a ready
binary in this repository, so it is not shipped by default. Place a compatible
executable at `cubegm/ppsspp` to opt in.

Put PSP content (`.iso`, `.cso`, `.pbp`, or supported homebrew formats) under
`roms/psp/`. Compatibility and speed depend heavily on the game; this is an
experimental port for testing rather than a generally playable PSP emulator.

## Enhanced experimental opt-in

Enhanced lists installed PSP games in its library and global search. Upgrading from the build that hid PSP invalidates old directory listings automatically. Game Details, artwork and favorites use the existing library views.

An explicit per-ROM override takes precedence. Otherwise PSP uses the existing standalone route if executable, or the PPSSPP Libretro core. If the selected PSP executable is missing, Enhanced shows an unavailable message and stays in the library. If a launched child exits with an error, the existing launcher logs the exit and returns to Enhanced. A hung child still requires physical troubleshooting.

The upstream investigation observed black screens and exits on hardware for both routes. Treat this as a discovery and dispatch change until game startup, display, sound and exit have been verified on a test SD. Use the existing PPSSPP assets and libraries already staged by the build. [Upstream investigation](https://github.com/tzubertowski/TreeFrogUI/blob/main/docs/dev/ppsspp-investigation.md)
