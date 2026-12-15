#!/usr/bin/env python3
"""Decode one frame of the game's graphics commands and summarise what it draws.

Input is what `build/rayman3 --gx-frame N PREFIX` writes: PREFIX.fifo (the command bytes
from power-on to the end of one game frame), PREFIX.mark (where that frame starts) and
PREFIX.r3st (RAM after it, for the display lists the commands call). Everything before
the frame is read only to know the graphics state the frame starts with. This is an analysis tool for docs/RENDERER.md: it shows how much and what kind
of drawing the original does, which the native renderer has to reproduce. It draws
nothing.

The command format is the GameCube graphics processor's, as documented by the community
(YAGCD, Dolphin's source): register loads for three register sets (CP, XF, BP), display
list calls, and primitives whose vertex layout the CP registers describe.

Usage: tools/gx_decode.py PREFIX [--list]
  --list also prints every draw call.
"""
import collections
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "oracle"))
import state  # noqa: E402

RAM_BASE = 0x80000000
PRIMITIVES = {0x80: "quads", 0x90: "triangles", 0x98: "triangle strip", 0xA0: "triangle fan",
              0xA8: "lines", 0xB0: "line strip", 0xB8: "points"}
COMPONENT_SIZE = [1, 1, 2, 2, 4]          # u8, s8, u16, s16, f32
COLOR_SIZE = [2, 3, 4, 2, 3, 4]           # RGB565, RGB8, RGBX8, RGBA4, RGBA6, RGBA8
ATTRIBUTE_KIND = ["-", "direct", "index8", "index16"]
TEXTURE_FORMATS = {0: "I4", 1: "I8", 2: "IA4", 3: "IA8", 4: "RGB565", 5: "RGB5A3", 6: "RGBA8",
                   8: "C4", 9: "C8", 10: "C14X2", 14: "CMPR"}


