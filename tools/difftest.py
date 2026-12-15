#!/usr/bin/env python3
"""Differential tests for native functions (CLAUDE.md rule 4).

The scripted game runs recompiled, and at sampled calls of every function in
src/native/natives.def the game stops, runs the recompiled original and the native
version from the same state, compares them, and goes on with the original's outcome
(build/rayman3 --difftest; src/runtime/guest.c). One run of about two minutes tests
every function. The two must agree on
  - the return value (r3, or f1, as natives.def says),
  - which bytes of RAM they wrote, and the value each was left with. Writes are
    recorded, so a write that stores the value already there counts too;
  - the registers a function must preserve (r1, r2, r13-r31, f14-f31),
  - the game time taken: guest time is counted in executed instructions, and the native
    version must pass as many (g_charge) as the original ran on the same call.
The stack below the caller's stack pointer is not compared: it is dead once the function
has returned, and native code keeps its locals elsewhere. Nor is the link-register slot
of the caller's frame (sp+4), which a function with its own frame may write. A call in
which the original reaches hardware registers is run once and not compared.
A function also fails if no captured call made the original write anything or return a
value, since that would test nothing.

With --write-progress and every function passing, docs/PROGRESS.md is rewritten.

The result line gives the range of instructions the original ran over the sampled calls
and each different length with the number of calls that had it: which paths the test
took, as far as their lengths tell them apart. Branches no sampled call took are not
tested.

With --slow the older method is used instead: states are captured to files at calls of
each function, and each state is replayed twice in fresh processes. It takes a hundred
times as long and compares the same things; it is kept as the check of the fast one
(both must give the same verdicts).

Usage: tools/difftest.py [--samples N] [--every K] [--from-frame F] [--to-frame F]
                         [--input SCRIPT] [--build BINARY] [--write-progress]
                         [--slow [--jobs J]] [NAME ...]
"""
import argparse
import collections
import concurrent.futures
import datetime
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "oracle"))
sys.path.insert(0, str(ROOT / "tools" / "recomp"))
import state  # noqa: E402

REPLAYED = r"replayed [0-9A-F]{8}: (\d+) instructions"
RAM_BASE = 0x80000000
DEAD_STACK = 0x10000  # bytes below the caller's stack pointer that are not compared
# Code that is not the game's own (docs/BOUNDARIES.md): startup, C library and debug
# kernel, the SDK. Native code replaces the game's functions; these go away with them.
NOT_GAME = [(0x80003100, 0x80005620), (0x8001208C, 0x80026A9C), (0x800A2650, 0x800C7FEC),
            (0x8017C444, 0x801813A8), (0x801F36F4, 0x801F42D4)]


def natives():
    """-> [(address, name, returns)] from src/native/natives.def."""
    text = (ROOT / "src" / "native" / "natives.def").read_text()
    return [(int(a, 16), name, returns)
            for a, name, returns in re.findall(r"^NATIVE\((0x[0-9A-Fa-f]+),\s*(\w+),\s*(\w+)\)", text, re.M)]


def written_bytes(path, dead):
    """The recorded writes (--written), as a set of RAM offsets, without the dead stack."""
    offsets = set()
    for line in Path(path).read_text().splitlines():
        lo, hi = (int(x, 16) - RAM_BASE for x in line.split())
        offsets.update(i for i in range(lo, hi) if i not in dead)
    return offsets


def compare(entry_path, original_path, native_path, returns):
    """-> (list of differences, bytes the original wrote outside the dead stack)."""
    entry, _ = state.read(entry_path)
    a, a_ram = state.read(original_path)
    b, b_ram = state.read(native_path)
    problems = []
    if returns == "INT" and a["gpr"][3] != b["gpr"][3]:
        problems.append(f"returns {b['gpr'][3]:08X}, original {a['gpr'][3]:08X}")
    if returns == "FLOAT" and a["fpr"][1] != b["fpr"][1]:
        problems.append(f"returns float bits {b['fpr'][1]:016X}, original {a['fpr'][1]:016X}")
    if returns == "FLOAT" and a["ps1"][1] != b["ps1"][1]:
        problems.append(f"the second half of f1 is {b['ps1'][1]:X}, original {a['ps1'][1]:X} (g_set_fpr_single)")
    for i in [1, 2] + list(range(13, 32)):
        if a["gpr"][i] != b["gpr"][i]:
            problems.append(f"r{i} is {b['gpr'][i]:08X}, original {a['gpr'][i]:08X}")
    for i in range(14, 32):
        if a["fpr"][i] != b["fpr"][i] or a["ps1"][i] != b["ps1"][i]:
            problems.append(f"f{i} differs")
    sp = entry["gpr"][1] - RAM_BASE
    dead = range(max(0, sp - DEAD_STACK), sp)
    wrote_a = written_bytes(str(original_path) + ".written", dead)
    wrote_b = written_bytes(str(native_path) + ".written", dead)
    for label, only in (("original wrote, native did not", wrote_a - wrote_b),
                        ("native wrote, original did not", wrote_b - wrote_a)):
        if only:
            first = min(only)
            problems.append(f"{len(only)} bytes the {label}, first at {RAM_BASE + first:08X}")
    wrong = sorted(i for i in wrote_a & wrote_b if a_ram[i] != b_ram[i])
    for i in wrong[:4]:
        problems.append(f"RAM {RAM_BASE + i:08X}: native left {b_ram[i]:02X}, original {a_ram[i]:02X}")
    if len(wrong) > 4:
        problems.append(f"... {len(wrong)} written bytes differ in value in all")
    return problems, len(wrote_a)


