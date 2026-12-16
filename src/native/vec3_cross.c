// 8007A25C: the cross product of two three-float vectors, widened to four floats.
//
// (out r3, a r4, b r5): out[0..2] = a x b, out[3] = 1.0. Returns nothing. Each
// component is one rounded product subtracted, fused, from the other product:
//   out[0] = a[1]*b[2] - a[2]*b[1]
//   out[1] = a[2]*b[0] - a[0]*b[2]
//   out[2] = a[0]*b[1] - a[1]*b[0]
// Each component is stored before the next one's inputs are read, so out may overlap a
// or b with the original's result. The 1.0 is read from .sdata2 (805DA790) before
// anything is stored, as the original does. Called from 80078B5C and 80078B84, each
// time with the three vectors rotated; what the vectors stand for there (axes of a
// matrix being made orthogonal fits, but is a guess) is not established.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum { CONST_ONE = 0x805DA790 };  // float 1.0

static float load_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// x*y - (rounded p), one rounding (fmsubs).
static float fused_sub(float x, float y, float p) { return fmaf(x, y, -p); }

void Vec3_CrossW1(void) {
    g_charge(24);
    uint32_t out = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    uint32_t one = g_read32(CONST_ONE);
    float p = g_single((double)load_float(a + 8) * load_float(b + 4));
    store_float(out + 0, fused_sub(load_float(a + 4), load_float(b + 8), p));
    p = g_single((double)load_float(a + 0) * load_float(b + 8));
    store_float(out + 4, fused_sub(load_float(a + 8), load_float(b + 0), p));
    p = g_single((double)load_float(a + 4) * load_float(b + 0));
    store_float(out + 8, fused_sub(load_float(a + 0), load_float(b + 4), p));
    g_write32(out + 0xC, one);
}
