# 0003: The native renderer attaches at the GX interface

- **Status:** accepted by Daniel on 2026-12-15 (M1 task 7)
- **Date:** 2026-12-15
- **Decides:** where the native renderer sits; changes CLAUDE.md rule 6 for graphics

## Decision

1. **The native renderer draws what the game's graphics code already produces:** the
   GX command stream (state changes, primitives, display lists) with the vertex arrays
   and textures it points at. It turns that into OpenGL calls limited to what vitaGL
   supports (rule 9).
2. **The game's graphics code** (`80141400`–`8017B400`, 480 functions) **is not
   redesigned.** It keeps running recompiled on the Mac, and in M2 it is rewritten
   natively function by function with differential tests, like all other game code.
3. **No Vita test first.** Daniel: "if it performs like ass we'll find ways to optimize
   it." Task 10 measures it on the Vita; hot paths can move up to the engine level then.
4. Sound, input, files, memory card and video stay as rule 6 had them: at the engine's
   boundaries.

## Why

Measured in `docs/RENDERER.md`. Rebuilding the graphics code at its entry points means
working out 480 undocumented functions and checking the result by eye. The GX interface
under it is public, narrow (per frame: 6–7 vertex layouts, about 14 material setups,
150–450 draw calls) and exactly checkable: Dolphin draws from the same commands, and
M1 task 5 showed our command stream equal to Dolphin's byte for byte.

## Costs and risks

- **Per-frame work on the Vita** that an engine-level renderer would not do: reading the
  stream, expanding vertices, building shaders for material setups. Expected small
  (geometry is static and can be cached); not measured. Mitigation: task 10, then
  caching, then engine-level replacements for whatever is still slow.
- **It reads GX's command format.** That is not a hardware emulator (no registers the
  game can read back, no timing, no FIFO) but it is closer to the hardware than rule 6
  wanted. Accepted for graphics only.
- **On the Vita the GX library itself must be native** (it is SDK code and is not
  recompiled there). Its functions only pack values into the command stream, so each can
  be tested exactly: the native version must produce the same bytes. Planned with M2.
