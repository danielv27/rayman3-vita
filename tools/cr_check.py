#!/usr/bin/env python3
"""Check that native functions set condition-register bits where their originals do.

Before a call of a function with a variable argument list (sprintf, OSReport, OSPanic and
the like) the original says with bit 6 of the condition register whether float arguments
are passed: `crclr 6` (crxor 6,6,6) for none, `crset 6` (creqv 6,6,6) for some. The callee
stores f1-f8 in its frame, or skips that, by the bit. A native caller that leaves the bit
as it finds it matches the original only while the bit happens to be clear, and no
differential test shows the difference then (docs/NATIVE.md, "A call with a variable
argument list").

For every function in src/native/natives.def this looks through the original's code for
condition-register logical instructions (crand, cror, crxor, crnand, crnor, creqv,
crandc, crorc) and counts the g_set_cr_bit calls in the native function's body. It prints
one line per function that has such an instruction:
  ok    as many g_set_cr_bit calls as the original has instructions, or more;
  MISS  fewer.
The calls are counted in the function's own body and in the static helpers of its file
that it uses (one level down). The exit status is 1 when any line says MISS.

Usage: local/venv/bin/python tools/cr_check.py   (run from the repo root)
"""

import bisect
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "recomp"))
from generate import Dol, find_functions  # noqa: E402

# Extended opcodes of the condition-register logical instructions (primary opcode 19).
CR_LOGICAL = {257: "crand", 449: "cror", 193: "crxor", 225: "crnand", 33: "crnor", 289: "creqv",
              129: "crandc", 417: "crorc"}


def natives():
    text = (ROOT / "src" / "native" / "natives.def").read_text()
    return [(int(a, 16), name) for a, name in re.findall(r"^NATIVE\((0x[0-9A-Fa-f]+),\s*(\w+),", text, re.M)]


def block_from(text, brace):
    """The text of the braces block that opens at text[brace], braces included."""
    depth = 0
    for i in range(brace, len(text)):
        depth += (text[i] == "{") - (text[i] == "}")
        if depth == 0:
            return text[brace:i + 1]
    return text[brace:]


def body_of(name, sources):
    """-> (file name, the native function's body with the bodies of the file's static
    helpers it uses, one level down), or (None, "")."""
    for file_name, text in sources.items():
        match = re.search(r"^void " + re.escape(name) + r"\(void\)\s*\{", text, re.M)
        if not match:
            continue
        body = block_from(text, match.end() - 1)
        for helper in re.finditer(r"^static [^;{}()]*?\b(\w+)\([^;{}]*\)\s*\{", text, re.M):
            if re.search(r"\b" + re.escape(helper.group(1)) + r"\(", body):
                body += block_from(text, helper.end() - 1)
        return file_name, body
    return None, ""


def main():
    dol = Dol((ROOT / "local/work/disc/sys/main.dol").read_bytes())
    starts = sorted(find_functions(dol))
    sources = {p.name: p.read_text() for p in sorted((ROOT / "src" / "native").glob("*.c"))}
    listed = natives()
    with_cr, missing = 0, 0
    for addr, name in listed:
        i = bisect.bisect_right(starts, addr)
        end = starts[i] if i < len(starts) else addr + 0x400
        found = []
        for at in range(addr, end, 4):
            word = dol.word(at)
            if word is None:
                break
            if word >> 26 == 19 and (word >> 1) & 0x3FF in CR_LOGICAL:
                found.append((at, CR_LOGICAL[(word >> 1) & 0x3FF], (word >> 21) & 31))
        if not found:
            continue
        with_cr += 1
        file_name, body = body_of(name, sources)
        calls = body.count("g_set_cr_bit")
        ok = calls >= len(found)
        missing += not ok
        places = ", ".join(f"{at:08X} {kind} {bit}" for at, kind, bit in found)
        print(f"{'ok  ' if ok else 'MISS'}  {addr:08X} {name} [{file_name}]: g_set_cr_bit x{calls}; original: {places}")
    print(f"{len(listed)} native functions, {with_cr} whose original has a condition-register instruction, "
          f"{missing} without the matching g_set_cr_bit")
    sys.exit(1 if missing else 0)


if __name__ == "__main__":
    main()
