// Small float helpers next to each other in the code (80077380-80077970): filling a
// four-float value, setting a 4x4 float matrix to identity, and turning a three-float
// vector by the upper 3x3 of a 4x4 matrix.
//
// The matrices are 16 floats, four to a 16-byte row. Whether they are row- or
// column-major in the engine's own terms, and what the four-float value of
// SetThreeFloatsAndOne is (a scale with w = 1, or a point), is not established.
//
// Originals: 80077380 (6 instructions), 80077398 (19), 800778F4 (31). None calls another
// function; none returns a value.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum { ONE_BITS = 0x3F800000, ZERO_BITS = 0x00000000 };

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

// Storing a double register as a single, as the PowerPC "store floating-point single"
// instruction defines it (PowerPC ISA, Book I): no rounding. In the single's normal
// range (and for zero, infinity and NaN) the 32 bits are picked out of the double; in
// the single's denormal range the significand is shifted right. Below that the ISA
// leaves the result undefined; this picks bits as in the normal case.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// (out, f1): out[0..2] = f1, stored as singles; out[3] = 1.0.
void SetThreeFloatsAndOne(void) {
    g_charge(6);
    uint32_t out = G_ARG(0);
    uint32_t value = store_single_bits(g_fpr(1));
    g_write32(out + 0x0, value);
    g_write32(out + 0x4, value);
    g_write32(out + 0x8, value);
    g_write32(out + 0xC, ONE_BITS);
}

// (matrix): writes all 16 floats, 1.0 on the diagonal and 0.0 elsewhere, in address order.
void SetIdentity4x4(void) {
    g_charge(19);
    uint32_t m = G_ARG(0);
    for (uint32_t i = 0; i < 16; i++)
        g_write32(m + 4 * i, i % 5 == 0 ? ONE_BITS : ZERO_BITS);
}

// (out, matrix, v): for i = 0..2,
//   out[i] = matrix[0][i] * v[0] + matrix[1][i] * v[1] + matrix[2][i] * v[2]
// where matrix[r] is the r-th 16-byte row. The first product is rounded to single, the
// other two are fused multiply-adds (one rounding each). Each out[i] is stored before
// the next is computed, and v is read again for each, so out may overlap the inputs.
void Vec3TimesMatrix3x3(void) {
    g_charge(31);
    uint32_t out = G_ARG(0), m = G_ARG(1), v = G_ARG(2);
    for (uint32_t i = 0; i < 3; i++) {
        float sum = g_single((double)load_float(m + 0x10 + 4 * i) * load_float(v + 4));
        sum = fmaf(load_float(m + 4 * i), load_float(v + 0), sum);
        sum = fmaf(load_float(m + 0x20 + 4 * i), load_float(v + 8), sum);
        store_float(out + 4 * i, sum);
    }
}
