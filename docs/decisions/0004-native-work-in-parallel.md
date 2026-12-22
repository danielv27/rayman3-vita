# 0004: Native game code is written in parallel with M1, by subagents

- **Status:** accepted by Daniel on 2026-12-15 ("Yes sounds good to me. Let's do it in
  parallel with M1")
- **Date:** 2026-12-15
- **Decides:** milestone scope (M2 work starts during M1) and who writes it

## Decision

1. **Rewriting game functions natively (M2) starts now, alongside M1.** M1's own tasks
   and exit criteria are unchanged.
2. **Subagents on Opus write the functions**, several at once, each in its own git
   working copy (`docs/NATIVE.md`, "Several at once"). The main session keeps M1: the
   Vita, the renderer, sound, saves.
3. **It starts as a pilot:** three subagents, about ten small functions each, all of
   them functions that call nothing (`tools/native_candidates.py`). The pilot's success
   rate and cost decide how far to scale it.
4. **Rule 4 is unchanged and is enforced by the main session, not by the subagent:**
   every function is tested again with `tools/difftest.py` in the main working copy and
   read against the original before it is merged.

## The pilot (2026-12-15)

Three subagents on Opus, ten functions each, 13 to 18 minutes each, about 100,000 tokens
each. All thirty functions passed their tests in the subagents' hands and again in the
main session's, with other sampling; all thirty matched the original when read against
it. One was changed at merge (the order of reads and writes in an 84-byte copy, which
matters only for overlapping records and which no test call exercised).

What the pilot changed in the method:

- Native functions take no game time in the reference build, so the game with them
  drifted from the game without (over a megabyte of memory differed at frame 8000).
  They now pass the original's time (`g_charge`), the test checks it on every call, and
  the difference is down to 1,299 bytes, nearly all of it dead stack
  (`tools/native_run_diff.py`).
- The subagents could not tell which branches their tests had covered. The test now
  prints how many different path lengths it saw; uncovered branches rest on reading.
- The test took 8 minutes for ten functions; it now runs functions side by side (32
  in about 4 minutes).
- `tools/disasm.py` prints the addresses and constants the subagents had to search for.
  Their findings on float behaviour are in `docs/NATIVE.md`, "Getting a function exact".

## Round 1 (2026-12-15)

Daniel approved scaling up ("Yes"): rounds of about five subagents with twenty functions
each. Round 1: five writers, 100 functions, 16 to 38 minutes and 115,000 to 136,000
tokens each; five reviewers, 3 to 5 minutes and about 110,000 tokens each. All 100
passed the writers' tests, the reviewers' reading and the main session's gate; the game
with 132 native functions differs from the game with none in the same 1,282 bytes as
with 32. Changed since the pilot: an independent reviewer per batch (the main session
no longer reads every function itself); float results are written to both halves of
the register and the test compares both; the test lists the path lengths it sampled.
The reviewers' edge cases are in `docs/NATIVE.md`, "Known limits".

## Round 2 (2026-12-15)

Five writers, 100 more functions, all of which passed the writers' tests, the five
reviewers' reading and the gate: 232 of 8,308. The game with 232 native functions
differs from the game with none in 1,250 bytes, the same 18 areas as before. Writers
took 65 to 130 minutes each because of the load on the Mac (next section); reviewers 3
to 5 minutes. Reviewers asked for three changes, all made at merge: one read moved
before the writes as in the original, and two comments whose arithmetic was wrong.
Several functions have paths no call in the scripted run takes (a full list, a null
pointer, a mode byte that is always 2); each was checked by the reviewer against the
generated code's blocks and is named in its file.

## Round 3 (2026-12-15)

Five writers, 99 functions listed, 95 merged: 328 of 8,308. Two thirds of this round's
functions call other functions (through `g_call`), and some are larger (up to 90
instructions, float work, loops over lists). With the test inside the run, the writers
took 8 to 19 minutes each (round 2: 65 to 130), the reviewers 5 to 9.

- **The writers found a fault in the new test**, within minutes: a callee's writes were
  not recorded when a native function called it. Two held their functions back rather
  than write the callee's work inline to get past the test; it was fixed in
  `guest.c` and all of them went back in.
- **The reviewers found no behaviour difference in the 95**, and three things outside
  them: native code stopped the run on a read through a null pointer where the
  original reads 0 and goes on (changed: both now get the same answer); float
  comparisons leave FPSCR bits the natives do not set; and the Vita's `fmaf` (for M3).
- **Four functions were left out** because nothing in the scripted run makes them do
  anything (an empty list, a value already set): no test can show them right.
  `docs/NATIVE.md`, "Known limits".
- The game with 328 native functions differs from the game with none in 1,314 bytes:
  the earlier areas, and scratch registers saved with a thread (f1, a condition
  register byte), which the limits allow.

## Round 4 (2026-12-15)

Five writers, 125 functions listed, 122 merged: 450 of 8,308. The list came from the
whole run's call counts for the first time. Larger and more float-heavy than before
(a memory allocator's list functions, a quaternion to a matrix, matrix products,
transforms by type).

- **Left out:** two functions that do nothing in the run, and one address that is not a
  function (the shared end of another; the candidate tool now leaves such out).
- **A writer caught a compiler effect** by sampling a longer stretch of play: a negated
  fused multiply-add compiled to an instruction that gives +0 where the original gives
  -0, on three calls in thousands. `guest.h` now has helpers for the four fused
  operations, and the build no longer lets the compiler merge a product and a sum
  (`-ffp-contract=off`; a reviewer's point), which could go wrong the other way.
- **The reviewers found no behaviour difference** in the 122; comments were corrected.
- **The whole-run comparison showed game data differing** for the first time (float
  values, about 400 bytes). Traced: it comes in with one allocator function that alone
  leaves the run identical to the last byte, and two runs with no native code at all
  differ the same way when only the timing of interrupts differs. The game's state
  depends on when interrupts land, and native functions shift that. `docs/NATIVE.md`
  says how to read the comparison from now on; `--atomic-natives` and `--native-range`
  were added for it.

## Round 5 (2026-12-15)

Five writers, 125 functions listed, 123 merged, and one more after a fix to the test:
650 of 8,308 with the 76 bare returns. Among them the game's memory allocator (first
fit, split, merge), its string helpers, list and tree helpers, and more float work.
The writers were cut off once by the account's usage limit and resumed where they
stopped.

- **Two faults in the test, both found because writers reported instead of working
  around:** the marker the test uses as a return address (0xFFFFFFF0) is a number the
  game can hold, and the test overwrote a register that held it; and a call in which
  the OS's float-register trap fires cannot be compared (the handler saves registers
  that differ by design).
