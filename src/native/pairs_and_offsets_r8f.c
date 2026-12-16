// Two functions of 8013FFFC-801409F4: a search of a list of unordered pairs of
// halfwords that adds the pair when it is not there, and a float function that moves a
// 3-vector by three table values (next to AccumulateScaledVectors_801407E8 in
// float_accumulate_r3d.c, whose vector at 80512B3C it reads).
//
// Time: each block as the generated code charges it (tools/blocks.py).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    BASE_805D9328 = 0x805D9328,     // a word (.sbss, r13 - 0x5C58): a pointer
    FLOAT_805D93C8 = 0x805D93C8,    // .sbss, r13 - 0x5BB8
    FLOAT_805D93CC = 0x805D93CC,    // .sbss, r13 - 0x5BB4
    FACTORS_805D7868 = 0x805D7868,  // three singles (.sdata, r13 - 0x7718)
    FLOATS_80512B24 = 0x80512B24,   // three singles: the size of the move, per component
    FLOATS_80512B3C = 0x80512B3C,   // three singles (V of float_accumulate_r3d.c)
    TABLE_80512B9C = 0x80512B9C,    // 64 singles
};

static float load_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static uint32_t float_bits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

// The offset into the table that the original takes from a single: its low six bits,
// times four.
// A single as a float register holds it (what lfs leaves): widened bit by bit, so that a
// signalling NaN stays one; a cast would quiet it.
static double widen(float value) {
    uint32_t bits = float_bits(value);
    if ((bits & 0x7F800000u) == 0x7F800000u && (bits & 0x007FFFFFu) != 0) {
        uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull | ((uint64_t)(bits & 0x007FFFFFu) << 29);
        double result;
        memcpy(&result, &wide, sizeof result);
        return result;
    }
    return (double)value;
}

static uint32_t table_offset(float value) { return (float_bits(value) & 0x3F) << 2; }

// 8013FFFC (a, b, count_ptr, pairs) -> index: pairs is an array of 4-byte entries, two
// signed halfwords each, and the word at count_ptr its length n. Returns the index of
// the first entry that holds a and b (as signed halfwords) in either order; when there
// is none, writes the low halfwords of a and b as entry n, adds 1 to the word at
// count_ptr (read again after the entry is written) and returns n. The result is the
// low halfword of the index, sign-extended. n is an unsigned loop count. The second
// order is also tried when the first halfword matched a and the second did not match b.
// Callers (all direct, all in 80140074): 80140100, 80140118, 80140130; three calls in a
// row with three pairs out of three values, which suggests the edges of a triangle
// collected without repeats: a guess.
// Time: 8; per entry 3, 3 more when its first halfword is a, then on a match 2 (the
// end), else 2, 3 more when its first halfword is b, then on a match 2 (the end), else
// 3 to step on; 7 for adding.
void PairList_FindOrAdd_8013FFFC(void) {
    uint32_t a_raw = G_ARG(0), b_raw = G_ARG(1), count_ptr = G_ARG(2), pairs = G_ARG(3);
    uint32_t n = g_read32(count_ptr);
    int32_t a = (int16_t)a_raw, b = (int16_t)b_raw;
    g_charge(8);
    for (uint32_t i = 0; i < n; i++) {
        g_charge(3);
        int32_t first = (int16_t)g_read16(pairs);
        bool found = false;
        if (first == a) {
            g_charge(3);
            found = (int16_t)g_read16(pairs + 2) == b;
        }
        if (!found) {
            g_charge(2);
            if (first == b) {
                g_charge(3);
                found = (int16_t)g_read16(pairs + 2) == a;
            }
        }
        if (found) {
            g_charge(2);
            G_RETURN((uint32_t)(int32_t)(int16_t)i);
            return;
        }
        g_charge(3);
        pairs += 4;
    }
    g_charge(7);
    g_write16(pairs, (uint16_t)a_raw);
    g_write16(pairs + 2, (uint16_t)b_raw);
    g_write32(count_ptr, g_read32(count_ptr) + 1);
    G_RETURN((uint32_t)(int32_t)(int16_t)n);
}

