# 0005: A native function may be left in the middle: host stacks for the game's threads

- **Status:** in use since 2026-12-20. Daniel approved the task that day ("the piece
  that lets native code pause and hand over to another thread"); the design below is
  Claude's.
- **Date:** 2026-12-20
- **Decides:** what happens when a native function calls a game function that makes
  its thread sleep or switches to another thread. Until now such a native function
  could not be used (`docs/ROADMAP.md`, "What M2 needs besides writing functions").

## The problem

The recompiled game keeps nothing on the Mac's stack between two slices of running, so
the game's OS can switch threads freely. A native function is C code: while it waits
for a function it called (`g_call`), its own frame, and the loop running the callee,
sit on the Mac's stack. If the game switched threads there, the next thread ran on top
of them, and no interrupt was delivered to wake anybody. So `tools/g_call_check.py`
kept every native function with such a callee out: 51 written ones in round 10, and
1,241 of the 1,662 candidates screened before round 11.

## Decision

1. **A native function stays one piece of the game's time for its own thread.** No
   interrupt is taken while it runs, whatever it calls. That is unchanged, and it is
   what lets a run with native functions be compared exactly with a run of their
   originals (`tools/native_run_diff.py`).
2. **When its thread leaves inside a callee, the game runs on as usual.** If the thread
   sleeps and nothing else is ready, the OS's idle loop runs in the same loop that ran
   the callee, with the machine moving and interrupts delivered, until the OS loads the
   thread again. If the OS loads another thread, that one runs on another host stack:
   the stack its own open calls are on, or a spare one in a main loop. When the first
   thread is loaded again the host goes back to its stack, and the native function goes
   on from where it was.
3. **Host stacks are made when needed, not one per thread.** A thread that leaves with
   no call from native code open needs nothing kept, so any main loop can run it. In
   the recorded runs one extra stack is enough.
4. **The change of mode and of stack happens at two functions of the game's OS, on
   entry**: the one that names the current context (the OS calls it first thing when
   the running thread changes) and the one that loads a context. The slice of running
   ends there. So it falls at the same instruction, at the same moment on the clock,
   in the run with native functions and in the run of their originals.
5. **Stacks are switched with the C library's context functions** (`getcontext`,
   `makecontext`, `swapcontext`; `src/runtime/hoststack.c`). All host stacks belong to
   the program's one thread, so the window and the renderer are not affected.
6. **The differential test compares a call only if its thread stays.** A sampled call
   in which the thread leaves runs once, as the original, and is counted as not
   compared. The whole-run comparison covers those calls.

## Why this way

- **Measured first.** In the nine recorded runs the scheduler loads the thread it has
  just left three to eight times a frame, and goes from one thread to another about 30
  times in 1,000 frames. The first case needs no second stack at all, only the loop to
  let the machine run. So the common case costs nothing, and the rare one a switch of
  about a third of a microsecond.
- **Threads of the Mac's own, one per game thread, were the alternative.** They would
  move the game's main thread off the program's main thread, which the window and
  OpenGL are tied to, and every hand-over would need locking. One thread with several
  stacks has neither problem.
- **The Vita is not served by this code, and does not need to be.** It runs no
  recompiled code (decision 0002). There, at M3, a game thread becomes a thread of the
  Vita's own.

## What it does not do

- **No interrupt is taken in a native function's own code** (see "Added 2026-12-22"
  below for what it calls). A function with a waiting loop of its own cannot be native.
- **A function that waits in every call cannot pass the differential test yet**, and so
  is not listed (rule 4). The test needs to compare the part before the wait.
- **A thread that ends, or is started again, with calls from native code open** leaves
  those calls unfinished, as it leaves the original's. Their host stack is not used
  again (1 MB of address space each; it has not happened in a recorded run).

## Added 2026-12-22: interrupts inside the calls

Point 1 changed two days later. A native function is still one piece of time in its own
code, but no longer through everything it calls: the game has loops that wait, with
interrupts on, for an interrupt handler to clear a flag (after a transfer to audio
memory, for one), and under a native function they never ended. Three of the functions
brought back in round 12 stopped a recorded run that way.

So inside a call made by a native function the machine is asked what is due, and
interrupts are delivered, each time the clock has passed a multiple of 131,072
instructions: at the next function entry (the recompiled code reports every entry while
such a call runs), or at the end of a slice of running that was aimed at that clock
value, which a loop that calls nothing needs. Both kinds of place are reached in the
same state, at the same clock value, by the run with native functions and by the run of
their originals: a slice aimed at a clock value ends at the same instruction wherever
it began. Two things differ between the two runs and are kept out: a stand-in's own
code (the native function takes no time there, so nothing is asked while it runs, and
its own entry does not count), and the float-register trap, which native code takes at
another moment than its original.

Checked: with the three functions listed, the first-level run passes frame 1935; in
2,600 frames the machine is asked 3,254 times inside such calls and 26 interrupts are
taken there, the same numbers in both runs, which end at the same clock value.

### The float-register trap inside such a call (found the same day)

A call from native code takes its time off its caller's slice, and when it returns it
puts the clock back to where it began and takes the time it used from the slice. The
float-register trap does not fit that: its handler runs as the main loop does, with its
time put on the clock. Taken inside such a call, at the entry of a native function
whose original uses a float register, the handler's time was dropped when the call
returned, and in a stand-in the time of its own code before the trap with it, so the
run with native functions and the run of their stand-ins lost different amounts.

It needs the float registers to be someone else's at that moment, which they are after
a thread switch: a native function calls something that switches threads (the
allocator) and then a native function that uses a float. Round 13 brought the first
such pair (`801C7D74` calling `801C871C`): the two runs were 73 instructions apart from
start-up on, and 2,000 by frame 8000 with everything listed.

Now the trap does what a thread that leaves does: from the trap on, the time of every
call that is open is on the clock, and none of them puts it back.

### A dead end

`g_dead_end(pc)`: where the original branches to itself for ever, native code ends the
run and names the place (docs/NATIVE.md). Recompiled code would spin there with
interrupts still taken; a loop in native code would stop the host silently, because no
interrupt is taken in a native function's own code and the run loop's limits are never
reached.

## How it was checked (2026-12-20)

- With the 2,032 native functions as they were, nothing of the new code runs: the old
  and the new build give the same whole-run comparison at frame 8000, byte for byte
  (64,866,582,848 instructions in both runs).
- With two of the held-back functions listed (80010BC0 and 80010E80, which signal a
  semaphore and so switch to a waiting thread) and a third written for the purpose
  (80154728, which waits for the retrace), a run with them native and a run of their
  originals log the same thread events at the same clock values, reach frames 2500,
  8000 and 19000 (second map) after the same number of instructions, and differ in the
  same bytes as before.
- The differential test compared 400 and 227 calls of the first two, and set aside the
  one call in which the thread gave way.
