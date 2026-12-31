# ENH-UI-02 visual conformance

ENH-UI-02 is a corrective continuation of ENH-UI-01 in PR #21. The operator authorized retaining the existing branch and keeping it unmerged until a new physical test.

## Physical reproduction

The test card's read-only SHA-256 was `462d0beff32b0477d7a4ea2967617fa3ce4e1e12fcc0b5d922e2f6e69feafc99`, matching the package from `be0d6c7`. The three operator photos show the Library, Details and R2 overlay. The card uses the Red theme, the Art Book NextUI background pack, Nunito at size 23 and a configured background dim of 20.

| Physical symptom | Root cause and correction |
| --- | --- |
| Saturated strip and logo behind the cover and text | The banner supplies the full theme image, which intentionally contains the right-side logo. The old Enhanced foreground was painted directly over it. The new RGB565 compositor retains the banner as a low-opacity decorative layer on Home and Library. Details, Profile and Gallery use the approved plain gradient. The source art is intact. |
| Orange header, orange title pill and hard-to-read text | The old Enhanced renderer called Classic header helpers and inherited the theme's orange and white roles in combinations the mockups never specified. Enhanced now uses a shared ink, mint, muted-text and dark-panel palette. Classic continues using its existing theme colors. |
| Cover size and position | The old library and Details used different content boxes and the Details transition started at stale cover dimensions. The new boxes match the reference regions, share the contained native scaler and keep portrait, landscape and square artwork proportional. Neighbor shading is applied only to the fitted artwork rectangle. |
| Raw filename and crowded Details | CSV titles remain authoritative. The fallback removes underscores only for presentation. Metadata starts with the year, player count, developer, genre and description. Secondary fields and valid gameplay statistics follow in the clipped scroll pane. The provider appears in the technical action. |
| 1970-01-01 | The source session ledger actually contained positive timestamp values 189, 236 and 259 with durations 158, 190 and 220 seconds. The old renderer accepted any positive epoch value. These values are consistent with an unset system clock, but the origin of the clock state itself was not traced. Dates outside 2000–2099 are omitted while duration, totals and ordering continue to use the existing ledger. |
| Clipped R2 action | The old menu height came from a theme-sized row and the top was fixed at one quarter of the screen. The corrected menu uses native scaled rows and a centered bounded panel. The current maximum of seven actions fits, including the bottom action. |
| Missing global identity | The old status block was called only from Home. The new header includes it across the redesigned surfaces. The test SD's selected profile has no avatar digest. Enhanced retains its digest-verified avatar path and shows initials with that export. |

## Asset inventory and replacement decision

| Source asset or role | Observed source and format | Native use | Replacement |
| --- | --- | --- | --- |
| Theme NES backdrop | SD `frogui/theme-packs/Art_Book_NextUI/nes.jpg`, 854×480 JPEG, opaque | Layer behind 640×480 foreground with approximately 1/16 source contribution. Details uses the plain approved background. | Reuse. |
| Platform images | SD `frogui/system-icons/{gb,nes,gba,psp}.png`, 85×130, 160×80, 160×91 and 240×42 PNG with alpha | Existing themed or native icon loader, contained to a platform cell. Favor theme fallback on missing files. | Reuse. |
| Studio covers | SD `roms/<platform>/.res/<stem>.png`. Castlevania III, Mallard and Brave Prove fixtures are 320×240 RGBA with varied visible bounds. | 282×247 library fit box and 240×235 Details fit box. The source alpha bounds are preserved and opaque borders remain part of the artwork. | Reuse. |
| Studio avatar | `cubegm/enhanced/ra/players/v1/<uuid>.json` and verified `assets/v1/<sha256>.png`. The inserted profile has no avatar reference. | Up to 27×27 in the status strip and 86×86 in Profile, using the native bounded avatar decoder. | Reuse. Initials for absent or invalid assets. |
| Trophy | Existing bundled RGBA trophy, 28×28, with theme `ra.trophy` override | Compact 22 px icon with separate gold diagnostic count. | Reuse. |
| Per-achievement badges | Contract `cubegm/enhanced/ra/assets/v1/<sha256>.png` and legacy compatibility resolver | Bounded, three-row visible cache with aspect-fit up to 48 px. Existing theme badge or trophy fallback. | Reuse. |
| Battery and controller glyphs | Native primitives for battery, focus, R2 and controller tokens | Battery at the approved top-right position. Tokens in bounded action rows and footer. | No bitmap needed. |
| Typeface | Mockups were generated with Segoe UI at 13–34 px. The test SD uses `frogui/fonts/alium_Nunito.ttf`. | Enhanced sets native component sizes while preserving the configured font and script-aware fallback. | Retain the configured and redistributed fonts. Segoe UI is a reference-only font. |

No asset replacement is necessary. The retrospective framebuffer renderer uses existing assets from the operator's SD where available. Personal assets and photos remain local and do not ship in the overlay or Git history.

## Screen comparison

| Screen | Corrected composition | Remaining differences to check physically |
| --- | --- | --- |
| Home | Shared status strip and footer, library heading, platform row and utility labels | Existing navigable utility entries and platform names retain their original order and titles. |
| Library | Enlarged centered art, attenuated neighbors, counters, centered plain title and low-opacity backdrop | Background tone, exact cover margins and motion depend on the original themed asset and selected artwork. |
| Details | Separate cover and information regions, compact lede, description, secondary metadata and bounded scrollbar | Metadata volume and controller chevrons vary. Dates, session totals and available actions come from the actual game. |
| R2 | Dark floating action panel, mint focus, left-side glyphs, and visible close instruction | The real action set may include achievements, profile, settings and Back. The approved example used fewer items. |
| Profile | Real validated avatar or initials, player name and two count rows | ENH-UI-01 had a Home status area only, so the baseline comparison shows that area rather than a nonexistent standalone Profile. |
| Gallery | Three visible rows, one shared badge model, title and local/locked/unknown state | Host fixtures can exercise the fallback and offline progress is verified by the gameplay fixture. Actual badge quality and scrolling on the console remain to be checked. |

## Physical validation and rollback

On a cloned test card, back up `cubegm/cores/frogui_libretro.so` and verify its old checksum. Copy the matching candidate from `sd-overlay/cubegm/cores/`, eject safely and boot Enhanced. Check all six views with the Red theme and the same NES banner. Try landscape 8-Bit Rhythm Land, the Castlevania portrait, a square cover and an absent cover. Review long titles and descriptions, missing metadata, status with and without an exported avatar, max R2 actions, direct L2, normal game launch and the return from Settings. Verify native color, scroll and speed on the device. Test a second language and toggle Classic to compare the preexisting layout.

To roll back, power off and replace only the copied core with the backup from a PC. Verify the backup hash before reboot. Keep the card's theme, settings, ROMs, saves and achievement records as they are.
