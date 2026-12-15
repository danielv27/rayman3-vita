# Oracle: comparing our build with Dolphin

M0 task 8, 2026-12-14. CLAUDE.md rule 5: the recompiled build must match Dolphin before
its functions are trusted as the reference for native code. This is the tooling for
that check.

## What works

- **Capture from Dolphin** at any function entry (first or Nth time), headless,
  without touching your normal Dolphin settings: `tools/oracle/dolphin.py`.
- **Capture from our build** at the same moment: `build/rayman3 --dump-at`.
- **Compare** registers and all 24 MB of RAM, grouped by region:
  `tools/oracle/compare.py`.
- **Result:** at the game's entry point, at `800C05E4` (early OS setup) and at the first
  `OSInit` call, our build matches Dolphin exactly, apart from
  `tools/oracle/known_differences.txt`. The `oracle_boot` test checks this on every
  `ctest` run (about 12 seconds).
- **Function-level checks** against Dolphin during play (M1 task 5): see the next
  section. This is how rule 5 is met.
- **Recording inputs** works through Dolphin's movie feature (`tools/oracle/record.sh`);
  playing a movie back during a capture is wired up (`--movie`) but not yet tried with a
  real recording.

## Function-level checks (M1 task 5)

Running the two sides next to each other and comparing frame by frame cannot work past
startup: their clocks differ (Dolphin counts emulated CPU cycles, we count instructions;
disc reads take different times), so the same thing happens a few frames apart. The
same input script does take both through the same screens at nearly the same frames
(trailer video: frame 1831 in Dolphin, 1832 in ours; intro video: 3666 and 3663), but
"nearly" is not a test.

What rule 5 needs is narrower and can be tested exactly: **a recompiled function, given
the state Dolphin had when it called that function, must leave the state Dolphin had
when the call returned.** `tools/oracle/funcdiff.py` does that:

1. Dolphin plays an input script (`tools/oracle/session.py`; the same script format as
   our `--input`). The controller state is written into the game's memory right after its
   `PADRead` call, and the game's two video functions are made to return at once, as in
   our build.
2. At a call of the function under test, Dolphin is stopped and its state captured:
   registers, all of RAM, the time base, both halves of every float register, and where
   the graphics command stream is being written.
3. The call runs to its return with interrupts off, and the state is captured again.
4. Our build loads the first state (`build/rayman3 --replay IN OUT`), runs the recompiled
   function, and writes its end state.
5. Every register and every byte of RAM must be equal.

One call of a large function checks everything below it: one frame of game logic is
about 18,000 calls, one frame of drawing about 68,000, and the drawing check compares
every byte of graphics commands the frame produced.

**What Dolphin's debugger does not give, and how it is obtained.** It shows only the
first half of each paired float register, and not where graphics commands are going.
The session keeps two tiny routines in unused low memory (`80001900`, `80001B00`) and
runs them in the stopped game: one stores all float registers as pairs, the other
reads the command buffer's registers after writing zero bytes (no-op commands) until
the CPU's 32-byte gather buffer is empty, a state our build can start from.

**Not compared, with reasons:**
- XER: Dolphin's debugger reports a stale copy (see Pitfalls).
- FPSCR status bits (which exceptions occurred, result class, inexact): DolRecomp does
  not track them as a CPU does. The control bits (rounding mode, enables) are compared.
  No game code has been seen reading the status bits; a function that did would fail
  its check on the values it computed from them.
- The RAM ranges in `tools/oracle/funcdiff_known.txt`, each with the code that explains
  it (so far: one clock reading kept by the controller library).

**Limits.** Only self-contained calls can be checked: a call that sleeps, waits for an
interrupt or switches threads does not come back in place and is reported as such.
A function that reads a hardware register is only as equal as our answer to that
register.

```sh
python3 tools/oracle/funcdiff.py --input tests/inputs/new_game.txt --frame 2900 \
    GAM_FrameLogic GAM_FrameDisplay            # about 3 minutes
python3 tools/oracle/funcdiff.py --input tests/inputs/first_level_random.txt \
    --frame 5200 --samples 3 GAM_FrameLogic    # in the first level, under random play
```

Reaching frame 2900 takes Dolphin about 80 seconds and frame 5200 about 170; each call
checked takes about 25 seconds, nearly all of it reading RAM twice through the
debugger. `tests/inputs/first_level_random.txt` continues the menu script with seeded
random stick and button input (`tools/oracle/make_inputs.py`).

