#!/usr/bin/env python3
"""Name the GameCube SDK functions in main.dol with Dolphin's signature database.

Dolphin (GPL-2.0+, https://github.com/dolphin-emu/dolphin) ships Data/Sys/totaldb.dsy: for
each known SDK function, a checksum of its instruction opcodes (operands masked out, so it
survives relinking) plus its size and name. This tool reads that file from the local Dolphin
install (path from local/paths.toml), computes the same checksum over every candidate
function in main.dol, and prints the matches. The database is read, never copied into
this repository.

A function matches when the checksum over [start, start + size) equals a database entry
of exactly that size. Functions shorter than MIN_SIZE are skipped: tiny stubs (a lone
blr, "li r3,0; blr") hash alike across unrelated functions. See reject_ambiguous for the
other filters.

Usage: tools/name_sdk_functions.py [--sym]   (run from the repo root)
  default  prints a summary by library
  --sym    prints matches in config/GRHE41.sym format, with the library in the comment
"""
import re
import struct
import sys
import tomllib
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "recomp"))
from generate import Dol, find_functions  # noqa: E402

MIN_SIZE = 16
MAX_SIZE = 0x8000
BLR = 0x4E800020


def load_dsy(path):
    data = Path(path).read_bytes()
    (count,) = struct.unpack_from("<I", data, 0)
    db = {}
    for i in range(count):
        checksum, size = struct.unpack_from("<II", data, 4 + i * 136)
        name = data[12 + i * 136 : 12 + i * 136 + 128].split(b"\0", 1)[0].decode("latin-1")
        db[checksum] = (size, name)
    return db


def opcode_key(opcode):
    """Dolphin's HashSignatureDB::ComputeCodeChecksum, per instruction (Dolphin 2412)."""
    op = opcode & 0xFC000000
    op2 = op3 = 0
    aux = op >> 26
    if aux == 4:
        op2 = opcode & 0x3F
        if op2 in (0, 8, 16, 21, 22):
            op3 = opcode & 0x7C0
    elif aux in (7, 8, 10, 11, 12, 13, 14, 15):
        op2 = opcode & 0x03FF0000
    elif aux in (19, 31, 63):
        op2 = opcode & 0x7FF
    elif aux == 59:
        op2 = opcode & 0x3F
        if op2 < 16:
            op3 = opcode & 0x7C0
    elif 32 <= aux < 56:
        op2 = opcode & 0x03FF0000
    return op | op2 | op3


def candidate_starts(dol):
    """Our function starts, plus each instruction after a blr (functions reached only by a
    tail branch are not call targets)."""
    starts = set(find_functions(dol))
    for o, a, s in dol.text:
        for i in range(0, s - 4, 4):
            if struct.unpack_from(">I", dol.data, o + i)[0] == BLR:
                nxt = a + i + 4
                while dol.is_code(nxt) and dol.word(nxt) == 0:
                    nxt += 4
                if dol.is_code(nxt):
                    starts.add(nxt)
    return sorted(starts)


def match(dol, db):
    sizes = {size for size, _ in db.values()}
    max_size = min(MAX_SIZE, max(sizes))
    starts = candidate_starts(dol)
    found = {}
    for n, start in enumerate(starts):
        limit = starts[n + 1] if n + 1 < len(starts) else start + max_size
        checksum, addr = 0, start
        best = None
        while addr < limit and addr - start < max_size and dol.is_code(addr):
            checksum = ((checksum << 17) & 0xFFFE0000) | ((checksum >> 15) & 0x0001FFFF)
            checksum ^= opcode_key(dol.word(addr))
            addr += 4
            size = addr - start
            if size >= MIN_SIZE and size in sizes:
                entry = db.get(checksum)
                if entry and entry[0] == size:
                    best = (size, entry[1])  # keep the longest match
        if best:
            found[start] = best
    return reject_ambiguous(found)


def reject_ambiguous(found):
    """The database also holds functions from other games. Their short, generic bodies match
    unrelated code here. Drop C++ member names (SDK and C runtime are plain C) and any name
    that matched at more than one address (a real function exists once)."""
    count = defaultdict(int)
    for _, name in found.values():
        count[name] += 1
    return {a: (size, name) for a, (size, name) in found.items()
            if count[name] == 1 and "::" not in name and "(" not in name}


