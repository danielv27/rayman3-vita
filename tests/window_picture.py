#!/usr/bin/env python3
"""Window test: with a window on the screen the renderer must draw the same picture as
without one. The step that shows a frame runs only with a visible window, so nothing
else notices when it breaks what is drawn next (on 2026-12-23 every frame after the
first shown was black in a window, and every other test passed).

This opens a game window for about fifteen seconds, so it only runs when asked: set
R3_WINDOW_TESTS=1. Otherwise it is skipped (exit 77).

Usage: R3_WINDOW_TESTS=1 tests/window_picture.py <path to rayman3 binary>   (from the repo root)
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FRAME = 900  # the language screen: no input needed to get there (a window takes live input only)


def main():
    if os.environ.get("R3_WINDOW_TESTS") != "1":
        print("skip: opens a game window; set R3_WINDOW_TESTS=1 to run")
        sys.exit(77)
    with tempfile.TemporaryDirectory(prefix="window-") as tmp:
        pictures = []
        for name, options in (("headless", []), ("window", ["--window"])):
            path = Path(tmp) / f"{name}.bmp"
            subprocess.run([sys.argv[1], *options, "--frames", str(FRAME + 300), "--screenshot", str(FRAME), str(path)],
                           capture_output=True, text=True, cwd=ROOT)
            if not path.exists():
                sys.exit(f"FAIL: no picture from the {name} run")
            pictures.append(path.read_bytes())
        headless, window = pictures
        if not any(headless[54:]):
            sys.exit("FAIL: the picture without a window is black: the test shows nothing")
        if headless != window:
            lit = sum(1 for byte in window[54:] if byte)
            sys.exit(f"FAIL: the picture in a window differs from the one without ({lit} of {len(window) - 54} bytes are not black)")
        print(f"ok: frame {FRAME} is the same picture in a window and without one")


if __name__ == "__main__":
    main()
