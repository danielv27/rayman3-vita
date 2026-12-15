// Three more small functions around the r13-relative globals of small_globals.c
// (805D9214, 805D9218, 805D9224); they belong with that file.
//
// What the globals hold is not established. 805D9214 and 805D9218 are floats (they are
// moved with single-precision loads and stores) that 80111F8C sets to 0.0 together;
// 805D9224 is the word IsWord805D9224 compares with. In the scripted run 80111F8C and
// 80113018 are called one after the other, from 8003B0F0 and 8003B0F4; 80111FAC from
// 80113254.
//
// Originals: 80111F8C (4 instructions), 80111FAC (2), 80113018 (3). None calls another
// function.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FLOAT_9214 = 0x805D9214,
    FLOAT_9218 = 0x805D9218,
    WORD_9224 = 0x805D9224,
    ZERO_BITS = 0x00000000,  // 0.0f, the constant the original loads (at 805DB558)
};

// The double that "load floating-point single" makes of 32 bits (PowerPC ISA, Book I):
// exact for every number; NaNs and infinities keep their bits, a signalling NaN is not
// quieted. (The same as load_single in small_globals.c.)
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

// 80111F8C: () -> nothing. Stores 0.0 at 805D9214, then at 805D9218. r3 is left as it
// came.
void ClearFloats805D9214(void) {
    g_charge(4);
    g_write32(FLOAT_9214, ZERO_BITS);
    g_write32(FLOAT_9218, ZERO_BITS);
}

// 80111FAC: () -> the float at 805D9214, in f1.
void GetFloat805D9214(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(g_read32(FLOAT_9214)));
}

// 80113018: () -> nothing. Stores 0 at 805D9224. r3 is left as it came.
void ClearWord805D9224(void) {
    g_charge(3);
    g_write32(WORD_9224, 0);
}
