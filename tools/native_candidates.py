#!/usr/bin/env python3
"""List game functions that are good to rewrite natively next: small ones that call
nothing, or only functions that are native already, ordered by how often the scripted
run calls them (docs/NATIVE.md).

A function is listed when it is the game's own code (docs/BOUNDARIES.md), is called
somewhere in the scripted run (so tools/difftest.py will have calls to test: the list
gives the first and last frame with a call, for its --from-frame), has no computed
jump or call through a pointer in it, calls (or jumps to) nothing that is not native
yet, and is not native yet itself. With --any-callee the last condition but one is
dropped: a native function may call recompiled code (g_call).

The calls are counted in one run of the game for each recorded run listed in
tests/inputs/runs.txt (build/rayman3 --count-calls), kept in build/ until the build or
the script is newer. A function's row is from the run that calls it most.

Usage: local/venv/bin/python tools/native_candidates.py [--max-instructions N] [--any-callee]
                                                         [--build BINARY] [--input SCRIPT] [--frames N]
Needs capstone (docs/TOOLCHAIN.md) and the Mac build.
"""
import argparse
import collections
import pathlib
import re
import signal
import struct
import subprocess
import sys

import capstone

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "recomp"))
sys.path.insert(0, str(ROOT / "tools"))
from generate import Dol, find_functions  # noqa: E402
from difftest import NOT_GAME, natives, recorded_runs  # noqa: E402


def calls_in_run(build, script, frames):
    """-> {function address: (calls, first frame, last frame)} over a recorded run."""
    counts = pathlib.Path(build).parent / f"call-counts-{pathlib.Path(script).stem}-{frames}.txt"
    newest = max(pathlib.Path(build).stat().st_mtime, (ROOT / script).stat().st_mtime)
    if not counts.exists() or counts.stat().st_mtime < newest:
        subprocess.run([build, "--no-native", "--input", script, "--frames", str(frames), "--count-calls", str(counts)],
                       capture_output=True, cwd=ROOT, check=True)
    return {int(a, 16): (int(n), int(first), int(last)) for a, n, first, last in (line.split() for line in counts.read_text().splitlines())}


def describe(md, dol, start, end, done):
    """-> (instructions up to the last return, calls something not native or through a
    pointer, uses floats, has a stack frame, number of calls to native functions, has a
    call through a pointer or a computed jump), or None."""
    words = [dol.word(addr) for addr in range(start, end, 4)]
    if None in words:
        return None
    last_return = max((i for i, w in enumerate(words) if w == 0x4E800020), default=None)
    if last_return is None:
        return None
    calls = floats = frame = pointer_calls = saves_link = False
    native_calls = 0
    for i, word in enumerate(words[:last_return + 1]):
        decoded = next(md.disasm(struct.pack(">I", word), start + 4 * i), None)
        if decoded is None:
            return None
        m = decoded.mnemonic
        if m in ("bla", "bctrl", "blrl", "bctr"):
            calls = pointer_calls = True  # a call through a pointer, or a computed jump (switch)
        elif m == "bl" or (m == "b" and not start <= int(decoded.op_str, 16) < end):
            if int(decoded.op_str, 16) in done:
                native_calls += 1  # a call of, or a jump into, a function that is native
            else:
                calls = True
        if m.startswith("f") or m in ("lfs", "lfd", "stfs", "stfd", "lfsx", "lfdx", "stfsx", "stfdx", "lfsu", "stfsu") or m.startswith("ps_"):
            floats = True
        if m == "stwu" and decoded.op_str.startswith("r1,"):
            frame = True
        if m == "mflr":
            saves_link = True
        # The shared end of another function (reached by jumps, listed as a function start
        # by the recompiler): it puts back a link register or a frame it did not save or
        # make. Native code cannot replace that.
        if (m == "mtlr" and not saves_link) or (m == "addi" and decoded.op_str.startswith("r1, r1,") and not frame):
            return None
    return last_return + 1, calls, floats, frame, native_calls, pointer_calls


def main():
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)  # `| head` is not an error
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--max-instructions", type=int, default=40)
    parser.add_argument("--any-callee", action="store_true", help="also functions that call ones not native yet")
    parser.add_argument("--build", default=str(ROOT / "build" / "rayman3"))
    parser.add_argument("--input", help="one recorded run to count calls in, in place of every run in tests/inputs/runs.txt")
    parser.add_argument("--frames", type=int, default=9000, help="with --input: how many video frames of it to run")
    args = parser.parse_args()

    dol = Dol((ROOT / "local/work/disc/sys/main.dol").read_bytes())
    starts = sorted(find_functions(dol))
    following = dict(zip(starts, starts[1:]))
    done = {address for address, _, _ in natives()}
    # A function's row comes from the run that calls it most: that is the run to test it in.
    runs = [(args.input, args.frames)] if args.input else recorded_runs()
    called = {}
    for script, frames in runs:
        for address, row in calls_in_run(args.build, script, frames).items():
            if address not in called or row[0] > called[address][0]:
                called[address] = row + (pathlib.Path(script).stem,)

    md = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN)
    rows = []
    for address, (count, first, last, run) in called.items():
        if address in done or address not in following or any(lo <= address < hi for lo, hi in NOT_GAME):
            continue
        found = describe(md, dol, address, following[address], done)
        if not found:
            continue
        size, calls, floats, frame, native_calls, pointer_calls = found
        if pointer_calls or (calls and not args.any_callee) or size > args.max_instructions:
            continue
        rows.append((count, address, size, floats, frame, first, last, native_calls, calls, run))
    rows.sort(reverse=True)
    print(f"{len(rows)} candidates: {'calling anything by name' if args.any_callee else 'calling nothing that is not native'}, "
          f"at most {args.max_instructions} instructions, called in a recorded run "
          f"({', '.join(f'{pathlib.Path(script).stem} to frame {frames}' for script, frames in runs)})\n")
    print("| Address | Instructions | Calls in the run | First frame | Last frame | Floats | Stack frame | Calls of native functions | Calls others | Run |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for count, address, size, floats, frame, first, last, native_calls, calls, run in rows:
        print(f"| `{address:08X}` | {size} | {count} | {first} | {last} | {'yes' if floats else ''} | {'yes' if frame else ''} | "
              f"{native_calls or ''} | {'yes' if calls else ''} | {run} |")


if __name__ == "__main__":
    main()
