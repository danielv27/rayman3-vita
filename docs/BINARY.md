# GRHE41 binary survey

Survey of the GameCube NTSC-U v1.00 disc (game ID `GRHE41`), done 2026-12-14.
This file holds facts about the binaries only (hashes, layout, sizes, toolchain
markers). The files themselves stay in `local/work/` and never enter git.

Reproduce:
```sh
. tools/env.sh
nodtool convert "<gamecube.image from local/paths.toml>" local/work/GRHE41.iso
nodtool extract -q local/work/GRHE41.iso local/work/disc
python3 tools/gc_survey.py local/work/disc/sys/main.dol local/work/disc/files/vid_dll.rel
```

## Disc image

The RVZ is lossless (Zstandard level 19, 128 KiB blocks, verification data present).
The converted ISO matches Redump ("Rayman 3 - Hoodlum Havoc (USA) (En,Fr,De,Es,It)").
The hashes were checked both by nodtool and separately with `shasum` and zlib:

| | Value |
|---|---|
| Size | 1,459,978,240 bytes |
| CRC32 | `913d67a3` |
| SHA-1 | `3941d6fc1e312bc89e1f54579e687fbfda2b1127` |
| Title / ID | `RAYMAN 3 HOODLUM HAVOC` / `GRHE41`, disc 1, revision 0 |
| Apploader date | 2002/09/05 |

## Executables: hashes

| File | Size | SHA-1 | SHA-256 |
|---|---|---|---|
| `sys/main.dol` | 2,344,544 | `08b777db17728fb987fb84f4671223b8eb687386` | `5096e6f89d49563baeaa554aafaf862e29445db22f419d13a6d8db1840a591db` |
| `files/vid_dll.rel` | 32,388 | `cdc44e34edd617632b678dd0f277357fb48d3ce6` | `787c4f9a817af9d58c51b05c68fdcedb1df68bd35f79158604fac8b37d575099` |

The build should check these before it recompiles anything.

## main.dol

Entry point `0x80005308` (in `.init`). Section names are inferred from the standard
CodeWarrior DOL layout. The contents match: `.ctors`/`.dtors` hold pointers into
`.text`, `extabindex` holds (function, size, extab) triples, and r13/r2 sit at
`.sdata`/`.sdata2` + 0x8000.

| DOL slot | Inferred section | VA start | VA end | Size |
|---|---|---|---|---|
| text0 | `.init` | `0x80003100` | `0x80005620` | 9,504 |
| data0 | `extab` | `0x80005620` | `0x8000A800` | 20,960 |
| data1 | `extabindex` | `0x8000A800` | `0x8000F900` | 20,736 (1,728 entries) |
| text1 | `.text` | `0x8000F900` | `0x801F4180` | 1,984,640 |
| data2 | `.ctors` | `0x801F4180` | `0x801F4200` | 128 (27 static constructors) |
| data3 | `.dtors` | `0x801F4200` | `0x801F4220` | 32 (3 entries) |
| data4 | `.rodata` | `0x801F4220` | `0x801F91C0` | 20,384 |
| data5 | `.data` | `0x801F91C0` | `0x8023B8C0` | 272,128 |
| bss | `.bss` | `0x8023B8C0` | `0x805D6F80` | (bss range covers this and the gaps below) |
| data6 | `.sdata` | `0x805D6F80` | `0x805D8400` | 5,248 |
| — | `.sbss` | `0x805D8400` | `0x805D99E0` | 5,600 |
| data7 | `.sdata2` | `0x805D99E0` | `0x805DC300` | 10,528 |
| — | `.sbss2` | `0x805DC300` | `0x805DC354` | 84 |

- DOL bss range: `0x8023B8C0` + `0x3A0A94` → `0x805DC354` (~3.6 MiB).
- Totals: code 1,994,144 bytes; initialized data 350,144 bytes.
- `__start` sets r1 = `0x805DE358` (initial stack top), r2 = `0x805E19E0` (`_SDA2_BASE_`),
  r13 = `0x805DEF80` (`_SDA_BASE_`).
- Static image ends at ~`0x805DE358`, about 6 MiB of the 24 MiB main RAM.
  The rest is heap, set up at runtime.

### Size of the job
- 6,458 distinct `bl` targets in `.init` + `.text` (34,288 `bl` instructions).
- Ghidra 12.1 auto-analysis finds 7,931 functions. That count includes SDK, MSL,
  libjpeg and runtime code; the PC exe has ~5,000.
- 4,755 paired-single / quantized load-store instructions (opcodes 4, 56, 57, 60, 61)
  in `.text`. The recompiler must support paired singles fully.
