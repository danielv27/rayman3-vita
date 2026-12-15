// Display-list cache: the unpacked vertices of each display list, kept in a vertex
// buffer on the graphics chip.
//
// Nearly all of the game's geometry comes from display lists it builds when a level loads
// (docs/RENDERER.md), so unpacking them again every frame is wasted work. A list is used
// from the cache when it is the same list (address, length, bytes), read with the same
// vertex setup (CP registers), and the parts of the vertex arrays it reads still hold the
// same bytes. Characters whose arrays the game rewrites every frame fail the last check
// and are unpacked again; everything else is drawn straight from the buffer.
#include <stdlib.h>
#include <string.h>

#include "gl.h"
#include "guest/guest.h"
#include "gx.h"

enum { ARRAYS = 12 };  // position, normal, two colours, eight texture coordinates

typedef struct {
    uint32_t address, length, list_hash;
    uint32_t cp[64];  // the CP registers that decide how vertices are read (see snapshot_cp)
} Key;

typedef struct {
    uint32_t first, count;  // in the entry's buffer
    uint8_t primitive;
} Primitive;

typedef struct {
    Key key;
    uint32_t array_start[ARRAYS], array_end[ARRAYS], array_hash[ARRAYS];  // guest byte ranges read, and their hashes
    Primitive *primitives;
    unsigned primitive_count;
    GLuint buffer;
    unsigned last_used;
    int next;  // the next entry in the same bucket of by_address, + 1 (zero ends the chain)
    bool valid, listed;
} Entry;

static Entry *entries;
static unsigned entry_count, entry_room;
static GxVertex *build_vertices;
static unsigned build_count, build_room;
static Entry *building, *replaying;
static unsigned replay_index;
static uint32_t use_start[ARRAYS], use_end[ARRAYS];
static bool use_failed;
static unsigned hits, misses;

// Entries by list address: a list is looked up many times a frame, and a level has
// thousands of lists.
enum { BUCKETS = 4096 };
static int by_address[BUCKETS];  // first entry + 1 (so zero is empty)

static unsigned bucket_of(uint32_t address) { return ((address >> 2) * 2654435761u) >> 20; }

static void index_remove(Entry *e) {
    if (!e->listed)
        return;
    int self = (int)(e - entries), *link = &by_address[bucket_of(e->key.address)];
    while (*link && *link - 1 != self)
        link = &entries[*link - 1].next;
    if (*link)
        *link = e->next;
    e->listed = false;
}

static void index_add(Entry *e) {
    int *head = &by_address[bucket_of(e->key.address)];
    e->next = *head;
    *head = (int)(e - entries) + 1;
    e->listed = true;
}

// Small ranges are hashed whole. Large ones (a level's vertex arrays, long display lists)
// are sampled: 256 words spread evenly, plus the first and last 64 bytes. A character
// whose arrays the game rewrites every frame changes nearly every word, so a sample sees
// it; a change confined to unsampled words would be missed. That is the trade for not
// reading megabytes every frame (docs/RENDERER.md).
//
// Four sums run side by side, each over every fourth word read: one sum makes every
// multiplication wait for the one before, and on the Vita's processor that wait was
// most of the cost of a cache check.
static uint32_t word_at(const uint8_t *p) {
    uint32_t w;
    memcpy(&w, p, 4);
    return w;
}

