#!/usr/bin/env python3
"""New-game test: the recompiled game, with no picture and no sound, must go from
power-on through the menus into the first level under a scripted controller.

Runs the desktop build twice with tests/inputs/new_game.txt and checks that
  - the milestones below appear in the log, in order,
  - the run reaches the frame limit without a fatal error,
  - both runs log exactly the same thing.

Usage: tests/new_game.py <path to rayman3 binary>   (run from the repo root)
"""
import subprocess
import sys

FRAMES = 4300
MILESTONES = [
    "files/rastfnt.tpl",                      # the boot screens' font
    'video "trailer.h4m" skipped',            # after the memory card question
    "files/GAMEDATABIN/fix.lvl",              # the engine's permanent data
    "files/GAMEDATABIN/menumap/menumap.lvl",  # the title screen is a level
    "video module call, command 7, skipped",  # the intro video, after "New"
    "files/GAMEDATABIN/intro_10/intro_10.lvl",
    "files/GAMEDATABIN/intro_10/intro_10_Lvl.tpl",
    "stopped: frame limit reached",
]


def run(binary):
    result = subprocess.run([binary, "--frames", str(FRAMES), "--input", "tests/inputs/new_game.txt", "--log-disc"],
                            capture_output=True, text=True, timeout=300)
    return result.returncode, result.stdout


def main():
    binary = sys.argv[1]
    code, log = run(binary)
    if code != 0 or "FATAL" in log:
        sys.exit(f"FAIL: exit code {code}\n{log[-3000:]}")
    position = 0
    for milestone in MILESTONES:
        found = log.find(milestone, position)
        if found < 0:
            sys.exit(f"FAIL: did not reach '{milestone}' (in order)\n{log[-3000:]}")
        position = found
    if run(binary) != (code, log):
        sys.exit("FAIL: two runs logged different things")
    reads = log.count("disc read")
    print(f"ok: {len(MILESTONES)} milestones in order, {reads} disc reads, {FRAMES} frames, run repeatable")


if __name__ == "__main__":
    main()
