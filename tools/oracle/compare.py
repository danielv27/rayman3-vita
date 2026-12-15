#!/usr/bin/env python3
"""Compare two state files (from Dolphin and from our build) taken at the same moment.

Reports differing registers, then differing RAM grouped by region of the game's memory,
with the first differing words of each region. Exit code 0 when nothing differs outside
the ignored ranges, 1 otherwise.

Usage: tools/oracle/compare.py A.r3st B.r3st [--ignore START-END ...] [--words N]
  --ignore takes hex guest addresses, e.g. --ignore 80000000-80000100. Ranges listed in
  tools/oracle/known_differences.txt are always ignored (with their reasons).
"""
import argparse
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import state  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
BASE = 0x80000000


def regions():
    """Named ranges of guest RAM from the DOL header."""
    dol = (ROOT / "local" / "work" / "disc" / "sys" / "main.dol").read_bytes()
    off = struct.unpack_from(">18I", dol, 0x00)
    addr = struct.unpack_from(">18I", dol, 0x48)
    size = struct.unpack_from(">18I", dol, 0x90)
    bss, bss_size = struct.unpack_from(">II", dol, 0xD8)
    out = [(0x80000000, 0x80003100, "low-memory globals and exception vectors")]
    for i in range(18):
        if size[i]:
            kind = f"text{i}" if i < 7 else f"data{i - 7}"
            out.append((addr[i], addr[i] + size[i], f"DOL {kind}"))
    out.append((bss, bss + bss_size, "bss (zero-initialised data)"))
    out.sort()
    # Whatever no section covers: gaps inside the image, then the heap and stacks above it.
    filled, cursor = [], BASE
    for start, end, name in out:
        if start > cursor:
            filled.append((cursor, start, "between sections"))
        if end > cursor:
            filled.append((max(start, cursor), end, name))
            cursor = end
    filled.append((cursor, BASE + state.RAM_SIZE, "heap, stacks and file system table"))
    return filled


def load_known():
    known = []
    path = Path(__file__).resolve().parent / "known_differences.txt"
    if path.exists():
        for line in path.read_text().splitlines():
            body, _, why = line.partition("#")
            if body.strip():
                lo, hi = body.split("-")
                known.append((int(lo, 16), int(hi, 16), why.strip()))
    return known


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("a")
    parser.add_argument("b")
    parser.add_argument("--ignore", action="append", default=[])
    parser.add_argument("--words", type=int, default=8, help="differing words to show per region")
    args = parser.parse_args()

    regs_a, ram_a = state.read(args.a)
    regs_b, ram_b = state.read(args.b)
    print(f"A: {regs_a['source']}\nB: {regs_b['source']}\n")

    differ = 0
    print("Registers:")
    # XER is not compared: Dolphin keeps its carry, overflow and byte-count fields apart and
    # refreshes the copy its GDB stub reports only when the game executes mfxer, so the
    # value Dolphin reports is usually stale (Dolphin 2412, GDBStub.cpp / PowerPC.h).
    for key in ("pc", "lr", "ctr", "cr", "msr", "fpscr"):
        if regs_a[key] != regs_b[key]:
            print(f"  {key:6} {regs_a[key]:08X} {regs_b[key]:08X}")
            differ += 1
    for key in ("gpr", "fpr"):
        for i, (x, y) in enumerate(zip(regs_a[key], regs_b[key])):
            if x != y:
                print(f"  {key[0]}{i:<5} {x:0{8 if key == 'gpr' else 16}X} {y:0{8 if key == 'gpr' else 16}X}")
                differ += 1
    if not differ:
        print("  all equal")
    print("  (XER not compared: Dolphin's GDB stub reports a stale copy)")

    ignored = load_known() + [(int(lo, 16), int(hi, 16), "--ignore")
                              for lo, hi in (r.split("-") for r in args.ignore)]

    def is_ignored(addr):
        return next((why for lo, hi, why in ignored if lo <= addr < hi), None)

    print("\nRAM (differing bytes per region):")
    total = 0
    for start, end, name in regions():
        lo, hi = start - BASE, end - BASE
        a, b = ram_a[lo:hi], ram_b[lo:hi]
        if a == b:
            continue
        words = [start + i for i in range(0, hi - lo, 4) if a[i:i + 4] != b[i:i + 4]]
        shown = [w for w in words if not is_ignored(w)]
        count = sum(1 for x, y in zip(a, b) if x != y)
        skipped = len(words) - len(shown)
        total += len(shown)
        print(f"  {start:08X}-{end:08X} {name}: {count} bytes in {len(words)} words"
              + (f" ({skipped} words ignored)" if skipped else ""))
        for w in shown[: args.words]:
            o = w - BASE
            print(f"      {w:08X}  A {ram_a[o:o + 4].hex().upper()}  B {ram_b[o:o + 4].hex().upper()}")
        if len(shown) > args.words:
            print(f"      … {len(shown) - args.words} more")
    if ignored:
        print("\nIgnored ranges:")
        for lo, hi, why in ignored:
            print(f"  {lo:08X}-{hi:08X}  {why}")
    sys.exit(1 if differ or total else 0)


if __name__ == "__main__":
    main()
