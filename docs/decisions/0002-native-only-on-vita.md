# 0002: The Vita runs native code only

- **Status:** accepted by Daniel on 2026-12-14 (after M0 task 9)
- **Date:** 2026-12-14
- **Decides:** how the game reaches the Vita, given the task 9 benchmark; replaces the
  "own translator" option left open in decision 0001, point 4

## Decision

1. **The whole game is rewritten as native C.** No new translator. Daniel: "I don't
   mind if it takes time. I want it to run well."
2. **DolRecomp stays, on the Mac only, as the reference.** Every native function is
   diff-tested against the recompiled original (hard rule 4) until none are left. The
   Vita build never contains recompiled code.
3. **The Vita gets the game when it is native.** Until then, Vita builds run native
   pieces on their own: the renderer, sound and input on hardware, and native
   functions' diff tests replayed from inputs and outputs recorded on the Mac (this
   also catches 32-bit ARM differences, such as float rounding).
4. **The roadmap changes accordingly** (`docs/ROADMAP.md`): M2 becomes native game
   code on the Mac, M3 brings it to the Vita at full speed.

## Why

Task 9 measured DolRecomp's output on the Vita at 58-113x the Mac's time, roughly 1%
of GameCube speed (`docs/M0-TASKS.md`, task 9). The results were correct; the speed
is the cost of its design (every guest instruction carries flag, memory and timing
bookkeeping). A leaner translator of our own would narrow that gap, not close it:
the Vita's processor is about as fast as the GameCube's, so translated code cannot
run the game at full speed. Only native code can. Building a second translator would
spend months on scaffolding that cannot ship.

## What does not change

- Hard rules 1-9, including the chain of trust: Dolphin → recompiled build → native code.
- M1: the native platform layer, playable on the Mac.
- DolRecomp, pinned as in decision 0001, for as long as recompiled functions remain.

## Costs and risks

- **No playable Vita build before M3.** Daniel accepted this. Mitigation: native
  pieces run on the Vita from M1, so hardware problems show up early.
- **Native code must be fast on a 333-444 MHz ARM core, not just correct.** Measure
  on the Vita as modules land, not only at the end.
- **Side effect:** Vita builds link no GPL code (DolRecomp's support file is only in
  the Mac build).
