# M1: native platform layer

- **Status:** approved by Daniel on 2026-12-14
- **Goal (ROADMAP):** graphics, sound, input, files and memory card native at the
  engine's boundaries; the game playable on the Mac from the title screen through the
  first level; state matches Dolphin under recorded inputs; the renderer, sound and
  input run on the Vita on their own (decision 0002).

In M1 the game's logic still runs as recompiled code, on the Mac only. Everything
written in M1 is final native code: it is what M3 ships on the Vita.

## Order: correct first, then visible

1. **Part A (tasks 1–6): the game runs with no picture and no sound, and matches
   Dolphin.** Until the recompiled game is shown to behave like Dolphin while it is
   being played, it cannot be the reference for anything (rule 5). Nothing to look at
   yet.
2. **Part B (tasks 7–10): graphics.** First QA build at task 8.
3. **Part C (tasks 11–13): sound, saves, the exit run.**

## How M1 code is checked

Rule 4's diff test compares a native function with its recompiled original. That works
for code that only computes. A platform function cannot be tested that way: its
original talks to GameCube hardware we do not emulate, so it cannot run in our build,
and the native version is meant to do something different (draw with OpenGL, not write
GX commands). So in M1:

- **Functions that only compute** (inside the replaced blocks): rule 4 as written,
  with the harness from task 6.
- **Platform functions:** checked against Dolphin, two ways.
  1. *Game-visible state:* the memory the rest of the game reads matches Dolphin at
     frame-aligned checkpoints under the same inputs (task 5).
  2. *Output:* frames match Dolphin screenshots and sound matches Dolphin audio dumps,
     with the tolerance written down per test.

Approved by Daniel on 2026-12-14 and recorded in CLAUDE.md rule 4.

## Tasks

"Model" follows CLAUDE.md: Fable for analysis, design and hard debugging; Opus for
bulk work.

### Part A: runs and matches, no picture

| # | Task | Done when | Model |
|---|---|---|---|
| 1 | **Events and time.** The game idles at `800C4B0C` waiting for an interrupt. Deliver the events natively: video retrace (60 Hz), alarms, disc-read completion. Guest time advances by a fixed step per event, never from the Mac's clock, so runs stay repeatable. The recompiled OS scheduler stays (it works). | The main thread wakes every retrace and the game's main loop runs; two runs give identical state | Fable |
| 2 | **Files.** Native versions of the 11 DVD functions the game uses, reading the extracted disc through `local/paths.toml`. | The game opens and reads `fix.lvl` and the first level's files; bytes read match the disc | Opus |
| 3 | **Quiet devices.** Every remaining call that waits on hardware returns the way an idle GameCube would: no memory card, no controller, drawing finished, sound idle. `VID_DLL.rel` is not loaded and videos report "finished" (real video playback is outside M1). | The game runs its frame loop from boot to the title screen logic with no picture; frame counter logged | Opus, Fable if it hangs |
| 4 | **Input.** Native versions of the 7 PAD functions, fed from an input script (frame number → buttons and sticks). Keyboard and controller come in task 8 through the same layer. | A script drives the menus: new game starts and the first level loads | Opus |
| 5 | **Oracle, second stage.** Compare with Dolphin while the game is played: same inputs on both sides, aligned on the game's frame count, not on wall time. Compare game memory only; each excluded region (SDK-private state) gets a written reason, as in `known_differences.txt`. Find every source of difference (time reads, random seeds, load timing) and pin it. Decide by experiment how inputs reach Dolphin: convert a recorded `.dtm`, or write the pad state into Dolphin's memory at the PAD read. | Boot → title → new game → into the first level matches Dolphin at every checkpoint, under a recording of Daniel playing; runs as a CTest | Fable |
| 6 | **Differential test harness** (rule 4) and `docs/PROGRESS.md`. Capture state at a function's entry, run the recompiled original and the native version on copies, compare the return value and every memory write. | One real function from the graphics block is native, tested and counted in PROGRESS | Fable (design), Opus |

### Part B: graphics