C_RUNTIME = re.compile(r"^(__[A-Za-z0-9_]+|[a-z][a-z0-9]{0,11})#?$")
NEIGHBOUR_GAP = 0x3000


def classify(found):
    """Assign each match a library, or drop it. A name is kept if it has an SDK prefix; if it
    sits between two matches of the same library (a library's internal helpers have plain
    names: VerifyFAT, cbForStateReadingFST); or if it looks like a C runtime name. Anything
    else is a stray match from another game in the database."""
    prefixed = sorted((a, library_of(n)) for a, (_, n) in found.items() if library_of(n))
    result = {}
    for addr, (size, name) in sorted(found.items()):
        lib = library_of(name)
        if not lib:
            before = [p for p in prefixed if p[0] < addr]
            after = [p for p in prefixed if p[0] > addr]
            if (before and after and before[-1][1] == after[0][1]
                    and after[0][0] - before[-1][0] < NEIGHBOUR_GAP):
                lib = before[-1][1]
            elif C_RUNTIME.match(name) and not name.startswith("__sinit_"):
                lib = "C runtime"
        if lib:
            result[addr] = (size, name.rstrip("#"), lib)
    return result


LIBRARIES = [  # name prefix -> library, longest prefix first
    ("__OS", "OS"), ("OS", "OS"), ("__DVD", "DVD"), ("DVD", "DVD"), ("__VI", "VI"), ("VI", "VI"),
    ("__GX", "GX"), ("GX", "GX"), ("__PAD", "PAD"), ("PAD", "PAD"), ("SPEC", "PAD"),
    ("__CARD", "CARD"), ("CARD", "CARD"), ("__AX", "AX"), ("AX", "AX"), ("__ARQ", "ARQ"),
    ("ARQ", "ARQ"), ("__AR", "AR"), ("AR", "AR"), ("__DSP", "DSP"), ("DSP", "DSP"),
    ("__AI", "AI"), ("AI", "AI"), ("__SI", "SI"), ("SI", "SI"), ("__EXI", "EXI"), ("EXI", "EXI"),
    ("THP", "THP"), ("MTX", "MTX"), ("PSMTX", "MTX"), ("C_MTX", "MTX"), ("PSVEC", "MTX"),
    ("C_VEC", "MTX"), ("VEC", "MTX"), ("PSQUAT", "MTX"), ("C_QUAT", "MTX"), ("QUAT", "MTX"),
    ("DB", "DB"), ("__DB", "DB"), ("GBA", "GBA"), ("__GBA", "GBA"), ("MIX", "MIX"),
    ("SYN", "SYN"), ("SEQ", "SEQ"), ("SP", "SP"), ("TRK", "TRK"), ("__TRK", "TRK"),
]


def library_of(name):
    for prefix, lib in LIBRARIES:
        if name.startswith(prefix):
            return lib
    return None


def dolphin_db_path():
    paths = tomllib.loads((ROOT / "local" / "paths.toml").read_text())
    app = paths.get("dolphin", {}).get("app", "/Applications/Dolphin.app")
    return Path(app) / "Contents" / "Resources" / "Sys" / "totaldb.dsy"


def main():
    db = load_dsy(dolphin_db_path())
    dol = Dol((ROOT / "local" / "work" / "disc" / "sys" / "main.dol").read_bytes())
    found = classify(match(dol, db))
    if "--sym" in sys.argv:
        for addr, (size, name, lib) in sorted(found.items()):
            print(f"{addr:08X} {name}".ljust(36) + f"# {lib}; Dolphin signature, {size} bytes")
        return
    by_lib = defaultdict(list)
    for addr, (size, name, lib) in found.items():
        by_lib[lib].append(name)
    print(f"{len(db)} signatures in the database; {len(found)} functions named")
    for lib, names in sorted(by_lib.items(), key=lambda kv: -len(kv[1])):
        print(f"  {lib:18} {len(names):4}")


if __name__ == "__main__":
    main()