class Decoder:
    def __init__(self, ram):
        self.ram = ram
        self.cp = {}                      # CP registers
        self.xf = {}
        self.bp = {}
        self.draws = []                   # (primitive, vertices, layout text, in display list, texture key, tev key)
        self.display_lists = collections.Counter()
        self.bytes_direct = self.bytes_lists = 0
        self.counts = collections.Counter()
        self.counting = True              # False while reading what came before the frame

    # --- vertex layout -----------------------------------------------------------

    def vertex_layout(self, fmt):
        lo, hi = self.cp.get(0x50, 0), self.cp.get(0x60, 0)
        a, b, c = self.cp.get(0x70 + fmt, 0), self.cp.get(0x80 + fmt, 0), self.cp.get(0x90 + fmt, 0)
        size, parts = 0, []
        matrix_indices = bin(lo & 0x1FF).count("1")
        size += matrix_indices
        if matrix_indices:
            parts.append(f"mtxidx*{matrix_indices}")

        def attribute(name, kind, direct_size):
            nonlocal size
            if kind:
                size += direct_size if kind == 1 else kind - 1
                parts.append(f"{name}:{ATTRIBUTE_KIND[kind]}")

        attribute("pos", (lo >> 9) & 3, COMPONENT_SIZE[min((a >> 1) & 7, 4)] * (3 if a & 1 else 2))
        normal_count = 9 if (a >> 9) & 1 else 3
        normal_kind = (lo >> 11) & 3
        if normal_kind > 1 and (a >> 31) & 1 and normal_count == 9:  # three indices
            size += 2 * (normal_kind - 1)
        attribute("nrm", normal_kind, COMPONENT_SIZE[min((a >> 10) & 7, 4)] * normal_count)
        attribute("clr0", (lo >> 13) & 3, COLOR_SIZE[min((a >> 14) & 7, 5)])
        attribute("clr1", (lo >> 15) & 3, COLOR_SIZE[min((a >> 18) & 7, 5)])
        tex = [(a >> 21) & 1, (a >> 22) & 7,
               b & 1, (b >> 1) & 7, (b >> 9) & 1, (b >> 10) & 7, (b >> 18) & 1, (b >> 19) & 7, (b >> 27) & 1, (b >> 28) & 7,
               (c >> 5) & 1, (c >> 6) & 7, (c >> 14) & 1, (c >> 15) & 7, (c >> 23) & 1, (c >> 24) & 7]
        for i in range(8):
            attribute(f"tex{i}", (hi >> (2 * i)) & 3, COMPONENT_SIZE[min(tex[2 * i + 1], 4)] * (2 if tex[2 * i] else 1))
        return size, " ".join(parts)

    # --- state keys, to count distinct setups ------------------------------------

    def texture_key(self):
        keys = []
        stages = (self.bp.get(0x00, 0) >> 10) & 0xF  # number of TEV stages - 1 lives in GEN_MODE
        for unit in range(8):
            image0 = self.bp.get((0x88 if unit < 4 else 0xA8) + unit % 4)
            image3 = self.bp.get((0x94 if unit < 4 else 0xB4) + unit % 4)
            if image0 is not None and image3 is not None:
                keys.append((unit, image3 << 5, (image0 & 0x3FF) + 1, ((image0 >> 10) & 0x3FF) + 1, (image0 >> 20) & 0xF))
        del stages
        return tuple(keys)

    def tev_key(self):
        stages = ((self.bp.get(0x00, 0) >> 10) & 0xF) + 1
        key = [stages, self.bp.get(0x00, 0) & 0xFFFFFF]
        for stage in range(stages):
            key += [self.bp.get(0xC0 + 2 * stage, 0), self.bp.get(0xC1 + 2 * stage, 0)]
        for order in range((stages + 1) // 2):
            key.append(self.bp.get(0x28 + order, 0))
        key += [self.bp.get(0xF3, 0), self.bp.get(0x41, 0), self.bp.get(0x40, 0)]  # alpha test, blend, z mode
        return tuple(key)

    # --- the stream --------------------------------------------------------------

    def run(self, data, in_list=False):
        i, n = 0, len(data)
        while i < n:
            command = data[i]
            if command == 0x00:
                i += 1
            elif command == 0x08:
                self.cp[data[i + 1]] = struct.unpack_from(">I", data, i + 2)[0]
                self.counts["CP register loads"] += 1
                i += 6
            elif command == 0x10:
                length, address = struct.unpack_from(">HH", data, i + 1)
                for k in range(length + 1):
                    self.xf[address + k] = struct.unpack_from(">I", data, i + 5 + 4 * k)[0]
                self.counts["XF loads (matrices, lights, texgens)"] += 1
                if address < 0x400:
                    self.counts["  of which matrix memory"] += 1
                i += 5 + 4 * (length + 1)
            elif command in (0x20, 0x28, 0x30, 0x38):
                self.counts["indexed XF loads"] += 1
                i += 5
            elif command == 0x40:
                address, size = struct.unpack_from(">II", data, i + 1)
                if self.counting:  # earlier frames' lists may be gone from RAM; they hold only vertices
                    self.display_lists[(address, size)] += 1
                    self.bytes_lists += size
                    offset = (address & 0x3FFFFFFF)
                    self.run(self.ram[offset:offset + size], in_list=True)
                i += 9
            elif command == 0x48:
                i += 1
            elif command == 0x61:
                value = struct.unpack_from(">I", data, i + 1)[0]
                self.bp[value >> 24] = value & 0xFFFFFF
                self.counts["BP register loads"] += 1
                i += 5
            elif command & 0x80:
                primitive, fmt = command & 0xF8, command & 7
                count = struct.unpack_from(">H", data, i + 1)[0]
                size, layout = self.vertex_layout(fmt)
                if self.counting:
                    self.draws.append((PRIMITIVES.get(primitive, hex(primitive)), count, layout, in_list,
                                       self.texture_key(), self.tev_key()))
                i += 3 + count * size
            else:
                raise ValueError(f"unknown command {command:02X} at offset {i} ({'display list' if in_list else 'stream'})")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    prefix = sys.argv[1]
    _, ram = state.read(prefix + ".r3st")
    start, end = (int(x) for x in Path(prefix + ".mark").read_text().split())
    everything = Path(prefix + ".fifo").read_bytes()
    decoder = Decoder(ram)
    decoder.counting = False
    decoder.run(everything[:start])
    decoder.counts.clear()
    decoder.counting = True
    data = everything[start:end]
    decoder.run(data)
    draws = decoder.draws
    print(f"{len(data)} command bytes sent directly, {decoder.bytes_lists} more in "
          f"{sum(decoder.display_lists.values())} display-list calls ({len(decoder.display_lists)} distinct lists)")
    print(f"{len(draws)} draw calls, {sum(d[1] for d in draws)} vertices "
          f"({sum(1 for d in draws if d[3])} calls and {sum(d[1] for d in draws if d[3])} vertices from display lists)")
    by_primitive = collections.Counter()
    for primitive, count, *_ in draws:
        by_primitive[primitive] += count
    print("vertices by primitive: " + ", ".join(f"{name} {n}" for name, n in by_primitive.most_common()))
    layouts = collections.Counter()
    for _, count, layout, *_ in draws:
        layouts[layout] += 1
    print(f"\n{len(layouts)} vertex layouts:")
    for layout, n in layouts.most_common():
        print(f"  {n:5d} draws  {layout}")
    textures = set()
    for *_, texture_key, _ in draws:
        textures.update(key[1:] for key in texture_key)
    formats = collections.Counter(TEXTURE_FORMATS.get(t[3], str(t[3])) for t in textures)
    print(f"\n{len(textures)} distinct textures bound while drawing; formats: "
          + ", ".join(f"{name} x{n}" for name, n in formats.most_common()))
    tev = collections.Counter(d[5] for d in draws)
    stages = collections.Counter(key[0] for key in tev)
    print(f"{len(tev)} distinct material setups (texture-combiner stages, alpha test, blending, depth); "
          "by number of combiner stages: " + ", ".join(f"{s} stage{'s' if s > 1 else ''} x{n}" for s, n in sorted(stages.items())))
    print("\nstate changes:")
    for name, n in sorted(decoder.counts.items(), key=lambda kv: kv[0].strip()):
        print(f"  {n:6d}  {name}")
    if "--list" in sys.argv:
        print()
        for primitive, count, layout, in_list, texture_key, tev_key in draws:
            print(f"{'list ' if in_list else '     '}{primitive:<15} {count:5d}  {layout}  textures={len(texture_key)} stages={tev_key[0]}")


if __name__ == "__main__":
    main()