| # | Task | Done when | Model |
|---|---|---|---|
| 7 | **Renderer analysis and design.** The graphics block (`80141400`–`8017B400`, 480 functions) is entered from the rest of the game through 186 functions (414 call sites) plus 60 reached through pointers. Name and document those entry points and the data they take (textures, meshes, materials, lights), using Ghidra, call traces from the running game, Raymap's format knowledge and the public Rayman 2 driver interface. Design the renderer: an engine-facing half, a draw list, and a small OpenGL half limited to what vitaGL supports (rule 9). Mac: system OpenGL in an SDL3 window. | `docs/RENDERER.md`: the entry points grouped by purpose, the data formats, the design, and the order to build in | Fable |
| 8 | **Renderer, 2D.** Window, 60 Hz pacing (rule 7), texture loading (`.tpl`, GameCube texture formats), loading screens, menus, text. Keyboard and controller input. | **QA build 1:** title screen and menus on the Mac, matching Dolphin screenshots | Opus |
| 9 | **Renderer, 3D.** World geometry, characters, lighting, transparency, fog and the effects the first level uses. | **QA build 2:** the first level playable on the Mac, silent; frames match Dolphin screenshots at chosen checkpoints | Opus, Fable for the hard effects |
| 10 | **Vita checks: picture and controls.** Record the draw lists of the heaviest frames on the Mac and replay them on the Vita through the same OpenGL half; measure frame time. A small app shows the Vita's controls through the input layer. | The recorded frames look the same on the Vita; frame time written down; anything over 16.6 ms has a plan | Opus |

### Part C: sound, saves, exit