static uint32_t hash(const uint8_t *data, uint32_t size) {
    enum { PRIME = 16777619u };
    uint32_t h0 = 2166136261u, h1 = 0x9E3779B9u, h2 = 0x85EBCA6Bu, h3 = 0xC2B2AE35u;
    uint32_t i = 0;
    if (size > 1024) {
        uint32_t step = (size / 256) & ~3u;
        for (uint32_t k = 0; k < 64; k += 8) {  // the first and last 64 bytes
            h0 = (h0 ^ word_at(data + k)) * PRIME, h1 = (h1 ^ word_at(data + k + 4)) * PRIME;
            h2 = (h2 ^ word_at(data + size - 64 + k)) * PRIME, h3 = (h3 ^ word_at(data + size - 60 + k)) * PRIME;
        }
        for (; i + 3 * step + 4 <= size; i += 4 * step) {
            h0 = (h0 ^ word_at(data + i)) * PRIME, h1 = (h1 ^ word_at(data + i + step)) * PRIME;
            h2 = (h2 ^ word_at(data + i + 2 * step)) * PRIME, h3 = (h3 ^ word_at(data + i + 3 * step)) * PRIME;
        }
        for (; i + 4 <= size; i += step)
            h0 = (h0 ^ word_at(data + i)) * PRIME;
    } else {
        for (; i + 16 <= size; i += 16) {
            h0 = (h0 ^ word_at(data + i)) * PRIME, h1 = (h1 ^ word_at(data + i + 4)) * PRIME;
            h2 = (h2 ^ word_at(data + i + 8)) * PRIME, h3 = (h3 ^ word_at(data + i + 12)) * PRIME;
        }
        for (; i + 4 <= size; i += 4)
            h0 = (h0 ^ word_at(data + i)) * PRIME;
        for (; i < size; i++)
            h0 = (h0 ^ data[i]) * PRIME;
    }
    h0 = (h0 ^ (h1 << 7 | h1 >> 25)) * PRIME;
    h0 = (h0 ^ (h2 << 14 | h2 >> 18)) * PRIME;
    h0 = (h0 ^ (h3 << 21 | h3 >> 11)) * PRIME;
    return h0 ^ size;
}

static void snapshot_cp(uint32_t out[64]) {
    unsigned n = 0;
    out[n++] = gx.cp[0x30], out[n++] = gx.cp[0x40], out[n++] = gx.cp[0x50], out[n++] = gx.cp[0x60];
    for (unsigned i = 0; i < 8; i++)
        out[n++] = gx.cp[0x70 + i], out[n++] = gx.cp[0x80 + i], out[n++] = gx.cp[0x90 + i];
    for (unsigned i = 0; i < ARRAYS; i++)
        out[n++] = gx.cp[0xA0 + i], out[n++] = gx.cp[0xB0 + i];
    while (n < 64)
        out[n++] = 0;
}

// From gx_vertex.c: an indexed read of `size` bytes at guest address `address` in array `array`.
void gx_cache_note_array(unsigned array, uint32_t address, uint32_t size) {
    if (!building || array >= ARRAYS)
        return;
    if (use_start[array] == use_end[array])
        use_start[array] = address, use_end[array] = address + size;
    else {
        if (address < use_start[array])
            use_start[array] = address;
        if (address + size > use_end[array])
            use_end[array] = address + size;
    }
    if (use_end[array] - use_start[array] > 8u * 1024 * 1024)
        use_failed = true;  // an index far out of line: do not trust this list to the cache
}

// Many lists read the same stretch of the same array (a level's big vertex arrays), so a
// stretch's hash is worked out once a frame.
static uint32_t range_hash(uint32_t start, uint32_t end) {
    enum { SLOTS = 256 };
    static struct {
        uint32_t start, end, hash;
        unsigned frame;
    } memo[SLOTS];
    unsigned frame = gx_draw_frames() + 1, slot = ((start >> 5) ^ (end * 31u)) % SLOTS;
    if (memo[slot].frame == frame && memo[slot].start == start && memo[slot].end == end)
        return memo[slot].hash;
    const uint8_t *data = g_ptr(start, end - start);
    uint32_t h = data ? hash(data, end - start) : 0;
    memo[slot].start = start, memo[slot].end = end, memo[slot].hash = h, memo[slot].frame = frame;
    return h;
}

static bool arrays_unchanged(const Entry *e) {
    for (unsigned a = 0; a < ARRAYS; a++)
        if (e->array_start[a] != e->array_end[a] && range_hash(e->array_start[a], e->array_end[a]) != e->array_hash[a])
            return false;
    return true;
}

