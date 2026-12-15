// Copying three or four 32-bit words from one guest address to another.
//
// What the words are is not established: the 16-byte copy is called from 80077C14,
// among the float matrix helpers near 80077380, so it may copy four floats; the 12-byte
// copy may copy a three-float vector. Both move the bits as they are, which is what
// lwz/stw do, so the type does not matter here.
//
// Originals: 8006BC00 (7 instructions) and 80077B94 (9). Both take (to, from) and return
// nothing. The order of reads and writes is kept, so overlapping copies behave the same.
#include "guest/guest.h"
#include "native.h"

// Word by word: read one, write one.
void CopyThreeWords(void) {
    g_charge(7);
    uint32_t to = G_ARG(0), from = G_ARG(1);
    for (uint32_t i = 0; i < 3; i++)
        g_write32(to + 4 * i, g_read32(from + 4 * i));
}

// Two words at a time: read two, write two.
void CopyFourWords(void) {
    g_charge(9);
    uint32_t to = G_ARG(0), from = G_ARG(1);
    for (uint32_t i = 0; i < 4; i += 2) {
        uint32_t a = g_read32(from + 4 * i), b = g_read32(from + 4 * i + 4);
        g_write32(to + 4 * i, a);
        g_write32(to + 4 * i + 4, b);
    }
}
