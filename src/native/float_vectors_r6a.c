// Small float vector helpers: a point through a 4x4 matrix with translation, a midpoint,
// a plane height, and a three-float output that is zeroed and then filled from a table.
//
// Arithmetic follows the reference: fadds/fmuls round once to single (C float arithmetic
// on singles; the build has -ffp-contract=off); fmadds and fnmsubs are fused, one
// rounding (g_fmadds, g_fnmsubs). Every second factor of a multiply here is a single, so
// its 25-bit rounding changes nothing. Floats move through memory as bits.
//
// Time: each block as the generated code charges it; the block with a `bl` is charged
// before the call, and the callee passes its own time.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ZERO_805D9FB0 = 0x805D9FB0,      // the float 0.0 (.sdata2)
    NOTHING_8007861C = 0x8007861C,   // (p): does nothing (native, Nothing_8007861C)
};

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

// lfs: the single at addr widened to double exactly, a NaN keeping its payload (as
// load_single in float_fields_r2e.c).
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF)
        return (double)load_float(addr);
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

// 800777B0 (out, m, v): out = v through the 4x4 float matrix m (rows of four, 16 bytes
// apart), translation included: for each k of 0-2,
// out[k] = m[2][k] * v[2] + (m[0][k] * v[0] + m[1][k] * v[1]), the inner product and the
// two fused multiply-adds as in the original, stored, read back, then out[k] + m[3][k]
// stored again. Row k is finished before row k+1 reads m and v, so out may be v or m, as
// in the original. Before that, Nothing_8007861C is called with m, then with v (it does
// nothing; the original calls it so). r3 is left as the second call leaves it and f1
// holding out[2] as read back before the translation, as in the original; declared INT
// (its caller, 80077764, returns straight after the call). Next to it,
// Vec3TimesMatrix3x3_Safe_800778A8 does the same without translation.
// Time: 11 before the first call, 2 before the second, 50 after.
// Callers (all direct): 80077794, 8007779C (both in 80077764).
// The original's frame (docs/NATIVE.md, "The stack frame"): 0x20 bytes, the back chain,
// the return address at sp + 4, r31, r30, r29 saved at sp - 4, - 8, - 0xC and holding
// v, m, out during the two calls; r1 and the three registers back before the float work.
void Vec3TimesMatrix4x4Point_800777B0(void) {
    uint32_t out = G_ARG(0), m = G_ARG(1), v = G_ARG(2);
    g_charge(11);
    uint32_t sp = g_gpr(1);
    uint32_t s29 = g_gpr(29), s30 = g_gpr(30), s31 = g_gpr(31);
    g_write32(sp - 0x20, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, s31);
    g_set_gpr(31, v);
    g_write32(sp - 8, s30);
    g_set_gpr(30, m);
    g_write32(sp - 0xC, s29);
    g_set_gpr(29, out);
    g_set_gpr(1, sp - 0x20);
    g_set_gpr(3, m);
    g_call_from(NOTHING_8007861C, 0x800777D8);
    g_charge(2);
    g_set_gpr(3, v);
    g_call_from(NOTHING_8007861C, 0x800777E0);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(1, sp);
    g_charge(50);
    double reread = 0;
    for (uint32_t k = 0; k < 3; k++) {
        float t = g_single((double)load_float(m + 0x10 + 4 * k) * load_float(v + 4));
        t = g_fmadds(load_float(m + 4 * k), load_float(v + 0), t);
        t = g_fmadds(load_float(m + 0x20 + 4 * k), load_float(v + 8), t);
        store_float(out + 4 * k, t);
        reread = load_single(out + 4 * k);
        store_float(out + 4 * k, g_single((double)load_float(out + 4 * k) + load_float(m + 0x30 + 4 * k)));
    }
    g_set_fpr_single(1, reread);
}

// 80091A64 (obj, out): out = (obj+0x60 + obj+0x6C) * 0.5, the midpoint of the two float
// triples at +0x60 and +0x6C: the three sums are stored first, then each is read back,
// halved and stored again, as in the original. f1 is left holding 0.5, as the original
// leaves it (its caller loads f1 next). Time: 23. Caller (only): 80091C78.
void MidpointOf60And6C_80091A64(void) {
    uint32_t obj = G_ARG(0), out = G_ARG(1);
    for (uint32_t k = 0; k < 3; k++)
        store_float(out + 4 * k, g_single((double)load_float(obj + 0x60 + 4 * k) + load_float(obj + 0x6C + 4 * k)));
    for (uint32_t k = 0; k < 3; k++)
        store_float(out + 4 * k, g_single((double)load_float(out + 4 * k) * 0.5));
    g_set_fpr_single(1, 0.5);
    g_charge(23);
}

// 800929D8 (p, q, f1, f2, f3) -> f1:
// p[2] - f1 * (q[0] * (f2 - p[0]) + q[1] * (f3 - p[1])), with the sum fused onto the
// second product and the outer product and difference one fused negated multiply-
// subtract, as in the original. Read as the height at (f2, f3) of a plane through the
// point p with slopes q, scaled by f1, but that is a guess from the shape. Its two
// callers pass singles in f1-f3 (f1 from an lfs or fdivs, f2 and f3 from fadds), so the
// fused operations on singles are exact. Time: 11.
// Callers (all direct): 80093230, 80093304 (both in 80092AAC).
void PlaneHeight_800929D8(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    float f1 = (float)g_fpr(1), f2 = (float)g_fpr(2), f3 = (float)g_fpr(3);
    float dz = g_single((double)f3 - load_float(p + 4));
    float dx = g_single((double)f2 - load_float(p + 0));
    float t = g_single((double)load_float(q + 4) * dz);
    t = g_fmadds(load_float(q + 0), dx, t);
    g_charge(11);
    g_set_fpr_single(1, g_fnmsubs(f1, t, load_float(p + 8)));
}

// 8002DA5C (a, i, j, out): out's three words are set to 0.0 (the constant at 805D9FB0,
// moved as bits); then, when the signed halfword i of the table the word at a + 0xC
// points to is 1, they are set to the three words of entry j (12 bytes each) of the
// table at +8 of record i of the word table at a + 0x10 (that table word read again
// before each, as in the original). i and j are the low 16 bits of r4 and r5, signed.
// r3 is left as the original leaves it: a when the halfword is not 1, otherwise the
// table word at +8 of the record (its caller sets r3 next; declared INT so the test
// compares it). Read as "a vector of item j of element i, when element i is of kind 1"
// is a guess. Time: 10 when not 1, 10 + 19 otherwise. Caller (only): 80095B30.
void Vec3FromKind1Entry_8002DA5C(void) {
    uint32_t a = G_ARG(0), out = G_ARG(3);
    int32_t i = (int16_t)G_ARG(1), j = (int16_t)G_ARG(2);
    uint32_t zero = g_read32(ZERO_805D9FB0);
    g_write32(out + 0, zero);
    g_write32(out + 4, zero);
    g_write32(out + 8, zero);
    int16_t kind = (int16_t)g_read16(g_read32(a + 0xC) + ((uint32_t)i << 1));
    if (kind != 1) {
        g_charge(10);
        return;
    }
    uint32_t record = g_read32(g_read32(a + 0x10) + ((uint32_t)i << 2));
    uint32_t off = (uint32_t)(j * 12);
    g_write32(out + 0, g_read32(g_read32(record + 8) + off));
    g_write32(out + 4, g_read32(g_read32(record + 8) + off + 4));
    uint32_t table = g_read32(record + 8);
    g_write32(out + 8, g_read32(table + off + 8));
    g_charge(29);
    G_RETURN(table);
}
