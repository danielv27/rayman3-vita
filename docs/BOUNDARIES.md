# Boundaries: where the game meets the GameCube

M0 task 7, 2026-12-14. This maps which GameCube SDK functions the game uses, and which
of the game's own functions call them. M1 replaces those game functions natively at the
engine's level (CLAUDE.md rule 6), so this is M1's work list.

Everything here comes from `main.dol` (hashes in `BINARY.md`) and is reproducible:

```sh
python3 tools/find_sdk_inits.py local/work/disc/sys/main.dol   # Init functions, by version string
python3 tools/name_sdk_functions.py                             # SDK names, by Dolphin's signatures
python3 tools/map_boundaries.py                                 # layout, calls, clusters (full lists)
```

Names live in `config/GRHE41.sym` (429 functions), each line tagged with its library
and how it was identified.

## How functions were named

1. **Version strings (13 functions).** Every SDK library passes its
   `<< Dolphin SDK - XX release build >>` string to `OSRegisterVersion` from its `Init`
   function. This gives `OSInit`, `DVDInit`, `VIInit`, `PADInit`, `GXInit`, `AIInit`,
   `ARInit`, `ARQInit`, `AXInit`, `DSPInit`, `CARDInit`, `SIInit` and `EXIInit`.
2. **Dolphin's signature database (409 functions).** Dolphin ships `totaldb.dsy`, a
   checksum of each known SDK function's opcodes (operands masked) with its size. The
   tool reads it from the local Dolphin install; it is never copied into this repo.
   The database also holds functions from other games, whose short bodies match
   unrelated code by accident. The tool drops C++ member names and names that match in
   more than one place, and keeps a plain name only inside an SDK block or when it
   looks like a C library name. No name from step 1 conflicted with step 2.
3. **Traced (5 functions).** Identified from behaviour while booting the recompiled
   game (task 6): the interrupt-control trio, `OSSleepThread` and `VIWaitForRetrace`.
4. **Handlers (M1 task 1).** Interrupt and exception handlers are passed by address,
   never called directly, so they are named from the registration calls in a traced
   run (`__VIRetraceHandler`, `ExternalInterruptHandler` and others). The VI library
   starts at the retrace handler, `800A2650`, a little before `__VIInit`.

Coverage is uneven. Dolphin's database is built from other SDK versions, so many
functions differ by an instruction or two and don't match. AX (sound) has 80 functions
and only `AXInit` is named; GX (graphics) has 361 with 34 named. The block they sit in
still identifies their library.

## Layout of the code

The linker keeps each library's code together, so `main.dol` divides into blocks.
SDK and runtime blocks take 14% of the code; the game's own code fills the rest.

| Address range | What | Functions | Named |
|---|---|---|---|
| `80003100`–`80005620` | `.init`: startup code, debug kernel stub, C runtime setup | 12 | 5 |
| `8000F900`–`8001208C` | **game** (boot and main loop: `winmain.c`) | | |
| `8001208C`–`800200E4` | C library (stdio, string, math, C++ runtime) | 259 | 46 |
| `800200E4`–`80026A9C` | MetroTRK debug kernel | 123 | 25 |
| `80026A9C`–`800A2650` | **game** | | |
| `800A2650`–`800C7FEC` | SDK: VI, AR, ARQ, AX, CARD, DB, DSP, DVD, GX, MTX, OS, PAD, AI | 892 | 302 |
| `800C7FEC`–`8017C444` | **game** | | |
| `8017C444`–`801813A8` | SDK: GBA link library, SI, EXI | 65 | 41 |
| `801813A8`–`801F36F4` | **game** | | |
| `801F36F4`–`801F42D4` | SDK: DB (debugger interface) | 12 | 10 |

The GBA link library shares the `8017C444` block with SI: its source-file string
`GBAKey.c` is used at `8017F7FC`.

## What the game calls in each library

Direct calls (`bl`) from game code into SDK blocks. Calls through function pointers
(callbacks, virtual methods) are not counted.

| Library | Purpose | SDK functions used | Call sites | Game functions calling it |
|---|---|---|---|---|
| GX | graphics chip | 104 | 3,150 | 217 |
| OS | threads, memory, cache, time | 45 | 248 | 133 |
| AX | sound mixing on the DSP | 21 | 167 | 28 |
| CARD | memory card | 20 | 101 | 21 |
| VI | video output | 8 | 63 | 18 |
| SI | serial bus (controllers, GBA) | 10 | 56 | 9 |
| DVD | disc reads | 11 | 41 | 21 |
| PAD | controllers | 7 | 27 | 14 |
| AI | audio output | 3 | 6 | 4 |
| EXI | external bus (only GBA download) | 6 | 14 | 1 |
| ARQ | audio RAM transfers | 2 | 13 | 8 |

The most-used named functions:

- **GX:** `GXSetArray` (176 call sites), `GXSetBlendMode` (127), `GXSetZMode` (124),
  `GXSetTevOp` (85), `GXLoadTexObj` (37), `GXLoadPosMtxImm` (28), `GXCallDisplayList`
  (18), `GXInvalidateTexAll` (17), `GXDrawDone` (13), plus 80 unnamed.
- **OS:** cache flushes (`DCFlushRange` 44, `DCInvalidateRange` 18, `DCStoreRange` 9),
  `OSReport` 17, `OSPanic` 13, mutexes, `OSGetTime`, thread control.
- **VI:** `VIWaitForRetrace` (24), `VIFlush` (16), `VISetNextFrameBuffer`, `VISetBlack`,
  `VIConfigure`.
