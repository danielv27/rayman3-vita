# 0001: Which recompiler

- **Status:** accepted by Daniel on 2026-12-14 (M0 task 5); point 4 settled by decision 0002 (the Vita runs native code only; DolRecomp stays as the Mac reference)
- **Date:** 2026-12-14
- **Decides:** which tool turns the GameCube `main.dol` into C for M0–M1

## Decision

1. **Use DolRecomp (C backend), pinned to commit `02e27ac`, for M0 and M1.**
   It is the only candidate that handles our whole binary correctly today.
2. **Treat it as an outside tool.** The build fetches it at the pinned commit into
   `local/`. We don't copy its code into our repo.
3. **Keep our native code independent of it.** Native functions and differential
   tests talk to the game through a small header of our own (registers, arguments,
   memory, "call guest function"). Swapping the recompiler later then touches one
   file, not every native function.
4. **Decide the Vita question with a measurement, not now.** DolRecomp's output is
   slow by design (details below). Run the benchmark from this evaluation on the
   real Vita during task 9. If it confirms the output is too slow to test with,
   decision 0002 covers writing our own leaner translator, checked function by
   function against DolRecomp.

## What we need

From `CLAUDE.md`:

| Need | Why |
|---|---|
| Correct on every instruction in our binary, including paired singles | Rule 5: the recompiled build is the oracle for native code |
| Plain C that builds for macOS arm64 and for the Vita (32-bit ARMv7, VitaSDK GCC) | Mac QA and Vita builds from the same generated code |
| Guest memory as base + offset, no fixed host address, no 4 GB reservation | Rule 8; the Vita has a 32-bit address space |
| Replace any single function with native C, and run any single function alone | Rules 4 and 6; the whole M1–M4 method |
| Handles indirect calls, jump tables and the REL | The game is C++ with virtual calls; `vid_dll.rel` is loaded at run time |
| Fast enough on the Vita to test with | M2 |
| A license we can live with | We publish only our own code |

## Candidates

