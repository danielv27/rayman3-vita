// 8007870C: copy(to, from), 48 bytes as 12 words, front to back. Returns nothing.
//
// The original reads two words, then writes two, six times; the order is kept so that
// overlapping copies come out the same. In the scripted run it copies between addresses
// 4 bytes into 84-byte records of the record stack at 80437E38 (state_stacks.c), so the
// 48 bytes may be a 3x4 or 4x3 float matrix inside those records; that is a guess. It
// belongs with the copies in word_copy.c.
#include "guest/guest.h"
#include "native.h"

void CopyTwelveWords(void) {
    g_charge(25);
    uint32_t to = G_ARG(0), from = G_ARG(1);
    for (uint32_t i = 0; i < 48; i += 8) {
        uint32_t first = g_read32(from + i), second = g_read32(from + i + 4);
        g_write32(to + i, first);
        g_write32(to + i + 4, second);
    }
}