- **The second led to a fault in native code itself, fixed in the runtime:** a native
  function did not take that trap, so a float result set by a native function could be
  overwritten when the caller's next float instruction trapped. `g_fpr` and the
  setters now take the trap first.
- **`tools/blocks.py` missed blocks** of a function split over two generated files;
  fixed.
- **The reviewers found no behaviour difference** in the 123. One function whose
  callers read r3 was changed from VOID to INT so that the test compares it.
- **Left out:** one function whose calls in the run all take its empty path.

## Round 6 (2026-12-15)

Five writers, 125 functions listed, 121 merged, and three more that the writers had to
leave out as untestable and that are testable once declared as returning a value: 774
of 8,308. Tree walks and lookups, a record pool, a text scanner, more float work.

- **A writer found that the game runs its float unit in non-IEEE mode** (FPSCR[NI]):
  a single result below the smallest normal single becomes zero. A function failed on
  9 of 34 calls for it and was held back. `g_single` in `guest.h` now rounds as the
  reference does; the notes said FPSCR was 0, which was wrong. Float functions written
  before use plain arithmetic and are to be moved over in one pass.
- **A reviewer found a wrong result** on an input that cannot occur (a pointer at the
  top of the address space); corrected. **The compiler found another:** a signed
  compare written against an unsigned constant, which no reviewer saw; corrected.
