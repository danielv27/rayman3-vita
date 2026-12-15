// A three-component vector widened to four components.
//
// Original: 800782CC, 9 instructions. Takes (to, from): copies the three 32-bit words at
// from+0/+4/+8 to to+0/+4/+8 and stores the float 1.0 at to+0xC. Returns nothing.
// The 1.0 is a constant in the small-data area (r2-0x7268, 805DA778); it is read from
// there rather than written out, as the original loads it. That the result is a
// homogeneous point (w = 1) is our reading of the constant, not shown by the callers yet.
#include "guest/guest.h"
#include "native.h"

enum { CONST_ONE = 0x805DA778 };  // float 1.0 in .sdata2

void Vec4_FromVec3W1(void) {
    g_charge(9);
    uint32_t to = G_ARG(0), from = G_ARG(1);
    // Word by word, in the original's order, so overlapping vectors behave the same.
    g_write32(to + 0, g_read32(from + 0));
    g_write32(to + 4, g_read32(from + 4));
    g_write32(to + 8, g_read32(from + 8));
    g_write32(to + 0xC, g_read32(CONST_ONE));
}
