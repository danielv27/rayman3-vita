# Roadmap

| Milestone | Result | Exit criteria |
|---|---|---|
| **M0: feasibility** | Disc verified, Dolphin reference working, `main.dol` recompiled and booting natively on the Mac | Recompiled build compiles on macOS arm64 and logs its first GameCube SDK calls; recompiler choice written up; Vita deploy loop works |
| **M1: native platform layer** | Graphics, sound, input, files and memory card native at the CPA module boundaries; game playable on the Mac | Title screen to first level playable on the Mac; state matches Dolphin under recorded inputs; the renderer, sound and input run on the Vita on their own |
| **M2: native game code** | Engine and game logic rewritten natively, function by function, on the Mac, each diff-tested against the recompiled original | Every function that runs from boot to the end of the game is native; the Mac plays the whole game with no recompiled code running |
| **M3: on the Vita** | The native game running on the Vita | Boots and plays on hardware at full speed (60 Hz logic) in the heaviest levels |
| **M4: full native** | Zero recompiled functions left; recompiler removed from the build | Every function native and diff-tested; assets loaded (and converted from big-endian) directly from the player's disc |

The Vita runs native code only (decision 0002): recompiled code is too slow there
(about 1% of GameCube speed, M0 task 9), so it stays on the Mac as the test reference.

## What M2 needs besides writing functions (noted 2026-12-15)

- **Recorded play that covers the game.** A function is tested on the calls a scripted
  run makes of it. The three recorded runs (first two maps and the pause menu, random
  play; `docs/NATIVE.md`, "Recorded runs") call 4,938 of the 9,712 functions; the rest
  wait for runs through other levels, menus, saves and the ending
  (`tools/native_candidates.py`).
- **A host stack per game thread.** Today no interrupt is taken while a native function
  runs, so native code stays near the leaves of the call tree. For the frame loop and
  the functions under it to be native, a native function must be left in the middle
  (an interrupt, a thread switch) and come back: each of the game's threads on its own
  host stack. The Vita needs the same.
- **Float results the same on the Vita** (no fused multiply-add instruction; the float
  unit's mode for very small numbers): `docs/NATIVE.md`, "Known limits".

After M4: native resolution, widescreen, higher frame rates (rendering decoupled from
the 60 Hz logic), optional HD textures.

## Not planned (for now)
- GBA-link features (Mad Trax, Wheelis, 2D Nightmare unlock).
- Distributing anything but our own code.
