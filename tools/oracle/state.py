"""State files: CPU registers plus main RAM at one moment, from Dolphin or our build.

Layout (big-endian where it matters, matching src/runtime/guest.c's writer):
  "R3ST"            4 bytes, magic
  u32 version       1
  u32 header_size   length of the JSON header that follows
  JSON header       {"source": str, "pc", "lr", "ctr", "cr", "xer", "msr", "fpscr": int,
                     "gpr": [32 ints], "fpr": [32 ints, IEEE double bits of slot 0],
                     "ps1": [32 ints, IEEE single bits of slot 1] (optional),
                     "tb": int, the 64-bit time base (optional),
                     "fifo": [base, end, write pointer] of the graphics command buffer,
                             which is empty at this moment (optional)}
  RAM               24 MiB, guest 0x80000000 onwards, as the game sees it
"""
import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MAGIC, VERSION = b"R3ST", 1
RAM_SIZE = 0x01800000


def write(path, regs, ram, source):
    header = json.dumps({"source": source, **regs}).encode()
    with open(path, "wb") as f:
        f.write(MAGIC + struct.pack(">II", VERSION, len(header)) + header + ram)


def read(path):
    data = Path(path).read_bytes()
    if data[:4] != MAGIC:
        raise ValueError(f"{path} is not a state file")
    version, size = struct.unpack_from(">II", data, 4)
    if version != VERSION:
        raise ValueError(f"{path}: state version {version}, expected {VERSION}")
    regs = json.loads(data[12 : 12 + size])
    ram = data[12 + size :]
    if len(ram) != RAM_SIZE:
        raise ValueError(f"{path}: {len(ram)} bytes of RAM, expected {RAM_SIZE}")
    return regs, ram


def resolve(text):
    """A hex address, or a function name from config/GRHE41.sym."""
    if re.fullmatch(r"(0x)?[0-9A-Fa-f]{8}", text):
        return int(text, 16)
    for line in (ROOT / "config" / "GRHE41.sym").read_text().splitlines():
        parts = line.split("#")[0].split()
        if len(parts) == 2 and parts[1] == text:
            return int(parts[0], 16)
    raise ValueError(f"unknown function {text!r} (not in config/GRHE41.sym)")