- **The whole-run comparison**, exact since round 5, is now part of the merge: same
  instruction count with and without, 105 bytes differing, all dead stack, scratch
  registers and padding bytes copied from dead stack.
- **Left out:** the function that needs `g_single` (8013D6A8), for the next round.

After the round (2026-12-16, main session, reviewed by a subagent like a batch): the 32
float functions written before `g_single` that add, subtract, multiply or divide were
moved over to it (four more only turn an integer into a float, which needs none), and
8013D6A8 was written with it: 775 of 8,308. Same gates as a merge; the whole-run comparison shows
the same instruction count and the same 105 bytes as before.

## Round 7 (2026-12-16)

Five writers, 125 functions listed, 124 merged (one left out: every call of it in the
runs sees an empty list): 899 of 8,308. Small readers and writers of fields, list and
tree helpers, a record compactor, a number-in-a-range routine.

- **No reviewer found a fault, and the whole-run comparison found one.** A function
  that fills a table entry with four floats passed its test on every call, and passed
  review; with it in, 32 entries of another table differed at frame 8000. Code that
  runs later reads a float register the function leaves behind, which neither the
  test nor a reading of the function can show. Found by halving `--native-range`;
  the function now leaves f0 to f5 as the original does.
- **Three recorded runs instead of one** (same day, before the merge): the functions
  are tested in each, 4,938 functions are called in them against 4,501, and the
  whole-run comparison is made in two of them.
- **The comparison names what it finds:** `tools/native_run_diff.py` walks the game's
  threads and marks dead stack and saved scratch registers, so the bytes left over
  (20, the same in both runs) are the ones to look at.
- A reviewer's note on the order of two reads in one function was applied.

## Round 8 (2026-12-16)

Eight writers with 30 functions each, on Fable this once at Daniel's request (usage
that was about to expire; reviews on Fable and Opus): 240 listed, 234 merged, 1,133 of
8,308. Longer functions than before (up to 84 instructions), more float work.

- **Left out by the writers (5):** functions whose calls in the runs do nothing
  (80040B70, 8007C5A4, 80132104, 80135510, 801552D8).
- **Held back at the merge (1):** 80190428 passes its test on every call and two
  readings, but with it installed the whole-run comparison shows one byte more
  (805D6CBD). Found the same day: the original saves r31 in its stack frame, and later
  game code copies a byte of that dead word into data. The native now writes the saved
  word too, and is listed (1,134).
- **Float registers:** after round 7's finding, writers leave every float register a
  function touches as the original leaves it, and reviewers check it register by
  register. The whole-run comparison shows nothing new from this round's 30 float
  functions.
- **Reviews:** no behaviour fault in 234 functions. Applied: a float register load
  that would have quieted a signalling NaN, one return register, comment wording.
  Some "functions" of 80134958's switch are case blocks reached by a jump; their
  comments still describe them as functions called through a pointer.
- **Reports go to files:** writers and reviewers write their full reports to the
  scratch folder and send the main session a few lines.
- Two more agents tried to steer the game by script from screenshots. They were
  stopped early for the usage limit; what they had (46 functions newly reached) is on
  the branches `play-1` and `play-2`, not merged.

## Round 9 (2026-12-16)

Twelve writers on Opus with 30 functions each (Fable agents avoided at Daniel's
request), reviews on Opus, two Opus agents steering the game for recorded play.
Merged in two steps: ten batches (1,422), then the last two: 1,479 of 8,308, from 1,134.

- **Left out:** functions whose calls do nothing (a list always empty, a value always
  set), and five addresses that are case blocks of a jump-table switch, not functions
  (80134978, 80134A00, 80134A30, 801B617C, 801B623C, 80134990, 801349A0, 80134A20).
  Case blocks listed in rounds 7 and 8 (80134980, 80134988, 80134998, 801349E0,
  801349F0, 80134A38, 80134A4C) behave right and stay listed for now.
