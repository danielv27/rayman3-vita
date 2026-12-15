#!/usr/bin/env python3
"""Find the draw where the Vita's picture parts from the Mac's.

Both frame players draw each recorded frame (local/frames/*.r3frame) stopping after the
first N draws, for every N given; the pictures are compared after scaling both to
640x448. The first N with a large difference names the draw to look at. The Vita's
time per frame at each N is printed too: how the time grows with the draws.

Usage: tools/vita/drawdiff.py N [N ...]       e.g. tools/vita/drawdiff.py 10 20 40 80 134

Needs the Vita frame player installed (tools/vita/deploy.sh install player) and the Mac
build (build/r3_player). Pictures land in local/vita/drawdiff/.
"""
import subprocess
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "local" / "vita" / "drawdiff"
DEPLOY = ROOT / "tools" / "vita" / "deploy.sh"


def pixels(path, scratch):
    """The picture scaled to 640x448, as a list of channel values (through sips)."""
    scaled = scratch / (path.stem + "-scaled.bmp")
    subprocess.run(["sips", "-s", "format", "bmp", "-z", "448", "640", str(path), "--out", str(scaled)],
                   capture_output=True, check=True)
    data = scaled.read_bytes()
    offset, step = int.from_bytes(data[10:14], "little"), int.from_bytes(data[28:30], "little") // 8
    body = data[offset:]
    return [body[i + k] for i in range(0, 640 * 448 * step, step) for k in range(3)]


def main():
    limits = [int(a) for a in sys.argv[1:]]
    if not limits:
        sys.exit(__doc__)
    OUT.mkdir(parents=True, exist_ok=True)
    ip = tomllib.load(open(ROOT / "local" / "paths.toml", "rb"))["vita"]["ip"]
    ftp = f"ftp://{ip}:1337/"
    listing = OUT / "draw-limits.txt"
    listing.write_text(" ".join(map(str, limits)) + "\n")
    subprocess.run(["curl", "-sS", "-T", str(listing), ftp + "ux0:/data/rayman3/draw-limits.txt"], check=True)
    try:
        subprocess.run([str(DEPLOY), "update", "player"], check=True, capture_output=True)
        subprocess.run([str(DEPLOY), "fetch-player", "150"], check=True, capture_output=True)
    finally:
        subprocess.run(["curl", "-sS", "-Q", "DELE ux0:/data/rayman3/draw-limits.txt", ftp], capture_output=True)
    for frame in sorted((ROOT / "local" / "frames").glob("*.r3frame")):
        print(frame.stem)
        for n in limits:
            vita = OUT / f"vita-{frame.stem}-{n}.bmp"
            mac = OUT / f"mac-{frame.stem}-{n}.bmp"
            subprocess.run(["curl", "-sS", "-m", "60", f"{ftp}ux0:/data/rayman3/frames/{frame.stem}-{n}.bmp", "-o", str(vita)],
                           check=True)
            subprocess.run(["curl", "-sS", "-Q", f"DELE ux0:/data/rayman3/frames/{frame.stem}-{n}.bmp", ftp], capture_output=True)
            subprocess.run([str(ROOT / "build" / "r3_player"), str(frame), "--frames", "2", "--draw-limit", str(n),
                            "--screenshot", str(mac)], check=True, capture_output=True)
            a, b = pixels(mac, OUT), pixels(vita, OUT)
            diff = sum(abs(x - y) for x, y in zip(a, b)) / len(a)
            print(f"  {n:5} draws: mean difference {diff:5.1f} (Mac level {sum(a) / len(a):5.1f}, Vita {sum(b) / len(b):5.1f})")
    print((ROOT / "local" / "vita" / "player.txt").read_text())  # the Vita's time per frame at each N


if __name__ == "__main__":
    main()