def game_function_count():
    from generate import Dol, find_functions
    dol = Dol((ROOT / "local" / "work" / "disc" / "sys" / "main.dol").read_bytes())
    return sum(1 for a in find_functions(dol) if not any(lo <= a < hi for lo, hi in NOT_GAME))


def write_progress(results):
    total = game_function_count()
    done = len(results)
    lines = [
        "# Progress",
        "",
        "Share of the game's functions that are native and pass their differential test",
        "(CLAUDE.md rule 4). Written by `tools/difftest.py --write-progress`; do not edit.",
        "",
        f"**{done} of {total} game functions ({100 * done / total:.2f}%)**, {datetime.date.today().isoformat()}.",
        "",
        "The count covers the game's own code in `main.dol`. Startup code, the C library, the",
        "debug kernel and the GameCube SDK are not counted: nothing replaces them one by one,",
        "they go away with the recompiled code.",
        "",
        "| Address | Function | Source | Calls tested | Instructions in the original |",
        "|---|---|---|---|---|",
    ]
    sources = {}
    for path in sorted((ROOT / "src" / "native").glob("*.c")):
        for name in re.findall(r"^void (\w+)\(void\)", path.read_text(), re.M):
            sources[name] = f"src/native/{path.name}"
    for address, name, samples, low, high in results:
        span = str(low) if low == high else f"{low}–{high}"
        lines.append(f"| `{address:08X}` | `{name}` | `{sources.get(name, '?')}` | {samples} | {span} |")
    (ROOT / "docs" / "PROGRESS.md").write_text("\n".join(lines) + "\n")


def test_function(args, address, name, returns):
    """-> (problems, the line to print when there are none, the row for docs/PROGRESS.md)."""
    outcome = sample_and_compare(args, address, name, returns, args.samples, args.every)
    if outcome[0] == ["no captured call wrote memory or returned a value: the test shows nothing"]:
        # A function that rarely writes (it checks something and mostly leaves it alone):
        # look at many more calls before saying the test shows nothing.
        outcome = sample_and_compare(args, address, name, returns, args.samples * 10, 17)
    return outcome


