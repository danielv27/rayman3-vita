#!/usr/bin/env python3
"""Run the scripted game with and without the native functions and compare the two
machines when they reach the same frame.

tools/difftest.py tests each native function on sampled calls. This looks at the whole
run instead: every call the game makes, on every path it takes, up to the chosen frame.
With every native function passing the game time its original takes (g_charge), the two
runs keep in step, and little still differs (1,299 bytes of 24 MB at frame 8000 with 32
native functions, on 2026-12-15):
  - mostly stack memory below the stack pointer (dead; native code keeps its locals
    elsewhere),
  - a dozen small areas elsewhere. The expected cause is the clock: an interrupt can come
    in the middle of a recompiled function but only before or after a native one, so the
    two runs see the clock a few instructions apart (803AEE24 is a clock reading). These
    areas have not been identified one by one.
A difference that grows, or a new large area, means a native function behaves
differently from its original somewhere the differential test did not sample. Without
g_charge the same comparison differs in over a megabyte, because disc reads and
interrupts then land on other frames.

Usage: tools/native_run_diff.py [--frame N] [--build BINARY] [--input SCRIPT]
"""
import argparse
import concurrent.futures
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "oracle"))
import state  # noqa: E402

RAM_BASE = 0x80000000
GAM_FRAME = "80035BD4"  # the game's frame function: both runs are stopped on entering it
# Thread records the game keeps in its own data: the one 80167A3C creates (OSCreateThread)
# and 80167A94 cancels. A cancelled thread is off the list of threads, and the registers
# last saved in its record stay as they were.
OFF_LIST_THREADS = (0x805CBB20,)
SCRATCH = ((0, 4), (0xC, 0x34), (0x80, 0x90), (0x90, 0x100), (0x190, 0x198), (0x1C8, 0x238))


def run(build, script, frame, native, folder, native_range=None, atomic=False):
    """The state on entering the game's frame function at `frame`: with the native functions,
    or without (`atomic`: with their originals run in one piece, as native functions run)."""
    command = [build] + ([] if native else ["--atomic-natives" if atomic else "--no-native"]) + (
        ["--native-range", native_range] if native_range and (native or atomic) else []) + [
        "--input", script, "--frames", str(frame + 200), "--capture", GAM_FRAME, folder, "1", "--capture-from", str(frame)]
    subprocess.run(command, capture_output=True, cwd=ROOT, check=True)
    return state.read(next(Path(folder).glob("*.r3st")))


def threads(ram, current_sp):
    """Memory that may differ without meaning anything, from the game's threads (the SDK's
    thread records, linked from 800000DC): -> [(first offset, end offset, what it is)].
    For a thread that is not running: its stack below the stack pointer saved with it,
    and the registers saved with it that a function may change freely (r0, r3-r12, the
    condition register, link and count registers, f0-f13 with their second halves, the
    float status). The running thread's saved registers are stale, and all of them may
    differ. The same scratch registers in the record of a thread that is off the list
    (OFF_LIST_THREADS)."""
    word = lambda offset: struct.unpack_from(">I", ram, offset)[0]
    found, thread, seen = [], word(0xDC), set()
    while RAM_BASE <= thread < RAM_BASE + len(ram) - 0x310 and len(found) < 400:
        t = thread - RAM_BASE
        saved_sp, stack_end = word(t + 4) - RAM_BASE, word(t + 0x308) - RAM_BASE
        name = f"thread {thread:08X}"
        if stack_end <= current_sp < word(t + 0x304) - RAM_BASE:  # the running thread
            found.append((stack_end, current_sp, "below the stack pointer"))
            found.append((t, t + 0x2C8, f"stale saved registers of the running {name}"))
        else:
            found.append((stack_end, saved_sp, f"dead stack of {name}"))
            for lo, hi in SCRATCH:
                found.append((t + lo, t + hi, f"scratch registers saved with {name}"))
        seen.add(thread)
        thread = word(t + 0x2FC)
    for thread in OFF_LIST_THREADS:
        if thread not in seen:
            for lo, hi in SCRATCH:
                found.append((thread - RAM_BASE + lo, thread - RAM_BASE + hi,
                              f"scratch registers last saved in thread {thread:08X}, which is off the list"))
    return found