- **DVD:** `DVDClose` (10), `DVDConvertPathToEntrynum` (5), `DVDReadAsyncPrio` (4),
  `DVDGetCommandBlockStatus`, `DVDGetDriveStatus`, plus 5 unnamed (open and read
  variants, by their callers).
- **CARD:** `CARDClose`, `CARDUnmount`, `CARDFreeBlocks`, `CARDWriteAsync`,
  `CARDProbeEx`, `CARDCheckAsync`, `CARDFormatAsync`, plus 12 unnamed.
- **AX:** only `AXInit` named; 20 unnamed functions take 165 calls.
- **ARQ:** `ARQPostRequest` only (11 calls): sound data is moved to audio RAM.

`tools/map_boundaries.py` prints the full list per library with addresses.

## The game's platform layer

The game functions that call the SDK cluster by address. Each cluster is identified
by what it calls and which file names and formats it references.

| Address range | Calls | Evidence | What it is |
|---|---|---|---|
| `8000FB3C`–`80010688` | OS, VI, GX, PAD, DVD, CARD | `winmain.c` at `8000FC30`; loads `VID_DLL.rel` at `80010258`; calls the SDK Init functions (seen in the task 6 trace) | **Boot and main loop** |
| `80010AE4`–`8001121C` | OS (22 functions) | `OSCreateThread`, `OSResumeThread`, the four semaphore functions | **Threads and semaphores** (the game's worker threads wait on semaphores) |
| `80035A04`, `8003BD9C` | | `%sBIN/fix.lvl`, `textures.cnt` | **Level and texture loading** |
| `8008C208`, `800EC3D8`–`800EE5B8` | DVD, OS | `.lvl`, `.ptr`, `transit` file names | **Level loading** (CPA `.lvl` and `.ptr` files) |
| `800EC780` | | `trailer.h4m` | **Video playback** (calls into `vid_dll.rel`) |
| `800973F4`–`8009CC64` | CARD, OS, PAD | `mcmngr.c`; `banner.tpl`, `icon.tpl`, `%s Save Data` | **Memory card / saves** |
| `800A2030`–`800A25CC` | VI, GX, OS, DVD, PAD | `OSClearContext`, `VISetBlack`, `DVDGetDriveStatus`, `GXDrawDone` | **Disc-error and reset screen** |
| `80141400`–`8017B400` | GX (most), OS, VI, PAD, DVD | `GC_Init.c`, `GC_HdwTx.c`, `GC_LoadingScreen.cpp`; `%sBIN/%s/%s_Lvl.tpl`, `LSBIN/*.TPL` | **Graphics** (GameCube renderer, textures, loading screens) |
| `801813D4`–`80184268` | SI, EXI, DVD, PAD | `Downloading %d/100` | **GBA link features** (out of scope, ROADMAP) |
| `8018F668`–`80197650` | OS, DVD | `/%sbin/world/sound/%s.hxg`, `.bnh` | **Sound bank loading** |
| `801D16B4`–`801DC640` | AX, AI, ARQ, DVD, OS | AX and ARQ calls; `usnd::` class names | **Sound engine** (mixing, streaming) |
| `801EA87C`–`801ECCF4` | GX, AX, OS | | unidentified |

**For M1 this means:**

- **Graphics** is one well-defined block (`80141400`–`8017B400`, 480 functions). 168
  of them call GX directly and make 2,923 of the game's 3,150 GX calls (93%). That
  block, not GX, is the boundary to replace.
- **Sound** is two blocks: bank loading (`8018F`–`80197`) and the engine
  (`801D1`–`801DC`). Replacing the engine means decoding the `.hxg`/`.bnh` banks and
  the 560 MB `.hst` stream ourselves.
- **Files** go through only 11 DVD functions, from about 21 game functions. Replacing
  the DVD functions themselves (open, read, close) is the simple option and still
  sits above the hardware.
- **Input** is small: 7 PAD functions, 14 callers.
- **Memory card** is one block (`80097`–`8009C`) plus 20 CARD functions.
- **Video** is `vid_dll.rel` plus the player around `800EC780`.

## Corrections (M1 task 1, 2026-12-14)

- The SDK block ends at `800C7FEC` (after `__AI_SRC_INIT`), not `800C8208`, and starts
  at `800A2650`. The earlier end was a guess of "last named function + 0x400", which
  swallowed four game functions. So the "AI wrapper with 110 callers" at `800C8230` is
  ordinary game code (it takes three floats), not an audio clock, and the game's real
  use of AI is 3 functions from 4 callers.
- The debug kernel ends at `80026A9C`. The code after it is the game's: it holds the
  caller of `ARInit` and `ARQInit` (`80026C58`).
- `tools/map_boundaries.py` now ends a library block at the end of its last named
  function when game code follows.

## What this does not cover yet

- **Indirect calls.** Callbacks registered with the SDK (retrace, alarms, sound, disc)
  and C++ virtual calls are invisible to a `bl` scan. Task 6's runtime can trace them
  at run time.
- **Engine module names.** Neither binary keeps enough strings to name CPA modules
  (the PC executable has five source paths; the GameCube one, eleven file names).
  The clusters above are named by behaviour. Naming the remaining game code by CPA
  module needs Ghidra work, guided by Raymap's description of the data formats.
- **Unnamed SDK functions.** 80 GX and 20 AX functions the game calls are unnamed.
  Their callers and Ghidra will name the ones M1 needs.
