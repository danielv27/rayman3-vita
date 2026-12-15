#!/usr/bin/env python3
"""Compare the renderer's picture of one frame with Dolphin's picture of the same frame.

Dolphin plays an input script with its window open and frame dumping on. At the chosen
video frame it is stopped where the game starts drawing (GAM_DrawFrame: the 3D scene, then
the 2D layer) and its state is captured; the next frame it shows is the reference
picture. Our build then loads that state at the same point of the same script and runs
on, through the native renderer, until the game shows the frame; that is its picture.

Both pictures show exactly the same game state, so they can be compared pixel by pixel.
The comparison printed is the mean absolute difference per colour channel (0-255) after
scaling both to 640x448; the pictures are kept for looking at.

A Dolphin window is open while this runs.

Usage: tools/oracle/framediff.py --input SCRIPT --frame N --out PREFIX [--build BINARY]
  writes PREFIX-dolphin.png, PREFIX-ours.png and PREFIX.r3st
"""
import argparse
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import dolphin  # noqa: E402
import session  # noqa: E402
import state  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
FRAMES = dolphin.USER_DIR / "Dump" / "Frames"


def dumped():
    return {int("".join(c for c in p.stem if c.isdigit())): p for p in FRAMES.glob("*.png")} if FRAMES.exists() else {}


def pixels(path, scratch):
    """The picture scaled to 640x448, as BGR bytes (through sips: no imaging library needed)."""
    bmp = scratch / (Path(path).stem + "-scaled.bmp")
    subprocess.run(["sips", "-s", "format", "bmp", "-z", "448", "640", str(path), "--out", str(bmp)],
                   capture_output=True, check=True)
    data = bmp.read_bytes()
    offset = int.from_bytes(data[10:14], "little")
    bits = int.from_bytes(data[28:30], "little")
    step = bits // 8
    body = data[offset:]
    return bytes(body[i + k] for i in range(0, 640 * 448 * step, step) for k in range(3))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--input", required=True)
    parser.add_argument("--frame", type=int, required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--build", default=str(ROOT / "build" / "rayman3"))
    parser.add_argument("--at", default="GAM_DrawFrame",
                        help="the function at whose start the state is taken and swapped in (default GAM_DrawFrame)")
    args = parser.parse_args()
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    shutil.rmtree(FRAMES, ignore_errors=True)
    display = state.resolve(args.at)

    started = time.time()
    with session.Session(args.input, dump_frames=True) as run:
        run.run_to_frame(args.frame)
        run.set_breakpoint(display)
        pc = run.resume()
        run.clear_breakpoint(display)
        if pc != display:
            sys.exit(f"Dolphin stopped at {pc:08X}, not at {args.at}")
        before = max(dumped(), default=0)
        run.capture(f"{out}.r3st", f"entering {args.at} in frame {run.frame}", flush=True)
        run.run_to_frame(run.frame + 4)  # long enough for that frame to be shown and written
        time.sleep(1.0)
        frames = dumped()
        if before + 1 not in frames:
            sys.exit("Dolphin dumped no frame after the capture")
        shutil.copy(frames[before + 1], f"{out}-dolphin.png")
        frame = run.frame
    shutil.rmtree(FRAMES, ignore_errors=True)
    print(f"Dolphin: state and picture taken around frame {frame} ({time.time() - started:.0f}s)")

    ours_bmp = Path(f"{out}-ours.bmp")
    ours_bmp.unlink(missing_ok=True)
    # Our build plays the same script to the same frame, swaps in Dolphin's state where its
    # own game is about to draw a frame, runs on until that frame is shown, and writes it.
    result = subprocess.run([args.build, "--no-native", "--input", args.input, "--frames", str(args.frame + 600),
                             "--replay", f"{out}.r3st", f"{out}-ours.r3st", "--replay-picture", str(args.frame),
                             str(ours_bmp), "--replay-at", args.at],
                            capture_output=True, text=True, cwd=ROOT)
    if not ours_bmp.exists():
        sys.exit("our build wrote no picture:\n" + "\n".join(result.stdout.splitlines()[-5:]))
    subprocess.run(["sips", "-s", "format", "png", str(ours_bmp), "--out", f"{out}-ours.png"], capture_output=True, check=True)
    a, b = pixels(f"{out}-dolphin.png", out.parent), pixels(f"{out}-ours.png", out.parent)
    ours_bmp.unlink()
    difference = sum(abs(x - y) for x, y in zip(a, b)) / len(a)
    print(f"mean difference per channel: {difference:.2f} of 255   ({out}-dolphin.png, {out}-ours.png)")


if __name__ == "__main__":
    main()
