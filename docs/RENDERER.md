# Renderer: what the game draws, and how to draw it natively

- **Status:** M1 task 7. Decision 0003 (2026-12-15): the native renderer attaches at the
  GX interface, option B below.
- Everything here is measured on the running game with the tools named; nothing is
  taken from non-public material.

## How drawing is organised in the game

From call traces of single frames (`build/rayman3 --trace-frame N`,
`tools/analyze_frame.py`):

```
GAM_Frame (80035BD4), once per frame
├─ GAM_FrameLogic (80037078)            game logic
├─ GAM_FrameDisplay (80036574)          drawing
│   └─ 8008FE84 → 800937F0 (recursive)  walks the scene tree, object by object
│       └─ 80096E1C → 8013BCC0          one object
│           └─ 80142D60                 ENTERS THE GRAPHICS BLOCK: draw one object
│               ├─ 80148878             set up one material
│               └─ 801461A4 → 80143970  send one mesh part: display lists, arrays
└─ 80154770                             end of frame: wait for the picture, flip
```

The **graphics block** is `80141400`–`8017B400`, 480 functions (`docs/BOUNDARIES.md`).
The rest of the game enters it through 186 functions (414 call sites). In one frame of
the first level, 61 of them are used, 3,075 calls in all, and most are one-instruction
accessors (two alone take 2,567 of the calls). The ones that draw are few and are called
a handful of times each: `80142D60` (draw an object, 27 calls), `80148878` (set a
material, 33), `80163468` (17), `80143328` (once: the 2D layer), `80147F0C`,
`80143140`, `80146618`.

Below the block is the SDK's GX library: the block calls 104 of its functions, about
3,000 call sites in all.

## What one frame draws

From the graphics commands themselves (`build/rayman3 --gx-frame N PREFIX`,
`tools/gx_decode.py`). The game sends them through GX exactly as on a GameCube, and
task 5 showed this command stream equal to Dolphin's byte for byte.

| | Title screen (frame 2900) | First level, opening flight (frame 5200) |
|---|---|---|
| Draw calls | 447 | 157 |
| Vertices | 46,820 | 43,882 |
| ... of which from display lists | 46,028 in 125 calls | 43,858 in 76 calls |
| Primitives | strips 80%, triangles 19%, quads (text) | strips 74%, triangles 26% |
| Vertex layouts | 7 | 6 |
| Textures bound | 36 (30 CMPR, 6 RGBA8) | 29 (27 CMPR, 2 RGBA8) |
| Material setups (combiner, alpha test, blend, depth) | not counted yet | 14: twelve 1-stage, one 3-stage, one 6-stage |
| Command bytes | 196 KB direct + 431 KB in lists | 37 KB direct + 401 KB in lists |

What this says:

- **Geometry is static and prepared at load.** Almost every vertex comes from a display
  list the game built when the level loaded (`801722F8` builds them), drawn from indexed
  arrays (position, normal, colour, up to three texture coordinates). A native renderer
  can turn each list into one vertex buffer, once.
- **The load is small:** about 150–450 draw calls and 45,000 vertices a frame.
- **Textures are nearly all CMPR**, the GameCube's form of DXT1, which the Vita's
  graphics chip reads directly after a byte reorder.
- **Materials are few and mostly simple:** one texture times vertex colour for nearly
  everything, with a few multi-stage effects.

## Where the native renderer attaches (decided: B)

CLAUDE.md rule 6 says: replace at the engine's boundaries, at the CPA module level; do
not build a GX hardware emulator. For graphics there are two ways to read "boundary",
and the measurements above are for choosing between them.

**A. At the graphics block's entry points (rule 6 as written).** Replace `80142D60`
"draw an object", `80148878` "set a material" and the rest of the 186 entry functions
with native code that reads the engine's own structures.

- For: no GX concepts in the final renderer; the renderer sees whole objects and
  materials.
- Against: it means working out, from the binary alone, what all 480 functions of the
  block do (materials, lights, texture animation, shadows, reflections, heat and water
  effects, particles, 2D, loading screens) and rebuilding it, with pictures as the only
  check. Nothing can be compared function by function, because the native version does
  something different. This is the largest and least certain piece of work in the project.

**B. Under the graphics block, at the GX interface.** Keep the block as it is and write
one native layer that takes what the block already produces (GX state, display lists,
vertex arrays, textures) and draws it with OpenGL / vitaGL.

- For: the interface is public and documented, and narrow: the numbers above (6–7
  vertex layouts, about 14 material setups a frame, two texture formats). It can be
  checked exactly: the same commands go to Dolphin, so every frame has a reference
  picture. A first picture comes much sooner. And in M2 the block's 480 functions are
  rewritten natively one by one like all other game code, each with its differential
  test, calling this same layer.
