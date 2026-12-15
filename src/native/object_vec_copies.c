// Two copies of three words out of a structure into a caller's buffer: (from r3, to r4)
// -> nothing. 80091A2C copies +0x60..+0x68, 80091A48 copies +0x6C..+0x74. Both are
// called one after the other from 80091B5C-80091B70, into two stack buffers. The words
// are moved one at a time (read, write, read, write), as the original does.
//
// That the words are two three-float vectors (a position and another vector, say) is
// a guess from their size and use; the code moves them as plain words.
#include "guest/guest.h"
#include "native.h"

static void copy_three_words(uint32_t from, uint32_t to) {
    g_charge(7);
    for (uint32_t i = 0; i < 12; i += 4)
        g_write32(to + i, g_read32(from + i));
}

// 80091A2C
void CopyVec60(void) { copy_three_words(G_ARG(0) + 0x60, G_ARG(1)); }

// 80091A48
void CopyVec6C(void) { copy_three_words(G_ARG(0) + 0x6C, G_ARG(1)); }
