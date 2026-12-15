// Three accessors of one kind of object, all called one after another from 8004403C-
// 80044064 in the scripted run (on objects at 807195C4 and 80719934). What the object is
// is not established; only the offsets are: a block of 21 words at +0x04..+0x57, floats
// at +0x58 and +0xCC, and a byte at +0xD8.
//
// Originals: 8013DD44 (11 instructions, a loop of 10), 8013DD84 (5), 8013DE64 (2).
// None calls another function; none returns a value.
#include "guest/guest.h"
#include "native.h"

// 8013DD44: (object, from) -> nothing. Copies 21 words from from[0..20] to
// object + 0x04..+0x54, two words a step (two reads, then two writes) for ten steps, then
// the last one. The original leaves object + 0x50 in r3; its static callers (8003EBE4,
// 8004403C, 800909E4) and the caller of 8003EBE4's function (8003EB04) set r3 again before
// reading it.
//
// Time: 57, the amount the test measures on the original: 4 to start (the `mtctr` counts
// 2), 5 for each of the ten passes of the loop, 3 after it. The loop always runs ten
// times, so there is one path.
void ObjectBlock_Set21Words(void) {
    g_charge(57);
    uint32_t to = G_ARG(0) + 0x04, from = G_ARG(1);
    for (uint32_t i = 0; i < 20; i += 2) {
        uint32_t a = g_read32(from + 4 * i), b = g_read32(from + 4 * (i + 1));
        g_write32(to + 4 * i, a);
        g_write32(to + 4 * (i + 1), b);
    }
    g_write32(to + 4 * 20, g_read32(from + 4 * 20));
}

// 8013DD84: (object, out_a, out_b) -> nothing. Stores the float at object + 0x58 at
// out_a, then the float at object + 0xCC at out_b (moved as 32 bits: a single loaded and
// stored again). r3 is left as it came.
void ObjectBlock_GetFloats58CC(void) {
    g_charge(5);
    uint32_t object = G_ARG(0);
    g_write32(G_ARG(1), g_read32(object + 0x58));
    g_write32(G_ARG(2), g_read32(object + 0xCC));
}

// 8013DE64: (object, value) -> nothing. Stores the low byte of value at object + 0xD8.
// The scripted run passes 0.
void ObjectBlock_SetByteD8(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 0xD8, (uint8_t)G_ARG(1));
}