- Against: it departs from rule 6 as written. The layer does per-frame work an
  engine-level renderer would not (reading state changes, building shaders for material
  setups); with display lists cached as vertex buffers and shaders cached per setup this
  should be small, and task 10 measures it on the Vita. It is not a hardware emulator
  (no registers, no timing, no FIFO), but it does read GX's command format for display
  lists.

**Decided: B** (decision 0003), with rule 6 reworded for graphics, and the Vita
measurement in task 10 as the check. If the Vita cannot hold 60 frames a second through
this layer, hot paths move up to the engine level then, with a working picture to
compare against.

## Design

```
game graphics code ──▶ GX library ──▶ command stream ──▶ renderer ──▶ OpenGL / vitaGL
 (recompiled; native    (SDK code:      bytes: state,      src/platform/gfx/
  function by function   recompiled on   primitives,
  in M2)                 the Mac)        display-list calls
```

The command stream is the interface. On the Mac it is what the recompiled GX library
writes to the write-gather pipe (`src/runtime/machine.c`); the renderer is handed those
bytes in order.

| Part | File | Does |
|---|---|---|
| Stream reader | `gx_stream.c` | Splits the bytes into commands; keeps the three register sets (BP, CP, XF) that are the whole graphics state; follows display-list calls into guest RAM |
| Vertices | `gx_vertex.c` | Reads each primitive's vertices as the CP registers describe them (direct or indexed, 6–7 layouts in practice) into one plain vertex format |
| Textures | `gx_texture.c` | Decodes GameCube texture formats from guest RAM (CMPR, RGBA8, RGB5A3, RGB565, I4/I8, IA4/IA8, palettes); cache keyed by address, size, format |
| Materials | `gx_shader.c` | One vertex and one fragment shader per distinct setup (lighting and texture-coordinate generation; combiner stages, alpha test), generated and cached |
| Drawing | `gx_draw.c` | Blend, depth, cull, scissor, viewport; draws; frame end (the copy to the display buffer) presents |
| Window | `window_sdl.c` (Mac) | SDL3 window, OpenGL 2.1 context, 60 Hz pacing, keyboard and controller into the game's controller port |

Rules for the code: only OpenGL features vitaGL has (rule 9); guest memory through
`guest/guest.h`; no state the game can read back.

**Not in the first version, added when measured:** vertex-buffer caching per display
list (needed on the Vita; skinned characters rewrite their arrays every frame, so the
cache must notice changed arrays).

## State (2026-12-15)

Done: command reader with display lists; all vertex layouts; transform, lighting and
texture-coordinate generation (in vertex shaders); all texture formats; generated shaders for
any combiner setup, alpha test and fog; depth, blending, culling, scissor, viewport;
presentation, window, input, screenshots.

Checked against Dolphin on the same game state (`tools/oracle/framediff.py`): whole
frames of the title screen and of the first level agree (mean difference per colour
channel 7.6 and 5.9 of 255, which is scaling and filtering). The 2D boot screens agree
by eye.

**End-of-frame passes.** After the scene the game draws full-screen untextured quads with
unusual blending: one keeps only the top bit of each pixel's stored alpha (a bitwise AND
with 0x80), the next darkens the pixels that have it (shadows, marked in alpha while the
scene was drawn), then two more raise the contrast (multiply by about 1.2, subtract 8).
OpenGL ES and vitaGL have no bitwise operation, and a shader cannot read the pixel it
writes, so there are two picture buffers: at the bitwise quad the picture is drawn once
more into the other buffer by a shader that keeps the top bit of alpha inside the
quad (`keep_top_alpha_bit` in `gx_draw.c`), and the frame goes on there. The Mac takes
the same path; its picture is the same bytes as with OpenGL's logic operation. Limits:
only this one bitwise draw is recognised (a flat rectangle, AND, alpha only, alpha
0x80; any other is drawn with OpenGL's operation on the Mac and left out on the Vita,
with a line in the log), and the other buffer starts with an empty depth buffer, so
what is drawn after the pass is not hidden by the scene. In the frames looked at only
flat pictures, text and one last quad follow. On the Vita the pass costs the first
level's frame 2.8 ms of the graphics chip's time.

