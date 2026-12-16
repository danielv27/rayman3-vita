// Float helpers next to each other in the code (80077B80-80078398): filling a
// four-float value, building one from a three-float vector (scaled, negated, as a sum or
// turned by a matrix) with the fourth float set to 1.0, copying a 4x4 matrix with its
// upper 3x3 transposed, and testing a three-float vector for zero.
//
// The four-float values are four 32-bit floats; the matrices are 16 floats, four to a
// 16-byte row. That the fourth float of 1.0 makes a homogeneous point, and whether the
// matrices are row- or column-major in the engine's own terms, is not established.
// These belong with Vec4_FromVec3W1 (vec4.c) and the helpers in float_matrix_vector.c.
//
// Originals: 80077B80 (5 instructions), 80077BB8 (12), 80077C48 (33), 80077D00 (33),
// 80077DF4 (12), 80078290 (15), 8007834C (6), 80078364 (14). None calls another
// function.
//
// Arithmetic follows the reference (DolRecomp's cpu.c): fmuls/fadds compute in double
// and round once to single; the second factor of fmuls is a single from memory here,
// so its 25-bit rounding changes nothing. fmadds is one rounding (fmaf).
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum { ONE_BITS = 0x3F800000 };  // 1.0, the constant at r2-0x7268 (805DA778)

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

// Storing a double register as a single, as stfs does: no rounding. The same as
// store_single_bits in float_matrix_vector.c (a copy, since that one is static there).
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

// 80077B80 (out, f1, f2, f3, f4): out[0..3] = f1..f4, stored as singles.
void Vec4_Set(void) {
    g_charge(5);
    uint32_t out = G_ARG(0);
    for (int i = 0; i < 4; i++)
        g_write32(out + 4 * (uint32_t)i, store_single_bits(g_fpr(1 + i)));
}

// 8007834C (out, f1, f2, f3): out[0..2] = f1..f3, stored as singles; out[3] = 1.0.
void Vec4_SetXYZW1(void) {
    g_charge(6);
    uint32_t out = G_ARG(0);
    for (int i = 0; i < 3; i++)
        g_write32(out + 4 * (uint32_t)i, store_single_bits(g_fpr(1 + i)));
    g_write32(out + 0xC, ONE_BITS);
}

// 80077BB8 (out, v, f1): out[i] = f1 * v[i] for i = 0..2, rounded to single; out[3] =
// 1.0. Each out[i] is stored before v[i + 1] is read, so out may overlap v (the scripted
// run calls it with out == v). f1 is used as passed (a double register).
void Vec4_ScaleVec3W1(void) {
    g_charge(12);
    uint32_t out = G_ARG(0), v = G_ARG(1);
    double scale = g_fpr(1);
    for (uint32_t i = 0; i < 3; i++)
        store_float(out + 4 * i, g_single(scale * (double)load_float(v + 4 * i)));
    g_write32(out + 0xC, ONE_BITS);
}

// 80077DF4 (out, v): out[i] = -v[i] for i = 0..2 (the sign bit flipped); out[3] = 1.0.
void Vec4_NegVec3W1(void) {
    g_charge(12);
    uint32_t out = G_ARG(0), v = G_ARG(1);
    for (uint32_t i = 0; i < 3; i++)
        g_write32(out + 4 * i, g_read32(v + 4 * i) ^ 0x80000000u);
    g_write32(out + 0xC, ONE_BITS);
}

// 80078290 (out, a, b): out[i] = a[i] + b[i] for i = 0..2, rounded to single; out[3] =
// 1.0. Component by component, so out may overlap a or b.
void Vec4_AddVec3W1(void) {
    g_charge(15);
    uint32_t out = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    for (uint32_t i = 0; i < 3; i++) {
        double x = load_float(a + 4 * i), y = load_float(b + 4 * i);
        store_float(out + 4 * i, g_single(x + y));
    }
    g_write32(out + 0xC, ONE_BITS);
}

// 80077C48 (out, matrix, v): for i = 0..2,
//   out[i] = matrix[0][i] * v[0] + matrix[1][i] * v[1] + matrix[2][i] * v[2]
// computed as in Vec3TimesMatrix3x3 (800778F4): the product with v[1] rounded to single,
// then two fused multiply-adds. out[3] = 1.0, written last. Each out[i] is stored before
// the next is computed, so out may overlap the inputs.
void Vec3TimesMatrix3x3W1(void) {
    g_charge(33);
    uint32_t out = G_ARG(0), m = G_ARG(1), v = G_ARG(2);
    for (uint32_t i = 0; i < 3; i++) {
        float sum = g_single((double)load_float(m + 0x10 + 4 * i) * load_float(v + 4));
        sum = fmaf(load_float(m + 4 * i), load_float(v + 0), sum);
        sum = fmaf(load_float(m + 0x20 + 4 * i), load_float(v + 8), sum);
        store_float(out + 4 * i, sum);
    }
    g_write32(out + 0xC, ONE_BITS);
}

// 80077D00 (out, matrix): copies the 16 floats with the upper-left 3x3 transposed:
// out[r][c] = matrix[c][r] for r, c < 3; the fourth float of each row and the whole
// fourth row are copied as they are. One word is read, then written, in the original's
// order (out row by row), so a copy onto an overlapping matrix comes out the same.
void Matrix4x4_CopyTransposed3x3(void) {
    g_charge(33);
    uint32_t out = G_ARG(0), m = G_ARG(1);
    for (uint32_t r = 0; r < 4; r++)
        for (uint32_t c = 0; c < 4; c++) {
            uint32_t from = r < 3 && c < 3 ? 4 * c + r : 4 * r + c;
            g_write32(out + 4 * (4 * r + c), g_read32(m + 4 * from));
        }
}

// 80078364 (v): returns 1 if v[0], v[1] and v[2] all compare equal to 0.0 (so -0.0
// counts as zero and a NaN does not), else 0. Stops at the first that is not.
void Vec3_IsZero(void) {
    uint32_t v = G_ARG(0);
    unsigned checked = 0;
    bool zero = true;
    while (checked < 3) {
        bool is_zero = load_float(v + 4 * checked) == 0.0f;
        checked++;
        if (!is_zero) {
            zero = false;
            break;
        }
    }
    g_charge(zero ? 14 : 4 + 3 * checked);
    G_RETURN(zero ? 1 : 0);
}
