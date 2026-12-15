#!/usr/bin/env python3
"""Disc test: every file byte the game can read through the disc layer (src/runtime/disc.c)
must equal the disc image. Needs a full ISO at local/work/GRHE41.iso (docs/BINARY.md shows
how to make one); skipped when it is not there.

Usage: tests/disc_image.py <path to rayman3 binary>   (run from the repo root)
"""
import pathlib
import subprocess
import sys

ISO = pathlib.Path("local/work/GRHE41.iso")
SKIP = 77


def main():
    if not ISO.exists():
        print(f"skipped: no {ISO}")
        sys.exit(SKIP)
    result = subprocess.run([sys.argv[1], "--verify-disc", str(ISO)], capture_output=True, text=True, timeout=300)
    print(result.stdout.strip() or result.stderr.strip())
    sys.exit(result.returncode)


if __name__ == "__main__":
    main()
