#!/usr/bin/env python3
"""Map where the game's own code meets the GameCube SDK in main.dol.

1. Lays out the binary: each SDK library occupies one contiguous block (the linker keeps a
   library's objects together). Blocks are anchored by the functions named in
   config/GRHE41.sym; unnamed functions inside a block belong to it.
2. Finds every direct call (bl) from game code into an SDK block, so we know which SDK
   functions the game uses and which game functions use them. Calls through function
   pointers are not seen here.
3. Finds the game functions that reference each source-file name string (__FILE__ in
   error or assert calls), which anchors the engine's modules.

Usage: tools/map_boundaries.py   (run from the repo root; prints a report)
"""
import bisect
import re
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "recomp"))
from generate import Dol, find_functions  # noqa: E402

SDA_BASE, SDA2_BASE = 0x805DEF80, 0x805E19E0
LIB_COMMENT = re.compile(r"#\s*([A-Za-z ]+?);")


def load_symbols():
    """address -> (name, library) from config/GRHE41.sym. The library is the first word
    of the comment when it reads '# LIB; ...'; version-string entries are named *Init."""
    symbols = {}
    for line in (ROOT / "config" / "GRHE41.sym").read_text().splitlines():
        body, _, comment = line.partition("#")
        parts = body.split()
        if len(parts) != 2:
            continue
        m = LIB_COMMENT.match("#" + comment)
        lib = m.group(1) if m and m.group(1) != "game" else None
        symbols[int(parts[0], 16)] = (parts[1], lib)
    return symbols


def library_blocks(symbols, starts, dol):
    """Contiguous runs of functions from one library -> [(start, end, lib)]. A run ends where
    the next run starts. Where the gap is wider than MAX_GAP (game code follows), it ends
    with its last named function."""
    MAX_GAP = 0x4000
    anchors = sorted((a, lib) for a, (_, lib) in symbols.items() if lib)
    runs = []
    for addr, lib in anchors:
        if runs and runs[-1][2] == lib and addr - runs[-1][1] < MAX_GAP:
            runs[-1][1] = addr
        else:
            runs.append([addr, addr, lib])
    blocks = []
    for i, (start, last, lib) in enumerate(runs):
        section_end = next(a + size for _, a, size in dol.text if a <= last < a + size)
        after_last = min(next((a for a in starts if a > last), section_end), section_end)
        nxt = runs[i + 1][0] if i + 1 < len(runs) else after_last
        end = nxt if nxt - last < MAX_GAP else after_last
        blocks.append((start, end, lib))
    return blocks


def main():
    dol = Dol((ROOT / "local" / "work" / "disc" / "sys" / "main.dol").read_bytes())
    symbols = load_symbols()
    starts = sorted(set(find_functions(dol)) | set(symbols))
    blocks = library_blocks(symbols, starts, dol)
    block_starts = [b[0] for b in blocks]

    def block_of(addr):
        i = bisect.bisect_right(block_starts, addr) - 1
        return blocks[i][2] if i >= 0 and addr < blocks[i][1] else None

    def function_of(addr):
        return starts[bisect.bisect_right(starts, addr) - 1]

    def name(addr):
        return symbols.get(addr, (f"fn_{addr:08X}", None))[0]

    # --- 1. layout
    print("## Layout (blocks of one library; everything else is game code)\n")
    total_sdk = 0
    for start, end, lib in blocks:
        n = sum(1 for s in starts if start <= s < end)
        named = sum(1 for s in symbols if start <= s < end)
        total_sdk += end - start
        print(f"  {start:08X}-{end:08X} {lib:10} {n:4} functions, {named:3} named")
    text = sum(s for _, _, s in dol.text)
    print(f"  library blocks: {total_sdk} of {text} code bytes ({100 * total_sdk / text:.0f}%)\n")

    # --- 2. game -> SDK calls
    calls = defaultdict(Counter)        # lib -> Counter(target)
    callers = defaultdict(set)          # lib -> set(caller function)
    caller_libs = defaultdict(set)      # caller function -> libs
    for o, a, s in dol.text:
        for i in range(0, s, 4):
            w = struct.unpack_from(">I", dol.data, o + i)[0]
            if w >> 26 != 18 or (w & 3) != 1:
                continue
            li = w & 0x03FFFFFC
            target = (a + i + (li - 0x04000000 if li & 0x02000000 else li)) & 0xFFFFFFFF
            src_lib, dst_lib = block_of(a + i), block_of(target)
            if src_lib or not dst_lib or dst_lib in ("C runtime", "TRK", "DB", "MTX"):
                continue
            caller = function_of(a + i)
            calls[dst_lib][target] += 1
            callers[dst_lib].add(caller)
            caller_libs[caller].add(dst_lib)
    print("## Game code -> SDK (direct calls)\n")
    for lib in sorted(calls, key=lambda k: -sum(calls[k].values())):
        sites = sum(calls[lib].values())
        print(f"### {lib}: {len(calls[lib])} functions used, {sites} call sites, {len(callers[lib])} calling game functions")
        for target, count in calls[lib].most_common():
            print(f"    {target:08X} {name(target):32} {count:4}")
        print()

    # --- 3. platform layer: game functions that call the SDK, grouped by address
    print("## Game functions that call the SDK, in address order (runs closer than 0x400)\n")
    groups = []
    for f in sorted(caller_libs):
        if groups and f - groups[-1][-1] < 0x400:
            groups[-1].append(f)
        else:
            groups.append([f])
    for g in groups:
        libs = sorted(set().union(*(caller_libs[f] for f in g)))
        print(f"  {g[0]:08X}-{g[-1]:08X} {len(g):3} functions -> {', '.join(libs)}")
    print()

    # --- 4. source-file strings and the functions that use them
    print("## Source-file names in strings, and the functions that load them\n")
    files = {}
    for m in re.finditer(rb"[A-Za-z0-9_\\/.]{2,60}\.(?:c|cpp|h)\x00", dol.data):
        for o, a, s, _ in dol.sections:
            if o <= m.start() < o + s:
                files[a + m.start() - o] = m.group(0)[:-1].decode()
    refs = defaultdict(set)
    for o, a, s in dol.text:  # lis rX,hi / addi rY,rX,lo pairs, and r2/r13-relative addi
        hi = {}
        for i in range(0, s, 4):
            w = struct.unpack_from(">I", dol.data, o + i)[0]
            op, rd, ra, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
            simm = imm - 0x10000 if imm & 0x8000 else imm
            target = None
            if op == 15 and ra == 0:
                hi[rd] = imm << 16
            elif op == 14 and ra in hi:
                target = (hi[ra] + simm) & 0xFFFFFFFF
            elif op == 14 and ra == 13:
                target = SDA_BASE + simm
            elif op == 14 and ra == 2:
                target = SDA2_BASE + simm
            if target in files:
                refs[files[target]].add(function_of(a + i))
    for addr, fname in sorted(files.items()):
        users = sorted(refs.get(fname, ()))
        shown = ", ".join(f"{u:08X}" for u in users[:6]) + (" …" if len(users) > 6 else "")
        print(f"  {fname:28} string {addr:08X}  used by {len(users):3}: {shown}")


if __name__ == "__main__":
    main()
