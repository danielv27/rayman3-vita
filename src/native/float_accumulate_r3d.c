// 801407E8: adds two integer vectors, scaled by a count, to two float vectors.
//
// Takes an unsigned count n (r3). With s = 0.0128f * (float)n (single-precision
// multiply), for i = 0..2:
//     V[i] = (float)A[i] * s + V[i]    and    W[i] = (float)B[i] * s + W[i],
// each a fused single-precision multiply-add (one rounding), where A (80512870) and
// B (80512B18) hold three signed 32-bit integers and V (80512B3C) and W (80512B60) three
// floats. All twelve values are read before anything is written; the writes go V[0..2]
// then W[0..2]. Returns nothing (its only call site, 800361CC, sets r3 and f1 afresh).
//
// The integers are converted by the original's 2^52 trick: exact as a double, then
// rounded to single once, which is the C conversion to float. That n is a time step and
// A and B rates (0.0128 as a per-tick factor) is a guess; nothing in this function
// shows it. Time: 73, one block.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    INTS_A = 0x80512870,
    INTS_B = 0x80512B18,
    FLOATS_V = 0x80512B3C,
    FLOATS_W = 0x80512B60,
    SCALE_BITS = 0x3C51B717,  // 0.0128f, the constant at 805DB900 (r2-relative)
};

static float bits_to_float(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static uint32_t float_to_bits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

void AccumulateScaledVectors_801407E8(void) {
    g_charge(73);
    float s = g_single((double)bits_to_float(SCALE_BITS) * (float)G_ARG(0));
    int32_t a[3], b[3];
    float v[3], w[3];
    for (int i = 0; i < 3; i++) a[i] = (int32_t)g_read32(INTS_A + 4 * i);
    for (int i = 0; i < 3; i++) b[i] = (int32_t)g_read32(INTS_B + 4 * i);
    for (int i = 0; i < 3; i++) v[i] = bits_to_float(g_read32(FLOATS_V + 4 * i));
    for (int i = 0; i < 3; i++) w[i] = bits_to_float(g_read32(FLOATS_W + 4 * i));
    for (int i = 0; i < 3; i++) g_write32(FLOATS_V + 4 * i, float_to_bits(fmaf((float)a[i], s, v[i])));
    for (int i = 0; i < 3; i++) g_write32(FLOATS_W + 4 * i, float_to_bits(fmaf((float)b[i], s, w[i])));
}