**Results (2026-12-14).** Every call checked so far is equal to Dolphin: all registers,
both halves of the float registers, and all 24 MB of RAM.

| Function | What it is | Where | Calls checked | Instructions per call |
|---|---|---|---|---|
| `GAM_FrameLogic` (`80037078`) | one frame of game logic: actors, AI scripts, dynamics | first level, random play | 4 | 305,000–323,000 |
| `GAM_FrameDisplay` (`80036574`) | one frame of drawing; about 65 KB of graphics commands | title screen; first level | 1 + 9 | 1,500,000 |
| `80054498`, `80036354` | more of the frame's drawing | title screen; first level | 1 + 7, 7 | 164,000; 187,000 |
| `IPT_ReadControllers` (`8003CB48`) | controller read and input actions | title screen; first level | 1 + 9 | 36,000–40,000 |
| `80036BD8`, `80036DF8`, `GAM_UpdateObjectTree`, `800441D0`, `80043F74`, `80174F7C` | parts of the above | first level | 2–5 each | 17,000–209,000 |

The last run alone (20 calls under random play) covered 8.8 million guest instructions.
The `oracle_functions` test repeats three of these checks at the title screen on every
`ctest` run (about three minutes).

What the first runs caught, all in the capture and none in the recompiled code: the
missing second halves of the float registers (functions save them on the stack), the
unknown fill of the graphics gather buffer, and the return-address marker our replay
used showing up in a register and a stack slot.

**Not done yet:** play by a person. The random script only reaches what random input
reaches in the opening flight. Once the Mac build is playable (M1 task 9), Daniel's own
play is recorded by our build as an input script and run through the same check.

## Pictures (M1 task 9)

`tools/oracle/framediff.py --input SCRIPT --frame N --out PREFIX` compares the native
renderer with Dolphin on one frame: Dolphin's state at the start of the frame's drawing
is loaded into our build (`--replay ... --replay-picture N FILE`), drawn, and compared
with the frame Dolphin shows next. A Dolphin window is open while it runs. Our build
swaps the state in where its own game is about to enter `GAM_DrawFrame` (so the renderer
is in the state a new frame expects) and then runs on normally until the game shows the
frame, so the picture has everything: scene, end-of-frame passes, 2D layer.

## Commands

```sh
python3 tools/oracle/dolphin.py --at OSInit --out local/oracle/dolphin.r3st   # ~10 s
build/rayman3 --dump-at OSInit --dump local/oracle/ours.r3st
python3 tools/oracle/compare.py local/oracle/dolphin.r3st local/oracle/ours.r3st
```

`--at` / `--dump-at` take a name from `config/GRHE41.sym` or a hex address, with an
optional hit count (`--hits 3`; ours: `OSInit:3`). Captures go in `local/oracle/`
(ignored by git: they contain game memory).

## How Dolphin is driven

Dolphin 2412 has a GDB debugger stub. With `General.GDBSocket` set, Dolphin starts the
game paused and listens on a Unix socket. `dolphin.py` speaks enough of the GDB protocol
to set a breakpoint, continue, and read registers and memory (4 KB per request; the
full 24 MB takes about 10 seconds).

Settings, passed on the command line, applied to a private settings folder
(`local/dolphin-user`):

| Setting | Why |
|---|---|
| `--batch`, `--video_backend Null` | no window, no rendering |
| `Interface.DebugModeEnabled=True` | without it, Dolphin ignores breakpoints |
| `Core.CPUCore=0` (interpreter) | slowest but exact; `--cpu jit` for the fast core |
| `Core.CPUThread=False` | single core, for repeatable runs |
| `Core.EnableCustomRTC=True`, `CustomRTCValue=946684800` | clock fixed at 2000-01-01. The game reads the boot time; our loader writes the same value |
| `Core.SkipIPL=True` | Dolphin's emulated boot, no BIOS file needed |

## What we learned about the boot state

Matching Dolphin at the entry point took these changes to our loader
(`src/runtime/loader.c`) and run start (`src/runtime/guest.c`):

- **Console type `0x10000006`** (a development kit), not retail `3`. Dolphin reports a
  devkit on purpose, because some games take different paths with the retail value.
