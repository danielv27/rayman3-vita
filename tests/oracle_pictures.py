#!/usr/bin/env python3
"""Picture test: the native renderer's frame must look like Dolphin's frame of the same
game state (tools/oracle/framediff.py), at the title screen.

This opens a Dolphin window for about a minute and a half, so it only runs when asked:
set R3_WINDOW_TESTS=1. Otherwise, and without Dolphin, it is skipped (exit 77).

Usage: R3_WINDOW_TESTS=1 tests/oracle_pictures.py <path to rayman3 binary>   (from the repo root)
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "oracle"))
import dolphin  # noqa: E402

FRAME = 2900
# Mean difference per colour channel, of 255. The two pictures differ by scaling (Dolphin's
# is stretched to the display's height) and texture filtering; a wrong material, a missing
# object or a wrong brightness is several times this.
LIMIT = 12.0


def main():
    if os.environ.get("R3_WINDOW_TESTS") != "1":
        print("skip: opens a Dolphin window; set R3_WINDOW_TESTS=1 to run")
        sys.exit(77)
    binary, _ = dolphin.dolphin_binary()
    if not binary.exists():
        print(f"skip: no Dolphin at {binary}")
        sys.exit(77)
    with tempfile.TemporaryDirectory(prefix="pictures-") as tmp:
        result = subprocess.run([sys.executable, str(ROOT / "tools" / "oracle" / "framediff.py"),
                                 "--input", "tests/inputs/new_game.txt", "--frame", str(FRAME),
                                 "--out", f"{tmp}/title", "--build", sys.argv[1]], capture_output=True, text=True, cwd=ROOT)
        print(result.stdout.strip())
        found = re.search(r"mean difference per channel: ([0-9.]+)", result.stdout)
        if result.returncode != 0 or not found:
            sys.exit(f"FAIL: no comparison\n{result.stderr[-2000:]}")
        if float(found.group(1)) > LIMIT:
            sys.exit(f"FAIL: difference {found.group(1)} is over {LIMIT}")
    print(f"ok: within {LIMIT}")


if __name__ == "__main__":
    main()
