# Rayman 3 → PS Vita: native port

## Goal
A full native port of *Rayman 3: Hoodlum Havoc* to the PS Vita.

Path: statically recompile the GameCube release as scaffolding, write the platform
layer natively from the start, then replace recompiled functions with hand-written
native C one at a time until none remain (milestone M4). See `docs/ROADMAP.md`.
Recompiled code runs on the Mac only, as the reference; the Vita runs native code
only (decision 0002).

## Roles
- **Claude Code** does the engineering: research, tooling, code, tests, builds.
- **Daniel** is project lead and QA: plays builds, files bugs, makes product calls.
- Ask Daniel before: changing a decision recorded in this file or in `docs/decisions/`,
  changing milestone scope, or installing anything outside Homebrew / the project folder.

## Base and references
- **Base:** Rayman 3 GameCube, NTSC-U, game ID `GRHE41`, disc version 1.00.
  Verified dump: CRC32 `913d67a3`, SHA-1 `3941d6fc1e312bc89e1f54579e687fbfda2b1127`.
  Stored as RVZ. Paths are in `local/paths.toml`.
- **Why NTSC-U:** the game logic is frame-locked; PAL runs at 50 Hz with no PAL60.
  The Vita screen is 60 Hz.
- **Reference (never ships):** PC DVD rerelease, `Rayman3.exe`: x86, MSVC 6 linker,
  built 2003-02-24, release build (static CRT, no symbols, no RTTI, no asserts),
  no copy protection found, ~1.66 MB `.text`, roughly 5,000 functions.
  Leftover source paths show the CPA module split: `InoMain.c`, `IPT_Main.c`,
  `P5\MouseDI.c`, `snd3d.cpp` (P5 = PC platform folder).
- **Oracle:** Dolphin 2412 on Daniel's Mac (JITARM64, Metal). The game boots in it.
  Dolphin game folder: `~/Documents/Vita` (Search Subfolders on).
- **Engine:** Ubisoft CPA / OpenSpace (shared with Rayman 2 and Rayman Arena).
- **Public community references:** Raymap (OpenSpace map viewer, reads R3 PC + GC formats),
  Rayman2Vita (MIT: Dreamcast SH-4 recomp + clean-room CPA engine on Vita),
  ACP_Ray2 (Rayman 2 PC engine types), gcrecomp / DolRecomp (GameCube recompilers),
  the Twin Snakes native port (GameCube SDK runtime on SDL3/Vulkan).

## Hard rules
1. **No game data in git, ever.** That includes disc images, `main.dol`, RELs,
   extracted assets, save files, the PC exe, and recompiled C generated from game code.
   Generated code is produced at build time from the player's own disc.
2. The build reads game files only through the paths in `local/paths.toml`.
3. **Clean room.** Never use leaked Ubisoft source or tools (e.g. the 2022 CPA engine
   leak) or any non-public Ubisoft material. Knowledge comes from the binaries we own,
   public community docs, and permissively licensed projects (credit them).
4. **No native function is merged until it passes its differential test** against the
   recompiled original: same input state → same return value and same memory writes.
   Float tolerances, if any, are documented per function.
   Platform functions, whose original talks to GameCube hardware, are checked against
   Dolphin instead: game-visible state at frame-aligned checkpoints, and output
   (frames against screenshots, sound against audio dumps). See `docs/M1-TASKS.md`.
5. The recompiled build must match Dolphin (state comparison under recorded inputs)
   before recompiled functions are trusted as the oracle. Chain of trust:
   Dolphin → recompiled build → native code.
   The comparison is made call by call: a recompiled function started from Dolphin's
   state must end in Dolphin's state (`docs/ORACLE.md`).
6. **Replace at the engine's boundaries, not the hardware's.** Sound, input, files,
   memory card and video are implemented natively at the CPA module level.
   Graphics is the exception (decision 0003): the native renderer sits under the game's
   graphics code and draws the GX command stream that code produces; the graphics code
   itself is rewritten natively function by function, like the rest of the game.
   Do not model hardware registers or timing, and do not build a DSP emulator.
7. **Game logic stays at a fixed 60 Hz.** Never change gameplay timing constants.
   When a frame runs long, skip rendering, never logic.
8. **Guest memory model:** game pointers are 32-bit offsets into emulated GameCube
   memory (24 MB main RAM + 16 MB ARAM), so 64-bit hosts (the Mac) work unchanged.
9. One renderer for Mac and Vita: keep to features vitaGL supports; the Mac backend
   is a thin shim. Mac QA should exercise the real Vita rendering path.

## QA loop
- Each QA build (Mac build and Vita `.vpk`) comes with a short note: what changed,
  what to test, known issues.
- Bug reports from Daniel: steps, the `.gci` save it happened on, and whether Dolphin
  does the same. Reproduce with recorded inputs before fixing.
- Save fixtures: Dolphin memory card in GCI-folder mode; copies under `local/saves/`.
- Vita deploys: VitaShell FTP + vitacompanion; the Vita's IP is in `local/paths.toml`.
- Progress metric: share of functions that are native and pass their diff test,
  tracked in `docs/PROGRESS.md`.

## Model use
Daniel runs planning, architecture and hard-debugging sessions on Fable, and bulk
work (many similar functions, tests, build wiring) on Opus.

## Current milestone
M1. Task list: `docs/M1-TASKS.md`. Keep it up to date as tasks finish.
In parallel since 2026-12-15 (decision 0004): native game functions (M2 work), written
by subagents on Opus in separate working copies; every function is re-tested in the
main working copy before it is merged (`docs/NATIVE.md`).
M0 finished on 2026-12-14 (`docs/M0-TASKS.md`).
