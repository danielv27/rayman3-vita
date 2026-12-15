#!/usr/bin/env python3
"""Oracle test: recompiled functions must do exactly what Dolphin does (CLAUDE.md rule 5).

Plays the menus in Dolphin up to the title screen, where the game runs a demo scene, and
checks one call each of three large functions: one frame of game logic, one frame of
drawing, and the controller update. For each, our build starts from Dolphin's state at
the call and must end with Dolphin's registers and RAM (tools/oracle/funcdiff.py).

Needs the local Dolphin install; skipped (exit 77, CTest's skip code) when it is missing.
Takes about three minutes.

Usage: tests/oracle_functions.py <path to rayman3 binary>   (run from the repo root)
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "oracle"))
import dolphin  # noqa: E402

FRAME = 2900  # title screen, demo running
FUNCTIONS = ["GAM_FrameLogic", "GAM_FrameDisplay", "IPT_ReadControllers"]


def main():
    binary, _ = dolphin.dolphin_binary()
    if not binary.exists():
        print(f"skip: no Dolphin at {binary}")
        sys.exit(77)
    result = subprocess.run([sys.executable, str(ROOT / "tools" / "oracle" / "funcdiff.py"),
                             "--input", "tests/inputs/new_game.txt", "--frame", str(FRAME),
                             "--build", sys.argv[1], *FUNCTIONS], capture_output=True, text=True, cwd=ROOT)
    print(result.stdout.strip())
    if result.returncode != 0 or result.stdout.count(": ok") != len(FUNCTIONS):
        sys.exit(f"FAIL\n{result.stderr[-2000:]}")


if __name__ == "__main__":
    main()
