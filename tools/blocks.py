#!/usr/bin/env python3
"""Print the game time the recompiled code charges for each block of a function, and
who calls the function: what a native version's g_charge calls must add up to
(docs/NATIVE.md).

The recompiled code charges time a block at a time (`ctx->downcount -= N` at the start
of the block), and N is not always the number of instructions: some instructions count
more than 1, and a loop moved into a helper (`loop_XXXXXXXX`) is charged by the helper's
own blocks on every pass. This reads the generated code, which is the authority.

Usage: python3 tools/blocks.py ADDRESS [--callers]

Each line is a block: its first address, its charge, how many instructions it holds and
how it ends. Blocks inside a loop helper are marked with the helper's name. With
--callers, also every direct call of (or jump to) the function, with the function the
call is in. Calls through a pointer are not found this way.
"""
import bisect
import pathlib
import re
import signal
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CHUNKS = ROOT / "gen" / "dolrecomp" / "generated" / "chunks"
sys.path.insert(0, str(ROOT / "tools" / "recomp"))
from generate import Dol, find_functions  # noqa: E402

HELPER = re.compile(r"^static void (loop_[0-9A-F]{8})\(")
CHARGE = re.compile(r"^\s*ctx->downcount -= (\d+);")
INSTRUCTION = re.compile(r"^\s*// ([0-9A-F]{8}): (\S+)\s*(.*)")


def chunks_of(address, end):
    """The generated files that hold [address, end): files are named by their first address,
    and a function can run on from one file into the next."""
    files = sorted(CHUNKS.glob("chunk_*.c"), key=lambda p: int(p.stem.rsplit("_", 1)[1], 16))
    firsts = [int(p.stem.rsplit("_", 1)[1], 16) for p in files]
    return files[bisect.bisect_right(firsts, address) - 1:bisect.bisect_left(firsts, end)]


def blocks(address, end):
    """-> [(first address, charge, [(address, mnemonic, operands)], helper or None)] for the
    charged blocks that start in [address, end)."""
    found, current, helper = [], None, None
    lines = [line for path in chunks_of(address, end) for line in path.read_text().splitlines() + ["}"]]
    for line in lines:
        if m := HELPER.match(line):
            helper = m[1]
        elif line.startswith("}"):
            helper, current = None, None
        elif m := CHARGE.match(line):
            current = [None, int(m[1]), [], helper]
        elif m := INSTRUCTION.match(line):
            at = int(m[1], 16)
            if current is not None:
                if current[0] is None:
                    current[0] = at
                    if address <= at < end:
                        found.append(current)
                current[2].append((at, m[2], m[3]))
                if m[2].startswith("b"):  # a branch ends the block; code up to the next charge line is not its
                    current = None
    # The same block can appear twice (once in a helper, once in the function's body).
    unique = {}
    for first, charge, instructions, where in found:
        unique.setdefault((first, where), (first, charge, instructions, where))
    return sorted(unique.values(), key=lambda b: (b[0], b[3] or ""))


def callers(address, starts):
    pattern = re.compile(rf"^\s*// ([0-9A-F]{{8}}): (bl|b)\s+0x{address:08X}\b", re.M)
    sites = set()
    for path in CHUNKS.glob("chunk_*.c"):
        for m in pattern.finditer(path.read_text()):
            sites.add((int(m[1], 16), m[2]))
    return [(site, kind, starts[bisect.bisect_right(starts, site) - 1]) for site, kind in sorted(sites)]


def main():
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    arguments = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(arguments) != 1 or "--help" in sys.argv:
        sys.exit(__doc__)
    address = int(arguments[0], 16)
    starts = sorted(find_functions(Dol((ROOT / "local/work/disc/sys/main.dol").read_bytes())))
    if address not in starts:
        sys.exit(f"{address:08X} is not the start of a function")
    end = starts[starts.index(address) + 1]
    print(f"{address:08X}: {(end - address) // 4} instructions up to {end:08X}")
    for first, charge, instructions, helper in blocks(address, end):
        last_at, mnemonic, operands = instructions[-1]
        ending = f"{mnemonic} {operands}".strip()
        where = f"  in {helper}: charged on every pass through it" if helper else ""
        print(f"  {first:08X}  charge {charge:3}  {len(instructions):3} instructions, to {last_at:08X} ({ending}){where}")
    if "--callers" in sys.argv:
        sites = callers(address, starts)
        print(f"direct calls of {address:08X}: {len(sites)}")
        for site, kind, function in sites:
            print(f"  {site:08X} in {function:08X}{' (a jump: the call is the function\'s end)' if kind == 'b' else ''}")


if __name__ == "__main__":
    main()
