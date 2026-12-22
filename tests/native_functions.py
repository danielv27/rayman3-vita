#!/usr/bin/env python3
"""Native-code test: every function in src/native/natives.def must pass its differential
test against the recompiled original (CLAUDE.md rule 4; tools/difftest.py): one run of
the game for each recorded run in tests/inputs/runs.txt (25 minutes with 3,001
functions on a Mac that does nothing else: the time grows with the list).

Usage: tests/native_functions.py <path to rayman3 binary>   (run from the repo root)
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    result = subprocess.run([sys.executable, str(ROOT / "tools" / "difftest.py"), "--build", sys.argv[1]],
                            capture_output=True, text=True, cwd=ROOT)
    print(result.stdout.strip())
    if result.returncode != 0:
        sys.exit(f"FAIL\n{result.stderr[-2000:]}")


if __name__ == "__main__":
    main()
