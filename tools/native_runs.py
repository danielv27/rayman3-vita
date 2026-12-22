#!/usr/bin/env python3
"""Play every recorded run to its end with the native functions, and say which native
functions hold interrupts back for long.

No interrupt is taken while a native function's thread runs, whatever the function calls
(docs/NATIVE.md, "Known limits"). That is harmless for a function that is done in a few
thousand instructions. A function high in the call tree is another matter: what it calls
may wait, with interrupts on, for something only an interrupt handler does, and then the
game stands still for ever. The differential test does not see this (it samples calls,
and compares each with nothing else running); the whole-run comparison stops with no
result. This tool finds it: each run of tests/inputs/runs.txt is played to its last
frame, and a run that does not get there fails, with the function the runtime names.

It also lists every native function with a call longer than --limit instructions during
which no interrupt could be taken (the thread did not sleep in it either): the retrace
comes every 8,100,000 instructions, so a function near that is felt by the game.

Usage: tools/native_runs.py [--build BINARY] [--limit N] [--atomic]
"""
import argparse
import concurrent.futures
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--build", default=str(ROOT / "build" / "rayman3"))
    parser.add_argument("--limit", type=int, default=1000000,
                        help="list native functions with a call of more instructions than this with no interrupt taken")
    parser.add_argument("--atomic", action="store_true",
                        help="play the run of stand-ins (--atomic-natives) instead of the native functions")
    args = parser.parse_args()
    runs = []
    for line in (ROOT / "tests" / "inputs" / "runs.txt").read_text().splitlines():
        words = line.split("#")[0].split()
        if words:
            runs.append((words[0], words[1]))

    def play(run):
        script, frames = run
        command = [args.build, "--long-calls", str(args.limit), "--input", script, "--frames", frames]
        return subprocess.run(command + (["--atomic-natives"] if args.atomic else []), capture_output=True, text=True,
                              cwd=ROOT).stdout

    failed, longest = 0, {}
    with concurrent.futures.ThreadPoolExecutor() as pool:
        for (script, frames), output in zip(runs, pool.map(play, runs)):
            stopped = re.search(r"stopped: (.*?) \(pc=", output)
            reason = stopped[1] if stopped else "no end of run in its output"
            if reason == "frame limit reached":
                print(f"ok   {script}: {frames} frames")
            else:
                failed += 1
                print(f"FAIL {script}: {reason}")
                for line in re.findall(r"\] (native function [0-9A-F]{8}: .*)", output)[:1]:
                    print(f"     {line}")
            for address, name, calls, length in re.findall(r"^long ([0-9A-F]{8}) (\S*) ?: (\d+) calls over \d+ .*? the longest (\d+)",
                                                           output, re.M):
                entry = longest.setdefault(address, [name, 0, 0, script])
                entry[1] += int(calls)
                if int(length) > entry[2]:
                    entry[2], entry[3] = int(length), script
    for address, (name, calls, length, script) in sorted(longest.items(), key=lambda item: -item[1][2]):
        print(f"long {address} {name}: {calls} calls over {args.limit} instructions with no interrupt taken, "
              f"the longest {length} ({script})")
    print(f"{len(runs) - failed} of {len(runs)} runs reach their last frame")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
