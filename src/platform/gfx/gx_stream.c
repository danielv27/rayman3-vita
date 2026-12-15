// Reads the GX command stream: register loads, display-list calls and primitives.
//
// Format (public knowledge: YAGCD, Dolphin): one opcode byte, then
//   00           nothing
//   08 rr vvvvvvvv            load CP register rr
//   10 nnnn aaaa v...         load nnnn+1 words of transform memory/registers at aaaa
//   20/28/30/38 iiii xxxx     load transform memory from an indexed array
//   40 aaaaaaaa ssssssss      run the display list of s bytes at guest address a
//   48           invalidate the vertex cache
//   61 rrvvvvvv               load BP register rr
//   80..BF nnnn vertices      draw: primitive type in the top five bits, vertex format
//                             0-7 in the low three, n vertices laid out as the CP
//                             registers for that format say
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "guest/guest.h"
#include "gx.h"
#include "runtime/runtime.h"

GxState gx;
GxProfile gx_profile;
unsigned gx_state_version;

// --- Batching ----------------------------------------------------------------------
// Primitives sent directly (not from a display list) one after another with no register
// load between them are drawn as one: the game draws text one letter at a time. Triangles
// and quads join a triangle batch.
static GxVertex *batch;
static unsigned batch_count, batch_room;

static bool batch_flat;  // the batch holds vertices placed by the CPU (gx_flat.c)

static void flush_batch(void) {
    if (batch_count && batch_flat)
        gx_draw_flat(batch, batch_count);
    else if (batch_count)
        gx_draw_primitive(GX_TRIANGLES, batch, batch_count);
    batch_count = 0;
}

// A change of position state alone (matrices, viewport, projection) leaves a batch of
// placed vertices as it is: they no longer depend on it.
static void flush_unless_flat(void) {
    if (!batch_flat)
        flush_batch();
}

static void add_to_batch(unsigned primitive, GxVertex *v, unsigned count) {
    bool flat = gx_flat_ok() && gx_flat_place(v, count);
    if (flat != batch_flat)
        flush_batch();
    batch_flat = flat;
    unsigned stored = primitive == GX_QUADS ? count / 4 * 6 : count;
    if (batch_count + stored > batch_room) {
        batch_room = (batch_count + stored) * 2 + 1024;
        batch = realloc(batch, batch_room * sizeof *batch);
    }
    if (primitive == GX_QUADS) {
        static const unsigned corner[6] = {0, 1, 2, 0, 2, 3};
        for (unsigned q = 0; q < count / 4; q++)
            for (unsigned k = 0; k < 6; k++)
                batch[batch_count + 6 * q + k] = v[4 * q + corner[k]];
    } else {
        memcpy(batch + batch_count, v, count * sizeof *v);
    }
    batch_count += stored;
}
unsigned gx_xf_generation[XF_BLOCKS];
unsigned gx_row_generation[64 + 96 + 64];
static unsigned row_counter;

void gx_xf_touch_all(void) {
    for (int i = 0; i < XF_BLOCKS; i++)
        gx_xf_generation[i]++;
    row_counter++;
    for (int i = 0; i < 64 + 96 + 64; i++)
        gx_row_generation[i] = row_counter;
}

static void touch_row(unsigned address) {
    if (address < 0x100)
        gx_row_generation[address / 4] = row_counter;
    else if (address >= 0x400 && address < 0x460)
        gx_row_generation[64 + (address - 0x400) / 3] = row_counter;
    else if (address >= 0x500 && address < 0x600)
        gx_row_generation[160 + (address - 0x500) / 4] = row_counter;
}

static void touch(unsigned address) {
    if (address < 0x100)
        gx_xf_generation[XF_POSITION]++;
    else if (address >= 0x400 && address < 0x460)
        gx_xf_generation[XF_NORMAL]++;
    else if (address >= 0x500 && address < 0x600)
        gx_xf_generation[XF_POST]++;
    else if (address >= 0x600 && address < 0x680)
        gx_xf_generation[XF_LIGHTS]++;
}