| # | Task | Done when | Model |
|---|---|---|---|
| 11 | **Sound.** Analysis first: the sound engine's entry points (about 38 in `801D16B4`–`801DC640`; the bank-loading block's limits need redrawing) and the formats (`.hxg`, `.bnh`, the 560 MB `.hst` stream; GameCube ADPCM). Then native decoding, mixing and output (SDL on the Mac, the Vita's audio output there). | **QA build 3:** music, voices and effects in the menus and first level; matches Dolphin audio dumps; a Vita test plays a music stream plus effects with the mixing cost measured | Fable (analysis), Opus |
| 12 | **Memory card.** Native saves stored as `.gci` files in a folder, so saves move between our build and Dolphin (QA loop). | **QA build 4:** save, quit, load; a save made in Dolphin loads in our build and the other way round | Opus |
| 13 | **Exit run.** Daniel plays title screen → end of the first level on the Mac. His inputs, replayed, match Dolphin (task 5's test, extended to the whole run). | ROADMAP's M1 exit criteria hold; QA note written; `CLAUDE.md` moves to M2 | Fable |

## Progress

- [x] **1. Events and time** (2026-12-14). The game's own OS code (threads, alarms,
  interrupt dispatch) runs recompiled; `src/runtime/machine.c` raises the interrupts it
  waits for, at fixed points of guest time: the retrace 59.94 times a guest second, and
  "draw done" / "draw sync" when the game asks. `src/runtime/guest.c` delivers them as
  the CPU would (external interrupt, decrementer for alarms, FP-unavailable so the OS
  swaps float registers between threads) and skips the clock ahead while every thread
  sleeps. Only the interrupt controller's cause and mask registers and the
  acknowledge bits of the video and pixel-engine interrupts are answered; nothing is
  drawn or displayed.
  Result: the game runs past the old idle point, through all SDK init, and keeps
  running frames. 1,500 frames: 3,303 external interrupts, one alarm (the disc drive's
  10-second timeout), FPU swaps between threads. Two runs log the same thing
  (CTest `boot_sequence`, 120 frames). `oracle_boot` still matches Dolphin at `OSInit`.
  **Where it stops now:** the game opens its first file, starts a disc read
  (`DVDReadAsyncPrio` from `800A2454`) and polls `DVDGetDriveStatus` forever, because no
  drive answers. That is task 2.
  New tools: `tools/disasm.py` (disassembler), `--frames N`, `--log-interrupts`.
  Handlers and callbacks named in `config/GRHE41.sym` now count as function starts
  (9,513 functions, was 9,444), so they can be traced and replaced.

- [x] **2. Files, 3. Quiet devices, 4. Input** (2026-12-14, done together: each one
  unblocked the next). With a scripted controller the game goes from power-on through
  the language screen, the "no Memory Card" question, the title screen and "New" into
  the first level (`intro_10`: Murfy flies Rayman in, Globox runs, the "Steer towards
  the red lums" hint appears), with no picture and no sound. 9,000 frames run without
  a fault; runs are repeatable. CTests: `new_game` (4,300 frames, milestones in order,
  two identical runs) and `disc_image` (all 1,454,074,572 file bytes the disc layer
  serves equal the ISO).
  - **How it was done differently from the task table:** see "How part A runs the
    game" below. The disc, controller and sound hardware are answered at the register
    level, so the SDK's DVD, PAD/SI, AX and AR code runs recompiled and unchanged.
  - **Videos** are skipped at the game's two video functions (`src/platform/video.c`).
    `vid_dll.rel` is never loaded.
  - **Without a memory card the game is playable:** "Continue without saving".
  - New tools: `--input FILE` (controller script, `tests/inputs/new_game.txt`),
    `--strings N` (the text on screen in frame N; this is how the menus were found),
    `--log-disc`, `--log-sound`, `--verify-disc ISO`.
  - **Known gaps, for task 5:** sound voices never advance (the mixer program is
    not run), so anything the game times against a playing sound may differ from
    Dolphin; the console's settings memory and clock (SRAM and RTC, behind the EXI
    bus) read as zero; the title screen ignores a 10-frame START but takes a 60-frame
    one (unexplained).

- [x] **5. Oracle, second stage** (2026-12-14). Done as function-level checks, not as
  a frame-by-frame comparison of two runs: `docs/ORACLE.md`, "Function-level checks".
  - **Why not frame by frame:** the two sides' clocks differ, so the same thing happens
    a few frames apart. The same script does take both through the same screens at
    nearly the same frames (the two videos start at frames 1831 and 3666 in Dolphin,
    1832 and 3663 in ours), which is a good sign but not a test.
  - **What is tested instead:** our recompiled function, started from Dolphin's state
    at a call, must end with Dolphin's registers and RAM at the return
    (`tools/oracle/funcdiff.py`). One call of `GAM_FrameLogic` checks a whole frame of
    game logic; one call of `GAM_FrameDisplay` checks every byte of graphics commands a
    frame produces.
  - **Result:** all calls checked are equal to Dolphin, at the title screen and in
    the first level under seeded random input (table in `docs/ORACLE.md`). CTest
    `oracle_functions`.
  - **Changed from the task table:** no recording of Daniel playing yet. Playing blind in
    Dolphin would have been a chore; his play gets recorded by our own build once it
    is playable (task 9) and then goes through the same check.
  - CLAUDE.md rule 5 now says so: "The comparison is made call by call: a recompiled
    function started from Dolphin's state must end in Dolphin's state" (approved by
    Daniel, 2026-12-15).
  - The function finder now also takes stack-frame prologues that follow a function's
    end, which finds functions only called through pointers set at run time (the
    per-frame logic function was one): 9,712 functions.
  - Not compared: XER, FPSCR status bits, and the ranges in
    `tools/oracle/funcdiff_known.txt` (reasons in `docs/ORACLE.md`).

- [x] **6. Differential test harness and `docs/PROGRESS.md`** (2026-12-14).
  `tools/difftest.py` tests every function in `src/native/natives.def` against its
  recompiled original, from states captured at real calls: return value, the registers
  a function must preserve, and the writes to RAM. How to add a function:
  `docs/NATIVE.md`.
  - **First native functions**, both from the graphics block: `GLI_SaveTrackedFields`
    (`801429F0`) and `GLI_RestoreTrackedFields` (`80142BA8`). `docs/PROGRESS.md`:
    2 of 8,308 game functions.
  - **Writes are recorded, not inferred.** The first version compared RAM after the
    call, and a deliberately broken function (one field never restored) passed: the
    field held the same value before and after, so the missing write changed nothing.
    Now a replay can record every byte written (`--replay ... --written FILE`); in one
    frame of game logic 39,084 bytes are written and only 8,187 change. The broken
    function fails.
  - State capture picks varied calls (rare argument values first, then every Kth
    call), so a function mostly called with nothing to do is still tested doing work.
  - `--no-native` runs everything recompiled; the Dolphin checks use it. CTest
    `native_functions`.

