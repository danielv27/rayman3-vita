#!/usr/bin/env python3
"""Recompile the player's main.dol to C under gen/ (never committed).

Steps, each skipped when already up to date:
  1. Read local/paths.toml; extract the disc to local/work/disc if needed (nodtool,
     downloaded into local/tools at the pinned release if it is not there).
  2. Check main.dol against the hash recorded in docs/BINARY.md.
  3. Fetch and build DolRecomp at the pinned commit into local/tools/DolRecomp.
  4. Run it (C backend) into gen/dolrecomp/.
  5. Find function starts and add an R3_FN(index) check at each one in the generated
     chunks, so the runtime can trace or replace any function (see src/guest/guest.h).
  6. Write gen/r3_functions.{h,c}: the function table.

Usage: tools/recomp/generate.py [--force]
"""
import bisect
import hashlib
import os
import platform
import re
import struct
import subprocess
import sys
import tomllib
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GEN = ROOT / "gen"
TOOLS = ROOT / "local" / "tools"
DISC = ROOT / "local" / "work" / "disc"

DOLRECOMP_URL = "https://github.com/ExpansionPak/DolRecomp.git"
DOLRECOMP_REV = "02e27aca1c408cfcb2a4079a3a5b5ab3ae39d340"  # docs/decisions/0001-recompiler.md
MAIN_DOL_SHA256 = "5096e6f89d49563baeaa554aafaf862e29445db22f419d13a6d8db1840a591db"  # docs/BINARY.md

# nodtool reads the disc image (RVZ, ISO and others). Release binaries of encounter/nod,
# checked against the digests GitHub lists for the release (docs/TOOLCHAIN.md).
NODTOOL_URL = "https://github.com/encounter/nod/releases/download/v2.0.0-alpha.12/nodtool-"
NODTOOL_SHA256 = {
    "macos-arm64": "524c0b27c0c4289e435df4474d288ea7e63d6a34814cc7c650231688dd1e53b4",
    "macos-x86_64": "d1e7ba904c2e557fafbd3bf2d9b75a7901a2bf1568c0fb3a505fca0f30b0a833",
    "linux-x86_64": "ee8345c004248eb82a86dd0c6068e0fcf3dc75baf68d18fe949bf4589822f5a5",
    "linux-aarch64": "33e801c0e4aee7e714ad84e89521f50e2f79005571b9d4779b695e44ea21ff99",
}

BLR = 0x4E800020


def run(*cmd, **kw):
    subprocess.run([str(c) for c in cmd], check=True, **kw)


def ensure_nodtool():
    exe = TOOLS / "nodtool"
    if exe.exists():
        return exe
    system = {"Darwin": "macos", "Linux": "linux"}.get(platform.system())
    machine = {"arm64": "arm64" if system == "macos" else "aarch64", "aarch64": "aarch64",
               "x86_64": "x86_64", "AMD64": "x86_64"}.get(platform.machine())
    name = f"{system}-{machine}"
    if name not in NODTOOL_SHA256:
        sys.exit(f"no nodtool download is listed for {platform.system()} {platform.machine()}: put a nodtool "
                 f"binary at {exe} (https://github.com/encounter/nod), or extract the disc to {DISC} yourself")
    print(f"downloading nodtool ({name}) to {exe}")
    with urllib.request.urlopen(NODTOOL_URL + name) as response:
        data = response.read()
    digest = hashlib.sha256(data).hexdigest()
    if digest != NODTOOL_SHA256[name]:
        sys.exit(f"the nodtool download does not match its recorded digest (sha256 {digest}); not installed")
    TOOLS.mkdir(parents=True, exist_ok=True)
    exe.write_bytes(data)
    exe.chmod(0o755)
    return exe


def ensure_disc():
    dol = DISC / "sys" / "main.dol"
    if not dol.exists():
        config = ROOT / "local" / "paths.toml"
        if not config.exists():
            sys.exit(f"{config} is missing: copy paths.example.toml there and set [gamecube] image to your disc image")
        image = Path(tomllib.loads(config.read_text())["gamecube"]["image"]).expanduser()
        if not image.exists():
            sys.exit(f"the disc image named in {config} does not exist: {image}")
        print(f"extracting disc image to {DISC}")
        run(ensure_nodtool(), "extract", "-q", image, DISC)
    digest = hashlib.sha256(dol.read_bytes()).hexdigest()
    if digest != MAIN_DOL_SHA256:
        sys.exit(f"main.dol is not the GRHE41 v1.00 executable (sha256 {digest}); see docs/BINARY.md")
    return dol