static bool active;
static uint8_t *pending;          // bytes received but not yet a whole command
static size_t pending_count, pending_room;
static GxVertex *vertices;
static unsigned vertices_room;

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static void load_bp(uint32_t word) {
    unsigned reg = word >> 24;
    // A load that writes the value already there changes nothing (the game repeats many),
    // except the registers that start an action: copy (0x52), palette load (0x65),
    // texture invalidate (0x66) and the write mask (0xFE).
    if (reg != 0x52 && reg != 0x65 && reg != 0x66 && reg != 0xFE && gx.bp[0xFE] == 0xFFFFFFu &&
        gx.bp[reg] == (word & 0xFFFFFFu) && !(reg >= 0xE0 && reg <= 0xE7))
        return;
    // Where a texture sits in the hardware's texture cache (two registers a texture unit,
    // set anew at every texture load, even of the same texture): nothing here reads them.
    if (((reg >= 0x8C && reg <= 0x93) || (reg >= 0xAC && reg <= 0xB3)) && gx.bp[0xFE] == 0xFFFFFFu) {
        gx.bp[reg] = word & 0xFFFFFFu;
        return;
    }
    flush_batch();
    gx_state_version++;
    uint32_t value = word & 0xFFFFFFu;
    // Register 0xFE is a write mask for the next load only.
    uint32_t mask = gx.bp[0xFE] & 0xFFFFFFu;
    if (reg != 0xFE && mask != 0xFFFFFFu && mask != 0) {
        value = (gx.bp[reg] & ~mask) | (value & mask);
    }
    if (reg != 0xFE)
        gx.bp[0xFE] = 0xFFFFFFu;
    gx.bp[reg] = value;
    if (reg >= 0xE0 && reg <= 0xE7) {
        // Two 11-bit signed values: red and alpha in even registers, blue and green in odd.
        int16_t low = (int16_t)((int32_t)(value << 21) >> 21), high = (int16_t)((int32_t)(value << 9) >> 21);
        int16_t (*target)[4] = (value & 0x800000u) ? gx.tev_konst : gx.tev_color;
        unsigned index = (reg - 0xE0u) / 2;
        if (reg & 1)
            target[index][2] = low, target[index][1] = high;
        else
            target[index][0] = low, target[index][3] = high;
    } else if (reg == 0x65) {
        gx_texture_load_palette();
    }
    if (reg == 0x52)
        gx_draw_copy(value);
    else if (reg == 0x66)
        gx_texture_invalidate_all();
}

static void load_xf(unsigned address, const uint8_t *words, unsigned count) {
    bool same = true;
    for (unsigned i = 0; i < count && same; i++) {
        unsigned a = address + i;
        uint32_t value = be32(words + 4 * i);
        same = a < 0x1000 ? gx.xf[a] == value : a < 0x1060 ? gx.xf_reg[a - 0x1000] == value : true;
    }
    if (same)
        return;
    // Matrix memory (positions and texture matrices, post matrices), the matrix indices,
    // the viewport and the projection: position state.
    unsigned last = address + count - 1;
    if ((last < 0x100) || (address >= 0x500 && last < 0x600) || (address >= 0x1018 && last <= 0x1026))
        flush_unless_flat();
    else
        flush_batch();
    gx_state_version++;
    touch(address);
    if (count > 1)
        touch(address + count - 1);
    row_counter++;
    for (unsigned i = 0; i < count; i++)
        touch_row(address + i);
    for (unsigned i = 0; i < count; i++, address++) {
        uint32_t value = be32(words + 4 * i);
        if (address < 0x1000)
            gx.xf[address] = value;
        else if (address < 0x1060)
            gx.xf_reg[address - 0x1000] = value;
    }
}

// Loads `count` words of transform memory at `address` from entry `index` of array `array`
// (positions-matrix arrays A-D are CP arrays 12-15).
static void load_xf_indexed(unsigned array, unsigned index, unsigned address, unsigned count) {
    uint32_t base = 0x80000000u | (gx.cp[0xA0 + 12 + array] & 0x03FFFFFFu);
    uint32_t stride = gx.cp[0xB0 + 12 + array] & 0xFF;
    const uint8_t *source = g_ptr(base + index * stride, 4 * count);
    if (source)
        load_xf(address, source, count);
}

