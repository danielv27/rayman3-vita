#!/usr/bin/env python3
"""Summarise one frame's calls into a block of code, from a --trace-frame log.

Shows which functions of the block are entered from outside it (the block's interface as
the game uses it in that frame), how often and from where, and which named SDK functions
the block calls. Used for docs/RENDERER.md.

Usage: build/rayman3 --frames N+2 --input SCRIPT --trace-frame N | tools/analyze_frame.py [LO HI]
  LO HI default to the graphics block, 80141400 8017B400.
"""
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SDK = [(0x800A2650, 0x800C7FEC), (0x8017C444, 0x801813A8), (0x8001208C, 0x80026A9C), (0x80003100, 0x80005620)]
CALL = re.compile(r"call ([0-9A-F]{8}) (\S*)\s+r3=([0-9A-F]{8}) r4=([0-9A-F]{8}) r5=([0-9A-F]{8}) from ([0-9A-F]{8})")


def main():
    lo, hi = (int(x, 16) for x in sys.argv[1:3]) if len(sys.argv) >= 3 else (0x80141400, 0x8017B400)
    names = {}
    for line in (ROOT / "config" / "GRHE41.sym").read_text().splitlines():
        parts = line.split("#")[0].split()
        if len(parts) == 2:
            names[int(parts[0], 16)] = parts[1]
    entries, callers, sdk_calls, inside = collections.Counter(), collections.defaultdict(collections.Counter), collections.Counter(), collections.Counter()
    total = 0
    for line in sys.stdin:
        m = CALL.search(line)
        if not m:
            continue
        total += 1
        target, source = int(m.group(1), 16), int(m.group(6), 16)
        in_block = lo <= target < hi
        from_block = lo <= source < hi
        if in_block:
            inside[target] += 1
        if in_block and not from_block and not any(a <= source < b for a, b in SDK):
            entries[target] += 1
            callers[target][source & ~0xFFF] += 1
        if from_block and any(a <= target < b for a, b in SDK):
            sdk_calls[names.get(target, f"{target:08X}")] += 1
    print(f"{total} calls in the frame; {sum(inside.values())} to {len(inside)} functions of {lo:08X}-{hi:08X}")
    print(f"\nEntered from outside: {len(entries)} functions, {sum(entries.values())} calls")
    for target, count in entries.most_common():
        where = ", ".join(f"{page:08X}x{n}" for page, n in callers[target].most_common(3))
        print(f"  {target:08X} {names.get(target, ''):<26} {count:6d}   from {where}")
    print(f"\nSDK functions called from the block: {len(sdk_calls)}, {sum(sdk_calls.values())} calls")
    print("  " + ", ".join(f"{name} x{n}" for name, n in sdk_calls.most_common(40)))


if __name__ == "__main__":
    main()