- **A gap in the test tool, found by the merge:** three functions merged in earlier
  rounds came out as "never called" in every run. Their only callers had become native
  this round and are called so rarely that every call is compared, and calls made
  inside a comparison are not sampled. `tools/difftest.py` now tests such functions
  again with nothing else under test (repeated: one was two callers deep).
- **Reviews:** no behaviour fault in eleven of the twelve batches. In batch c a reviewer
  found 80116BB4 leaving the second half of f0 wrong (the test does not compare it);
  fixed before its merge.
- **Recorded play:** six runs became nine (the title menu's Options, the pause menu
  with quitting to the title, the second map's cutscenes and a walk); 4,984 functions
  were called before them. A play agent reports that in the second map the camera
  stays where the last cutscene left it and does not follow Rayman: to be compared
  with Dolphin.
- 80190428, held back in round 8, is listed: its original saves r31 in its frame and
  the game later copies a byte of that word; the native writes the saved word too.

## Round 10 (2026-12-16)

Twelve writers on Opus with 30 functions each, reviews on Opus. For the first time a
third of each batch calls game functions that are not native (`g_call`): the functions
that call nothing new are running out (236 were left). 332 written, 281 merged: 1,760
of 8,308, from 1,479.

- **Held back: 51 functions whose callee can switch threads.** Reviews of batches a, k
  and l found wrappers of the OS's mutex and semaphore functions, and callees that reach
  them several calls down. `g_call` runs a callee to its return with no interrupt taken;
  a thread switch inside it would leave the native caller on another thread's registers
  (`src/guest/guest.h` forbade it; nothing checked it). `tools/g_call_check.py` now
  follows every `g_call` target's direct calls to the OS's thread switch (800C49C0) or
  to a call through a pointer, and the merge fails if a listed native has one. 34 call
  targets of this round did; the functions that call them stay in the source, not
  listed, until guest threads get host stacks of their own.
- **Left out by the writers (28):** calls that all reach hardware (the test cannot
  compare them), calls that do nothing, and seven whose stores at start-up the test did
  not compare: the test took the 64 KB below the stack pointer as dead, and at start-up
  that reached into `.bss`. It now stops at the end of the running thread's stack (or
  of the first stack, before the OS has threads), and its result line counts the calls
  it could not compare.
- **The whole-run comparison found two faults the test cannot see.** With all of the
  round in, the game took 6,682 more instructions by frame 8000: 80195C48 did not build
  its frame, so its callees' frames, and what they leave in the stack, fell elsewhere,
  and game code later read one of those words. 800347B0 left 30 bytes of game data
  different: its original's float conversion leaves four words in its frame that the
  game later copies. Both now build their frames as the originals do. The stand-ins of
  the reference run now put back the return address the plain game saves in the
  caller's frame.
- **Reviews:** one charge fault on a path no call took (8015A618, held back in any case),
  comment corrections; no other behaviour fault.

## Round 11 (2026-12-20)

Twelve writers on Opus with 25 functions each, reviews on Opus. Most of the batch (253
of 300) calls game functions that are not native. 274 written, 272 merged: 2,032 of
8,308, from 1,760.

- **Screened before writing.** The walk of `tools/g_call_check.py` was run over the
  candidates first: of 1,662 functions of up to 200 instructions called in a recorded
  run, 968 have a callee that can switch threads and 273 one that calls through a
  pointer. 421 could be written; 300 went into batches, about 80 wait. What is left
  after that needs guest threads with host stacks of their own, or more recorded play.
  No function of this round was held back for a thread switch.
- **Frames.** New rule: a native that calls others builds its original's stack frame
  around its calls (back chain, return address, saved registers in their slots, r1
  lowered, r14-r31 as the original has them during each call), so that callees' frames
  fall where the original's do. Every review checked the frames instruction by
  instruction; none was wrong.
