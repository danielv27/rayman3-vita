// 80040B20: appends an entry to a list of up to 150 (pointer, three words) pairs kept
// in two parallel tables.
//
// (pointer, value): with the count, the byte at 805D85F8 (r13 - 0x6988), below 150,
// stores pointer at 803F0B6C + 4 * count, copies the three words at value to the
// 12-byte slot at 803F14CC + 12 * count (word by word, each read just before its
// write), then stores count + 1 as a byte. With the count at 150 or above it does
// nothing. Returns nothing. The only caller in the scripted run is 8012FFFC, passing
// what look like object addresses (around 811DC000) and a stack address for value;
// whether the three words are a position is not established, nor where the list is
// read and emptied.
//
// Original: 20 instructions, two paths (3 and 22 instructions of game time); it calls
// nothing.
#include "guest/guest.h"
#include "native.h"

enum {
    COUNT = 0x805D85F8,     // u8
    POINTERS = 0x803F0B6C,  // u32[150]
    TRIPLES = 0x803F14CC,   // 12-byte records [150]
    CAPACITY = 150,
};

void PointerTriple_Append(void) {
    uint32_t pointer = G_ARG(0), value = G_ARG(1);
    uint32_t count = g_read8(COUNT);
    if (count >= CAPACITY) {
        g_charge(3);
        return;
    }
    g_charge(22);  // 20 instructions; the multiply counts for 3
    g_write32(POINTERS + 4 * count, pointer);
    uint32_t slot = TRIPLES + 12 * count;
    for (uint32_t i = 0; i < 12; i += 4)
        g_write32(slot + i, g_read32(value + i));
    g_write8(COUNT, (uint8_t)(count + 1));
}
