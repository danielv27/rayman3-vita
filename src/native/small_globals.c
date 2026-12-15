// Small functions around three r13-relative globals (code at 80111FB4-8011C948).
//
// What the globals hold is not established; only how these functions use them.
//   805D9218  a float, returned as is.
//   805D9224  a word compared with the argument (a pointer in the sampled calls).
//   805D9258  a word that one function sets and another hands out once and clears.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FLOAT_9218 = 0x805D9218,
    WORD_9224 = 0x805D9224,
    PENDING_9258 = 0x805D9258,
};

// The double that "load floating-point single" makes of 32 bits (PowerPC ISA, Book I):
// exact for every number; NaNs and infinities keep their bits, a signalling NaN is not
// quieted (a C conversion might quiet it).
static double load_single(uint32_t bits) {
    if ((bits & 0x7F800000u) != 0x7F800000u) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t d = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                 ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double value;
    memcpy(&value, &d, sizeof value);
    return value;
}

// 80111FB4: () -> the float at 805D9218, in f1. Called several times in a row from
// 8011328C-801132A8.
void GetFloat805D9218(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(g_read32(FLOAT_9218)));
}

// 8011302C: (p) -> 1 if p equals the word at 805D9224, else 0. Called from 80113170,
// which skips the element when the result is non-zero.
void IsWord805D9224(void) {
    g_charge(5);
    G_RETURN(G_ARG(0) == g_read32(WORD_9224) ? 1 : 0);
}

// 8011C90C: (a, b). Stores b at 805D9258, or 0 when a == b. Returns nothing (r3 is left
// as it came). Called from 8011C980.
void Pending805D9258_Set(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(a == b ? 5 : 4);
    g_write32(PENDING_9258, a == b ? 0 : b);
}

// 8011C920: (flag, fallback, out). When the word at 805D9258 is 0, stores fallback at
// out. Otherwise, when the low byte of flag is non-zero, stores that word at out and
// clears it; when the low byte is 0 it does nothing. Returns nothing (r3 is left as it
// came). Called from 80107878, 80123CCC, 80114A9C, among others.
void Pending805D9258_Take(void) {
    uint32_t flag = G_ARG(0), fallback = G_ARG(1), out = G_ARG(2);
    uint32_t pending = g_read32(PENDING_9258);
    if (pending == 0) {
        g_charge(5);
        g_write32(out, fallback);
    } else if ((flag & 0xFF) == 0) {
        g_charge(5);
    } else {
        g_charge(9);
        g_write32(out, pending);
        g_write32(PENDING_9258, 0);
    }
}
