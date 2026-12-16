#!/usr/bin/env python3
"""Write an input script that plays "at random" after a fixed opening.

The opening is an existing script (the menus, from tests/inputs/new_game.txt). After it,
every few frames the stick moves somewhere new and buttons go down or up, from a seeded
random generator, so the same command always writes the same file. The point is to push
the game through varied states for tools/oracle/funcdiff.py; nobody is steering.

With "menus" as the last word, START and the direction pad are pressed now and then and
the camera stick is moved: the game gets paused and its menus walked at random.

Usage: tools/oracle/make_inputs.py OPENING.txt START_FRAME END_FRAME [SEED [menus]] > SCRIPT.txt
"""
import random
import sys

BUTTONS = ["A", "B", "X", "Y", "Z", "L", "R"]  # no START: it pauses the game
PAD = ["UP", "DOWN", "LEFT", "RIGHT"]


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    opening, start, end = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    rng = random.Random(int(sys.argv[4]) if len(sys.argv) > 4 else 1)
    menus = sys.argv[5:] == ["menus"]
    print(open(opening).read().rstrip())
    print(f"\n# From frame {start}: seeded random play{' with menus' if menus else ''} "
          f"(tools/oracle/make_inputs.py, seed {rng.getstate()[1][0]}).")
    frame, held = start, set()
    stick = (0, 0)
    while frame < end:
        if rng.random() < 0.7:  # push the stick fully somewhere, or let go
            stick = rng.choice([(0, 127), (0, -128), (127, 0), (-128, 0), (90, 90), (-90, 90), (90, -90), (-90, -90), (0, 0)])
        for button in BUTTONS:
            if rng.random() < (0.5 if button in held else 0.08):
                held ^= {button}
        extra, camera = [], ""
        if menus:
            if rng.random() < 0.06:
                extra.append("START")
            if rng.random() < 0.25:
                extra.append(rng.choice(PAD))
            if rng.random() < 0.2:
                x, y = rng.choice([(127, 0), (-128, 0), (0, 127), (0, -128)])
                camera = f" cstick {x} {y}"
        words = sorted(held) + extra + ([f"stick {stick[0]} {stick[1]}"] if stick != (0, 0) else [])
        print(f"{frame} {' '.join(words)}{camera}".rstrip())
        frame += rng.randint(8, 45)


if __name__ == "__main__":
    main()
