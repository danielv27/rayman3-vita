# Native functions: how one is added

Rule 4: no native function is merged until it passes its differential test against the
recompiled original. This is the routine.

1. **Read the original.** `local/venv/bin/python tools/disasm.py ADDRESS` prints it;
   `build/rayman3 --trace-frame N` shows how it is called during frame N.
2. **Write it** in `src/native/`, as `void Name(void)`. Arguments come from `G_ARG(n)`
   (and `g_fpr`), the result goes back with `G_RETURN`, and guest memory is reached only
   through `guest/guest.h` (`g_read32`, `g_write16`, ...). Guest pointers stay 32-bit
   addresses (rule 8). Say in a comment what the function does and what is still
   unknown about its data.
3. **Charge its time.** Guest time in the reference build is counted in executed
   instructions, and native code executes none. Call `g_charge(n)` with the number the
   original runs on the same path (one amount per path through the function; the test
   prints what the original took, so a first guess is corrected in one run). An
   instruction counts as 1 except those listed in `instruction_cycles` in
   `local/tools/DolRecomp/src/backend/c_cfg.c`, which is the rule the reference uses:
   `mulli` 3; `mullw`, `mulhw`, `mulhwu` 5; `divw`, `divwu` 40; `fdivs` 17; `fdiv` 31;
   `mtspr` (so `mtctr`, `mtlr`) 2; `lmw`, `stmw` 11; `dcbz` 5. Time is charged a block
   at a time, and the last word is the generated code: the `ctx->downcount -= N` lines
   for the function in `gen/dolrecomp/generated/chunks/`. Some loops are moved into a
   helper (`loop_XXXXXXXX`) and charged less per pass than their instructions add up to
   (the branch back, or the test, is not charged again). `python3 tools/blocks.py
   ADDRESS` prints the charge of every block of a function from those lines, and with
   `--callers` every direct call of it. Read them for any path
   the test did not take: the test cannot correct a charge it never sees. Without
   it the game with native functions drifts away from the game without: disc reads and
   interrupts land on other frames.
4. **List it** in `src/native/natives.def`: `NATIVE(0x8xxxxxxx, Name, VOID|INT|FLOAT)`.
   Every `.c` file in `src/native/` is built; run `cmake build` once after adding a
   file. From then on the game runs the native version.
5. **Test it:** `python3 tools/difftest.py Name` (or no name, for every function; either
   way the game is run once for each recorded run in `tests/inputs/runs.txt`, side by
   side, about a minute and a half; `--input SCRIPT` uses one run alone and is quicker).
   A function passes when at least one run compares calls of it and none finds a
   difference. A function called only by native functions that are themselves compared
   on every call (rarely called ones are) runs only inside their comparison, where calls
   are not sampled; the tool tests such functions again with nothing else under test,
   and repeats that while it finds more. At sampled calls the game stops,
   runs the original and the native version from the same state and compares them: they
   must agree on the return value, on which bytes of RAM they wrote and with what
   values, on the registers a function must preserve, and on the game time taken. The
   game then goes on with the original's outcome, so testing does not change the run
   (checked: the state at frame 8000 is the same byte for byte with and without it). A write that stores the value
   already there still counts: writes are recorded, not inferred from what changed.
   For a function whose original calls others, the test also compares what is written
   to the stack below the caller's stack pointer, which is the function's own frame and
   its callees' frames ("The stack frame", below; `--no-stack` leaves that out, as
   before round 12).
6. **Count it:** `python3 tools/difftest.py --write-progress` rewrites
   `docs/PROGRESS.md` when every function passes. `ctest` runs the same tests with fewer samples
   (`native_functions`).
7. **Look at the whole run** now and then: `python3 tools/native_runs.py` plays every
   recorded run to its end with the native functions (a function that makes the game
   stand still is found here and nowhere else), and `python3 tools/native_run_diff.py` plays the
   scripted game with and without the native functions and compares the two machines
   at the same frame. It covers every call and every path the run takes, not a sample,
   but it is not exact, and what it shows has to be read (below).

### Reading the whole-run comparison