def sample_and_compare(args, address, name, returns, samples, sample_every):
    with tempfile.TemporaryDirectory(prefix="difftest-") as tmp:
        # Spread the samples over the run: every Kth call. A function called too rarely
        # for that is sampled on every call instead.
        for every in (sample_every, 1):
            for old in Path(tmp).glob("*.r3st"):
                old.unlink()
            subprocess.run([args.build, "--no-native", "--input", args.input, "--frames", str(args.to_frame),
                            "--capture", f"{address:08X}", tmp, str(samples), "--capture-every",
                            str(every), "--capture-from", str(args.from_frame)],
                           capture_output=True, cwd=ROOT, check=True)
            states = sorted(Path(tmp).glob("*.r3st"))
            if len(states) >= min(8, samples) or every == 1:
                break
        problems, worked, counts, most_written = [], 0, [], 0
        for entry in states:
            original, native = entry.with_suffix(".original"), entry.with_suffix(".native")
            first = subprocess.run([args.build, "--no-native", "--replay", str(entry), str(original),
                                    "--written", str(original) + ".written"],
                                   capture_output=True, text=True, cwd=ROOT)
            second = subprocess.run([args.build, "--replay", str(entry), str(native),
                                     "--written", str(native) + ".written"],
                                    capture_output=True, text=True, cwd=ROOT)
            if not original.exists() or not native.exists():
                problems.append(f"{entry.name}: a replay did not finish")
                continue
            ran = re.search(REPLAYED, first.stdout)
            counts.append(int(ran.group(1)) if ran else 0)
            charged = re.search(REPLAYED, second.stdout)
            if not charged:
                problems.append(f"{entry.name}: native replay did not report")
            elif ran and charged.group(1) != ran.group(1):
                problems.append(f"{entry.name}: takes {charged.group(1)} instructions of game time, original "
                                f"{ran.group(1)} (g_charge)")
            found, wrote = compare(entry, original, native, returns)
            worked += bool(wrote) or returns != "VOID"
            most_written = max(most_written, wrote)
            problems += [f"{entry.name}: {p}" for p in found]
            for path in (original, native):
                path.unlink()
        if not states:
            problems.append("never called in this run: no state captured")
        elif not worked:
            problems.append("no captured call wrote memory or returned a value: the test shows nothing")
    if problems:
        return problems, "", None
    # The lengths of the paths the sampled calls took, with how many calls took each (the
    # rarest first, at most six): what the test covered, as far as length tells paths apart.
    by_length = sorted(collections.Counter(counts).items(), key=lambda item: (item[1], item[0]))
    shown = ", ".join(f"{length} ({calls})" for length, calls in by_length[:6]) + (", ..." if len(by_length) > 6 else "")
    line = (f"ok   {address:08X} {name}: {len(states)} calls, {worked} that write or return something "
            f"(up to {most_written} bytes), {min(counts)}-{max(counts)} instructions in the original; "
            f"path lengths (calls): {shown}")
    return problems, line, (address, name, len(states), min(counts), max(counts))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("names", nargs="*", help="functions to test (default: all in natives.def)")
    parser.add_argument("--samples", type=int, help="calls compared per function (default 400; 40 with --slow)")
    parser.add_argument("--every", type=int, help="after the first calls and the rare kinds, every Kth call (default 211; 499 with --slow)")
    parser.add_argument("--slow", action="store_true", help="the older method: state files, a process per call")
    parser.add_argument("--from-frame", type=int, help="first frame to compare in (default 0; 3700 with --slow: the first level starts loading at 3663)")
    parser.add_argument("--to-frame", type=int, default=9000)
    parser.add_argument("--input", default="tests/inputs/first_level_random.txt")
    parser.add_argument("--build", default=str(ROOT / "build" / "rayman3"))
    parser.add_argument("--write-progress", action="store_true")
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2), help="functions tested at once")
    args = parser.parse_args()

    selected = [n for n in natives() if not args.names or n[1] in args.names]
    unknown = sorted(set(args.names) - {name for _, name, _ in selected})
    if unknown or not selected:
        sys.exit(f"not in src/native/natives.def: {', '.join(unknown) or 'any function'}")
    failed, results = 0, []
    if not args.slow:
        # One run of the game compares every selected function at its sampled calls.
        run = subprocess.run([args.build, "--input", args.input, "--frames", str(args.to_frame),
                              "--difftest", ",".join(name for _, name, _ in selected) if args.names else "all",
                              "--difftest-from", str(args.from_frame or 0), "--difftest-every", str(args.every or 211),
                              "--difftest-samples", str(args.samples or 400)], capture_output=True, text=True, cwd=ROOT)
        seen = set()
        for line in run.stdout.splitlines():
            ok = re.match(r"ok   ([0-9A-F]{8}) (\w+): (\d+) calls, .*?, (\d+)-(\d+) instructions", line)
            if ok:
                results.append((int(ok[1], 16), ok[2], int(ok[3]), int(ok[4]), int(ok[5])))
                seen.add(ok[2])
            elif line.startswith("FAIL "):
                failed += 1
                seen.add(line.split()[2])
            if ok or line.startswith(("FAIL ", "    ")):
                print(line)
        missing = [name for _, name, _ in selected if name not in seen]
        if missing or run.returncode not in (0, 1):
            failed += len(missing) or 1
            print(f"the run gave no result for: {', '.join(missing) or 'anything'} (exit status {run.returncode})")
            print("\n".join((run.stdout + run.stderr).splitlines()[-6:]))
    else:
        args.samples, args.every = args.samples or 40, args.every or 499
        args.from_frame = 3700 if args.from_frame is None else args.from_frame
        # One function's test is independent of another's: run several at once.
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            outcomes = list(pool.map(lambda n: test_function(args, *n), selected))
        for (address, name, _), (problems, line, result) in zip(selected, outcomes):
            if problems:
                failed += 1
                print(f"FAIL {address:08X} {name}")
                for problem in problems[:12]:
                    print(f"    {problem}")
            else:
                print(line)
                results.append(result)
    if args.write_progress:
        if failed or args.names:
            print("docs/PROGRESS.md not written: it needs every function, passing")
        else:
            write_progress(results)
            print("wrote docs/PROGRESS.md")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