**Speed work (task 10).** Transform, lighting and texture-coordinate generation run in
generated vertex shaders; the CPU only unpacks vertices (`gx_vertex.c`). Display lists
are unpacked once and kept in vertex buffers (`gx_cache.c`): a list is reused when its
bytes, the vertex setup and the array data it reads are unchanged, checked by hashes
that sample large ranges (a change confined to unsampled words would be missed), and a
list is found by its address through an index, not by looking at every kept list. The
cost of a check on the Vita is reading the sampled words from memory (2 to 5 ms a
frame): summing them four at a time, so that no multiplication waits for another, took
only a fifth off. Reading fewer words each frame would be the next step and would
weaken the check; it has not been taken. Matrix
memory is sent only when rows changed, from the first row to the last changed one;
register loads that repeat the stored value are ignored; consecutive direct triangles
and quads are drawn as one. On the Vita, linked shader programs are kept on the memory
card and loaded from there (`glGetProgramBinary`, whole programs: vitaGL translates a
vertex and a fragment shader as a pair). Timings in `docs/M1-TASKS.md`.

**Flat 2D draws** (`gx_flat.c`). Menus and text arrive a quad at a time, each with its own
viewport, projection or matrix, so nothing could be drawn together. For such a quad
(orthographic, unlit, plain texture coordinates, no fog) the CPU does the whole transform
and the draw no longer depends on position state; consecutive ones are sent as one,
through a vertex shader that passes everything on. A quad the viewport or depth range
would have clipped takes the usual path. Registers that only say where a texture sits in
the hardware's texture cache (BP 0x8C-0x93, 0xAC-0xB3) change with every letter and are
ignored: nothing here reads them.

**What vitaGL does differently** (found 2026-12-15; each cost a black or wrong picture
on the Vita while the Mac was right):

- `glGetUniformLocation` finds an array by its name only, never one element
  (`"u_matrix[5]"` gives -1). Arrays are set from element 0.
- A valid uniform location can be any number but -1 (it is a pointer in disguise): test
  for -1, never for "negative".
- `glUniform*fv` writes as many elements as it is told, without checking the array's
  size. The renderer asks each program for its arrays' sizes (`glGetActiveUniform`)
  and never sets more.
- An array of `float` reached the shaders with elements in the wrong places (vitaGL and
  the shader compiler space them differently). All uniform arrays are of `vec4`.
- A float converted to an array index is rounded to nearest, not cut off: `int(33.5)`
  read row 34. Indices are made whole with `floor()` first.
- `glReadPixels` on the screen returned white while the screen was black. The Vita
  frame player reads the display's own buffer instead (`sceDisplayGetFrameBuf`), which
  is what the screen shows whatever OpenGL says.
- In the mode used here (attributes bound by name at link time), shaders are compiled
  when the program is linked, not at `glCompileShader`.

- Per-pixel work is what costs on the Vita. Measured on the first-level frame: fog as
  the hardware formula (two divisions and two roundings a pixel) 4.4 ms, now one
  division; each texture read about 2 ms; the combiner's generic formula 3.4 ms, now
  written without terms that a constant 0 or 1 input cancels.

- Measuring: `glFinish` after every frame adds CPU and graphics-chip time, which a game
  does not (the frame player reports both ways). With frames held for the screen's
  refresh, anything faster than the refresh reads as 16 ms and waiting moves between the
  parts of the profile, so the Vita build shows frames as they finish
  (`vglWaitVblankStart(GL_FALSE)`) and paces itself.

The check that finds such things: `tools/vita/drawdiff.py N ...` draws each recorded
frame up to its first N draws on both machines and compares the pictures; the first N
that differs names the draw. It also prints the Vita's time per frame at each N, which
shows which draws cost the time.

Not done: copies of the picture into textures; mipmaps; indirect textures and bump
mapping (not seen in use yet); the combiner's exact integer rounding; colour-index
compare modes beyond the simple one; line width and point size; vertex-buffer caching.

## Build order

1. Window, stream reader, positions and matrices: geometry in flat colour (task 8).
2. Textures, vertex colours, the simple material; blend, depth, alpha test: boot
   screens, menus, the title screen (task 8, QA build 1).
3. Lighting, texture-coordinate generation, multi-stage materials, fog, copies of the
   picture into textures (reflections, heat, water): the first level (task 9, QA build 2).
4. Reference pictures from Dolphin for the same commands, as an automated test (task 9).
5. The Vita: the same renderer on vitaGL, measured on recorded frames (task 10).

## Tools

```sh
build/rayman3 --input tests/inputs/first_level_random.txt --frames 5202 --trace-frame 5200 \
    | python3 tools/analyze_frame.py               # the block's interface in one frame
build/rayman3 --input tests/inputs/first_level_random.txt --frames 5400 \
    --gx-frame 5200 /tmp/gx                        # ~390 MB: commands since power-on
python3 tools/gx_decode.py /tmp/gx                 # what the frame draws
build/r3_player local/frames/level-5200.r3frame --screenshot /tmp/level.bmp   # one recorded frame, no game
tools/vita/drawdiff.py 0                           # Vita's picture against the Mac's (0: whole frames)
tools/vita/drawdiff.py 32 64 96 128                # ... after the first N draws: where they part
```