// Runs the commands in data[0..size). Returns the bytes consumed: all of them, or fewer
// when the last command is incomplete (only for the live stream; a display list is whole).
static size_t run(const uint8_t *data, size_t size, int depth) {
    size_t i = 0;
    while (i < size) {
        uint8_t op = data[i];
        size_t left = size - i;
        if (op == 0x00 || op == 0x48) {
            i += 1;
        } else if (op == 0x08) {
            if (left < 6)
                break;
            if (gx.cp[data[i + 1]] != be32(data + i + 2)) {
                flush_unless_flat();  // CP registers say how vertices are read: position state for a batch
                gx_state_version++;
            }
            gx.cp[data[i + 1]] = be32(data + i + 2);
            i += 6;
        } else if (op == 0x10) {
            if (left < 5)
                break;
            unsigned count = ((unsigned)data[i + 1] << 8 | data[i + 2]) + 1, address = (unsigned)data[i + 3] << 8 | data[i + 4];
            if (left < 5 + 4 * (size_t)count)
                break;
            load_xf(address, data + i + 5, count);
            i += 5 + 4 * (size_t)count;
        } else if (op == 0x20 || op == 0x28 || op == 0x30 || op == 0x38) {
            if (left < 5)
                break;
            unsigned index = (unsigned)data[i + 1] << 8 | data[i + 2], word = (unsigned)data[i + 3] << 8 | data[i + 4];
            load_xf_indexed((op - 0x20u) >> 3, index, word & 0xFFF, (word >> 12) + 1);
            i += 5;
        } else if (op == 0x40) {
            if (left < 9)
                break;
            uint32_t address = be32(data + i + 1), length = be32(data + i + 5);
            const uint8_t *list = g_ptr(0x80000000u | (address & 0x03FFFFFFu), length);
            if (list && depth < 4) {
                flush_batch();
                uint64_t t0 = gx_now_ns();
                gx_cache_begin(address, list, length);
                gx_profile.cache_ns += gx_now_ns() - t0;
                run(list, length, depth + 1);
                gx_cache_end();
            }
            i += 9;
        } else if (op == 0x61) {
            if (left < 5)
                break;
            load_bp(be32(data + i + 1));
            i += 5;
        } else if (op & 0x80) {
            if (left < 3)
                break;
            unsigned count = (unsigned)data[i + 1] << 8 | data[i + 2];
            size_t bytes = (size_t)count * gx_vertex_size(op & 7);
            if (left < 3 + bytes)
                break;
            gx_profile.vertices += count;
            if (depth > 0 && gx_cache_draw_next()) {
                i += 3 + bytes;
                continue;
            }
            if (count > vertices_room) {
                vertices_room = count + 1024;
                vertices = realloc(vertices, vertices_room * sizeof *vertices);
            }
            uint64_t t0 = gx_now_ns();
            gx_vertex_process(data + i + 3, op & 7, count, vertices);
            gx_profile.vertex_ns += gx_now_ns() - t0;
            if (depth > 0) {
                gx_cache_keep(op & 0xF8, vertices, count);
                gx_draw_primitive(op & 0xF8, vertices, count);
            } else if ((op & 0xF8) == GX_QUADS || (op & 0xF8) == GX_TRIANGLES) {
                add_to_batch(op & 0xF8, vertices, count);
            } else {
                flush_batch();
                gx_draw_primitive(op & 0xF8, vertices, count);
            }
            i += 3 + bytes;
        } else {
            // Not a command. In a display list this is padding at its end; in the live
            // stream it means the reader has lost its place, which should not happen.
            if (depth == 0)
                r3_log("gfx: unknown command byte %02X; skipped", op);
            i += 1;
            if (depth > 0)
                break;
        }
    }
    return i;
}

// --- Recording one frame ---------------------------------------------------------
// A frame file holds what the renderer needs to draw one frame again with no game
// running: its state when the frame starts, the frame's command bytes, and guest RAM
// (for the textures, arrays and display lists the commands point at). The frame player
// (tools/player) draws it, on the Mac and on the Vita.
//   "R3FR", u32 version 1, u32 state size, state, u32 command size, commands, u32 RAM size, RAM
// (all little-endian, as written by this machine; the Vita is little-endian too).

static const char *record_path;
static unsigned record_from;
static int record_state;  // 0 waiting for the frame, 1 recording, 2 done
static GxState record_start;
static uint8_t *recorded;
static size_t recorded_count, recorded_room;

void r3_gfx_record_frame(unsigned frame, const char *path) { record_from = frame, record_path = path, record_state = 0; }