// Called when the stream reaches a display-list call, before running it. Returns true if
// the list will be drawn from the cache (gx_cache_draw_next answers its primitives).
bool gx_cache_begin(uint32_t address, const uint8_t *list, uint32_t length) {
    if (building || replaying)
        return false;  // a list called from a list: not cached
    uint64_t t0 = gx_now_ns();
    Key key = {address, length, hash(list, length), {0}};
    gx_profile.list_hash_ns += gx_now_ns() - t0;
    snapshot_cp(key.cp);
    unsigned frame = gx_draw_frames();
    for (int i = by_address[bucket_of(address)]; i; i = entries[i - 1].next) {
        Entry *e = &entries[i - 1];
        if (e->key.address != address || !e->valid || memcmp(&e->key, &key, sizeof key))
            continue;
        t0 = gx_now_ns();
        bool unchanged = arrays_unchanged(e);
        gx_profile.array_hash_ns += gx_now_ns() - t0;
        if (!unchanged) {  // same list, new data: build it again
            e->valid = false;
            break;
        }
        e->last_used = frame;
        replaying = e;
        replay_index = 0;
        hits++;
        return true;
    }
    misses++;
    // Build: find a free slot, or the entry unused longest.
    Entry *slot = NULL;
    for (unsigned i = 0; i < entry_count && !slot; i++)
        if (!entries[i].valid)
            slot = &entries[i];
    if (!slot && entry_count < 4096) {
        if (entry_count == entry_room) {
            entry_room = entry_room ? entry_room * 2 : 256;
            entries = realloc(entries, entry_room * sizeof *entries);
        }
        slot = &entries[entry_count++];
        memset(slot, 0, sizeof *slot);
    }
    if (!slot) {
        slot = &entries[0];
        for (unsigned i = 1; i < entry_count; i++)
            if (entries[i].last_used < slot->last_used)
                slot = &entries[i];
    }
    if (!slot->buffer)
        glGenBuffers(1, &slot->buffer);
    index_remove(slot);
    slot->key = key;
    index_add(slot);
    slot->primitive_count = 0;
    slot->valid = false;
    building = slot;
    build_count = 0;
    memset(use_start, 0, sizeof use_start);
    memset(use_end, 0, sizeof use_end);
    use_failed = false;
    return false;
}

// A primitive inside a list. While replaying, draws it from the cache and returns true;
// the caller then skips unpacking it.
bool gx_cache_draw_next(void) {
    if (!replaying)
        return false;
    if (replay_index >= replaying->primitive_count) {
        replaying->valid = false;  // the list did not run as when it was built
        return false;
    }
    Primitive *p = &replaying->primitives[replay_index++];
    gx_draw_buffer(p->primitive, replaying->buffer, p->first, p->count);
    return true;
}

// While building, keeps a copy of a primitive's unpacked vertices (quads as triangles,
// which OpenGL ES needs).
void gx_cache_keep(unsigned primitive, const GxVertex *vertices, unsigned count) {
    if (!building)
        return;
    unsigned stored = primitive == GX_QUADS ? count / 4 * 6 : count;
    if (build_count + stored > build_room) {
        build_room = (build_count + stored) * 2;
        build_vertices = realloc(build_vertices, build_room * sizeof *build_vertices);
    }
    if (primitive == GX_QUADS) {
        static const unsigned corner[6] = {0, 1, 2, 0, 2, 3};
        for (unsigned q = 0; q < count / 4; q++)
            for (unsigned k = 0; k < 6; k++)
                build_vertices[build_count + 6 * q + k] = vertices[4 * q + corner[k]];
    } else {
        memcpy(build_vertices + build_count, vertices, count * sizeof *vertices);
    }
    Entry *e = building;
    e->primitives = realloc(e->primitives, (e->primitive_count + 1) * sizeof *e->primitives);
    e->primitives[e->primitive_count++] = (Primitive){build_count, stored, (uint8_t)(primitive == GX_QUADS ? GX_TRIANGLES : primitive)};
    build_count += stored;
}

// At the end of the list.
void gx_cache_end(void) {
    if (replaying) {
        if (replay_index != replaying->primitive_count)
            replaying->valid = false;
        replaying = NULL;
        return;
    }
    Entry *e = building;
    building = NULL;
    if (!e || use_failed || !build_count)
        return;
    for (unsigned a = 0; a < ARRAYS; a++) {
        e->array_start[a] = use_start[a], e->array_end[a] = use_end[a];
        e->array_hash[a] = use_end[a] > use_start[a] ? range_hash(use_start[a], use_end[a]) : 0;
    }
    glBindBuffer(GL_ARRAY_BUFFER, e->buffer);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(build_count * sizeof *build_vertices), build_vertices, GL_STATIC_DRAW);
    e->last_used = gx_draw_frames();
    e->valid = true;
}

void gx_cache_stats(unsigned *hit, unsigned *miss) {
    *hit = hits, *miss = misses;
    hits = misses = 0;
}