- Audio RAM size, top-of-memory pointer, and the disc's second header block (`bi2.bin`)
  copied 8 KB below the file table, as the disc's apploader does.
- `rfi` stubs at the three default exception vectors.
- **MSR `0x2032`** at entry (FPU, address translation, recoverable-interrupt bits).
- **The registers Dolphin hands over** at the entry point (boot ROM and apploader
  leftovers). The game sets r1, r2 and r13 itself. The others only matter because the
  game saves them on its stack, and they would otherwise show up as differences there.

`known_differences.txt` lists what legitimately differs: the disc's apploader code and
data (Dolphin runs it at boot; we load the game directly), Dolphin's own homebrew hook,
and one word the apploader writes that no game code reads.

## Pitfalls found

- **XER can't be compared.** Dolphin keeps the carry and overflow bits apart and only
  refreshes the copy its GDB stub reports when the game executes `mfxer`. The first
  "difference" found this way was a stale Dolphin value: our build's carry flag was the
  correct result of `memset`'s last instruction. `compare.py` skips XER and says so.
- **Only the first half of each paired-single register** is readable over GDB. Our dump
  writes the same half, so they compare; the second half is not checked.
- **Dolphin's two CPU cores differ from each other.** At `ARQInit`, the JIT and the
  interpreter disagree on the sticky floating-point status bits (FPSCR) and a few
  time-derived values. Compare against one core consistently; compare FPSCR only
  against the interpreter.
- Dolphin is already paused at the entry point when the script connects, so a
  breakpoint there would never fire. `dolphin.py` treats that case as the first hit.

## Divergence after startup is expected for now

At `ARQInit` (7.3 million instructions in) the two sides differ in about 700 words. All
of it traces to what our build does differently on purpose: hardware reads return 0, and
three SDK functions are stubs. For example, Dolphin's version-string buffer holds the
audio RAM library's banner; ours holds the previous library's, because our `ARInit`
stand-in doesn't register one. As M1 replaces those parts natively, the comparison
point moves later.

## Input movies

Dolphin records controller input as a `.dtm` movie and replays it exactly.

- **Recording:** `tools/oracle/record.sh` opens Dolphin with its window, the private
  settings folder and the fixed clock. Use *Movie > Start Recording*, play, then
  *Movie > Stop Recording*, and save into `local/movies/`. A movie records Dolphin's
  settings and forces them on playback (CPU core, dual core, video backend, and some
  graphics options). The helper therefore records with the JIT core (fast enough to
  play) and single core. With the fixed clock on, the movie's start time is that clock
  value.
- **Playback during a capture:** `dolphin.py --movie local/movies/x.dtm --at ... --hits N`.
  Tested: the JIT core does stop on breakpoints when debug mode is on. Not yet tested
  with an actual recording.
- **"At frame N":** captures are taken at the Nth entry to a function, which both sides
  count the same way. A frame becomes the Nth call of the game's per-frame function
  (to be identified in M1; `VIWaitForRetrace` stands in for now).
- **Our build cannot play movies yet.** That needs a `.dtm` reader (format documented
  on the Dolphin wiki) feeding a native PAD library. That's M1 work, where input becomes
  native.

## Not used, and why

- **Save states:** Dolphin's format is internal, changes between versions and is
  compressed. GDB reads give exactly the RAM we want.
- **The debugger's "Dump MRAM" button:** GUI only; can't be scripted.
- **Dolphin Memory Engine:** an external tool that reads Dolphin's process memory. It
  can't stop the game at an exact instruction, which the GDB stub can.

## Limits of the picture comparison

`tools/oracle/framediff.py` swaps Dolphin's CPU state and memory into our run at the
start of `GAM_DrawFrame` and compares the frame both then draw. The graphics chip's own
state is not part of what is swapped. Whatever the game sent it before that point stays
as our run left it: seen on 2026-12-15 with the lights, which are loaded earlier in the
frame, so a lit character came out about half as bright as in Dolphin while everything
unlit matched. In our own run of the same scene the character is lit correctly. A
difference confined to lit objects in a comparison picture is this until shown
otherwise; check it against a picture from our own run (`build/rayman3 --screenshot`).
`--at NAME` moves the swap to another function's start; `--at GAM_FrameDisplay` did not
finish within nine minutes when tried and has not been looked into.