def end_markers(ram_a, ram_b, current_sp):
    """Return addresses that differ by design in a stack's live frames -> [(first offset,
    end offset, what it is)]. The callee of a native function runs with an end marker
    (FFFFFFF0) as its return address and saves it in its caller's frame; the stand-in for
    a native function is itself run with the marker, and saves it one frame further up.
    While the call is open, each run has the marker where the other has an address in
    the game's code. Calls are open at the compared moment when a thread sleeps inside
    one (src/runtime/guest.c, "Host stacks"), or when the frame function was itself
    called from a native function."""
    word = lambda ram, offset: struct.unpack_from(">I", ram, offset)[0]
    code = lambda value: 0x80003100 <= value < 0x80300000
    found, thread = [], word(ram_b, 0xDC)
    seen = 0
    while RAM_BASE <= thread < RAM_BASE + len(ram_b) - 0x310 and seen < 400:
        t, seen = thread - RAM_BASE, seen + 1
        base, end = word(ram_b, t + 0x304) - RAM_BASE, word(ram_b, t + 0x308) - RAM_BASE
        low = current_sp if end <= current_sp < base else word(ram_b, t + 4) - RAM_BASE
        if 0 <= end <= low < base <= len(ram_b):
            for offset in range((low + 3) & ~3, base - 3, 4):
                a, b = word(ram_a, offset), word(ram_b, offset)
                if a != b and ((a == 0xFFFFFFF0 and code(b)) or (b == 0xFFFFFFF0 and code(a))):
                    found.append((offset, offset + 4, f"end marker of an open call, thread {thread:08X}"))
        thread = word(ram_b, t + 0x2FC)
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--frame", type=int, default=8000)
    parser.add_argument("--build", default=str(ROOT / "build" / "rayman3"))
    parser.add_argument("--input", default="tests/inputs/first_level_random.txt")
    parser.add_argument("--plain", action="store_true",
                        help="compare with the plain recompiled game, in which an interrupt can fall inside these functions")
    parser.add_argument("--native-range", help="FIRST,COUNT: only these native functions of natives.def (from 0), to find which one changes the run")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as a, tempfile.TemporaryDirectory() as b, concurrent.futures.ThreadPoolExecutor() as pool:
        with_natives = pool.submit(run, args.build, args.input, args.frame, True, a, args.native_range)
        without = pool.submit(run, args.build, args.input, args.frame, False, b, args.native_range, not args.plain)
        (regs_a, ram_a), (regs_b, ram_b) = with_natives.result(), without.result()
    print(f"with natives:    {regs_a['source']}\nwithout natives: {regs_b['source']}")
    registers = [k for k in regs_a if k != "source" and regs_a[k] != regs_b[k]]
    print("registers that differ:", ", ".join(registers) if registers else "none")
    for name in registers:  # which of a set, and how
        a, b = regs_a[name], regs_b[name]
        if isinstance(a, list):
            for i, (x, y) in enumerate(zip(a, b)):
                if x != y:
                    print(f"  {name}[{i}]: {x:016X} with natives, {y:016X} without" if isinstance(x, int) else f"  {name}[{i}]: {x} / {y}")
        else:
            print(f"  {name}: {a:08X} with natives, {b:08X} without" if isinstance(a, int) else f"  {name}: {a} / {b}")
    sp = regs_b["gpr"][1] - RAM_BASE
    dead = [(sp - 0x10000, sp, "below the stack pointer")] + threads(ram_b, sp) + end_markers(ram_a, ram_b, sp)
    areas = []  # [first, last, bytes, what it is or None]
    for i in (i for i in range(len(ram_a)) if ram_a[i] != ram_b[i]):
        what = next((label for lo, hi, label in dead if lo <= i < hi), None)
        if areas and i - areas[-1][1] <= 256 and areas[-1][3] == what:
            areas[-1][1], areas[-1][2] = i, areas[-1][2] + 1
        else:
            areas.append([i, i, 1, what])
    total = sum(n for _, _, n, _ in areas)
    explained = sum(n for _, _, n, what in areas if what)
    print(f"memory: {total} bytes differ in {len(areas)} areas; {explained} of them are dead stack, a thread's saved scratch "
          f"registers or an open call's end marker, {total - explained} are not (stack pointer {RAM_BASE + sp:08X})")
    for lo, hi, n, what in areas[:60]:
        print(f"  {RAM_BASE + lo:08X}-{RAM_BASE + hi:08X}  {n} bytes{f'  ({what})' if what else ''}")
    if len(areas) > 60:
        print(f"  ... and {len(areas) - 60} more areas")


if __name__ == "__main__":
    main()
