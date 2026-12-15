#!/usr/bin/env python3
"""Find the SDK libraries' Init functions in main.dol without symbols.

Each Dolphin SDK library keeps a pointer to its "<< Dolphin SDK - XX release build ... >>"
string in .sdata, and its Init function passes that pointer to OSRegisterVersion:
    lwz r3, version@sda21(r13) ; bl OSRegisterVersion
So: find each string, the pointer to it, the load of that pointer, the function around
the load, and the call that follows. Prints lines in config/GRHE41.sym format.

Usage: tools/find_sdk_inits.py local/work/disc/sys/main.dol
"""
import bisect
import re
import struct
import sys

SDA_BASE = 0x805DEF80  # r13, set in __start (docs/BINARY.md)


def main(path):
    d = open(path, "rb").read()
    off, addr, size = (struct.unpack_from(">18I", d, o) for o in (0x00, 0x48, 0x90))
    sections = [(off[i], addr[i], size[i]) for i in range(18) if size[i]]
    text = [s for i, s in enumerate(sections) if i < sum(1 for j in range(7) if size[j])]

    def to_va(file_offset):
        for o, a, s in sections:
            if o <= file_offset < o + s:
                return a + file_offset - o

    def words(section_list):
        for o, a, s in section_list:
            for i in range(0, s - 3, 4):
                yield a + i, struct.unpack_from(">I", d, o + i)[0]

    def call_target(va, w):
        if w >> 26 == 18 and (w & 3) == 1:
            li = w & 0x03FFFFFC
            return (va + (li - 0x04000000 if li & 0x02000000 else li)) & 0xFFFFFFFF

    code = dict(words(text))
    starts = sorted({t for va, w in code.items() if (t := call_target(va, w))})
    for m in re.finditer(rb"<< Dolphin SDK - (\w+)", d):
        string_va = to_va(m.start())
        for pointer_va, w in words(sections):
            if w != string_va or not -0x8000 <= pointer_va - SDA_BASE < 0x8000:
                continue
            load = 0x806D0000 | ((pointer_va - SDA_BASE) & 0xFFFF)  # lwz r3, offset(r13)
            for va, w2 in code.items():
                if w2 != load:
                    continue
                init = starts[bisect.bisect_right(starts, va) - 1]
                register = next((t for k in (4, 8, 12) if (t := call_target(va + k, code.get(va + k, 0)))), None)
                print(f"{init:08X} {m.group(1).decode()}Init".ljust(30) + f"# version string; registers via {register:08X}")


if __name__ == "__main__":
    main(sys.argv[1])
