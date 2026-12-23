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

A block's charge is what entering it at its start costs. Three things cost otherwise, and
are shown on lines of their own, marked "!":
  - the function runs from one generated file (chunk) into the next: a note at the top;
  - a branch lands in the middle of a block, or in another chunk: the generated code
    jumps to the label at the target, in the chunk that holds it, and charges what
    follows that label up to the next charge, which can be nothing. The branch's block
    line says "-> !" and a "!" line under the target's block says what is charged;
  - a loop moved into a helper (loop_XXXXXXXX): a summary of what the helper charges
    per pass and what the function charges around it.
"""
import bisect
import functools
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
LABEL = re.compile(r"^label_([0-9A-F]{8}):")
MAIN = re.compile(r"^void func_[0-9A-F]{8}\(")
SET_PC = re.compile(r"^\s*ctx->pc = 0x([0-9A-F]{8})u;")
GOTO = re.compile(r"goto label_([0-9A-F]{8});")
LOOP_CALL = re.compile(r"^\s*(loop_[0-9A-F]{8})\(ctx\);")
TARGET = re.compile(r"0x([0-9A-F]{8})$")


@functools.cache
def chunk_files():
    """-> ([first address], [path]) of the generated files, in address order."""
    files = sorted(CHUNKS.glob("chunk_*.c"), key=lambda p: int(p.stem.rsplit("_", 1)[1], 16))
    return [int(p.stem.rsplit("_", 1)[1], 16) for p in files], files


def chunks_of(address, end):
    """The generated files that hold [address, end): files are named by their first address,
    and a function can run on from one file into the next."""
    firsts, files = chunk_files()
    return files[bisect.bisect_right(firsts, address) - 1:bisect.bisect_left(firsts, end)]


def chunk_of(address):
    firsts, files = chunk_files()
    return files[bisect.bisect_right(firsts, address) - 1]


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


@functools.cache
def chunk_code(path):
    """-> (events, labels, helpers) of a generated file. events: the chunk function's body in
    order, as ("label", address), ("charge", n), ("instruction", address, mnemonic, operands),
    ("goto", address) (a jump inside the chunk), ("leave", address or None) (pc set, then
    back to the dispatcher: a call, a jump into another chunk, the budget check) and
    ("loop", helper); labels: {address: index of its label in events}; helpers:
    {name: events of the helper, ending in ("exit", the address its last pass goes on at)}."""
    events, labels, helpers = [], {}, {}
    into, pc, switch = None, None, False
    for line in path.read_text().splitlines():
        if m := HELPER.match(line):
            into = helpers[m[1]] = []
        elif MAIN.match(line):
            into, switch = None, True  # the entry switch comes first: its gotos are not code
        elif line.startswith("return_dispatch_") or line.startswith("}"):
            if into is not None and into is not events:
                into.append(("exit", pc))  # a helper ends with the pc its last pass goes on at
            into, switch = None, False
        elif switch and LABEL.match(line):
            into, switch = events, False
        if into is None or HELPER.match(line):
            continue
        if m := LABEL.match(line):
            if into is events:
                labels[int(m[1], 16)] = len(events)
            into.append(("label", int(m[1], 16)))
            pc = None
        elif m := CHARGE.match(line):
            into.append(("charge", int(m[1])))
        elif m := INSTRUCTION.match(line):
            into.append(("instruction", int(m[1], 16), m[2], m[3]))
            pc = None
        elif m := SET_PC.match(line):
            pc = int(m[1], 16)
        elif line.strip() == "return;":
            into.append(("leave", pc))
        elif m := LOOP_CALL.match(line):
            into.append(("loop", m[1]))
            pc = None
        elif m := GOTO.search(line):
            into.append(("goto", int(m[1], 16)))
    return events, labels, helpers


def unconditional(mnemonic, operands):
    return mnemonic in ("b", "blr", "bctr") or (mnemonic in ("bc", "bclr", "bcctr") and operands.startswith("20,"))


def arrival(target, depth=0):
    """What the generated code charges when a jump lands on target: the label there, in the
    chunk that holds it, and what follows it in that chunk up to the next charge.
    -> ("charge", n) (a charge right at the label), ("loop", helper), ("none",) (no label:
    the dispatcher drops the jump), or ("free", [instructions run before the next charge],
    address the run goes on to, or None if it ends in an unconditional branch)."""
    events, labels, _ = chunk_code(chunk_of(target))
    if target not in labels:
        return ("none",)
    run, expected = [], []
    for event in events[labels[target] + 1:]:
        if event[0] == "charge":
            if not run:
                return "charge", event[1]
            return "free", run, run[-1][1] + 4  # the next block
        if event[0] == "loop" and not run:
            return "loop", event[1]
        if event[0] == "instruction":
            run.append(event)
            if unconditional(event[2], event[3]):
                return "free", run, None
            branch = TARGET.search(event[3]) if event[2].startswith("b") else None
            expected = [int(branch[1], 16)] if branch else [None] if event[2].startswith("b") else []
        elif event[0] == "leave" and run:
            if event[1] in expected:
                expected.remove(event[1])  # the branch taken, or the call
            else:  # back to the dispatcher, which lands on the label of the next address: off the
                # chunk's end into the next chunk, or after an instruction the runtime carries out
                then = event[1] if event[1] is not None else run[-1][1] + 4
                after = arrival(then, depth + 1) if depth < 8 else ("charge", None)
                if after[0] == "free":
                    return "free", run + after[1], after[2]
                return "free", run, then
    return "free", run, None


def describe_arrival(target):
    how = arrival(target)
    if how[0] == "charge":
        return f"charged {how[1]}, as the block at {target:08X}"
    if how[0] == "loop":
        return f"runs {how[1]} (below)"
    if how[0] == "none":
        return "no label there: the generated code cannot land on it"
    _, run, then = how
    count = f"{len(run)} instruction{'s' if len(run) > 1 else ''}"
    if then is None:
        return f"charged 0 for {run[0][1]:08X}-{run[-1][1]:08X} ({count}, to the {run[-1][2]})"
    return f"charged 0 for {run[0][1]:08X}-{run[-1][1]:08X} ({count}), then the block at {then:08X} charges its own"


@functools.cache
def branches(address, end):
    """-> [(source, mnemonic, operands, target, how)] for every branch with a target in the
    function's own code (not in loop helpers), how being "goto" (within the chunk) or
    "leave" (back to the dispatcher, into the chunk that holds the target)."""
    found = []
    for path in chunks_of(address, end):
        events = chunk_code(path)[0]
        for i, event in enumerate(events):
            if event[0] != "instruction" or not address <= event[1] < end:
                continue
            _, at, mnemonic, operands = event
            target = TARGET.search(operands)
            if not mnemonic.startswith("b") or mnemonic in ("bl", "bla") or not target:
                continue
            target = int(target[1], 16)
            ways = set()
            for e in events[i + 1:]:
                if e[0] in ("instruction", "label"):
                    break
                if e[0] in ("goto", "leave") and e[1] == target:
                    ways.add(e[0])
            how = "goto" if "goto" in ways else "leave" if ways else None  # a loop's budget check leaves too
            found.append((at, mnemonic, operands, target, how))
    return found


def loop_summary(helper, address, end, listed):
    """Lines that say what a loop helper charges and how the function gets in and out, read
    from the helper's code."""
    start = int(helper[5:], 16)
    events, labels, helpers = chunk_code(chunk_of(start))
    code = helpers[helper]
    instructions = [e for e in code if e[0] == "instruction"]
    charges = [str(e[1]) for e in code if e[0] == "charge"]
    first, last = instructions[0][1], instructions[-1][1]
    lines = [f"! {helper}: {first:08X}-{last:08X}, {len(instructions)} instructions; each pass, "
             f"the first one too, charges {' + '.join(charges) or 'nothing'}"
             + ("" if charges == [str(len(instructions))] else f", not {len(instructions)}")]
    for i, e in enumerate(code):
        if e[0] == "goto":
            source = next(x for x in reversed(code[:i]) if x[0] == "instruction")
            lines.append(f"!     {source[1]:08X} ({source[2]} {source[3]}) starts another pass at {e[1]:08X}")

    def block_of(at):
        return next((f" (the block at {begin:08X}, charge {charge})" for begin, charge, held, where in listed
                     if where is None and begin <= at <= held[-1][0]), "")

    entries = [f"{mnemonic} at {at:08X}{block_of(at)}" for at, mnemonic, _, target, _ in branches(address, end)
               if target == start]
    i = labels.get(start)
    if i is not None:
        before = next((e for e in reversed(events[:i]) if e[0] in ("instruction", "loop", "leave")), None)
        if before and before[0] == "instruction" and before[1] == start - 4 and not unconditional(before[2], before[3]):
            entries.append(f"falling through from {before[1]:08X}{block_of(before[1])}")
    lines.append(f"!     entered at {start:08X} from {', '.join(entries) or 'nowhere in this function'}")
    exit_at = code[-1][1] if code[-1][0] == "exit" else None
    if exit_at is not None:
        lines.append(f"!     after its last pass it goes on at {exit_at:08X}: {describe_arrival(exit_at)}")
    return lines