`tools/native_run_diff.py` compares the game with native functions against a run in
which each of those functions is replaced by its recompiled original run in one piece
(`build/rayman3 --atomic-natives`): the same functions, taking no interrupt in their own
code in both, and taking them at the same places inside what they call. Since
2026-12-15 the two keep the same clock: **with 3,001 functions both runs reach frame
8000 after the same number of instructions, and 34 bytes of memory differ** (at frame
19000 of the second-map run, `--input tests/inputs/second_map_random.txt --frame
19000`: the same count, 88 bytes; at frame 7000 of `pause_menu_quit.txt`: 28). Before
round 12 gave every function that calls others its frame, it was 514 and 1,890. A
stand-in puts back in its caller's frame the return address the plain game
saves there (run from native code, the original would save the call's end marker). The
tool walks the game's threads and says which differing areas are dead stack or a
waiting thread's saved scratch registers; 2 bytes are neither, in all three runs
(80275734 and 803B5999). It also knows the record of a thread the game keeps in its own
data and cancels (805CBB20, made by 80167A3C): a cancelled thread is off the list of
threads, and the scratch registers last saved in its record differ like any other
thread's (12 bytes; until round 13 they were counted with the unexplained ones). What
may differ, and nothing else:

- the stack below the stack pointer, and what callees leave there after a native
  function's own frame is gone (a few bytes now);
- the end marker of a call that is open at the compared moment (a thread that is asleep
  inside a native function): `g_call` runs the callee with a marker as its return
  address, the stand-in is itself run with one, so each run has the marker where the
  other has a return address. The tool names these words;
- scratch registers saved with a thread (a byte of a condition register, f1);
- a byte the game itself copies out of such dead stack: it stores small records with
  padding it never set (a single byte at 803B5999 now; until round 12 also 803B61B5 and
  803B6215; in the
  reference they are bytes a callee's frame left behind, the top of a return address
  or of a marker a function keeps in its frame). When a new function brings in such a
  byte, the native can write the word its original leaves in its frame (80190428 writes
  its saved r31): find which word by writing the frame's words one at a time. A native
  that calls other functions may need its whole frame as the original has it, so that
  the callees' frames, and what they leave, fall where the original's do (round 10:
  80195C48 changed a run by 6,682 instructions until it built its 0x10-byte frame, with
  r31 as the original has it during the calls; 800347B0 brought 30 bytes until it wrote
  the four words its float conversion leaves in its frame). Since round 11 every native
  that calls others builds its frame. The callee of a `g_call` runs with an end marker
  as its return address, and one that saves its link register would leave the marker in
  the caller's frame: `g_call` puts back what the original has there, the address after
  its `bl` (found in the original's code), or the function's own return address when the
  native has not lowered the stack pointer (round 11: a static initialiser, 801C7E78,
  brought the marker's top byte into a record at 803B5FB5). To find which native: the
  `--native-range FIRST,COUNT` option, halving the range; a difference that is already
  there early is found in seconds with a small `--frame` (2500 is the first that works
  with the first-level run).

Anything else is a fault to find: a different instruction count means some call took
another time than the original (a wrong `g_charge` on a path no sample took), a
difference in game data means a wrong value. It need not be a value the function
writes: in round 7 a function's test passed on every call, and 32 table entries
elsewhere differed, because code that runs later reads a float register this function
happens to leave behind (see "Known limits", scratch registers). To find it:

- `--native-range FIRST,COUNT` installs only part of `natives.def`: halve the range
  until one function brings the difference in, then halve the other side to find
  whether it needs a partner.
- `build/rayman3 ... --difftest NAME --difftest-every 1 --difftest-samples 100000000`
  compares every call of one function in the run.
- `--frame N` shows when a difference begins; `build/call-counts.txt` when the function
  is called.

`--plain` compares with the recompiled game as it is, where interrupts land inside
these functions. That differs widely and is not a test: the game measures time, its
animation follows, and two recompiled runs that differ only in when interrupts land
already differ in thousands of words of the heap.

What it took to make the comparison exact (each was first a difference that looked like
a fault): calls made by native functions run inside the caller's slice
(`call_guest_inside`); the OS's float-register trap is taken by native code where the
original takes it (`need_float_registers`, on entry of every native function whose
original has a float instruction, and before any float register is read or set); a
thread that sleeps or is switched away from inside a native function leaves, and comes
back, at the same instruction and the same moment on the clock in both runs (the slice
ends at the OS function where it leaves and at the one that loads it again:
`src/runtime/guest.c`, "Host stacks").

## Getting a function exact

What the first thirty functions taught (the pilot of decision 0004):

- **Globals and constants.** r13 = `805DEF80` and r2 = `805E19E0` for the whole run
  (`docs/BINARY.md`). `tools/disasm.py` prints the address behind every r13- and
  r2-relative access, and for r2, where the constants are, the value.
- **Width and sign.** `lbz`/`lhz` zero-extend; `lha`, `extsb`, `extsh` sign-extend;
  `stb`/`sth` store the low bits. A write that stores the value already there is still
  a write; a write the original does not make is a failure.
- **Order.** Keep the original's order of reads and writes (a copy that reads two words
  before it writes two behaves differently on overlapping memory from one that goes
  word by word).
- **Floats in memory** are 32 bits, big-endian: move the bits (`g_read32`/`g_write32`),
  convert with `memcpy`, never by a numeric cast. A single loaded and stored again
  (`lfs` then `stfs`) is a 32-bit copy.
- **Float arithmetic.** `fadds`/`fsubs`/`fmuls`/`fdivs` round to single once
  (`g_single`, which also applies the game's non-IEEE mode; see "Known limits");
  `fmadds`/`fmsubs`/`fnmadds`/`fnmsubs` are fused (one rounding): `g_fmadds`,
  `g_fmsubs`, `g_fnmadds`, `g_fnmsubs` in `guest/guest.h`. Do not write the negated ones
  as `-fmaf(...)`: the compiler may merge the minus into the operation, and the result
  then differs in the sign of a zero (found in round 4 on one call in thousands). The
  other way round, a product and a sum that are two instructions in the original stay
  two operations: the build switches the compiler's merging off (`-ffp-contract=off`).
  On this CPU the
  second factor of a single-precision multiply is first rounded to 25 bits; the
  reference does the same (`force_25_bit` in DolRecomp's `cpu.c`). That changes nothing
  when the factor is a single already, which is the usual case; a factor that is a
  double-precision result needs the same rounding in native code.
- **Storing a register as a single** (`stfs` of an argument or a double result) picks
  bits out of the double; it does not round. See `store_single_bits` in
  `src/native/float_matrix_vector.c`.
- **Returning a float.** A result that the original leaves by `lfs` or by single-precision
  arithmetic goes back with `g_set_fpr_single(1, value)`: this CPU keeps a second copy of
  a single in the register's other half, and the test compares both halves of f1.
- **Float registers left behind** (since round 7, every one the original writes, not
  only f1: code that runs later was found reading them). `lfs` and single-precision
  arithmetic set both halves; `lfd`, `fmr`, `fctiwz` and double arithmetic set the first
  half only, so a register that `lfs` loaded and `fctiwz` then rewrote keeps the loaded
  single in its second half: `g_set_fpr_single(N, loaded)` first, then
  `g_set_fpr(N, result)` (`Float70ToHalf_80116BB4`). A value loaded from memory is
  widened bit-exactly (a signalling NaN stays signalling), never by a plain cast.
- **What the test compares.** r3 only for `INT`, f1 only for `FLOAT`. "up to 0 bytes"
  in a result line means the function wrote no memory and passed on its return value.
- **What the test does not tell.** Which branches the sampled calls took. The instruction
  result line lists the path lengths the sampled calls had and how many calls had each:
  a path whose length is not listed was not run. Such paths rest on reading the code, so read every
  branch against the disassembly, and say in the report which ones no call covered.

Not compared: the stack below the caller's stack pointer (dead after the return; native
code keeps its locals on the host stack), and the registers a function may clobber.
"Below the stack pointer" is the 64 KB under it, but never past the end of the stack
it is in: the running thread's, or at start-up, before the OS has threads, the one that
sits on the DOL's `.bss`. Until round 10 the 64 KB reached into `.bss` at start-up and
stores there went uncompared.

A float tolerance, if a function ever needs one, is written next to its entry in
`natives.def` and in the function's comment (rule 4). None so far: results are bit-exact.

`build/rayman3 --no-native` runs everything recompiled. That is the reference, and what
`tools/oracle/funcdiff.py` checks against Dolphin.

## A function that calls other functions

A native function calls another game function with `g_call(ADDRESS)`: arguments first,
into the registers the callee reads (`g_set_gpr(3, ...)`, `g_set_fpr(1, ...)`), the
result afterwards from `g_gpr(3)` or `g_fpr(1)`. `g_call` runs the callee's native
version if it has one and the recompiled one otherwise; under the differential test
the callee is always the recompiled one, so a caller is tested on its own.

`src/native/cursor_step_test.c` is the example. The test's "instructions in the
original" and path lengths for such a function include the callee's time.

- **Arguments and results as the original has them.** Pass what the original passes,
  in the same registers, and nothing more: a callee may read a register the original
  caller happened to leave set (r4 still holding the caller's own second argument is
  common). When in doubt, set every argument register the original sets before the
  call and leave the others alone.
- **Order.** Calls, reads and writes in the original's order: a callee may read what
  the caller has just written, or write what the caller reads next. Read a value again
  after a call if the original reads it again.
- **Time.** Charge the caller's own instructions only, by block, as the generated code
  does (`ctx->downcount -= N` in `gen/dolrecomp/generated/chunks/`); the callee passes
  its own time. The block with the `bl` is charged before the call.
  The generated code is the reference, and `tools/blocks.py` shows it in all cases but
  three, each met in rounds 13 and 14:
  - A lone `b` is a block of its own and costs 1 (`b` to the common exit after a chain
    of tests), and so does a one-instruction block at a branch target. Reviews found
    such a 1 missing in three functions of round 14 (`801225EC`, `801038A4`,
    `8010B7C4`), each on a path no recorded run takes: count every path block by block.
  - A branch that lands in the middle of a block, or in another chunk of the generated
    code, is charged what the label there charges, which may be nothing (`8006F904`:
    0 where the block list suggests 3; the jumps from `80137818` to `80137948` in the
    next chunk pass an epilogue that is not charged). `blocks.py` lists blocks by
    their start and does not show this: read the chunk for such a branch.
  - A loop the generator moved into a helper (`loop_8012EAD8` and the like) charges
    its entry test once and then a small fixed amount per further pass (1 or 2), not
    the body's instruction count. Read the helper.
- **The stack frame** (`stwu r1`, the saved link register, saved registers). A function
  that calls nothing builds none: its frame is below the caller's stack pointer, or in
  the link-register slot the test leaves out, and registers the original saves and
  restores (r14-r31) are simply not touched. A function that calls others builds the
  original's frame around its calls (since round 11): the back chain at the frame's
  address, the return address (`g_lr()`) at the caller's sp + 4, each saved register in
  its slot, r1 at the frame during the calls, every callee-saved register the original
  changes holding during a call what the original has in it, and any other word the
  original writes into its frame; r1 and the registers are put back on every path
  (`StoreWordBehindViaHelpers_80195C48`). The callees' frames, and what they leave in
  the stack below, then fall where the original's do, and game code does read such
  words ("Reading the whole-run comparison"). The test checks it (since 2026-12-20;
  `build/rayman3 --difftest-stack`): for a function whose original has a call in it, nothing below the
  stack pointer is left out of the comparison, nor the link-register slot, so a missing
  back chain, a register saved in the wrong slot or holding the wrong value during a
  call, or a callee's frame at another address, all fail ("N bytes the original wrote,
  native did not", with the address). A temporary in the frame whose address goes to a
  callee is written at the original's address in the same way
  (`Vec3TimesMatrix3x3_Safe_800778A8`).
  Two things the stack comparison shows that are not the frame itself. A callee saves its return
  address in this function's frame; `g_call` puts there what the original has, the
  address after its `bl`, found by searching the original's code onwards from the last
  call it had to look up (a callee that saves no return address is not looked up, and
  does not move the search on). Where the original calls one function from more than
  one place (two branches, or a second call further on with only such callees between)
  the search can take the wrong one: say which with `g_call_from(ADDRESS, SITE)`, SITE
  being the address of the `bl`, or of the `b` for a jump at the end (one or two
  differing bytes at the frame + 6 or + 7 are this;
  `ThroughTemporaryIfAliased_80077F68`). When in doubt, name the site of every call of
  that callee.
  And a callee that saves the whole condition register saves the fields this function's
  own compares set, which native code does not set: none has been met in 2,082
  functions.
  **Round 12 gave the functions written before round 11 their frames** (2026-12-20 to
  22): 498 of rounds 3 to 10 that call others failed the stack comparison, and four of
  round 11's 250 (written to the rule, never tested on it; all four for the two-places
  reason). They had passed the test without it, and the whole-run comparison at its two
  usual frames; but the leftovers were real: at frame 7000 of the pause-menu run, a
  temporary's address that the game writes into a display list as an ambient colour (a
  mistake of the game's own: it passes the colour's address where the colour is wanted)
  differed between the two runs, because `Vec3TimesMatrix4x4Point_Safe_80077764` and
  `Vec3TimesMatrix4x4Point_800777B0` left the stack below them as it was. Twelve of the
  twenty bytes the whole-run comparison used to list as known turned out to be the same
  thing. The stack comparison is the test's default since.
- **A jump to another function at the end** (`b` instead of `bl`, a tail call) is a call
  whose result is returned as it comes.
- **A call with a variable argument list** (sprintf, OSReport and the like): the original
  clears or sets bit 6 of the condition register just before it (`crclr 6`: no float
  arguments; `crset 6`: some), and the callee's first instructions store f1-f8 into its
  frame, or skip that, by the bit. Do the same with `g_set_cr_bit(6, false)` (or `true`)
  just before the `g_call`: otherwise the callee writes 64 bytes of stack the original
  leaves alone, takes eight more instructions, and may take the float-register trap,
  whenever the bit happens to be set on entry. No sampled call showed it in round 13;
  three reviews did. `tools/cr_check.py` lists every native function whose original has
  such an instruction and says `MISS` where the native has no `g_set_cr_bit` for it
  (every such function so far was written in rounds 13 and 14; none before).
- **Argument registers and the result register, exactly.** Set r3-r10 at a call as the
  original has them, also where the callee does not read one (a `lis` left in r4 or r5
  while an address was built, a list word in r5): a callee that is still the original
  may store it. And leave in r3 what the original leaves on every exit, also where no
  caller reads it: an update-form load or store (`lfsu`, `lwzu`, `stwu`) changes its
  base register, a division by a constant leaves its sign correction in a register, an
  inlined list unlink leaves a list word. Reviews found r3 wrong on six exits of four
  functions in round 14 (`8005A474`, `801720F0`, `80168E60`, `8003F220`), all on paths
  no recorded run takes.
- **A dead end.** Where the original branches to itself for ever (after it has reported
  a fatal error, or on a state it never leaves), the native calls `g_dead_end(pc)` with
  the loop's address and returns. A loop in native code would hang the host with nothing
  said: no interrupt is taken in a native function's own code and the run loop's limits
  are not reached. `g_dead_end` names the place and ends the run. Four functions have
  one (`8013CA3C`, `8013CC18`, `8013CE88`, `8006CEF4`); no recorded run reaches any.
- **Bytes of the frame that the original never wrote.** Some originals copy words of
  their own frame into an object without having written them (`801BF654`, `801C87E8`,
  `801AC234`): what is copied is what earlier calls left on the stack. The native reads
  the same addresses at the same moment, and gets the same bytes because every native
  function builds the original's frame (the stack comparison checks it).
- **Copies.** Where several originals are the same code but for the functions they call
  and a few constants (the tree functions `8018C...` in round 14: twelve copies of
  four), write each native out in full, by hand or generated from one of them. A shared
  helper that takes the call target as a parameter makes `tools/g_call_check.py` say
  `variable`. A reviewer compares each copy with its own original, not with the one it
  was generated from.
- **An argument on the stack.** A callee may read from its caller's frame (`8002CA7C`
  reads a byte at its r1 + 0x1B, inside the caller's frame): write it at the original's
  address and give the callee r1 as the original has it, as for a temporary.
- **A callee that makes the thread sleep, or switches to another** (allowed since
  2026-12-20; until then such a native was written and kept unlisted). `g_call` runs the
  callee to its return with no interrupt taken. Every switch the game's OS makes outside
  an interrupt goes through `800C49C0` (reached from OSSleepThread, OSWakeupThread, the
  semaphore and mutex functions, VIWaitForRetrace, GXDrawDone). When the calling thread
  leaves there, the run loop lets the machine and the other threads run, interrupts and
  all, on a host stack of their own where they need one, and the call returns when the
  thread is running again and the callee has finished (`src/runtime/guest.c`, "Host
  stacks"; `build/rayman3 --log-threads` logs each time it happens). The native function
  looks the same as any other, but two rules that were about the comparison now decide
  what the game does:
  - **the frame, exactly as the original has it** (above). While the thread is away its
    stack is live: the OS has saved its stack pointer, the idle loop and interrupt
    handlers run right below it, and the whole-run comparison sees every word;
  - **each block's time charged before the call that ends it**, never added up at the
    end: the other threads and the machine read the clock while this one is away.

  The differential test cannot run such a call twice (other threads run in it, and the
  machine moves). A sampled call in which the thread leaves is run once, as the
  original, and counted: "in N more calls the thread slept or gave way to another, and
  they were not compared". The function's other calls are compared as usual. A function
  whose thread leaves in every sampled call fails ("not comparable in a run") and stays
  unlisted, until the test can compare the part before the thread leaves (not built
  yet). If the native version makes the thread leave where the original did not, that
  is a failure. The whole-run comparison covers these calls like any others.
  `tools/g_call_check.py` lists the calls that can switch (`switch`: a chain of direct
  calls reaches `800C49C0`; `pointer`: a callee calls through a pointer, so it cannot be
  ruled out). It reads the source a line at a time: give `g_call` an address or a named
  constant, on one line; a target passed through a helper's parameter, a struct field
  or a call that spans two lines is reported as `variable` (and a call inside a helper
  may be listed under the wrong function's name).
  **Interrupts are taken inside the calls** (since 2026-12-22). Code under a native
  function may wait, with interrupts on, for something only an interrupt handler does,
  without putting its thread to sleep: the game waits so for sound data to reach audio
  memory (three instructions at 80026F58 that spin until a byte is cleared). With no
  interrupt taken inside a native function the game stood still there: three of the 51
  functions brought back in round 12 (80133F20, 80133F78, 80135810, which call into
  the code that runs the objects' scripts) stopped the first-level run at frame 1935.
  Now the machine is asked what is due, and interrupts are delivered, each time the
  clock has passed a multiple of 131,072 instructions (a quarter of a millisecond of
  the game's time) while a callee runs: at the next function entry, or where a loop
  that calls nothing next checks. Never in the native function's own code, which takes
  no time; so a function with a waiting loop of its own cannot be native yet.
  `tools/native_runs.py` is the check: it plays every recorded run to its end with the
  native functions, fails a run that does not get there (the runtime stops a call after
  2,000,000,000 instructions and says which native function made it and where the game
  was), and lists the native functions with a call longer than a million instructions
  with no interrupt taken. It is part of every merge.
  How often a thread leaves, in the nine recorded runs with nothing native above it yet:
  three to eight times a frame the scheduler loads the thread it has just left (it
  slept and was woken with nothing else ready, as the frame loop does waiting for the
  retrace or the graphics processor, or it gave way and nothing else was waiting); the
  OS goes from one thread to another about 30 times in 1,000 frames. 174 functions are
  on the stack at one or the other, 8 of them among the 61 that were written and kept
  unlisted.
- **Which branch a call took** cannot be read from the path lengths when they include a
  callee's time. While working, a temporary `fprintf(stderr, ...)` in the native (removed
  before the commit) shows it; `tools/difftest.py` does not pass the game's output on,
  so run `build/rayman3 --input SCRIPT --frames N` itself for that.

## Writing a batch

For a subagent given a list of functions (`build/batch.txt` in its working copy).

- Work only in the working copy named in the brief; `local` and `gen` in it are links
  to shared data and read-only. The repository above it is another session's.
- Off limits: `tools/oracle/`, `tools/vita/`, `tests/oracle_*.py`, `ctest`, Dolphin,
  `tools/difftest.py --write-progress`.
- Change nothing outside `src/native/`. There: new `.c` files, whose names end with the
  suffix the brief gives (two batches must not create a file of one name), and new
  lines in `natives.def`. Existing `.c` files are not edited; a function that belongs
  in one goes into a new file, and the report says so. A function whose name only says
  what it reads gets its address as a suffix (`GetField24_8007D8E8`).
- Rule 3 of `CLAUDE.md` (clean room) binds a subagent as anyone: knowledge comes from
  disassembling this binary and from public documentation only. Rule 1: no disassembly
  listings and no recompiled C in any file (a comment that says what code does is fine).
- For each function: the routine at the top of this file. Comments say what the
  function does, its arguments and result, and what is not known about its data; where
  they name callers, they say whether those are all callers or the ones seen in the
  scripted run.
- Test all functions of the batch together and often: `python3 tools/difftest.py
  --build build/rayman3 Name1 Name2 ...` takes a minute or two. (In zsh a variable
  holding several names is one argument: write `${=NAMES}`. On macOS, `sed` does not
  take `\|` in a pattern.) With `--every 1` the test takes the first 400 calls after
  `--from-frame`, so a rare path is found with a larger `--every` over a long range,
  or several narrow ranges; `--every 1 --samples 100000` compares every call there is,
  and the number of calls it reports then equals the batch list's. A range that has
  no call of a function says "never called in this run" for it: that is the range, not
  a fault. The path lengths in a result line include the time of the functions called,
  and two paths of one length cannot be told apart by them. With several runs the line
  is that of the run with the most calls; `--input` shows another run's, and prints
  FAIL for a function that run never calls, which is no fault. Write the output to a
  file in the scratch folder the brief names, and read all of it. With many agents on
  one machine a test of all nine runs takes minutes: compare every call one run at a
  time (`--input`), not in all runs at once. A function tested together with a native
  caller of the same batch is compared only where recompiled code calls it (test it
  alone to see all its calls), and the batch list's call counts include a function's
  calls of itself, which the test does not compare.
- A function that is never called in the run, or shows nothing (try other frame ranges
  with `--from-frame`/`--to-frame`), or still fails after three real attempts, is taken
  out again (no line in `natives.def`, no code) and reported. So is one whose every
  call reaches hardware ("every sampled call reaches hardware registers"), and one whose
  compared calls all do nothing while the others were not compared (the result line
  says how many calls reached hardware and were not compared). The test is never
  loosened or bypassed.
- Before the commit: `local/venv/bin/python tools/g_call_check.py` on the batch's files.
  A native with a `switch` or `pointer` call is named in the report (its frame and where
  it charges its time are what the review reads first); a `variable` call is rewritten
  so that the tool can follow it. And `local/venv/bin/python tools/cr_check.py`: no line
  may say `MISS`.
- A function that the batch's other functions call is not compared in its own right
  while its caller's call is being compared. Where a function's own lines show only a
  trivial path (an "already built" exit) and its real work runs inside another
  function of the batch, test it alone: `tools/difftest.py NAME` (`801C08E8` in round
  13: 78 trivial calls in the batch's test, its one building call compared when alone).
- No disassembly listing is written to any file, in the working copy or outside it.
- Every command runs in the foreground. No background jobs, and no waiting loops on
  `pgrep -f` (such a loop matches its own command line and never ends).
- At the end: one more test of everything, the output kept; one commit on the batch's
  branch (`git add src/native && git commit`), not pushed, not merged.
- The report, as plain text: a table with a row per function (address, name, file,
  VOID/INT/FLOAT, what it does in one line, the test's result line verbatim); for every
  function with more than one path, each path with its `g_charge` and whether a sampled
  call took it or it rests on reading; functions left out, with the reason and what was
  tried; functions that belong in an existing file; what in the tools, the docs or the
  brief was wrong or missing; and which statements about what a function is for are
  shown by the code and which are guesses.

## What to write next

`local/venv/bin/python tools/native_candidates.py` lists the game's functions that call
nothing but native functions, are at most 40 instructions long (`--max-instructions`)
and are called somewhere in a recorded run, most-called first, with the run that calls
each most and the first and last frame of it with a call. The calls are counted over
each whole run (`build/rayman3 --count-calls`): 4,938 of the 9,712 functions are called
in the three runs of 2026-12-16, and with 775 native, 807 functions of up to 120
instructions qualified (714 with 899 native) (2,402 with `--any-callee`, which also lists functions that call
ones not native yet). Before round 11 (1,760 native), of the 1,662 candidates of up to
200 instructions with `--any-callee`, 968 had a callee that can switch threads and 273
one that calls through a pointer (`tools/g_call_check.py`'s walk): 421 could be written.

Functions that call others come after the ones they call, for now. That order is a
choice, not a need: a native function may call recompiled code, and since 2026-12-20
its callee may make the thread sleep or switch to another ("A callee that makes the
thread sleep", above), which is what had kept 968 of those 1,662 candidates out, and
with the calls through pointers 1,241. Interrupts are taken inside the calls a native
function makes (since 2026-12-22), so a function high in the call tree no longer holds
them back; what it cannot have is a waiting loop of its own.

A function no recorded run calls cannot be tested and is not written yet: more recorded
play is what unlocks it (4,774 functions today).

### Recorded runs

`tests/inputs/runs.txt` lists them: an input script and a number of frames each. A new
one is a script in `tests/inputs/` and a line there; every native function is then
tested in it too, so adding a run can find a fault in a function merged long ago, and
all of them must pass before the line is committed. Two ways to make a script:

- **Random play:** `tools/oracle/make_inputs.py OPENING START END SEED [menus]` presses
  buttons and moves the stick at random after a fixed opening. Nobody steers, and it
  gets further than one would think: the first map ends by itself and the second
  (`intro_15`) loads at about frame 9,500, which is where 370 of the 437 functions
  added on 2026-12-16 came from. With `menus` it also presses START and the direction
  pad, and wanders through the pause menu (39 more). Random play then stays in the
  second map: runs of 60,000 frames reached nothing new after frame 20,000.
- **Played by hand:** `build/rayman3 --window --record FILE` writes what is pressed as
  a script. This is what reaches the rest of the game.

## Several at once (decision 0004)

Native functions are independent of each other and each has its own test, so several
can be written side by side, by subagents on Opus, each in its own working copy:

```sh
git worktree add ../r3-native-1 -b native-1          # a second working copy, on a branch
cd ../r3-native-1
ln -s /path/to/rayman3-vita/local local              # the disc, tools and Python environment
ln -s /path/to/rayman3-vita/gen gen                  # the recompiled game (read-only here)
cmake -S . -B build -G Ninja && ninja -C build       # about half a minute
python3 tools/difftest.py --build build/rayman3 Name
```

In a working copy like this, `config/` and `tools/recomp/` are left alone: changing them
would regenerate the shared `gen/`. Each working copy adds its own files to
`src/native/` and its own lines to `natives.def` (merged line by line, `.gitattributes`).

Nothing is merged on a writer's word. Each batch is read against the original by a
second subagent that did not write it (every function, every branch, the `g_charge` of
every path, the callers of functions declared `VOID`); the main session reads its
report and anything it flags. Then, with all batches merged, the main session runs
`tools/difftest.py` on every function with other sampling than the writers used
(`--every`), runs `tools/native_runs.py` and `tools/native_run_diff.py`, and only then
commits and runs `--write-progress`. Writers add new files only: two batches editing one file collide,
and so do two files of one name. Functions that belong together are moved together
later, in one pass.

## Reviewing a batch

For the second subagent, which has not written the functions and changes no file. The
writer's tests passed, but a test covers only the paths its sampled calls took; the
review is the part a test cannot do. Read every function of the batch's last commit
(`git show --stat HEAD`; `git show HEAD -- src/native/natives.def` lists them) against
the original, `local/venv/bin/python tools/disasm.py ADDRESS`, on every path:

- every memory read and write: address, width, zero- or sign-extension, value;
- the order of reads and writes where it could matter (a write that changes a later
  read; source and destination that overlap);
- writes the original makes and the native does not, and the reverse (storing an
  unchanged value is still a write);
- the return value and its kind. For `VOID`: does the original compute something in r3
  that a caller reads? Look at the callers;
- comparisons, signed against unsigned, and the exact condition of each branch;
- arithmetic that wraps at 32 bits, shifts and masks (`rlwinm` and friends), float
  operations (one rounding or two, fused multiply-add, the order and signs of terms);
- `g_charge` on every path. A charge the writer's test confirmed on a sampled path is
  right; count the others yourself. The recompiled reference under
  `gen/dolrecomp/generated/chunks/` shows the amount per block (`ctx->downcount -= N`;
  `python3 tools/blocks.py ADDRESS --callers` prints them, and the function's callers);
- for a function that calls others: the frame it builds around its calls, against the
  original's prologue, body and epilogue (size, back chain, return address, each saved
  register's slot, what r14-r31 hold during each call, everything put back on every
  path). The test covers it on the paths the sampled calls took; the others are
  yours. Where a `g_call` target can switch threads
  (`tools/g_call_check.py FILES` lists them, and changes nothing), also that each
  block's time is charged before the call that ends it;
- the comments: do they claim what the disassembly does not show?

Do not edit, build, commit or run tests (the machine is shared). Report, in this order:
findings, most serious first, each with the function, the path or instruction, what the
original does, what the native does, and how sure you are; then one line per function
("matches on every path" or the finding's number); then the paths no test covered and
whether your reading of each agrees with the native code, charge included; then what
you could not verify. What is in "Known limits" below need not be reported again unless
a function depends on it more than usual.

## Known limits

What a native function is not held to, as of 2026-12-15 (each was raised by a reviewer):

- **Invalid float inputs.** With a NaN or an infinity going into float arithmetic, which
  NaN comes out (its sign and payload) can differ from the original: PowerPC and the
  host choose between two NaN operands differently. No sampled call has had such input.
- **Float status.** The FPSCR status bits are not updated, and non-default rounding
  modes and enabled float exceptions are not honoured. **The game runs with FPSCR[NI]
  set** (the non-IEEE mode; found in round 6, where a function's products came out
  below the smallest normal single on 9 of 34 calls): a single-precision result that
  small becomes a zero of the same sign. `g_single(value in double)` in `guest/guest.h`
  rounds as the reference does, with that; float code uses it for every `fadds`,
  `fsubs`, `fmuls`, `fdivs` and `frsp` result (the float functions written before it
  were moved over on 2026-12-16; an integer made into a float is left as a cast, its
  result being a whole number). The reference does not treat the fused operations
  so, and native code follows the reference; whether the console does is not checked
  (the comparison with Dolphin has shown no difference there). A float comparison in the original sets four of those bits on every call,
  not only on bad input; the game reads FPSCR in two places only (a getter at 800A8D20
  and the save of a thread's float registers at 800C0888), and the whole-run comparison
  (`tools/native_run_diff.py`) would show it reaching memory.
- **The float registers belong to one thread at a time.** The game's OS swaps them in
  when a thread's first float instruction traps. `g_fpr`, `g_set_fpr` and
  `g_set_fpr_single` take that trap first when it is due (`src/runtime/guest.c`), so a
  native function reads its own thread's arguments and its float result is not lost.
  A native function that only moves float bits through memory does not trap where the
  original would; the swap then happens at the thread's next float instruction. The
  differential test does not compare a call in which the trap is taken (the handler
  saves registers as they stand, and those differ by design): it counts it with the
  calls that reach hardware.
- **What a function draws is compared; other hardware is not.** Every drawing command
  goes to one address, the graphics FIFO (`0xCC008000`), and what a function writes
  there is output like its memory writes: the test keeps the original's writes and the
  native version's as two lists and they must be the same values, of the same sizes, in
  the same order (since 2026-12-23; the result line says in how many calls). Native code
  writes there with `g_write8/16/32(0xCC008000, ...)`, as the original's `stb/sth/stw`
  do. A call that reads a hardware register, or writes any other one, still cannot be
  compared and is counted with "reached hardware".
- **Addresses outside RAM** (a null pointer followed, mostly): native code gets what
  recompiled code gets, a logged access answered with 0, and goes on
  (`src/runtime/guest.c`). The differential test cannot compare such a call (it runs
  once), so these paths rest on reading.
- **Interrupts inside loops.** The recompiled code can be interrupted in the middle of a
  loop, and after a call. A native function's own code takes no interrupt (it takes no
  time: its whole block is charged at once), and its callees take them only at function
  entries and loop checks, when the clock has passed a multiple of 131,072 instructions
  (since 2026-12-22; before, not at all). So an interrupt can come up to a quarter of a
  millisecond late inside a native function's call, in the run with native functions
  and in the run of stand-ins alike. A loop in a native function's OWN code that waits
  for an interrupt would never end.
- **Registers a function may clobber** are left as they were, where the original leaves
  scratch values (callers of every `VOID` function were checked for reading r3). That
  goes for r0, r4-r12, f0-f13, the condition register's volatile fields and the carry
  bit. They reach memory when a thread's registers are saved, so the whole-run
  comparison shows them (with 328 functions: f1, FPSCR, one byte of a saved condition
  register), next to stack frames the original made and native code does not.
- **For the Vita (M3), not yet checked:** the Vita has no fused multiply-add instruction,
  so `fmaf` there comes from its maths library and may round twice; and if its float
  unit runs in flush-to-zero mode, very small (denormal) values come out as zero (a
  float comparison could then give another answer). The differential test runs on the
  Mac only. Native functions that use `fmaf` as of round 4: `Vec3_CrossW1` and its
  neighbours, `AccumulateScaledVectors_801407E8`, `Vec4TimesMatrix4x4_80077E84`,
  `Matrix3x3_TimesTransposed_80078944`, `Vec3_ProjectOntoPlaneAlong_8007E04C` (`grep
  fmaf src/native`). Where
  the product is exact in double (two singles), the reference's result can be had
  without a fused instruction: a double add, the correction at a halfway point, one
  rounding.
- **Scratch registers.** A function may change r0, r3 to r12, f0 to f13 and the
  condition, link and count registers freely, and native code does not leave in them
  what the original leaves (beyond the result). The game's compiler never reads them
  after a call, with one known exception so far: after `801638EC` something reads a
  float register it left, so that function sets f0 to f5 as the original does. The
  differential test does not compare these registers; the whole-run comparison shows
  the consequence when there is one.
- **Paths the recorded runs never take.** A function is merged when the calls the runs
  do make all agree and a reviewer has read every other path against the original.
  A function whose calls in the run do nothing at all (a list that is always empty, a
  value that is always already set) is left out until a run exercises it; four were in
  round 3 (80135554, 8013EE9C, 801637C8, 8008F5E0). A result counts as doing something
  only if it varies or is written somewhere: a function that returns 0 on every call,
  writes nothing, and whose callers only branch on that 0, does nothing (8018E378 and
  8004CC1C in round 11: written, read against the original, and kept unlisted).