- **The whole-run comparison found one byte.** A record at 803B5FB5 held 0xFF where the
  reference has 0x80: the top byte of a return address, copied by the game out of dead
  stack. A callee run by `g_call` gets an end marker (0xFFFFFFF0) as its return address
  and saves it in the caller's frame, which now sits where the original's does. Found in
  seconds by halving `--native-range` at frame 2500 (801C7E78, a static initialiser).
  Fixed in the runtime, for every native at once: `g_call` puts back the address the
  original has there (the one after its `bl`, found in the original's code) in the frame
  and in registers. Two reviewers had named this before the comparison ran.
- **Left out by the writers (26):** 13 whose calls all reach hardware, 13 whose calls
  in the recorded runs do nothing. **Held back at the merge (2):** 8018E378 and
  8004CC1C, read against the original and found right, but every compared call returns
  0 and writes nothing. The seven functions left out in round 10 for the start-up
  window of the test are in (the test compares their stores now).
- **Reviews:** no behaviour fault in 274 functions. Comment corrections (one in a round
  10 file: 80075F08 takes three pointers, not a size), one shift written so that it is
  defined for every input, two argument registers set as the original sets them.
- **Tools:** `tools/disasm.py` shows addresses taken in the small-data areas
  (`addi rX, r13, offset`); a writer had worked three of them out wrongly by hand.

## Round 12 (2026-12-20 to 2026-12-22)

No new functions: the round made what was there exact, after two changes to the runtime
(decision 0005: a native function's callee may make its thread sleep or switch to
another, and interrupts are taken inside the calls a native function makes). 2,082 of
8,308, from 2,032.

- **The 51 functions held back in round 10 came back, 50 of them.** One (80093E58) does
  nothing in the recorded runs and stays unlisted. Three (80133F20, 80133F78, 80135810)
  first stopped the game: code under them waits for an interrupt in a loop of three
  instructions, and no interrupt was taken inside a native function. That is what
  brought the second runtime change forward; with it they are listed.
- **The test learned to compare the stack** (`tools/difftest.py`, the default now): for
  a function whose original calls others, everything written below the caller's stack
  pointer. Until then a frame was checked by a reviewer's reading alone. Round 11's
  250 functions, written to the frame rule but never tested on it, passed at once but
  for four, all for one reason (a callee called from two places: `g_call_from`).
- **498 functions of rounds 3 to 10 failed it** and got their frames: eleven writers on
  Opus with about 50 each, each batch reviewed. No review found a fault. Writers were
  told to change nothing but the frame; where a function's shape had to change (early
  returns that now restore registers), the reviewer read every path again.
- **Why it mattered.** A run nobody had compared before (the pause menu, frame 7000)
  differed in 84 bytes outside dead stack, with the old build too: addresses of
  temporaries that the game itself leaks into display lists. Two matrix functions of
  rounds 6 and 7 that built no frame, harmless apart, changed them together. Found by
  halving `--native-range` twice (a pair needs both ends). Twelve of the twenty bytes
  the comparison had carried as "known" since round 8 went away with the frames.
- **A new check at every merge:** `tools/native_runs.py` plays each recorded run to its
  end with the native functions. A function that makes the game stand still passes its
  own test and stops the whole-run comparison without a word; this names it.
- **Tools:** `build/rayman3 --log-threads`, `--long-calls N`; `g_call_check.py` reports
  instead of failing.

## Rounds 13 and 14 (2026-12-21 to 2026-12-22)

The first rounds of functions that sit above code which can make their thread sleep
or switch (decision 0005 made them possible). 3,001 of 8,308, from 2,082: 919 new.

- **Thirty-two writers at once**, on Opus, each in its own working copy: sixteen with
  40 functions of up to 60 instructions (round 13), sixteen with 25 of 30 to 120
  (round 14). Each batch got its own reviewer, who read every function against the
  original on every path, with the points of that batch named in its brief.