def ensure_dolrecomp():
    src = TOOLS / "DolRecomp"
    exe = src / "build" / "dolrecomp"
    if not src.exists():
        run("git", "clone", "-q", DOLRECOMP_URL, src)
    head = subprocess.run(["git", "-C", str(src), "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
    if head != DOLRECOMP_REV:
        run("git", "-C", src, "fetch", "-q", "origin")
        run("git", "-C", src, "checkout", "-q", DOLRECOMP_REV)
        run("git", "-C", src, "submodule", "update", "-q", "--init", "--recursive")
    if not exe.exists() or head != DOLRECOMP_REV:
        run("git", "-C", src, "submodule", "update", "-q", "--init", "--recursive")
        run("cmake", "-S", src, "-B", src / "build", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", stdout=subprocess.DEVNULL)
        run("cmake", "--build", src / "build", "--target", "dolrecomp", stdout=subprocess.DEVNULL)
    return src, exe


class Dol:
    def __init__(self, data):
        self.data = data
        off = struct.unpack_from(">18I", data, 0x00)
        addr = struct.unpack_from(">18I", data, 0x48)
        size = struct.unpack_from(">18I", data, 0x90)
        self.sections = [(off[i], addr[i], size[i], i < 7) for i in range(18) if size[i]]
        self.text = [(o, a, s) for o, a, s, is_text in self.sections if is_text]
        self.entry = struct.unpack_from(">I", data, 0xE0)[0]

    def is_code(self, va):
        return any(a <= va < a + s for _, a, s in self.text) and va % 4 == 0

    def word(self, va):
        for o, a, s, _ in self.sections:
            if a <= va < a + s:
                return struct.unpack_from(">I", self.data, o + va - a)[0]
        return None


SYMBOLS = ROOT / "config" / "GRHE41.sym"


def named_functions():
    """Addresses in config/GRHE41.sym. Interrupt handlers and callbacks are only ever
    passed by address (lis/addi), so the scans below miss them; naming one adds it."""
    addrs = set()
    for line in SYMBOLS.read_text().splitlines():
        parts = line.split("#")[0].split()
        if len(parts) >= 2:
            addrs.add(int(parts[0], 16))
    return addrs


def find_functions(dol):
    """Function starts: entry point, direct call targets, code pointers stored in data
    (virtual tables, callbacks) that follow a function end, stack-frame prologues that
    follow a function end, and every named function."""
    starts = {dol.entry} | {a for a in named_functions() if dol.is_code(a)}
    for o, a, s in dol.text:
        for i in range(0, s, 4):
            w = struct.unpack_from(">I", dol.data, o + i)[0]
            if w >> 26 == 18 and (w & 3) == 1:  # bl
                li = w & 0x03FFFFFC
                if li & 0x02000000:
                    li -= 0x04000000
                target = (a + i + li) & 0xFFFFFFFF
                if dol.is_code(target):
                    starts.add(target)
    # A function that sets up a stack frame, right after the end of the one before it.
    # This finds functions that are only ever called through a pointer set at run time
    # (the per-frame logic function is one).
    for o, a, s in dol.text:
        for i in range(4, s, 4):
            before, word = struct.unpack_from(">II", dol.data, o + i - 4)
            if before == BLR and (word == 0x7C0802A6 or (word >> 16 == 0x9421 and word & 0x8000)):  # mflr r0 / stwu r1,-N(r1)
                starts.add(a + i)
    for o, a, s, is_text in dol.sections:
        if is_text:
            continue
        for i in range(0, s - 3, 4):
            target = struct.unpack_from(">I", dol.data, o + i)[0]
            if target in starts or not dol.is_code(target):
                continue
            before = dol.word(target - 4)
            # Accept a data pointer only where the previous word ends a function or is padding.
            if before is None or before == BLR or before == 0 or before >> 26 == 18 or before == 0x4E800420:
                starts.add(target)
    return sorted(starts)


LABEL = re.compile(rb"^label_([0-9A-F]{8}):$")
CHUNK_FUNC = re.compile(rb"^void func_[0-9A-F]{8}\(CPUState\* ctx\) \{$")


def instrument(chunks_dir, starts):
    index = {a: i for i, a in enumerate(starts)}
    done = 0
    for path in sorted(chunks_dir.glob("*.c")):
        out, in_main = [], False
        for line in path.read_bytes().split(b"\n"):
            out.append(line)
            if CHUNK_FUNC.match(line):
                in_main = True
            elif in_main:
                m = LABEL.match(line)
                if m:
                    i = index.get(int(m.group(1), 16))
                    if i is not None:
                        out.append(b"    R3_FN(%d);" % i)
                        done += 1
        path.write_bytes(b"\n".join(out))
    return done


def main():
    force = "--force" in sys.argv
    dol_path = ensure_disc()
    src, exe = ensure_dolrecomp()
    stamp = GEN / "stamp"
    # Naming a function regenerates only if it adds a function start.
    dol = Dol(dol_path.read_bytes())
    starts = find_functions(dol)
    key = "\n".join([DOLRECOMP_REV, MAIN_DOL_SHA256, hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                     hashlib.sha256(repr(starts).encode()).hexdigest()])
    if not force and stamp.exists() and stamp.read_text() == key:
        return
    out = GEN / "dolrecomp"
    if out.exists():
        run("rm", "-rf", out)
    GEN.mkdir(exist_ok=True)
    log = subprocess.run([str(exe), f"-j{os.cpu_count() or 4}", "--gamecube", str(dol_path), str(out)],
                         capture_output=True, text=True)
    (GEN / "dolrecomp.log").write_text(log.stdout + log.stderr)
    if log.returncode != 0:
        sys.exit(f"dolrecomp failed; see {GEN / 'dolrecomp.log'}")
    unknown = sum(int(n) for n in re.findall(r"(\d+) unknown", log.stdout))
    if unknown:
        sys.exit(f"dolrecomp left {unknown} unknown instructions; see {GEN / 'dolrecomp.log'}")

    hooked = instrument(out / "generated" / "chunks", starts)
    if hooked != len(starts):
        sys.exit(f"only {hooked} of {len(starts)} function starts found in the generated code")

    (GEN / "r3_functions.h").write_text(
        "// Generated by tools/recomp/generate.py. Function starts in main.dol, sorted.\n"
        f"#define R3_FN_COUNT {len(starts)}\n"
        f"#define R3_ENTRY_POINT 0x{dol.entry:08X}u\n")
    (GEN / "r3_functions.c").write_text(
        "// Generated by tools/recomp/generate.py.\n#include <stdint.h>\n"
        f"const uint32_t r3_fn_addr[{len(starts)}] = {{\n"
        + "".join(f"    0x{a:08X}u,\n" for a in starts) + "};\n")
    stamp.write_text(key)
    print(f"generated {len(list((out / 'generated' / 'chunks').glob('*.c')))} chunks, {len(starts)} functions")


if __name__ == "__main__":
    main()
