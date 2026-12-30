# RA-FULL multiplatform candidate

This extends the existing RA-K09 review in Enhanced #19 and PicoArch #6. The previous RA-K07 and RA-K09 installation archives remain independent baselines. This candidate has no physical acceptance yet.

| System | Core | MIPS/QEMU result |
|---|---|---|
| NES | Exact FCEUmm from RA-K07 | 22 launch regressions passed, including the accepted legacy laboratory |
| GB | Exact Gambatte | A-button unlock from an originally generated test cartridge, including a read of MBC5 bank 1 |
| GBC | Exact Gambatte | A-button unlock, MBC5 bank 1 and additional WRAM banks |
| GBA | Exact VBA Next | A-button unlock after checks of EWRAM and save memory |

Each mapped test uses the real content loader and the installed MIPS core. The controller trace verifies no unlock before input, one unlock after A, notification drawing and audible PCM, reset and restore, persistence, and no duplicate on relaunch. The harness simulates the stock kernel returning ENOSYS for sealed snapshots to exercise the approved local-offline-v1 trust policy. The protected content copy still contains the exact effective bytes. ASan/UBSan verifies the fail-closed evaluator and the host gallery reader.

The same v1 contract carries the launch identity, metadata, badges and scope. The frontend uses the canonical platform of each verified identity to resolve the existing galleries and totals. Studio imported the three new diagnostic events into a temporary SQLite library, imported zero on the second pass, and reopened with all three persisted. The production Studio database and SD were not used for the tests.

The candidate installs two binaries. GB/GBC retain Gambatte routing and the sample GBA cartridge uses the existing gbav route for VBA Next. No default gameplay core changes. Gearboy needs a separate live provider qualification. mGBA/GBA remains blocked by the QEMU restore fault and the save backing mismatch. gpSP still needs an exact-content handoff for its full-path requirement as well as a qualified memory provider. Commercial acceptance and coordinated expansion of the v1 transport limits remain pending.

For physical comparison use a test card and the package's on/off marker. Compare startup cost, forward-frame timing, evaluator CPU, process peak RSS and audio ring starvation recovery under the same inputs. Metrics from the headless QEMU harness describe that environment only. Mapped fixtures stress qualification paths with one trigger each, while the earlier NES benchmark covers the larger sets. Physical long-session and audio validation are still required.

Hardware Diagnostics is available separately as the recovered H0.1 Guiado Plus StartupFix package. Its launcher is roms/ports/H01-Diagnostico.sh and its MIPS executable is roms/ports/h01-guided/wizard. The archived host tests, source and QEMU startup check were recovered. Physical framebuffer visibility is still pending. RA Diagnostics stays independent.
