# Helping with rayman3-vita

The port is made by rewriting the game's functions one at a time as plain C, each one
tested against the original before it is merged. There are 8,308 game functions;
`docs/PROGRESS.md` says how many are done. Anyone who can read PowerPC disassembly and
write careful C can take some.

## Rules that are not negotiable

1. **No game data, anywhere.** No disc images, executables, assets, saves, memory dumps,
   screenshots of the game, disassembly listings or recompiled code: not in commits, not
   in issues, not in pull requests. A comment may say what a function does; it may not
   quote its instructions. You build from your own disc (GameCube, US, `GRHE41`, version
   1.00; hashes in `docs/BINARY.md`).
2. **Clean room.** Knowledge comes from the binary you own, from public documentation,
   and from permissively licensed projects (credit them). Nothing from leaked source or
   internal tools, and nothing you are not sure of the origin of.
3. **Nothing is merged on its author's word.** A native function is merged when it
   passes its differential test (same result, same memory writes, same game time as
   the original) and a second person has read every path of it
   against the original. `docs/NATIVE.md` is the whole procedure.

## Writing a function

1. Build (`README.md`), then read `docs/NATIVE.md` from the top: the routine, "Getting
   a function exact" and "Known limits".
2. Pick functions. The tools that read the original need a disassembler library, once:
   `python3 -m venv local/venv && local/venv/bin/pip install capstone`. Then
   `local/venv/bin/python tools/native_candidates.py` lists the functions that can be
   written and tested today, most-called first, and
   `local/venv/bin/python tools/disasm.py ADDRESS` prints one. Say in an issue which
   addresses you are taking, so two people do not write the same ones.
3. Write them in new files under `src/native/`, add their lines to
   `src/native/natives.def`, and test: `python3 tools/difftest.py Name1 Name2 ...`
   (a minute or two for any number).
4. In the pull request, paste the test's result lines, and for every function with more
   than one path say which paths the test took and which rest on your reading
   (`docs/NATIVE.md`, "Writing a batch", lists what a report needs). The tests cannot
   run on a build server, because they need the game: a maintainer runs them again
   before merging.

## Knowing the engine

The game runs on Ubisoft's OpenSpace engine, shared with Rayman 2 and Rayman Arena.
Our functions are named after what the code shows and often after their address,
because we do not know what most structures are. If you know the engine from the
community's public work (Raymap and others), naming structures and fields, with the
source of the knowledge, is worth as much as code.

## Other ways to help

- **Recorded play.** A function can only be tested on calls a recorded run makes of it,
  and the runs so far cover the start of the game, its first two maps and the pause
  menu, played at random. Input recordings of the rest of the game unlock more:
  `build/rayman3 --window --record FILE` writes one as you play (`docs/NATIVE.md`,
  "Recorded runs"). An input recording holds button presses only, no game data.
- **The Vita renderer and the platform layer** (`docs/M1-TASKS.md`, `docs/RENDERER.md`).
- **Building on Linux or Windows**: the project builds on macOS only today.

## How this project is made

Most of the code so far was written by Claude (Anthropic's AI model) working as the
engineer, with a person as project lead and tester. The rules above
were set for that way of working, and they are the same for everyone: what counts is
that the function passes its test and survives a second reading.