- [x] **7. Renderer analysis and design** (2026-12-15). `docs/RENDERER.md`: how a
  frame's drawing is organised, what a frame draws (measured), the design and the build
  order. **Decision 0003** (Daniel, 2026-12-15): the native renderer attaches under the
  game's graphics code, at the GX interface, not at the graphics block's entry points;
  rule 6 reworded. So tasks 8–10 build one renderer for the GX command stream, and the
  graphics block's 480 functions join M2's function-by-function rewrite. Tools:
  `tools/analyze_frame.py`, `tools/gx_decode.py`, `--gx-frame`.

- [x] **8. Renderer, 2D; window and input** (2026-12-15). `src/platform/gfx/` draws the
  GX command stream with OpenGL (design in `docs/RENDERER.md`). `build/rayman3 --window`
  opens the game at 60 Hz with keyboard or controller input; `--record FILE` writes what
  is pressed as an input script. Without a window, `--screenshot N FILE` writes a
  picture. The boot screens (language, memory card question) and the title screen match
  Dolphin's pictures. **QA build 1 is this**, and it goes further than planned: the
  first level draws too.
- [ ] **9. Renderer, 3D** (started 2026-12-15). Whole frames now match Dolphin on the
  same game state. `tools/oracle/framediff.py` swaps Dolphin's state into our build
  where the game is about to draw a frame, lets it run until the frame is shown, and
  compares with Dolphin's picture of that frame: title screen 7.6 and first level 5.9
  mean difference per colour channel (of 255), the remainder being scaling and
  filtering. CTest `oracle_pictures` (opens a Dolphin window; runs with
  `R3_WINDOW_TESTS=1`).
  - Found on the way: the game ends every frame with full-screen passes that darken
    shadowed pixels (marked in the picture's alpha, selected with a bitwise AND) and
    raise the contrast. The bitwise step has no equivalent in vitaGL and needs another
    way on the Vita (`docs/RENDERER.md`).
  - **Still to do:** copies of the picture into textures (none seen yet up to the first
    level), mipmaps, exact colour rounding, vertex-buffer caching.
  - Scenes in our run and in Dolphin's drift apart in time during the opening cutscene:
    ours runs slower, most likely because it is timed by sound that does not advance
    yet (task 11). The pictures agree; the moments do not.

- [ ] **10. Vita checks** (started 2026-12-15). `build/rayman3 --record-frame N FILE`
  records one frame (renderer state, graphics commands, guest RAM), and the frame
  player (`src/player/`, `build/r3_player`) draws it through the same renderer with no
  game code. On the Mac: 3.0 ms for a title-screen frame, 2.3 ms for a first-level
  frame. The Vita build of the player (`vita/CMakeLists.txt`, `r3_player.vpk`) compiles:
  the renderer on vitaGL, with `window_vita.c` for the screen and controls.
  `tools/vita/deploy.sh install player` uploads it with the frame files in
  `local/frames/`.
  - **On the Vita (2026-12-15), renderer alone, waiting for the graphics chip after
    every frame, with the picture checked against the Mac's:**

    | | First-level frame | Title frame |
    |---|---|---|
    | Whole frame | **31.5 ms (32 frames a second)** | **48.7 ms (21 frames a second)** |
    | of which: the graphics chip finishing | 22.5 ms | 22.3 ms |
    | of which: OpenGL calls | 4.2 ms | 12.5 ms |
    | of which: display-list cache checks | 2.9 ms | 5.9 ms |
    | of which: choosing the shader, setting its values | 1.8 ms | 5.4 ms |
    | First frame, programs loaded from the memory card | 0.36 s | 0.29 s |
    | First frame, programs compiled (first run ever) | 7.5 s | 2.9 s |

    The Vita's picture differs from the Mac's by 0.8 (level) and 1.8 (title) of 255 per
    colour channel on average, which is the scaling to the Vita's screen
    (`tools/vita/drawdiff.py 0`).
  - **Correction.** Earlier timings recorded here (down to 16.6 ms, "60 frames a second")
    were measured while the Vita drew a black screen, and are void. Nobody had looked at
    the Vita's picture. Three things were wrong on the Vita only, each invisible on the
    Mac (details in `docs/RENDERER.md`, "What vitaGL does differently"): matrix rows were
    set by element name, which vitaGL does not find; an array of float reached the
    shaders with its elements in the wrong places; and a float used as an array index is
    rounded to nearest there, so every matrix but number 0 was read one row off.
    The rule from now on: **no Vita timing is recorded without its picture checked.** The
    frame player saves what the screen shows after every frame file.
  - **Where the graphics chip's time goes** (first-level frame, measured by switching
    parts off on the Vita): of 22 ms, fog 4.4, reading the two textures 4.5, combiner
    maths 3.4, everything else about 10 (vertex work and drawing; not broken down yet).
    Three single draws, the cave walls that fill the screen, cost 11 ms between them.
    Texture filtering, half-precision colour maths and projective lookups made no
    difference. **Step 1 (2026-12-15):** fog with one division per pixel (the vertex
    shader prepares it) and combiner formulas without their constant 0 and 1 terms:
    **27.5 ms (36 frames a second)** for the level frame, 45.8 ms for the title. The
    pictures are unchanged (Mac: 25 of 860,160 bytes differ by at most 2).
  - **How the frame rate is measured (corrected 2026-12-15).** The timings above wait for
    the graphics chip after every frame, which adds the CPU's time and the chip's time
    together. A game does not do that: the CPU prepares the next frame while the chip
    draws the current one. The player now also runs the frames without that wait (and
    the Vita no longer holds a finished frame for the screen's next refresh, which had
    capped and distorted every timing under 16 ms):

    | Renderer alone, frames flowing | First-level frame | Title frame |
    |---|---|---|
    | Per frame | **15.2 ms (66 frames a second)** | **26.2 ms (38 frames a second)** |
    | Same frames, waiting after each (CPU + chip) | 27.5 ms | 45.9 ms |

    The title frame is limited by the CPU (414 draws: 12.5 ms of OpenGL calls, 5.9 ms
    of cache checks, 5.3 ms choosing shaders), so merging its letters is what helps it.
    **Done 2026-12-15:** flat 2D draws are placed by the CPU and consecutive ones go
    out as one (`gx_flat.c`): 226 draws, **22.4 ms (45 frames a second)**, the picture
    unchanged. What is left in that frame is its 3D scene.
    The game's own logic will need CPU time too; on the Vita it can run on another core
    than the renderer.
  - Looked at and ruled out as costs: the vertex shaders (a near-empty one saves 0.8 ms),
    the sizes of the graphics chip's buffers, any single draw (the character of 5,514
    vertices that seemed to cost 3.9 ms costs nothing when drawn alone: that reading
    came from the refresh cap).
  - Compiled shader programs are kept on the memory card
    (`ux0:data/rayman3/programs/`) and loaded on later runs: the first frame takes
    0.36 s instead of 7.5 s. The very first run still compiles (about 0.7 s a program).
  - **A colour-channel fault found on the way** (wrong on the Mac too, since task 9):
    with one colour channel, a vertex's alpha was taken from the material register
    whatever its control said, so the end-of-frame shadow pass made shadows black
    instead of half-dark. Fixed; on the same Dolphin state the level frame's difference
    to Dolphin went from 6.38 to 5.91, the title's from 7.87 to 7.64. Rayman himself is
    darker than in Dolphin in that comparison, but not in our own run of the same scene:
    the comparison swaps in Dolphin's game state when the game starts drawing a frame,
    after it has sent that frame's lights to the graphics chip, so lit objects get the
    lights of whatever scene our own run was in. A limit of the comparison, not a fault
    of the renderer (`docs/ORACLE.md`).
  - **Where the CPU's time goes** (measured 2026-12-15; the player now reports the
    CPU's whole time per frame and the parts of a cache check):

    | Per frame, on the Vita | First-level frame | Title frame |
    |---|---|---|
    | CPU's whole time | 8.9 ms (was 9.6) | 21.2 ms (was 22.8) |
    | Display-list cache checks | 2.6 ms (was 3.2) | 5.1 ms (was 6.5) |
    | Choosing shaders, uniforms, textures | 1.9 ms | 3.3 ms |
    | Other OpenGL calls | 2.5 ms | 4.1 ms |
    | Reading the command stream and loading registers | about 1.6 ms | about 7 ms |
    | Frames flowing | 15.2 ms (the graphics chip's limit) | 21.0 ms (was 22.4) |

    The gain is from a faster sum in the cache check and from finding a list by its
    address through an index (a full level has thousands of lists; the scan it replaces
    grew with them). The title frame sends 7,300 transform loads and 7,700 register
    loads a frame, six in seven of them repeating what is already set: its text.
    The game's own text code is where that is cured (when it is native), not the
    renderer.
  - **Still to do on the Vita:** the rest of the CPU side of the renderer. Compiling on the very first run. Measuring with
    a real game frame loop. A small app showing the Vita controls.
  - **The end-of-frame shadow pass runs on the Vita** (2026-12-15): the bitwise step is
    drawn through a second picture buffer (`docs/RENDERER.md`), one way for Mac and
    Vita. The Vita's pictures are closer to the Mac's than before (level 0.8 -> 0.6,
    title 1.8 -> 1.7 mean difference). It costs graphics-chip time: the level frame,
    flowing, 15.2 -> 17.9 ms (56 frames a second); the title frame is unchanged
    (21.3 ms, limited by the CPU). The level frame is now over the 16.7 ms of a
    60 Hz frame by 1.2 ms: to be won back. Measured: drawing the pass over the 448 shown
    rows only saves 0.13 ms (and would lose picture outside a smaller quad, so it is
    not done); the pass's own pixels cost about 0.9 ms, the rest is the price of
    starting a second scene on the graphics chip. What would pay: doing the darkening
    and the two contrast quads that follow in the same shader (three full-screen
    layers fewer), or time won in the scene itself.

## How part A runs the game

The task table planned native versions of the DVD and PAD functions. What was built
instead sits one layer lower, and only in the Mac reference build:

| File | Answers | So this runs recompiled, unchanged |
|---|---|---|
| `src/runtime/machine.c` | interrupt controller, retrace, draw-done signals, the pipe that carries graphics commands into memory | the OS, VI and GX libraries |
| `src/runtime/disc.c` | disc-drive commands, from the extracted disc | the DVD library |
| `src/runtime/pad_hw.c` | controller-port transfers and polling, from an input script | the SI and PAD libraries |
| `src/runtime/audio_hw.c` | audio RAM, the sound processor's mailbox handshake, the output interrupt | the AI, AR, ARQ, AX and MIX libraries |

Why: part A exists to show that the recompiled game behaves like the game in Dolphin.
The less of the original is replaced, the fewer differences there are to explain.
Function-level replacements would also have needed the SDK's private state rebuilt by
hand (the first sound request alone goes through three libraries).

This is not the platform layer and not a hardware emulator: nothing is drawn, mixed or
displayed, and each file is a few hundred lines. Rule 6 is about the native game, which
replaces the game's own renderer, sound engine and input code at the engine's
boundaries (parts B and C) and never touches these files. Decision 0002 keeps all of
this off the Vita.

## What Daniel does in M1

- From task 8: play each QA build and report what looks, sounds or plays wrong, with
  whether Dolphin does the same. From task 9 the build records what he presses, and
  that recording is checked against Dolphin (task 5's method).

## Open questions (answered during the tasks named)

- ~~The 110 callers of the audio-clock wrapper at `800C8230`: timer or audio?~~ Neither:
  it is ordinary game code. The SDK block was drawn too long (`docs/BOUNDARIES.md`,
  Corrections). (task 1)
- ~~The block at `80010AE4`–`8001121C`: allocators or threads?~~ Threads and semaphores:
  the game's worker threads wait on semaphores. (task 1)
- The unidentified block `801EA87C`–`801ECCF4` (calls GX, AX, OS; 20 functions). (task 7)
- DolRecomp's 108 self-modifying-code warnings: none has caused a fault through boot,
  the menus and 9,000 frames of the first level; still not examined one by one. (task 5)
- ~~Whether the game can be played without a memory card until task 12.~~ Yes:
  "Continue without saving". (task 3)
- Licenses of outside projects before taking any code from them (formats and
  knowledge are fine; code only from permissively licensed projects, credited). (tasks 7, 11)

## Not in M1

- Video playback (`.h4m`, `vid_dll.rel`): skipped in M1; placed in a later milestone.
- GBA-link features (ROADMAP: not planned).
- Anything running recompiled code on the Vita (decision 0002).
