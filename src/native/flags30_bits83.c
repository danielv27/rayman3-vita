// 8003335C: sets or clears bits 0x83 of the flag word at +0x30 of a structure.
//
// (p, clear): does nothing when the halfword at 805D8640 (r13 - 0x6940) is 2, or when
// p is null. Otherwise, if the low byte of the second argument is non-zero, clears bits
// 0x83 (bits 0, 1 and 7) of the word at p + 0x30; if it is zero, sets them. Note the
// sense: non-zero clears. Returns nothing. The only caller in the scripted run is
// 80055728, with clear = 1. What the bits mean, what the structure is and what value 2
// of the halfword stands for are not established.
//
// Original: 15 instructions, four paths; it calls nothing.
#include "guest/guest.h"
#include "native.h"

enum {
    MODE_HALFWORD = 0x805D8640,
    FLAGS = 0x30,
    BITS = 0x83,
};

void Flags30_SetOrClearBits83(void) {
    uint32_t p = G_ARG(0), clear = G_ARG(1) & 0xFF;
    if (g_read16(MODE_HALFWORD) == 2) {
        g_charge(3);
        return;
    }
    if (p == 0) {
        g_charge(5);
        return;
    }
    uint32_t flags = g_read32(p + FLAGS);
    g_charge(clear ? 12 : 11);
    g_write32(p + FLAGS, clear ? flags & ~(uint32_t)BITS : flags | BITS);
}
