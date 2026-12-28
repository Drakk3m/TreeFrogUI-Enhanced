# FrogUI implementation plan

1. Resolve the versioned catalog outside rendering using the native launcher selection and Game Details. Normalize reader output before rendering. Apply path and content association hints without hashing the entire SD. Missing metadata and corrupt optional assets use ordinary fallbacks.
2. Extend the shared gallery model with identity, metadata, compatibility and progress as independent inputs. Reuse the L2 route, cached thumbnails and existing monochrome/color/Local indicators. Unknown shows neutral state, never locked official progress. Existing public entries are metadata-only until independent evidence is available.
3. At frontend init and return from game, read the Studio-exported profile and selection, then read the two scoped snapshot slots and union valid IDs and update galleries/Home with a single bounded model. Profile and selection files are read-only for FrogUI. Counts are distinct IDs in the displayed scope; points are a separate total. Keep diagnostics separated from normal/official aggregation. Do not evaluate conditions in FrogUI. Keep Classics, launch paths, navigation, RA profile and avatar rendering behavior.
4. Once PicoArch has current compatibility evidence, show concise missing definition, unsupported core/provider, or unknown state without blocking launch. Take runtime evidence from an agreed host result channel in a later implementation, not a writable SD capability assertion.

Verify the original lab first with the ordinary POC still working. Expand only after test-card acceptance, including restart, load-state and no duplicate popups on prior unlocks. No edits to rendering or production runtime in RA-POC-01.2.

## RA-POC-01.3 reconciliation gate

Use the pinned contract revision distributed with the handoff. Implement a general normalization boundary using existing platform/folder mappings. Legacy public association accepts the documented logical token or launcher alias only after unique canonical and console matching. Keep exact path, stat and pack cross-checks. v1 consumes canonical lowercase platform and actual SD-relative locator. Do not alter ordinary ROM discovery, default core or gallery presentation under the alias adapter. Test the included Studio export through the real compatibility reader once this adapter exists.

Test the normal roms/nes launch defaults to QuickNES and the existing exact per-ROM override selects the approved FCEUmm. Keep roms/FC default and legacy regression behavior. Use the same gallery/Home for generalized verified progress, keeping legacy public metadata and diagnostic totals distinct. Fail closed for unknown platform/core/console, unsupported provider, alias collisions and mismatched ROM identity.


## Universal presentation invariant

Every v1 set enters the same definition discovery and progress reader. Game Details receives normalized items containing stable IDs, titles, optional descriptions, points, optional badge references and earned state. One gallery, badge cache and L2 indicator consume these items. The player showcase derives local and diagnostic totals separately from the same validated progress. PicoArch owns one notification renderer driven by its unlock queue.

Definition availability, presentation eligibility, runtime admission and durable progress are independent. A valid set can be presented without a selected player or a compatible core. Missing assets use the generic badge fallback. Invalid progress remains unknown. Provenance and authorization are validated before projection and remain available for statistics without selecting a distinct gallery.

Public RA-02.1 metadata remains readable through its compatibility adapter and enters the same presentation model. Pre-contract laboratory files remain supported by the preserved reference runtime and fixture. For the current gallery, migrate that fixture to the existing v1 package and import historical progress through the documented Studio workflow. No serialized v1 fields or scope keys change.

### Multi-v1 operator SD audit

This table records the read-only audit of the test card. ROM SHA-256 matched its identity and definition for all nine v1 packages. The host reader opened the same gallery data for all nine. Its progress count below reflects the selected profile at audit time. Unknown means no validated snapshot was recovered for that scope.

| ROM | Revision | Gallery items | Verified earned |
|---|---:|---:|---:|
| Treasure Trail | 1 | 6 | 6 (36 diagnostic points) |
| 8-Bit Rhythm Land | 2 | 41 | 1 |
| Mallard | 2 | 8 | Unknown |
| GB controller probe | 1 | 1 | 1 |
| GBC controller probe | 1 | 1 | 1 |
| GBA controller probe | 1 | 1 | Unknown |
| GB visible probe | 2 | 1 | Unknown |
| GBC visible probe | 2 | 1 | Unknown |
| GBA visible probe | 2 | 1 | Unknown |

Castlevania III has 55 legacy metadata entries and no v1 executable definition on the audited card. Until Studio approves and exports the executable set, it can be presented from valid public metadata and cannot activate through the v1 runtime.
