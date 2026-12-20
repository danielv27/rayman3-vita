#!/usr/bin/env python3
"""Disassemble part of main.dol, with function names from config/GRHE41.sym.

Usage: local/venv/bin/python tools/disasm.py START [END | +COUNT]   (run from the repo root)
  START, END   hex addresses or function names; END defaults to the end of the function
  +COUNT       number of instructions
Loads and stores through r2 and r13 (the small-data areas) are shown with the address
they reach; for r2, where the program's constants are, with the value too. An address
taken there (addi rX, r13, offset) is shown as well.
Needs capstone (docs/TOOLCHAIN.md).
"""
import pathlib
import re
import struct
import sys

import capstone

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "recomp"))
from generate import Dol, find_functions  # noqa: E402

BLR = 0x4E800020
SDA_BASE, SDA2_BASE = 0x805DEF80, 0x805E19E0  # r13 and r2, set once by __start (docs/BINARY.md)


def load_symbols():
    names = {}
    for line in (ROOT / "config" / "GRHE41.sym").read_text().splitlines():
        parts = line.split("#")[0].split()
        if len(parts) >= 2:
            names[int(parts[0], 16)] = parts[1]
    return names


def main():
    if len(sys.argv) < 2 or sys.argv[1] in ("-h", "--help"):
        sys.exit(__doc__)
    dol = Dol((ROOT / "local/work/disc/sys/main.dol").read_bytes())
    names = load_symbols()
    by_name = {name: addr for addr, name in names.items()}

    def resolve(text):
        return by_name[text] if text in by_name else int(text, 16)

    start = resolve(sys.argv[1])
    if len(sys.argv) > 2 and sys.argv[2].startswith("+"):
        end = start + 4 * int(sys.argv[2][1:])
    elif len(sys.argv) > 2:
        end = resolve(sys.argv[2])
    else:  # to the next function start
        starts = find_functions(dol)
        end = next((a for a in starts if a > start), start + 0x400)
    md = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN)
    for addr in range(start, end, 4):
        word = dol.word(addr)
        if word is None:
            break
        if addr in names:
            print(f"\n{names[addr]}:")
        decoded = next(md.disasm(struct.pack(">I", word), addr), None)
        text = f"{decoded.mnemonic} {decoded.op_str}" if decoded else f".long 0x{word:08X}"
        if decoded and decoded.mnemonic in ("bl", "b"):
            target = int(decoded.op_str, 16)
            if target in names:
                text += f"    ; {names[target]}"
        # Small-data accesses: the address, and the value main.dol holds there (constants
        # sit at r2; r13's area is mostly variables, zero in the file until the game runs).
        small = decoded and re.fullmatch(r"\w+, (-?0x[0-9a-f]+|-?\d+)\((r2|r13)\)", decoded.op_str)
        if small:
            target = (SDA2_BASE if small[2] == "r2" else SDA_BASE) + int(small[1], 0)
            text += f"    ; {target:08X}"
            value = dol.word(target)
            if small[2] == "r2" and value is not None:
                if decoded.mnemonic.startswith("lfd") and dol.word(target + 4) is not None:
                    bits = value << 32 | dol.word(target + 4)
                    text += f" = {bits:016X} ({struct.unpack('>d', struct.pack('>Q', bits))[0]!r})"
                elif decoded.mnemonic.startswith("lfs"):
                    text += f" = {value:08X} ({struct.unpack('>f', struct.pack('>I', value))[0]!r})"
                else:
                    text += f" = {value:08X}"
        # An address taken in a small-data area (addi rX, r13, offset).
        taken = decoded and decoded.mnemonic in ("addi", "subi") and \
            re.fullmatch(r"\w+, (r2|r13), (-?0x[0-9a-f]+|-?\d+)", decoded.op_str)
        if taken:
            offset = int(taken[2], 0) * (-1 if decoded.mnemonic == "subi" else 1)
            text += f"    ; {(SDA2_BASE if taken[1] == 'r2' else SDA_BASE) + offset:08X}"
        print(f"{addr:08X}  {word:08X}  {text}")


if __name__ == "__main__":
    main()