// Called by the renderer each time the game shows a frame.
void gx_stream_frame_shown(void) {
    if (!record_path || record_state == 2)
        return;
    if (record_state == 0) {
        if (r3_frames() < record_from)
            return;
        record_start = gx;
        recorded_count = 0;
        record_state = 1;
        return;
    }
    record_state = 2;
    FILE *f = fopen(record_path, "wb");
    uint32_t ram_size = 0x01800000u, sizes[3] = {(uint32_t)sizeof record_start, (uint32_t)recorded_count, ram_size};
    const uint8_t *ram = g_ptr(0x80000000u, ram_size);
    uint32_t version = 1;
    bool ok = f && ram && fwrite("R3FR", 1, 4, f) == 4 && fwrite(&version, 4, 1, f) == 1 &&
              fwrite(&sizes[0], 4, 1, f) == 1 && fwrite(&record_start, sizeof record_start, 1, f) == 1 &&
              fwrite(&sizes[1], 4, 1, f) == 1 && fwrite(recorded, 1, recorded_count, f) == recorded_count &&
              fwrite(&sizes[2], 4, 1, f) == 1 && fwrite(ram, 1, ram_size, f) == ram_size;
    if (f)
        ok = fclose(f) == 0 && ok;
    r3_log(ok ? "gfx: recorded one frame (%zu command bytes) to %s" : "gfx: could not write %.0zu%s", recorded_count, record_path);
    r3_stop("frame recorded");
}

void r3_gfx_write(const uint8_t *bytes, unsigned count) {
    if (!active)
        return;
    if (record_state == 1) {
        if (recorded_count + count > recorded_room) {
            recorded_room = (recorded_count + count) * 2 + 65536;
            recorded = realloc(recorded, recorded_room);
        }
        memcpy(recorded + recorded_count, bytes, count);
        recorded_count += count;
    }
    if (pending_count + count > pending_room) {
        pending_room = (pending_count + count) * 2 + 4096;
        pending = realloc(pending, pending_room);
    }
    memcpy(pending + pending_count, bytes, count);
    pending_count += count;
    size_t used = run(pending, pending_count, 0);
    memmove(pending, pending + used, pending_count - used);
    pending_count -= used;
}

bool r3_gfx_init(const R3GfxOptions *options) {
    memset(&gx, 0, sizeof gx);
    gx.bp[0xFE] = 0xFFFFFFu;
    if (!gx_draw_init(options->window))
        return false;
    gx_draw_set_screenshot(options->screenshot_frame, options->screenshot_path, options->stop_after_screenshot);
    active = true;
    return true;
}

bool r3_gfx_active(void) { return active; }
unsigned r3_gfx_state_size(void) { return (unsigned)sizeof gx; }

void gx_profile_add_finish(uint64_t ns) { gx_profile.finish_ns += ns; }
void gx_profile_add_cpu(uint64_t ns) { gx_profile.cpu_ns += ns; }

void r3_gfx_profile(char *out, unsigned size, unsigned frames) {
    double f = frames ? frames : 1;
    unsigned hits, misses;
    gx_cache_stats(&hits, &misses);
    snprintf(out, size, "per frame: %u draws, %u vertices; vertex work %.2f ms, shader choice %.2f ms, textures %.2f ms "
             "(%u uploads in all), OpenGL calls %.2f ms, cache checks %.2f ms, presenting %.2f ms, waiting for the "
             "graphics chip %.2f ms; display lists from the cache %u, unpacked %u; of the cache checks, hashing lists "
             "%.2f ms and arrays %.2f ms; the CPU's whole time %.2f ms",
             (unsigned)(gx_profile.draws / f), (unsigned)(gx_profile.vertices / f), gx_profile.vertex_ns / 1e6 / f,
             gx_profile.shader_ns / 1e6 / f, gx_profile.texture_ns / 1e6 / f, gx_profile.texture_uploads,
             gx_profile.gl_ns / 1e6 / f, gx_profile.cache_ns / 1e6 / f, gx_profile.present_ns / 1e6 / f,
             gx_profile.finish_ns / 1e6 / f, (unsigned)(hits / f), (unsigned)(misses / f),
             gx_profile.list_hash_ns / 1e6 / f, gx_profile.array_hash_ns / 1e6 / f, gx_profile.cpu_ns / 1e6 / f);
    memset(&gx_profile, 0, sizeof gx_profile);
}
void r3_gfx_set_state(const void *state) {
    memcpy(&gx, state, sizeof gx);
    pending_count = 0;
    batch_count = 0;
    gx_state_version++;
    gx_xf_touch_all();
}
void r3_gfx_retrace(void) {
    if (active)
        gx_draw_pump(true);
}
unsigned r3_gfx_frames_presented(void) { return gx_draw_frames(); }

void r3_gfx_restart(void) {
    pending_count = 0;
    batch_count = 0;
    if (active)
        gx_draw_clear();
}

bool r3_gfx_snapshot(const char *path) { return active && gx_draw_snapshot(path); }

void r3_gfx_shoot_next(const char *path) {
    if (active)
        gx_draw_set_screenshot(0, path, true);
}

void r3_gfx_shoot(const char *path) {
    if (active)
        gx_draw_set_screenshot(0, path, false);
}
