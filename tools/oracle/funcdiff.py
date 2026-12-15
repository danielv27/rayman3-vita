#!/usr/bin/env python3
"""Check recompiled functions against Dolphin, one call at a time (CLAUDE.md rule 5).

For each function named: Dolphin is stopped at a call of it during play, the state is
captured, the call runs to its return with interrupts off, and the state is captured
again. Our build then loads the first state, runs the recompiled function, and its end
state must equal Dolphin's: every register and every byte of RAM.

This does not depend on the two sides running in step with each other, which they cannot
(their clocks differ). It tests what the recompiled build is used for: as the reference
that native functions are compared with.

A call that waits for hardware, sleeps or switches threads cannot be checked this way and
is reported as "not self-contained".

Usage: tools/oracle/funcdiff.py --input SCRIPT --frame N [--samples K] [--build BINARY]
                                [--keep DIR] FUNCTION...
  FUNCTION is a hex address or a name from config/GRHE41.sym. Play follows the input
  script (as our --input); sampling starts once the game reaches frame N.
"""
import argparse
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import session  # noqa: E402
import state  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
RAM_BASE = 0x80000000
# FPSCR: the control bits (exception enables, non-IEEE mode, rounding mode) must match.
# The status bits (which exceptions occurred, result class, rounded/inexact) are not
# compared: DolRecomp does not track them the way a real CPU does. See docs/ORACLE.md.
FPSCR_COMPARED = 0x000000FF


def known_differences():
    """Ranges of RAM that hold clock readings or other values the two sides cannot share,
    each with its reason: tools/oracle/funcdiff_known.txt."""
    ranges = []
    for line in (Path(__file__).resolve().parent / "funcdiff_known.txt").read_text().splitlines():
        body = line.split("#")[0].split(None, 1)
        if body:
            lo, hi = (int(x, 16) for x in body[0].split("-"))
            ranges.append((lo - RAM_BASE, hi - RAM_BASE))
    return ranges


def differences(expected_path, actual_path):
    """-> (register differences, differing RAM bytes, first differing addresses)."""
    expected, expected_ram = state.read(expected_path)
    actual, actual_ram = state.read(actual_path)
    regs = []
    for key in ("pc", "lr", "ctr", "cr", "msr"):  # XER: Dolphin's stub reports a stale copy
        if expected[key] != actual[key]:
            regs.append(f"{key}: Dolphin {expected[key]:08X}, ours {actual[key]:08X}")
    if (expected["fpscr"] ^ actual["fpscr"]) & FPSCR_COMPARED:
        regs.append(f"fpscr: Dolphin {expected['fpscr']:08X}, ours {actual['fpscr']:08X}")
    for key, label, width in (("gpr", "r", 8), ("fpr", "f", 16), ("ps1", "f (second half) ", 8)):
        for i, (e, a) in enumerate(zip(expected.get(key, []), actual.get(key, []))):
            if e != a:
                regs.append(f"{label}{i}: Dolphin {e:0{width}X}, ours {a:0{width}X}")
    actual_ram = bytearray(actual_ram)
    for lo, hi in known_differences():
        actual_ram[lo:hi] = expected_ram[lo:hi]
    actual_ram = bytes(actual_ram)
    count, first = 0, []
    step = 1 << 16
    for base in range(0, len(expected_ram), step):
        if expected_ram[base:base + step] == actual_ram[base:base + step]:
            continue
        for i in range(base, min(base + step, len(expected_ram))):
            if expected_ram[i] != actual_ram[i]:
                count += 1
                if len(first) < 8 and (not first or (RAM_BASE + i) // 4 != first[-1][0] // 4):
                    word = i & ~3
                    first.append((RAM_BASE + word, expected_ram[word:word + 4].hex().upper(),
                                  actual_ram[word:word + 4].hex().upper()))
    return regs, count, first


def written(entry_path, exit_path):
    _, a = state.read(entry_path)
    _, b = state.read(exit_path)
    return sum(1 for base in range(0, len(a), 4096) if a[base:base + 4096] != b[base:base + 4096]
               for i in range(base, base + 4096) if a[i] != b[i])


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("functions", nargs="+")
    parser.add_argument("--input", required=True)
    parser.add_argument("--frame", type=int, required=True)
    parser.add_argument("--samples", type=int, default=1, help="calls to check per function")
    parser.add_argument("--build", default=str(ROOT / "build" / "rayman3"))
    parser.add_argument("--keep", help="folder to keep the state files of failed checks in")
    args = parser.parse_args()
    functions = [state.resolve(f) for f in args.functions]
    work = Path(args.keep) if args.keep else Path(tempfile.mkdtemp(prefix="funcdiff-"))
    work.mkdir(parents=True, exist_ok=True)

    failed = checked = total_instructions = 0
    started = time.time()
    with session.Session(args.input) as dolphin_run:
        dolphin_run.run_to_frame(args.frame)
        print(f"Dolphin at frame {dolphin_run.frame} after {time.time() - started:.0f}s")
        for function in functions:
            for sample in range(args.samples):
                tag = f"{function:08X}-{sample}"
                entry, leave, ours = (work / f"{tag}-{kind}.r3st" for kind in ("entry", "exit", "ours"))
                pair = dolphin_run.capture_call(function, entry, leave)
                if pair is None:
                    print(f"{function:08X} frame {dolphin_run.frame}: not self-contained (did not return in place)")
                    continue
                # --no-native: this checks the recompiled code, the reference for native code.
                result = subprocess.run([args.build, "--no-native", "--replay", str(entry), str(ours)],
                                        capture_output=True, text=True, cwd=ROOT)
                checked += 1
                if result.returncode != 0 or not ours.exists():
                    failed += 1
                    lines = [line for line in result.stdout.splitlines() if "FATAL" in line or "stopped" in line]
                    print(f"{function:08X} frame {dolphin_run.frame}: FAIL, our replay did not finish: {lines[:2]}")
                    continue
                regs, count, first = differences(leave, ours)
                size = written(entry, leave)
                ran = re.search(r"replayed [0-9A-F]{8}: (\d+) instructions", result.stdout)
                instructions = int(ran.group(1)) if ran else 0
                total_instructions += instructions
                if not regs and not count:
                    print(f"{function:08X} frame {dolphin_run.frame}: ok ({instructions} instructions, "
                          f"{size} bytes of RAM changed)")
                    if not args.keep:
                        for path in (entry, leave, ours):
                            path.unlink()
                    continue
                failed += 1
                print(f"{function:08X} frame {dolphin_run.frame}: FAIL, {len(regs)} registers and {count} RAM bytes differ"
                      f" ({instructions} instructions, {size} bytes changed); states in {work}")
                for line in regs[:12]:
                    print(f"    {line}")
                for addr, theirs, mine in first:
                    print(f"    {addr:08X}: Dolphin {theirs}, ours {mine}")
    print(f"{checked} calls checked ({total_instructions} guest instructions), {failed} failed, "
          f"{time.time() - started:.0f}s")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