def callers(address, starts):
    pattern = re.compile(rf"^\s*// ([0-9A-F]{{8}}): (bl|b)\s+0x{address:08X}\b", re.M)
    sites = set()
    for path in CHUNKS.glob("chunk_*.c"):
        for m in pattern.finditer(path.read_text()):
            sites.add((int(m[1], 16), m[2]))
    return [(site, kind, starts[bisect.bisect_right(starts, site) - 1]) for site, kind in sorted(sites)]


def special_targets(address, end, listed):
    """-> ({source: mark for its block line}, {target: line}) for the branches whose target
    is not the start of a block of the function's own body in the same chunk: the line
    says what landing there by such a branch is charged."""
    marks, sources = {}, {}
    starts = {first for first, _, _, helper in listed if helper is None}
    for at, mnemonic, operands, target, how in branches(address, end):
        if not address <= target < end:
            continue
        other = chunk_of(target) != chunk_of(at)
        if not other and (target in starts or arrival(target)[0] == "loop"):
            continue
        mid = "" if target in starts else "mid-block "
        marks[at] = f"  -> ! {mid}{target:08X}, {'in another chunk' if other else 'not a block start'}"
        where = ("from the chunk before" if at < target else "from the chunk after") if other else "from this chunk"
        where += ", through the dispatcher" if how == "leave" else ""
        sources.setdefault(target, {}).setdefault(where, []).append(f"{mnemonic} at {at:08X}")
    return marks, {target: f"! {target:08X}  landed on by "
                           f"{'; '.join(', '.join(found) + f' ({where})' for where, found in by.items())}: "
                           f"{describe_arrival(target)}"
                   for target, by in sources.items()}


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
    for path in chunks_of(address, end)[1:]:
        first = int(path.stem.rsplit("_", 1)[1], 16)
        print(f"! chunk boundary at {first:08X}: from there on the code is in {path.name}, and a jump"
              f" across the boundary lands on that chunk's label; running on into it: {describe_arrival(first)}")
    listed = blocks(address, end)
    marks, extra = special_targets(address, end, listed)
    pending = sorted(extra.items())
    for first, charge, instructions, helper in listed:
        while pending and pending[0][0] < first:
            print(pending.pop(0)[1])
        last_at, mnemonic, operands = instructions[-1]
        ending = f"{mnemonic} {operands}".strip()
        where = f"  in {helper}: charged on every pass through it" if helper else ""
        mark = marks.get(last_at, "") if not helper else ""
        print(f"  {first:08X}  charge {charge:3}  {len(instructions):3} instructions, to {last_at:08X} ({ending}){where}{mark}")
    for _, line in pending:
        print(line)
    for helper in sorted({helper for _, _, _, helper in listed if helper}):
        print("\n".join(loop_summary(helper, address, end, listed)))
    if "--callers" in sys.argv:
        sites = callers(address, starts)
        print(f"direct calls of {address:08X}: {len(sites)}")
        for site, kind, function in sites:
            print(f"  {site:08X} in {function:08X}{' (a jump: the call is the function\'s end)' if kind == 'b' else ''}")


if __name__ == "__main__":
    main()
