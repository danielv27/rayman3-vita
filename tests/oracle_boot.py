#!/usr/bin/env python3
"""Oracle test: at the first OSInit call, our build's registers and RAM must equal Dolphin's
(apart from tools/oracle/known_differences.txt). Needs the local Dolphin install; skipped
(exit 77, CTest's skip code) when it is missing.

Usage: tests/oracle_boot.py <path to rayman3 binary>   (run from the repo root)
"""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "oracle"))
import dolphin  # noqa: E402

POINT = "OSInit"


def main():
    binary, _ = dolphin.dolphin_binary()
    if not binary.exists():
        print(f"skip: no Dolphin at {binary}")
        sys.exit(77)
    with tempfile.TemporaryDirectory() as tmp:
        ours, theirs = Path(tmp) / "ours.r3st", Path(tmp) / "dolphin.r3st"
        subprocess.run([sys.argv[1], "--dump-at", POINT, "--dump", str(ours)], check=True,
                       capture_output=True, timeout=120)
        dolphin.capture(dolphin.state.resolve(POINT), 1, theirs)
        result = subprocess.run([sys.executable, str(ROOT / "tools" / "oracle" / "compare.py"),
                                 str(theirs), str(ours)], capture_output=True, text=True)
        if result.returncode != 0:
            sys.exit(f"FAIL: state differs from Dolphin at {POINT}\n{result.stdout}")
    print(f"ok: registers and RAM equal Dolphin's at {POINT}")


if __name__ == "__main__":
    main()
