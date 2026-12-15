#!/usr/bin/env python3
"""Survey a GameCube DOL and any REL modules: headers, sections, hashes, SDK strings.

Prints facts about the binaries only (layout, sizes, hashes, short identifying
strings). It never writes game data anywhere.

Usage: tools/gc_survey.py <main.dol> [module.rel ...]
"""
import hashlib
import re
import struct
import sys


def hashes(data):
    return {
        "size": len(data),
        "sha1": hashlib.sha1(data).hexdigest(),
        "sha256": hashlib.sha256(data).hexdigest(),
    }


def parse_dol(data):
    off = struct.unpack_from(">18I", data, 0x00)
    addr = struct.unpack_from(">18I", data, 0x48)
    size = struct.unpack_from(">18I", data, 0x90)
    bss_addr, bss_size, entry = struct.unpack_from(">3I", data, 0xD8)
    sections = []
    for i in range(18):
        if size[i] == 0:
            continue
        kind = "text" if i < 7 else "data"
        idx = i if i < 7 else i - 7
        sections.append((f"{kind}{idx}", off[i], addr[i], size[i]))
    return sections, bss_addr, bss_size, entry


def parse_rel(data):
    (rid, _nxt, _prv, nsec, secoff, nameoff, namesize, ver, bss_size,
     reloff, impoff, impsize, prolog_s, epilog_s, unres_s, _pad,
     prolog, epilog, unres) = struct.unpack_from(">IIIIIIIIIIIIBBBBIII", data, 0)
    align = bss_align = fix = None
    if ver >= 2:
        align, bss_align = struct.unpack_from(">II", data, 0x40)
    if ver >= 3:
        (fix,) = struct.unpack_from(">I", data, 0x48)
    secs = []
    for i in range(nsec):
        o, s = struct.unpack_from(">II", data, secoff + i * 8)
        exe = bool(o & 1)
        secs.append((i, o & ~3, s, exe))
    imps = []
    for i in range(impsize // 8):
        mid, o = struct.unpack_from(">II", data, impoff + i * 8)
        imps.append((mid, o))
    return dict(id=rid, version=ver, nsec=nsec, sections=secs, bss_size=bss_size,
                name_off=nameoff, name_size=namesize, imports=imps,
                prolog=(prolog_s, prolog), epilog=(epilog_s, epilog),
                unresolved=(unres_s, unres), align=align, bss_align=bss_align,
                fix_size=fix)


# Short strings that identify toolchain / SDK builds, not game content.
ID_PATTERNS = [
    rb"<< Dolphin SDK[^>]*>>",
    rb"<< RVL_SDK[^>]*>>",
    rb"Metrowerks[ -~]{0,60}",
    rb"CodeWarrior[ -~]{0,60}",
    rb"MSL_C[ -~]{0,40}",
    rb"Runtime\.PPCEABI[ -~]{0,20}",
    rb"__init_cpp_exceptions",
    rb"(?:Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec|Jan) [ 0-9]\d \d{4}",
    rb"\d\d:\d\d:\d\d",
]


def id_strings(data):
    found = {}
    for pat in ID_PATTERNS:
        for m in re.finditer(pat, data):
            s = m.group(0).decode("latin-1")
            found.setdefault(s, m.start())
    return sorted(found.items(), key=lambda kv: kv[1])


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    dol_path, rel_paths = argv[1], argv[2:]
    data = open(dol_path, "rb").read()
    h = hashes(data)
    print(f"== {dol_path}\n size {h['size']}  sha1 {h['sha1']}\n sha256 {h['sha256']}")
    sections, bss_addr, bss_size, entry = parse_dol(data)
    print(f" entry 0x{entry:08X}  bss 0x{bss_addr:08X}+0x{bss_size:X} (end 0x{bss_addr + bss_size:08X})")
    text_total = data_total = 0
    for name, off, addr, size in sections:
        print(f"  {name:6} file 0x{off:07X}  vaddr 0x{addr:08X}-0x{addr + size:08X}  size 0x{size:07X} ({size})")
        if name.startswith("text"):
            text_total += size
        else:
            data_total += size
    print(f" text total {text_total} bytes, data total {data_total} bytes")
    print(" id strings:")
    for s, off in id_strings(data):
        print(f"  0x{off:07X}  {s}")

    for p in rel_paths:
        rd = open(p, "rb").read()
        h = hashes(rd)
        r = parse_rel(rd)
        print(f"\n== {p}\n size {h['size']}  sha1 {h['sha1']}\n sha256 {h['sha256']}")
        print(f" module id {r['id']}  REL version {r['version']}  sections {r['nsec']}  bss {r['bss_size']}"
              f"  align {r['align']}  bss_align {r['bss_align']}  fix_size {r['fix_size']}")
        print(f" prolog s{r['prolog'][0]}+0x{r['prolog'][1]:X}  epilog s{r['epilog'][0]}+0x{r['epilog'][1]:X}"
              f"  unresolved s{r['unresolved'][0]}+0x{r['unresolved'][1]:X}")
        for i, o, s, exe in r["sections"]:
            if s or o:
                print(f"  sec{i:<2} off 0x{o:06X} size 0x{s:06X} ({s}){'  exec' if exe else ''}")
        print(" imports (module id: 0 = main.dol):", ", ".join(str(m) for m, _ in r["imports"]))
        for s, off in id_strings(rd):
            print(f"  0x{off:06X}  {s}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
