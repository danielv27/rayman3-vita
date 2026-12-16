# Toolchain (macOS arm64)

Recorded 2026-12-14 on Daniel's Mac (macOS 27.2, Apple Silicon).

Rule of thumb: Homebrew for general tools; everything else lives in `local/tools/`
(gitignored), so nothing is installed outside Homebrew or the project folder.
`. tools/env.sh` puts the project-local tools on `PATH` and sets `VITASDK`,
`GHIDRA_INSTALL_DIR` and `JAVA_HOME`.

## Homebrew

| Tool | Version | Notes |
|---|---|---|
| cmake | 4.4.4 | already installed |
| ninja | 1.13.2 | already installed |
| python3 | 3.14.7 | already installed |
| zstd | 1.5.7 | already installed |
| gh | 2.103.2 | already installed; logged in as `danielv27` |
| git | 2.54.0 (Apple Git-157) | system |
| openjdk@21 | 21.0.13.1 | **new**; keg-only, used only by Ghidra |
| gradle | 9.9.4 | **new**; used only to build Ghidra's native decompiler |
| Apple clang | 21.0.0 | Xcode Command Line Tools |

## Project-local (`local/tools/`)

| Tool | Version | Source | Verified |
|---|---|---|---|
| Ghidra | 12.1 PUBLIC (20260513) | NationalSecurityAgency/ghidra release `Ghidra_12.1_build` | SHA-256 `aa5cbcbb…f302` matches release notes |
| Ghidra GameCube Loader | 1.3.1 release, asset `GameCubeLoader-1.3.0-921504c-Ghidra_12.1.zip` | Cuyler36/Ghidra-GameCube-Loader | imports `main.dol` |
| VitaSDK | snapshot `sdk-snapshot-20261213.1005.1`, native `arm64-apple-darwin` build; `arm-vita-eabi-gcc` 15.2.0 | vitasdk/autobuilds | SHA-256 `3774e368…dd3f` matches the release's `SHA256SUMS` |
| nodtool (nod-rs) | 2.0.0-alpha.12 (`ebd80ca`) | encounter/nod release, `nodtool-macos-arm64`; fetched by `tools/recomp/generate.py` when missing, checked against the release's SHA-256 | its RVZ→ISO output matches Redump (see `BINARY.md`) |
| DolRecomp | commit `02e27ac` (2026-10-10) | ExpansionPak/DolRecomp, fetched and built by `tools/recomp/generate.py` | its 20 tests pass; see `docs/decisions/0001-recompiler.md` |

Downloaded archives are kept in `local/dl/` for reinstalls.

### Why these choices
- **Ghidra is pinned to 12.1, not Homebrew's 12.2.** A Ghidra extension must match
  Ghidra's exact version, and the loader's newest build targets 12.1. Homebrew's
  `ghidra` formula is 12.2. Move up once the loader ships a matching build (or we
  build it from source with `GHIDRA_INSTALL_DIR`).
- **Ghidra's native decompiler was built locally.** The public release ships no
  macOS binaries. Built with `cd support/gradle && gradle buildNatives` (JDK 21,
  Gradle 9.9.4, Apple clang); output in `Ghidra/Features/*/build/os/mac_arm_64/`.
  `support/launch.properties` has `JAVA_HOME_OVERRIDE` set to the Homebrew JDK 21.
- **`dolphin-tool` doesn't exist on this Mac.** Dolphin 2412's macOS app bundle
  ships only the GUI binary (`Contents/MacOS/Dolphin`), and Homebrew has no package.
  nodtool does the same job (RVZ → ISO, file-tree extraction) and checks the result
  against Redump. Dolphin's *Convert File* in the GUI is the fallback.
- **VitaSDK native arm64.** The autobuilds release now publishes an
  `arm64-apple-darwin` SDK tarball, so no Rosetta or Linux VM is needed. vitaGL
  is not in the base SDK; it's installed with `vdpm` in M0 task 9.

## Python tools

- **capstone 5.0.7** (PowerPC disassembler library) in a project-local environment:
  `python3 -m venv local/venv && local/venv/bin/pip install capstone`. Used by
  `tools/disasm.py`: `local/venv/bin/python tools/disasm.py OSInit` prints a function
  with names from `config/GRHE41.sym`. The other tools need only the system Python.

## Vita libraries and deploy

- **vitaGL** and its dependencies (vitaShaRK, libmathneon, taihen, SceShaccCgExt),
  installed into the project-local VitaSDK with its package manager:
  `vdpm refresh nightly` (the channel that matches the nightly SDK snapshot), then
  `yes | vdpm install vitaGL`. Installed: vitaGL `0.0.0.r1574.ga226645-1`,
  vitaShaRK 1.7-1, taihen 0.11-1. vitaGL needs `stdc++` at link time.
- **Vita builds:** `vita/CMakeLists.txt` builds `r3_smoke.vpk` (title `RMVT00001`, a
  vitaGL triangle) and `r3_bench.vpk` (`RMVT00002`, the recompiler benchmark linked with
  the whole recompiled game). Output in `build-vita/` (ignored by git).
- **Deploy:** `tools/vita/deploy.sh` uploads over FTP and installs and launches through
  the vitacompanion plugin (FTP port 1337, commands port 1338). Needs the Vita's IP in
  `local/paths.toml`. It closes the running app first and waits 3 s: the Vita runs one
  app at a time, and a launch sent while the old app is still closing is dropped.
- **vitacompanion** 1.12 ([devnoname120/vitacompanion](https://github.com/devnoname120/vitacompanion)),
  installed 2026-12-14 on Daniel's Vita through VitaShell's FTP. Two files in `ur0:tai/`:
  `vitacompanion_kernel.skprx` under `*KERNEL` and `vitacompanion.suprx` under `*main`
  in `ur0:tai/config.txt` (the active config; there is no `ux0:tai/`). The config from
  before is kept as `ur0:tai/config.txt.bak_before_vitacompanion` and in
  `local/vita-backup/`. The release files are in `local/tools/vitacompanion/1.12/`.
  It can also press buttons and touch the screen (`press`/`release`), for scripted tests.
- **Vita app lessons.** An app that draws nothing and reads no input gets paused when
  the Vita dims and sleeps; long-running apps call `sceKernelPowerTick` (the benchmark
  does it once a second). The FTP server only creates folders when curl walks the path
  (`--ftp-create-dirs` without `--ftp-method nocwd`). Newlib's `printf` on the Vita does
  not support `%a`.

## Smoke checks run
- Ghidra headless: import + auto-analysis of `main.dol` in ~24 s, 7,931 functions,
  decompiler returns C for the entry point.
- VitaSDK: a minimal C program compiled, linked, and packaged with
  `vita-elf-create` + `vita-make-fself` into an `eboot.bin`. Run on hardware in task 9
  (vitaGL triangle, and the 24 MB benchmark executable).

## Recipes

Ghidra headless import. The `-loader-autoloadMaps false` flag is required: without it
the loader opens a Swing dialog asking for a symbol map, and headless import fails
with `HeadlessException`.
```sh
. tools/env.sh
analyzeHeadless local/ghidra GRHE41 -import local/work/disc/sys/main.dol \
  -overwrite -loader GameCubeLoader -loader-autoloadMaps false
```

Disc conversion and extraction (see `BINARY.md`):
```sh
nodtool convert "<image from local/paths.toml>" local/work/GRHE41.iso
nodtool extract -q local/work/GRHE41.iso local/work/disc
```
