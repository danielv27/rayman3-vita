# rayman3-vita

A work-in-progress native port of *Rayman 3: Hoodlum Havoc* to the PS Vita.

This repository contains only original code. It includes no game data and no code
from the game. Building it requires your own copy of the GameCube release (US, GRHE41).

Rayman is a trademark of Ubisoft. This project is not affiliated with or endorsed by Ubisoft.

Project rules and context: `CLAUDE.md`. Plan: `docs/ROADMAP.md`. How to help:
`CONTRIBUTING.md`.

## Status (2026-12-16)

Not playable on the Vita yet. What exists:

- **The reference.** The GameCube executable, recompiled to C at build time from your
  own disc, runs on a Mac and is checked against the Dolphin emulator call by call. It
  boots, shows the title screen and plays the first level.
- **Native game code.** 1,133 of the game's 8,308 functions are rewritten as plain C
  (`docs/PROGRESS.md`), each tested against the original; the game with all of them in
  place runs the same number of instructions as the reference over a recorded run.
- **The renderer.** Our own, drawing the game's graphics commands with OpenGL; it runs
  on the Vita (vitaGL) at about 56 frames a second for a first-level frame.
- **Not started:** sound, memory card, the rest of the platform layer on the Vita.

The Vita will run native code only; the recompiled code is the test reference and
stays on the Mac.

## Build and run (macOS, work in progress)

Needs your own disc image (GRHE41, NTSC-U, v1.00) with its path in `local/paths.toml`
(copy `paths.example.toml` there), and CMake, Ninja, Python 3.11 or newer and git from
Homebrew. The first `cmake` run downloads two tools into `local/tools/` (nodtool, to
read the disc image, checked against its release digest; DolRecomp at a pinned commit)
and extracts and recompiles your disc. A fresh copy was last built and tested this way
on 2026-12-16. `docs/TOOLCHAIN.md` lists everything else (Dolphin for the oracle tests,
which are skipped without it; VitaSDK for the Vita build).

```sh
cmake -S . -B build -G Ninja   # also recompiles your main.dol into gen/
cmake --build build
build/rayman3 --frames 4300 --input tests/inputs/new_game.txt --log-disc   # from the repo root
ctest --test-dir build         # boot, new game, disc contents, native code, state vs Dolphin
```

```sh
build/rayman3 --window         # play: arrows move, Return START, Space A, X B; or a controller
```

Today the game runs with a picture and no sound, from power-on through the menus into
the first level. Videos are skipped and there is no memory card yet. Without `--window`
it runs with no picture, for the tests. `build/rayman3 --help` lists the options.

## Licence and credits

The code in this repository is under the MIT licence (`LICENSE`). It covers our code
only: the game, its data and its names belong to Ubisoft, and nothing of them is here.

This project stands on public work by others, used as tools or as documentation:

- [Dolphin](https://dolphin-emu.org), the GameCube emulator the recompiled game is
  checked against.
- [DolRecomp](https://github.com/ExpansionPak/DolRecomp), the static recompiler that
  turns your own `main.dol` into C at build time.
- [Raymap](https://github.com/byvar/raymap) and the Rayman reverse-engineering
  community's public documentation of the OpenSpace engine and its file formats.
- Rayman2Vita and ACP_Ray2, public work on the Rayman 2 version of the same engine,
  read as documentation.
- [vitaGL](https://github.com/Rinnegatamante/vitaGL) and [VitaSDK](https://vitasdk.org)
  for the Vita builds.