| Tool | Commit | License | What it is | Result |
|---|---|---|---|---|
| [DolRecomp](https://github.com/ExpansionPak/DolRecomp) | `02e27ac` (2026-10-10) | GPL-3.0 | GameCube/Wii PowerPC → C or LLVM. 5 contributors, test suite, CI | **Ran on our binary. Proposed.** |
| [gcrecomp](https://github.com/sp00nznet/gcrecomp) | `67491ae` (2026-08-21) | MIT | GameCube PowerPC → C++, one function per guest function. 1 author | Ran on our binary. Wrong results in places. |
| [Wiicompiled](https://github.com/patchzyy/Wiicompiled) translator | `e389ef5` (2026-12-14) | GPL-3.0 | Optimizing PowerPC → C++ translator behind the Mario Kart Wii port. Needs .NET 8 | Not run; source read. Ruled out: 64-bit hosts only. |
| [wii-recomp](https://github.com/Zontex/wii-recomp) | `7c53f30` (2026-12-14) | GPL-3.0 | Python PowerPC → C translator plus a full Wii hardware runtime | Not run; source read. Ruled out: 64-bit hosts only. |
| [GekkoAOT](https://github.com/ant0-blase/GekkoAOT) | `e21bbb5` (2026-12-01) | GPL-3.0+ | PC launcher and runtime | Not a recompiler: it drives a pinned DolRecomp. x86-64 only. |
| [GameCubeRecompiled](https://github.com/KaiserGranatapfel/GameCubeRecompiled) | `d380537` (2026-06-30) | CC0 | GameCube → Rust | Not run. Emits Rust; our code and the Vita toolchain are C. |
| [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) | — | MIT | Xbox 360 PowerPC → C++ | Not run. Different console: no GameCube executables or paired singles. |

Also seen, not evaluated: `powerpc-recomp-core` (an adapted DolRecomp), `sunbright`
(no license), `GCRecompiler` (DolRecomp's predecessor).

Wiicompiled and wii-recomp could not be run in this session, so their rows rest on
reading the source. The reason they are ruled out is visible there: Wiicompiled
reserves a flat 4 GB guest address space (`runtime/include/guest_flat_memory.h`),
and wii-recomp maps guest memory at a fixed address above 4 GB
(`recomp/runtime/guest_memory.h`). Neither works on a 32-bit Vita without
rewriting the memory model and the runtime that depends on it.

## Results on our `main.dol`

Measured on Daniel's Mac. Reproduce with `tools/recomp-eval/run.sh` (add `--vita`
for the ARMv7 sizes).

| | DolRecomp (C backend) | gcrecomp |
|---|---|---|
| Runs on `main.dol` | yes, 0.5 s | yes, 0.3 s |
| Instructions it could not translate | **0** of 498,536 words. 1,649 were classed as embedded data, not code; 1,642 of those are in `.init`, starting at the debug-kernel string. Correction from task 6: about 300 supervisor instructions (special-register moves, cache control) are not translated inline but passed to a host callback, which our runtime supplies | 57 quantized indexed load/stores left as "UNIMPLEMENTED"; 201 special-register accesses stubbed |
| Paired singles | full, with its own tests | arithmetic present; register model wrong (see findings) |
| Runs on `vid_dll.rel` | yes, 4,881 instructions, 0 unknown | yes, 113 functions |
| Shape of output | 123 files, one per 16 KB of code. Every instruction is an entry point; calls and returns go back to a dispatcher | 9,004 C++ functions with direct calls; 19% of instructions emitted more than once (overlapping functions) |
| Generated source | 123 MB | 48 MB |
| Compiles for macOS arm64 (clang -O2) | yes, 28 s, 18.2 MB code | yes, 9 s, 10.8 MB code |
| Compiles for Vita ARMv7 (VitaSDK GCC -O2) | yes, unmodified, 5.8 min, 23.5 MB code | 13 of 46 files fail on a missing `<cmath>` include; with it added, 2.7 min, 9.5 MB code |
| Indirect calls and jump tables | always work (any address can be entered) | lookup table of known functions; 275 jump tables turned into `switch` |
| Replace one function | hook called with the target address, but only on calls that cross a 16 KB chunk (see costs) | swap the function pointer / symbol |
| Record memory writes | built in (write journal) | no |

### Speed

Three real functions from the game, run natively on the Mac: the C library `memcpy`
(`0x800031EC`), a straight-line float routine (`0x80078944`, 97 instructions) and
a straight-line paired-single routine (`0x800BEB1C`, 51 instructions). Times in
seconds; lower is better. "Inline memory" means guest memory access compiled inline
as base + offset, which is how we would build either one. The last column is
DolRecomp's time divided by gcrecomp's, both with inline memory.

| Test | DolRecomp | gcrecomp | DolRecomp, inline memory | gcrecomp, inline memory | Ratio (inline) |
|---|---|---|---|---|---|
| `memcpy` of 64 KB × 2,000 | 0.48 | 0.21 | 0.26 | 0.15 | 1.8× |
| `memcpy` of 16 bytes × 5 M | 0.33 | 0.14 | 0.17 | 0.11 | 1.6× |
| Float routine × 5 M | 1.28 | 0.49 | 0.84 | 0.20 | 4.2× |
| Paired-single routine × 5 M | 1.19 | 0.24 | 1.12 | 0.11 | 11× |

Both tools left guest memory byte-for-byte identical after every test.

## Findings

**DolRecomp is correct and complete, and built like an emulator core.** It
translated every instruction in the DOL and the REL. It models the processor
closely (rounding, status flags, exceptions), and its 20 tests pass here. Its output
is a dispatcher: each instruction can be jumped to, the program counter is kept up
to date, cycles are counted, every call returns to a dispatch loop, and float
operations call out to exact helper routines. That is why it never fails on an
indirect jump, and why it is slow, most of all on float code. This game is
float-heavy.

**gcrecomp has the shape we want and is not trustworthy yet.** One C++ function per
game function with direct calls is easy to replace, test and optimize, and it was
1.6–11× faster. But in the paired-single test it left register `f1` holding 0 where
DolRecomp had the right value: it keeps two separate copies of each float
register and does not keep them in sync. Add the 57 untranslated instructions, the
stubbed special registers, non-fused multiply-add, a plain `1/sqrt` where the
GameCube uses a table-based estimate, and the duplicated code. Using it
would mean rewriting most of a 3,200-line tool by one author. Its MIT license does
make it a legitimate starting point if we write our own.

**DolRecomp's faster LLVM backend does not help us.** It targets x86-64 and 64-bit
ARM only.

**The Vita's processor is about as fast as the GameCube's.** The GameCube CPU runs
at 486 MHz. A Vita core runs at 333 MHz by default and 444 MHz in its faster mode
(500 MHz with an overclock plugin). Per MHz the two cores are in the same range;
that is an estimate from published benchmark figures, not a measurement. So no
recompiled code will run CPU-heavy parts of the game
at full speed on the Vita. Native code (M3 and M4) is what gets us there. A leaner
translator narrows the gap; it does not close it. One public data point: a Nintendo
Switch port of another GameCube game built on DolRecomp reported about 42% speed on
real hardware in November 2026, on a processor several times faster than the Vita's
(the cause was not broken down).

**The reference project uses the same combination.** The Twin Snakes native port
(`alphanu1/msg-twinsnakes-recomp`) pairs DolRecomp with an SDK runtime written
from scratch. Its runtime replaces the SDK; ours will replace whole engine modules,
one level higher.

## Why this choice

- Task 6 (first native boot) can start right away, on a tool that already handles
  the whole binary.
- The oracle is the most exact option available, which is what rule 5 asks for.
  The built-in write journal is what rule 4's "same memory writes" check needs.
- Function-by-function replacement works, with one addition of ours (see the
  replacement-hook note under costs). A single function can be run alone by setting the
  program counter and a sentinel return address; the benchmark here does exactly
  that.
- The cost is speed and size, and that cost lands on the Vita, which we reach in
  M2. By then we will have real numbers.

## Costs and risks

- **Vita speed.** Likely too slow for useful Vita testing in M2. Mitigation: the
  Vita benchmark in task 9, then decision 0002. *Measured in task 9 (2026-12-14):
  58-113x slower than the Mac, roughly 1% of GameCube speed; results identical to the
  Mac. Too slow for Vita testing. Numbers in `docs/M0-TASKS.md`, task 9.*
- **Vita size.** 23.5 MB of ARM code before our runtime is added. Whether the Vita
  loads an executable that large is unverified; check it in task 9. *Checked in task 9:
  it loads and runs.*
- **License.** DolRecomp is GPL-3.0. We run it as a tool and compile its small CPU
  support file from the fetched checkout, so our repo holds no GPL code. A build
  that links that file is GPL-3.0 as a whole; that matters only if binaries are
  distributed, which the roadmap rules out. This is an engineering reading, not
  legal advice.
- **Upstream changes.** Pinned commit; we upgrade on purpose.
- **Replacement hook (found in task 6).** DolRecomp's hook is checked only when a
  call goes through its dispatcher. Calls within one 16 KB chunk skip it. We add our
  own check at every function start when generating (`tools/recomp/generate.py`).
- **Function list.** DolRecomp does not know where functions start and end. The
  progress metric and the replacement table need that list from our own analysis
  (call targets, Ghidra, and the 1,728 exception-table entries, which give exact
  starts and sizes).
- **Self-modifying code warnings.** DolRecomp flagged 108 places that may write
  into code. Not examined yet; task 6 has to check them.

## Questions for Daniel (answered)

1. Approve DolRecomp (pinned, C backend) for M0–M1? **Yes (Daniel, 2026-12-14).**
   Building our own translator first was discussed and set aside; it comes back
   only if the Vita benchmark calls for it.
2. Is depending on a GPL-3.0 build tool acceptable? **Yes (Daniel, 2026-12-14).**
   The license for our own repo is not decided yet; it only matters if the repo
   goes public.
3. Add the Vita benchmark to task 9? **Yes (Daniel, 2026-12-14).**