- C++ with exception tables: 1,728 `extabindex` entries. The binary contains
  readable class-name strings in namespaces (e.g. a `usnd::` sound namespace), which
  looks like MW-style RTTI.

### SDK
Dolphin SDK libraries found by their build-banner strings. All are release builds
dated Sep 5 2002, tagged `(0x2301)`:
**OS, DVD, VI, PAD, SI, EXI, GX, AI, AX, AR, ARQ, DSP, CARD**.

Also present:
- OSLink, the REL loader (`OSLink: unknown relocation type` message).
- MetroTRK for GAMECUBE v0.9, the CodeWarrior debug kernel. It's linked in, and
  `OSInit` reports when TRK takes over exceptions.
- IJG libjpeg ("Thomas G. Lane" copyright string).
- No AXFX, MIX, SP, THP player, DEMO or GBA libraries show build banners. Those
  libraries don't always print banners, so this is not proof they're absent.
  `GBAKey.c` and `GbaDownload.c` strings point to GBA link code (out of scope,
  see roadmap).

### Compiler
**Metrowerks CodeWarrior** (not SN ProDG/GCC). Evidence:
- the CW section layout above (`extab`/`extabindex` between `.init` and `.text`);
- MetroTRK and the "Metrowerks Target Resident Kernel" string in `.init`;
- no GCC/SN strings anywhere.

The `(0x2301)` in the SDK banners is the `__CWCC__` of the compiler Nintendo built
the SDK with. Which CodeWarrior for GameCube release Ubisoft built the game code
with is **still open**. It matters only for byte-matching decompilation, not for
static recompilation. If we need it, pin it with prologue/epilogue and scheduling
patterns against known CW versions.

### Source-file names in strings
A handful of `__FILE__`-style names survive, e.g. GameCube platform files
(`GC_Init.c`, `GC_HdwTx.c`, `GC_LoadingScreen.cpp`), a memory-card manager and
SDK sources (`dvd.c`, `dvdfs.c`, `vi.c`). They'll help name modules in task 7.
They follow the PC exe's pattern of platform-prefixed files, so the GameCube
platform layer is likely `GC_*`.

## vid_dll.rel

| Field | Value |
|---|---|
| Module ID | 1 |
| REL format version | 2 (has `align` = 32, `bssAlign` = 8; no `fixSize`) |
| Sections | 18 entries; in use: sec2 code 19,524 bytes (exec), sec3/sec4 4 bytes each (likely `.ctors`/`.dtors`), sec5 116 bytes, sec6 7,948 bytes data, sec7 bss 5,324 bytes |
| prolog / epilog | sec2 + `0x13C4` / sec2 + `0x13F8` |
| unresolved | none (sec0 + 0) |
| Imports | module 0 (main.dol) and module 1 (itself) |

**Game code lives almost entirely in `main.dol`.** The single REL is a ~19 KB
module, very likely the video player/decoder for the `.h4m` movies. The file name
points that way, but this is unconfirmed until it's looked at in Ghidra. The
recompiler must still handle it: either as a REL (OSLink relocations against
`main.dol`) or by pre-linking it at a fixed address.

## Disc file tree (819 files, 1.4 GB)

| Type | Count | What it likely is |
|---|---|---|
| `.lvl` + `.ptr` | 251 + 251 | CPA level data + pointer/relocation tables (formats known from Raymap) |
| `.tpl` | 139 | Nintendo TPL textures (loading screens, fonts, banner/icon) |
| `.hxg` | 68 | Ubisoft Hxx sound banks (GameCube flavour); one more under `Drivers/` |
| `.bnh` | 66 | sound bank headers/indices |
| `.hst` | 1 | `World/Sound/rayman3.hst`, 560 MB: streamed audio |
| `.h4m` | 20 | FMV; extension suggests HVQM4 (to confirm) |
| other | — | `opening.bnr`, GBA download/demo binaries, `gba.nfo` |

Layout: `files/GAMEDATABIN/` has 67 level folders plus `World/` (shared data and
`Sound/` with Ambiances, Bruitages, French, Musiques, Onomatop, trans) and `videos/`.
Other folders: `files/LSBIN/` (loading-screen textures), `files/Drivers/`,
`files/GbaDownload/`, `files/gbademo/`.

## Open questions
- Exact CodeWarrior version for game code (only needed for matching decomp).
- Confirm `vid_dll.rel` is the video player and that `.h4m` is HVQM4.
- Whether AXFX/MIX/THP are linked without banners. Task 7 settles this with
  function signatures.
