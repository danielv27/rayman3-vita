#!/usr/bin/env python3
"""Boot smoke test: the recompiled game must get through the SDK init sequence and
keep running frames.

Runs the desktop build twice for FRAMES video frames and checks that
  - the SDK Init functions are called in the expected order,
  - retrace interrupts arrive and the run ends at the frame limit, not on an error,
  - both runs log exactly the same thing (guest time is counted in instructions, so
    a run must be repeatable).

Usage: tests/boot_sequence.py <path to rayman3 binary>   (run from the repo root)
"""
import re
import subprocess
import sys

FRAMES = 120
EXPECTED = ["OSInit", "EXIInit", "SIInit", "DVDInit", "VIInit", "PADInit", "GXInit", "CARDInit", "DSPInit", "ARInit", "ARQInit"]


def boot(binary):
    result = subprocess.run([binary, "--frames", str(FRAMES), "--log-interrupts"], capture_output=True, text=True,
                            timeout=120)
    return result.returncode, result.stdout


def main():
    binary = sys.argv[1]
    code, log = boot(binary)
    if code != 0:
        sys.exit(f"FAIL: exit code {code}\n{log[-2000:]}")
    calls = re.findall(r"call [0-9A-F]{8} (\w+Init)\b", log)
    position = 0
    for name in EXPECTED:
        try:
            position = calls.index(name, position) + 1
        except ValueError:
            sys.exit(f"FAIL: {name} not called in order; saw {calls}")
    if "stopped: frame limit reached" not in log:
        sys.exit(f"FAIL: run did not reach frame {FRAMES}\n{log[-2000:]}")
    interrupts = log.count("external interrupt at")
    if interrupts < FRAMES:
        sys.exit(f"FAIL: {interrupts} external interrupts delivered in {FRAMES} frames")
    if boot(binary) != (code, log):
        sys.exit("FAIL: two runs logged different things")
    print(f"ok: {len(EXPECTED)} SDK init calls in order, {interrupts} interrupts in {FRAMES} frames, run repeatable")


if __name__ == "__main__":
    main()
