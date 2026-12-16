// Four small float functions: two that set float globals, and two on 3x3 parts of
// float matrices and vectors. None calls another function.
//
// Originals: 8006B1E0 (2 instructions), 8006B1F0 (8, two paths), 80077D84 (13),
// 80077DB8 (15).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FLOAT_805D8980 = 0x805D8980,     // r13 - 0x6600
    FLOAT_805D7360 = 0x805D7360,     // r13 - 0x7C20
    FLOAT_805D7364 = 0x805D7364,     // r13 - 0x7C1C
    ZERO_CONSTANT = 0x805DA694,      // .sdata2, 0.0f
    ONE_CONSTANT = 0x805DA690,       // .sdata2, 1.0f
    ONE_CONSTANT_B = 0x805DA778,     // .sdata2, 1.0f (another copy)
};

// stfs of a register: picks the single's bits out of the double, without rounding
// (store_single_bits in float_matrix_vector.c; a copy, since that one is static there).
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

// lfs: the single's value as a double, the bits kept (a NaN is not made quiet).
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if ((bits & 0x7F800000u) == 0x7F800000u && (bits & 0x007FFFFFu) != 0) {
        uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                        ((uint64_t)(bits & 0x007FFFFFu) << 29);
        double value;
        memcpy(&value, &wide, sizeof value);
        return value;
    }
    float f;
    memcpy(&f, &bits, sizeof f);
    return (double)f;
}

// 8006B1E0: (f1) stores f1 as a single at 805D8980. Returns nothing. In the scripted run
// called from 8008FD4C, 80094148 and 80094708, just before 8006B1F0 each time. What the
// global holds is not known.
void SetFloat805D8980(void) {
    g_charge(2);
    g_write32(FLOAT_805D8980, store_single_bits(g_fpr(1)));
}

// 8006B1F0: (f1) stores f1 as a single at 805D7360 and, unless f1 equals 0.0 (an
// unordered compare: a NaN is not equal), stores 1.0 / f1 (fdivs: one rounding to
// single, done as the reference does it, in double then to single) at 805D7364. When f1
// is 0.0 the reciprocal is left as it was. Returns nothing. In the scripted run called
// from 8008FD54 (with f1 = 0.0 there), 80094150 and 80094710. That the two globals are
// a value and its reciprocal is what the code shows; what the value is (a scale, a
// distance) is not known.
void SetFloat805D7360AndReciprocal(void) {
    double value = g_fpr(1);
    double zero = load_single(ZERO_CONSTANT);
    g_write32(FLOAT_805D7360, store_single_bits(value));
    if (value == zero) {
        g_charge(4);
        return;
    }
    g_charge(24);  // 8 instructions, the divide counted as the reference counts it
    float reciprocal = g_single(load_single(ONE_CONSTANT) / value);
    g_write32(FLOAT_805D7364, store_single_bits((double)reciprocal));
}

// 80077D84: (m) transposes the upper-left 3x3 of a matrix of 16-byte rows in place,
// swapping the floats at +0x04 and +0x10, +0x08 and +0x20, +0x18 and +0x24, in that order
// (each pair read, then written first-of-pair first). Bits are moved, not converted.
// In the scripted run called from 80077CE4.
void Matrix3x4_Transpose3x3(void) {
    g_charge(13);
    uint32_t m = G_ARG(0);
    static const uint8_t pairs[3][2] = {{0x04, 0x10}, {0x08, 0x20}, {0x18, 0x24}};
    for (int k = 0; k < 3; k++) {
        uint32_t a = m + pairs[k][0], b = m + pairs[k][1];
        uint32_t first = g_read32(a), second = g_read32(b);
        g_write32(a, second);
        g_write32(b, first);
    }
}

// 80077DB8: (out, a, b) out[i] = a[i] * b[i] for i = 0..2 (fmuls: one rounding to
// single), then out[3] = 1.0. Each product is written before the next pair is read, so
// out may overlap a or b as in the original. Returns nothing. In the scripted run called
// from 80076064 and 80076088.
void Vec3_MulComponentsW1(void) {
    g_charge(15);
    uint32_t out = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    uint32_t one = g_read32(ONE_CONSTANT_B);  // loaded before anything is stored, as in the original
    for (uint32_t i = 0; i < 12; i += 4) {
        double x = load_single(a + i), y = load_single(b + i);
        float product = g_single(x * y);  // exact in double, then rounded once
        g_write32(out + i, store_single_bits((double)product));
    }
    g_write32(out + 12, one);
}