// 8014090C (v): moves the three singles x, y, z at v. With t the single at 805D93C8
// when the word at (the word at 805D9328) + 0x5A6CC is not 0, else the one at 805D93CC;
// c0, c1, c2 the singles at 805D7868; A the three at 80512B3C, S the three at 80512B24
// and T the 64 at 80512B9C:
//     p0 = t + (A[0] + (y * c1 + z * c2))        x = S[0] * T[low 6 bits of p0] + x
//     p1 = t + (A[1] + (x * c0 + z * c2))        y = S[1] * T[low 6 bits of p1] + y
//     p2 = t + (A[2] + (y * c1 + x * c0))        z = S[2] * T[low 6 bits of p2] + z
// "low 6 bits" is of the single's 32 bits as stored, not of its value: the original
// stores each sum and reads it back as an integer. So each component is moved by a
// table value picked by a phase made of the other two components, a per-axis offset and
// a time-like t: a wave over a surface, or a wobble, is a guess (T's contents and who
// writes t were not looked at). Rounding as the original: z * c2 and x * c0 are single
// multiplies, each "u * c + product" and the three results are fused, the additions of
// A and of t are single additions. Everything is read before v is written, x then y
// then z. r3 is left as it came. Callers (all direct): 8010BCA0, 8013E874, 80146360.
// The original's temporary for the sums is in its own stack frame and is not
// reproduced.
// Float registers as the original leaves them: f0 = new z, f1 = S[2], f2 = new y,
// f3 = S[1], f4 = new x, f5 = A[1], f6 = S[0], f7 = p0, f8 = old z, f9 = c1,
// f10 = old y, f11 = old x, f12 = t.
// Time: 57 when the word is not 0, else 56.
void Vec3_AddTableWave_8014090C(void) {
    uint32_t v = G_ARG(0);
    uint32_t base = g_read32(BASE_805D9328) + 0x60000;
    float t;
    g_charge(6);
    if (g_read32(base - 0x5934) != 0) {
        g_charge(2);
        t = load_float(FLOAT_805D93C8);
    } else {
        g_charge(1);
        t = load_float(FLOAT_805D93CC);
    }
    g_charge(49);
    float z = load_float(v + 8);
    float c2 = load_float(FACTORS_805D7868 + 8);
    float y = load_float(v + 4);
    float zc = g_single((double)z * c2);
    float c1 = load_float(FACTORS_805D7868 + 4);
    float a0 = load_float(FLOATS_80512B3C + 0);
    float sum0 = g_fmadds(y, c1, zc);
    float x = load_float(v + 0);
    float c0 = load_float(FACTORS_805D7868 + 0);
    float a1 = load_float(FLOATS_80512B3C + 4);
    float sum1 = g_fmadds(x, c0, zc);
    float s0 = load_float(FLOATS_80512B24 + 0);
    sum0 = g_single((double)a0 + sum0);
    float a2 = load_float(FLOATS_80512B3C + 8);
    float xc = g_single((double)x * c0);
    float s1 = load_float(FLOATS_80512B24 + 4);
    float p0 = g_single((double)t + sum0);
    float s2 = load_float(FLOATS_80512B24 + 8);
    sum1 = g_single((double)a1 + sum1);
    float sum2 = g_fmadds(y, c1, xc);
    float p1 = g_single((double)t + sum1);
    sum2 = g_single((double)a2 + sum2);
    float new_x = g_fmadds(s0, load_float(TABLE_80512B9C + table_offset(p0)), x);
    float p2 = g_single((double)t + sum2);
    float new_y = g_fmadds(s1, load_float(TABLE_80512B9C + table_offset(p1)), y);
    float w2 = load_float(TABLE_80512B9C + table_offset(p2));
    g_write32(v + 0, float_bits(new_x));
    float new_z = g_fmadds(s2, w2, z);
    g_write32(v + 4, float_bits(new_y));
    g_write32(v + 8, float_bits(new_z));
    g_set_fpr_single(0, (double)new_z);
    g_set_fpr_single(1, widen(s2));
    g_set_fpr_single(2, (double)new_y);
    g_set_fpr_single(3, widen(s1));
    g_set_fpr_single(4, (double)new_x);
    g_set_fpr_single(5, widen(a1));
    g_set_fpr_single(6, widen(s0));
    g_set_fpr_single(7, (double)p0);
    g_set_fpr_single(8, widen(z));
    g_set_fpr_single(9, widen(c1));
    g_set_fpr_single(10, widen(y));
    g_set_fpr_single(11, widen(x));
    g_set_fpr_single(12, widen(t));
}
