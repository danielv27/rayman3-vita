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
- **A host stack per game thread.** Done on the Mac, 2026-12-20 (decision 0005): a
  native function can call a function that makes its thread sleep or switches to
  another, and comes back to where it was (`src/runtime/guest.c`, "Host stacks"). The
  Vita needs its own version of this at M3: it has no recompiled code, so there a game
  thread is a thread of the Vita's own.
- **Interrupts inside a native function.** Done, 2026-12-22: while a function called by
  a native function runs, the machine is asked what is due and interrupts are delivered
  each time the clock has passed a multiple of 131,072 instructions, at the next
  function entry or loop check. Those are places the run with native functions and the
  run of stand-ins reach in the same state at the same moment, so the comparison stays
  exact (`src/runtime/guest.c`, `call_guest_inside`). It was needed sooner than
  planned: code that waits for an interrupt without sleeping stood still under a native
  function (three functions brought back in round 12). What remains: a native function
  takes no interrupt in its own code, so a function with a waiting loop of its own has
  to stay recompiled, or get its wait from the platform layer.
- **A test for functions that always wait.** The differential test compares a call only
  if its thread never leaves during it. A function that waits in every call (for the
  retrace, for the disc) needs the part before the wait compared.
- **Float results the same on the Vita** (no fused multiply-add instruction; the float
  unit's mode for very small numbers): `docs/NATIVE.md`, "Known limits".

After M4: native resolution, widescreen, higher frame rates (rendering decoupled from
the 60 Hz logic), optional HD textures.

## Not planned (for now)
- GBA-link features (Mad Trax, Wheelis, 2D Nightmare unlock).
- Distributing anything but our own code.
