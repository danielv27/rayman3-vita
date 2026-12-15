# M0: feasibility

Goal: prove the recompiled game can boot natively on the Mac, and that the
Mac → Vita deploy loop works.

## Done
- [x] GameCube dump verified in Dolphin: CRC32 and SHA-1 match the GRHE41 v1.00 entry.
- [x] Game boots in Dolphin 2412 on the Mac (JITARM64, Metal).
- [x] PC reference identified and surveyed (release build, no DRM, ~5k functions).
- [x] Project folder, CLAUDE.md, roadmap and this list created.
- [x] 1. Repo bootstrap: private GitHub repo `danielv27/rayman3-vita`; `.gitignore`
      checked against every file type on the disc (2026-12-14).
- [x] 2. Toolchain: see `docs/TOOLCHAIN.md`. No `dolphin-tool` in Dolphin 2412's
      macOS app, so nodtool replaces it. Ghidra is pinned to 12.1 to match the
      GameCube loader (2026-12-14).
- [x] 3. Disc extracted to `local/work/`; ISO matches Redump; hashes in `docs/BINARY.md` (2026-12-14).
- [x] 4. Binary surveyed: `docs/BINARY.md`. CodeWarrior build, SDK of Sep 2002; game
      code is in `main.dol`, and the only REL (`vid_dll.rel`, ~19 KB) is likely the
      video player (2026-12-14).
- [x] 5. Recompiler chosen: DolRecomp, C backend, pinned to `02e27ac`
      (`docs/decisions/0001-recompiler.md`, approved by Daniel 2026-12-14). Numbers are
      reproducible with `tools/recomp-eval/run.sh`.
- [x] 6. First native boot (2026-12-14). `main.dol` is recompiled into `gen/` and runs
      natively on the Mac. The game's own startup code runs through `OSInit`, `EXIInit`,
      `SIInit`, `DVDInit`, `VIInit`, `PADInit`, `GXInit`, `CARDInit`, `DSPInit`, `ARInit`
      and `ARQInit`, goes on into its own setup, then idles waiting for an interrupt. Three SDK
      functions are native stubs so far (`src/sdk/sdk.c`); the rest of the SDK still
      runs recompiled against hardware registers that go nowhere.
      Build and run: see `README.md`. Smoke test: `ctest --test-dir build`.
- [x] 7. Boundaries mapped: `docs/BOUNDARIES.md` (2026-12-14). 415 SDK and runtime
      functions named in `config/GRHE41.sym` (version strings plus Dolphin's signature
      database). The game's calls into each SDK library are counted, and its platform
      code is located: graphics, sound, files, memory card, input, video, boot.
- [x] 8. Oracle tooling: `docs/ORACLE.md` (2026-12-14). Dolphin runs headless through its
      GDB stub; state (registers + 24 MB RAM) is captured at any function entry on both
      sides and compared. At the entry point, early OS setup and `OSInit`, our build
      matches Dolphin exactly (CTest `oracle_boot`). Movie recording is set up
      (`tools/oracle/record.sh`) but no movie has been recorded yet; our build can't
      play movies until input is native (M1).

## To do
9. **Vita smoke test.** Build a minimal vitaGL app with VitaSDK on the Mac and deploy
   it to Daniel's Vita with VitaShell FTP + vitacompanion. Daniel confirms it runs.
   Also run the recompiler speed benchmark (`tools/recomp-eval/`) on the Vita and check
   that a ~24 MB executable loads (decision 0001; added 2026-12-14 with Daniel's OK).
   *Done 2026-12-14.* Daniel confirmed the triangle on hardware (colour cycle, spinning
   triangle). The deploy loop runs from the Mac without touching the Vita
   (`tools/vita/deploy.sh`, vitacompanion 1.12). The 24 MB executable loads and runs.
   Benchmark, same code and same results (checksums match the Mac on all four tests),
   Vita at its default 333 MHz:

   | Test | Mac | Vita | Vita / Mac |
   |---|---|---|---|
   | memcpy 64 KB x 2,000 | 0.47 s | 29.1 s | 61x |
   | memcpy 16 B x 5 M | 0.34 s | 19.8 s | 58x |
   | float routine (97 instrs) x 5 M | 1.18 s | 132.8 s | 113x |
   | paired-single routine (51 instrs) x 5 M | 1.10 s | 118.6 s | 108x |

   The float test runs about 3.7 million guest instructions a second on the Vita; a
   GameCube runs a few hundred million. So DolRecomp's output runs at roughly 1% of
   GameCube speed on the Vita: too slow to play or test with on hardware. This is the
   case decision 0001 anticipated (point 4); decision 0002 is next.

## Notes for M1 (found during task 6)
- **Next wall: interrupts.** The game appears to be multi-threaded; its main thread sleeps
  until an interrupt-driven event (retrace, disc read, alarm). The OS's interrupt
  vectors are code it copies into low memory at run time, so they are not recompiled.
  M1 delivers those events natively and does not emulate the interrupt hardware.
  *(Done in M1 task 1, slightly differently: the OS's own dispatch code runs, and only
  the interrupt controller's cause and mask registers are answered. See
  `docs/M1-TASKS.md`.)*
- **DolRecomp's replacement hook is not enough on its own.** Calls inside one 16 KB
  chunk jump straight to the target and skip the hook. `tools/recomp/generate.py`
  therefore adds its own check at every function start (9,444 of them), which also
  gives a call trace of any address range (`--trace-sdk`, `--trace-all`).
- **About 300 supervisor instructions** (special-register moves, cache control) are
  passed by DolRecomp to a host callback; `src/runtime/guest.c` handles them.
- The real OS scheduler and context switches run correctly as recompiled code.
- The 108 self-modifying-code warnings from DolRecomp caused no fault up to the idle
  point; they are still unexamined.

## M0 is done when
Steps 1–9 are complete, the recompiled build logs its init sequence on the Mac,
and the Vita deploy loop works.

**Done 2026-12-14.** All three hold. Next: M1, under decision 0002 (the Vita runs
native code only).