- **919 of 1,040 are listed.** 111 the writers left out: most reach hardware in every
  call (graphics, disc and menu code: one batch lost 17 of 40), the rest sleep in
  every call or do nothing in the recorded runs. Ten more were unlisted at the merge,
  their code kept with a note: nine whose compared calls do nothing or take only a
  trivial exit while the real work is never compared, and one (`8008BFD4`) whose own
  loop would hold interrupts for most of a frame.
- **What the reviews found**, all of it where no test could: on paths the recorded runs
  never take, or in state the test does not compare.
  - Fifteen functions call a function with a variable argument list (sprintf, OSReport,
    OSPanic) and did not clear the condition-register bit the original clears before
    it. In one (`80027054`) the caller can arrive with the bit set. The runtime got
    `g_set_cr_bit`, and `tools/cr_check.py` now finds every such place.
  - Three functions charged one instruction too few on an untested path; four left a
    wrong value in r3 on untested exits.
  - Four functions copied a loop the original never leaves. In native code that would
    hang the host with nothing said; the runtime got `g_dead_end`.
- **What the whole-run comparison found.** With everything merged the two runs were
  2,000 instructions apart at frame 8000. Halving `--native-range` showed that 840 of
  the new functions left the run exactly as it was, and three of the first batch
  changed it only together: one calls the allocator (which can switch threads) and
  then another whose original uses a float register. The float-register trap was then
  taken inside a call from native code, and that call put the clock back when it
  returned, dropping the trap handler's time (decision 0005, "The float-register trap
  inside such a call"). The functions were right; the runtime was not. No function test
  can show this: it is what the whole-run comparison is for.
- **Checked before merging:** every function that got a change at the merge was tested
  again in the main working copy (seven sets, all passing), and `801C08E8`, whose
  real work had run only inside another function's test, was tested alone.
- **What the function test over everything found.** With 3,001 functions under test in
  one run, four were left with no call the run could judge: a call made inside another
  function's compared call is not compared in its own right, and what remained of
  theirs wrote nothing, reached hardware or slept. Two of the four were written many
  rounds ago. Each passes when tested alone, and `tools/difftest.py` now does that by
  itself: such functions are tested again with nothing else under test.
- **The gate, on a fresh build:** the three whole-run comparisons end at the same
  instruction in both runs (2 bytes unexplained in each, both known); all nine
  recorded runs play to their end with the native functions and with their stand-ins,
  no call running longer than one step of the clock without an interrupt; 3,001 pass
  the function test in both samplings; the project's five tests pass.
- **For the next round:** screen out functions that reach hardware in every call before
  handing out batches; `tools/blocks.py` should show branches into the middle of a
  block and what loop helpers charge (three writers had to read the generated code);
  the test's result line should say when every sampled call wrote only the frame.

## The test inside a run (2026-12-15)

Round 2 ran three times slower than round 1: five writers testing at once kept the Mac
at a load of 35. The test cost 150 seconds of processor time a function, most of it in
starting the game 80 times and writing a 25 MB state each time. `build/rayman3
--difftest` now does the comparison inside one run of the game (`src/runtime/guest.c`):
132 functions in 47 seconds, from about five and a half processor-hours. It compares
the same things; planted faults of every kind it compares were caught (a wrong result,
a wrong written value, a write too many, a write too few, half a float result, a wrong
game time); and the run is unchanged by it. The old method stays as `--slow`.

## Why

8,306 of the game's 8,308 functions are still recompiled. Each has an automatic
pass/fail test that needs only the Mac, and they are independent of each other: this is
the part of the project that parallel work shortens. The Vita work is the opposite (one
console, hard diagnosis) and stays serial.

## Costs and risks

- Tokens: several agents at once.
- A subagent's report reads as confident when it is wrong. Hence point 4.
- Functions that call nothing are the easy ones; the rate will fall as the remaining
  ones get larger and depend on data structures nobody has named yet.
- Clean room (rule 3) applies to subagents exactly as to the main session, and is
  stated in every brief.
