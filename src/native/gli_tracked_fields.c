// Renderer: saving and restoring a few fields of "tracked" objects.
//
// The renderer keeps a list of up to 50 object pointers (at 80506DA8; the function at
// 80152888 appends to it). Around some drawing it saves five fields of each listed object
// into four tables and later puts them back. What the objects are is not established yet;
// the fields are a 16-bit value at +0x08, a byte at +0xB2, four floats at +0x9C and three
// floats at +0x54.
//
// Originals: 801429F0 (save) and 80142BA8 (restore), 110 instructions each, loops
// unrolled two objects at a time. Both take (list, count) and return nothing.
#include "guest/guest.h"
#include "native.h"

enum {
    SAVED_WORD16 = 0x80517688,   // u16[50]
    SAVED_BYTE = 0x805176EC,     // u32[50]: the byte, zero-extended
    SAVED_FLOATS4 = 0x805177B4,  // float[50][4]
    SAVED_FLOATS3 = 0x80517AD4,  // float[50][3]
};

// Floats are moved as their 32 bits, which is what loading and storing a single does.
static void copy32(uint32_t to, uint32_t from, int count) {
    for (int i = 0; i < count; i++)
        g_write32(to + 4 * (uint32_t)i, g_read32(from + 4 * (uint32_t)i));
}

// Game time the originals take for `count` objects: a prologue, 60 instructions for each
// pair of objects, 33 for an odd last one, a few around the loops (`mtctr` counts 2).
// The amounts for 0, even and odd counts are the ones the test measures on the
// original; a count of exactly 1 takes a branch of its own that no sampled call has
// taken, so its amount is counted from the code: 14 to the branch, 2 for `mtctr`, 33
// for the object, 1 to return.
static void charge(int32_t count) {
    if (count <= 0)
        g_charge(10);
    else if (count == 1)
        g_charge(50);
    else
        g_charge(16 + 60 * (uint32_t)(count / 2) + (count % 2 ? 36 : 0));
}

void GLI_SaveTrackedFields(void) {
    uint32_t list = G_ARG(0);
    int32_t count = (int32_t)G_ARG(1);
    charge(count);
    for (int32_t i = 0; i < count; i++) {
        uint32_t object = g_read32(list + 4 * (uint32_t)i), n = (uint32_t)i;
        g_write16(SAVED_WORD16 + 2 * n, g_read16(object + 0x08));
        g_write32(SAVED_BYTE + 4 * n, g_read8(object + 0xB2));
        copy32(SAVED_FLOATS4 + 16 * n, object + 0x9C, 4);
        copy32(SAVED_FLOATS3 + 12 * n, object + 0x54, 3);
    }
}

void GLI_RestoreTrackedFields(void) {
    uint32_t list = G_ARG(0);
    int32_t count = (int32_t)G_ARG(1);
    charge(count);
    for (int32_t i = 0; i < count; i++) {
        uint32_t object = g_read32(list + 4 * (uint32_t)i), n = (uint32_t)i;
        g_write16(object + 0x08, g_read16(SAVED_WORD16 + 2 * n));
        g_write8(object + 0xB2, (uint8_t)g_read32(SAVED_BYTE + 4 * n));
        copy32(object + 0x9C, SAVED_FLOATS4 + 16 * n, 4);
        copy32(object + 0x54, SAVED_FLOATS3 + 12 * n, 3);
    }
}
