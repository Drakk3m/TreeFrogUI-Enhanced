# RA-K09 native NES acceptance evidence

PicoArch admits complete sets through the pinned native parser. The 32-term, 9,999-hit and 4 KiB per-trigger limits are removed. Native authoring diagnostics can inform an audit without excluding an otherwise executable definition. PicoArch retains the 128 KiB aggregate native-size guard and v1's 192 KiB JSON, 1,024-byte condition and 128-row limits. The 384 KiB preparation guard, verified 2 KiB RAM view, 128 KiB persistence-worker stack and six-entry notification queue still apply. The size sum includes each trigger's memory references and differs from actual heap consumption because rcheevos shares references and allocates tables.

The pinned upstream rc_client parses and initializes triggers separately from memory validation. RetroArch delegates frame evaluation to that client. In PicoArch, document and parse failures reject the set, a provider mismatch keeps it inactive, and allocation exhaustion rejects it as a resource failure. An invalid read discards staged events and destroys that launch's evaluator, including shared references and hit counters. Normal gameplay and previously durable progress continue. No individual achievements are altered or dropped to fit a set.

| Set | Full native preflight on MIPS | Native size sum | Approx. retained heap delta | Mean CPU time/frame in QEMU | Actual gameplay evidence |
|---|---:|---:|---:|---:|---|
| Original NES lab | 6/6, integrated tests | — | — | — | All six events in generalized and legacy regression |
| Treasure Trail | 6/6 | 1,104 B | 3,448 B | 2.91 µs | Six events, six recovered on relaunch, Studio imported six then zero and reopened with 36 diagnostic points |
| 8-Bit Rhythm Land | 41/41 | 21,248 B | 19,560 B | 33.68 µs | SD set activated and automatic warning persisted. Gameplay trophy pending |
| Castlevania III | 56/56 | 69,080 B | 64,208 B | 83.85 µs | Actual SD ROM matches staged RA hash. No authorized full SD export or gameplay run |
| Action 52 | 110/110 | 58,288 B | 54,528 B | 56.42 µs | Authentic staged data; exact matching local ROM and authorization for export remain unverified |

CPU measurements use 6,000 evaluations against synthetic RAM in QEMU user mode with the SDK MIPS build. Results measure host process CPU spent emulating those instructions. Retained heap is an allocator delta after activation, not a peak RSS measurement. Neither substitutes for a stock R36SX measurement alongside real FCEUmm gameplay. The largest tested set occupies 69,080 of 131,072 guarded native bytes. No larger wire envelopes are needed for these sets, so existing transport limits and historical progress serialization are preserved.

## Studio handoff

The two staged sets have usage_approval=pending and sd_export_allowed=false. Their directories contain the original patch and status but no staged exact bound v1 candidate. Castlevania III has seven triggers containing the native 16-bit operand space. Action 52 has one. Studio's converter and its pinned schema both reject that byte. A two-field handoff patch was checked against Studio main and tested in a scratch process: 56/56 and 110/110 rows convert with the original IDs and condition strings intact while approval remains pending.

Before integrating the Studio handoff, review both producer paths. The current collect / persist_staged fallback can call remember after matching identity and a cache digest. remember emits an authorized-offline label and records a verified row. Identity and cache integrity alone do not establish usage permission. Do not use this path to publish a pending set. Apply the encoding update together with a verified provenance gate for fresh publications. Preserve already authorized and verified packages, digests and historical progress. No Studio branch, database, cache or physical SD was written by this iteration.

Physical acceptance remains pending for this build. Test real gameplay, persistence, import and reimport on a cloned SD. For Castlevania III and Action 52, obtain legitimate export approval and the exact matched ROM before the physical tests. Timing and memory must be measured on the console with a complete authorized set.

Upstream comparison: [pinned rc_client](https://github.com/RetroAchievements/rcheevos/blob/fd57e900758a9e3de343e7b0316b8a6059dce228/src/rc_client.c), [RetroArch integration](https://github.com/libretro/RetroArch/blob/master/cheevos/cheevos.c).
