// 8013D6A8: blends two of three keyed entries of a structure by where a value falls
// between their keys.
//
// The structure (r3) holds, as far as this function shows: three 16-byte rows at +0,
// +0x10, +0x20, three more at +0x30, +0x40, +0x50, and three 8-byte entries at +0x60
// (a key float at +0, a second float at +4). An index (r5) picks a pair of entries,
// (0, 1) for 0, (1, 2) for 1, (2, 0) for 2 and (0, 1) for anything else (unsigned).
// With a the first and b the second of the pair and x the argument f1:
//   s = (x - key[a]) / (key[b] - key[a]),  w = 1 - s,
// and each of the eight output floats is w * A + s * B, A from entry a and B from entry
// b: words 0-3 of row a and row b to out +0..+0xC, words 0-3 of row a + 3 and row b + 3
// to out +0x10..+0x1C (written interleaved: 0, 0x10, 4, 0x14, ... as the original
// does). Then x itself is stored at out +0x20 (its single bits, not rounded), and the
// second floats of the two entries are blended the same way into out +0x24. Nothing is
// returned (r3, f1 are left with scratch values; both callers set them afresh).
// What the structure is (keyframes of a curve or a colour ramp would fit) is a guess.
//
// Floats: x - key[a] is the double argument minus a single, rounded once to single as
// the reference rounds it (the exact difference rounded to double, then to single).
// key[b] - key[a], the quotient and 1 - s are single operations on singles. s * B is a
// single product, and w * A + (s * B) one fused multiply-add (one rounding), as in the
// original. The second factor of every product is a single already, so its 25-bit
// rounding changes nothing. The single operations go through g_single: the run has
// calls whose product s * B is below the smallest normal single, which the float
// unit's non-IEEE mode turns into a zero (the fused operation is not treated so).
//
// Callers (all direct calls in the binary): 8013DB18, 8013DB30, both in 8013D7E4.
// The scripted run calls it 34 times, with index 0 and index 2 only: the other two
// index paths are written from the code and not tested.
// Time: 2 + 3 + 78 for index 0, 2 + 2 + 3 + 78 for 1, 2 + 2 + 2 + 3 + 78 for 2,
// 2 + 2 + 2 + 2 + 78 for any other (the 78 counts the division as 17).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum { ONE_BITS = 0x3F800000 };  // 1.0, constant at 805DB838

static float float_of_bits(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static uint32_t bits_of_float(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static float load_float(uint32_t addr) { return float_of_bits(g_read32(addr)); }

// A double register stored as a single: bits picked, not rounded (as store_single_bits
// in float_matrix_vector.c).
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

void KeyedPairBlend_8013D6A8(void) {
    uint32_t base = G_ARG(0), out = G_ARG(1), index = G_ARG(2);
    uint32_t a, b;
    if (index == 0) {
        a = 0, b = 1;
        g_charge(2 + 3 + 78);
    } else if (index == 1) {
        a = 1, b = 2;
        g_charge(2 + 2 + 3 + 78);
    } else if (index == 2) {
        a = 2, b = 0;
        g_charge(2 + 2 + 2 + 3 + 78);
    } else {
        a = 0, b = 1;
        g_charge(2 + 2 + 2 + 2 + 78);
    }
    uint32_t entry_a = base + a * 8, entry_b = base + b * 8;
    uint32_t row_a = base + a * 16, row_b = base + b * 16;
    double x = g_fpr(1);
    float key_a = load_float(entry_a + 0x60);
    float key_b = load_float(entry_b + 0x60);
    float offset = g_single(x - (double)key_a);
    float span = g_single((double)key_b - key_a);
    float s = g_single((double)offset / span);
    float w = g_single((double)float_of_bits(ONE_BITS) - s);

    static const uint8_t from[8] = {0x00, 0x30, 0x04, 0x34, 0x08, 0x38, 0x0C, 0x3C};
    static const uint8_t to[8] = {0x00, 0x10, 0x04, 0x14, 0x08, 0x18, 0x0C, 0x1C};
    for (int i = 0; i < 8; i++) {
        float far = load_float(row_b + from[i]);
        float near = load_float(row_a + from[i]);
        float scaled = g_single((double)s * far);
        g_write32(out + to[i], bits_of_float(g_fmadds(w, near, scaled)));
    }
    g_write32(out + 0x20, store_single_bits(x));
    float far = load_float(entry_b + 0x64);
    float near = load_float(entry_a + 0x64);
    float scaled = g_single((double)s * far);
    g_write32(out + 0x24, bits_of_float(g_fmadds(w, near, scaled)));
}
