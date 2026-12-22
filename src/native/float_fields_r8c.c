// Functions of 80074A54-8008556C that use float registers: three float getters, a float
// setter, a copy of three float triples, and a point put through a transform whose
// first word says which kind it is.
//
// Arithmetic follows the reference: fadds and fmuls round once to single, in the float
// unit's non-IEEE mode (g_single on the value worked out in double); every second
// factor of a multiply here is a single, so its 25-bit rounding changes nothing. Floats
// move through memory as bits; a single loaded and stored again is a 32-bit copy.
//
// Every float register a function touches is left as the original leaves it, on every
// path (the differential test compares f1 only, and only for a FLOAT function; code
// that runs later may read the others). Each function's comment says which.
//
// Time: each block as the generated code charges it (tools/blocks.py); the block with
// a `bl` is charged before the call, and the callee passes its own time. The one
// function here that calls another, 8007568C, builds the original's stack frame on
// every path (docs/NATIVE.md, "The stack frame"). Callers named are the functions holding every direct `bl` site
// in the binary (tools/blocks.py --callers).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    VEC3_TIMES_MATRIX_SAFE_80077764 = 0x80077764,  // (out, matrix, v) -> out = v through the 4x4 matrix
    TABLE_8042F620 = 0x8042F620,                   // entries of 0xFC bytes
};

// What lfs leaves in a register from the 32 bits of a single: the value as a double, a
// NaN keeping its payload (as load_single in float_fields_r2e.c).
static double single_from_bits(uint32_t bits) {
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

static double load_single(uint32_t addr) { return single_from_bits(g_read32(addr)); }

static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// The 32 bits that `stfs` stores from a register holding a double (PowerPC ISA, Book I):
// picked out of the double in the single's normal range (and for zero, infinity and NaN);
// the significand shifted right in its denormal range; below that the ISA leaves the
// result undefined, and this picks bits as in the normal case. As store_single_bits in
// float_matrix_vector.c.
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

// 80074A54 (i) -> f1 = the single at +0x2EC of entry i of the table of 0xFC-byte
// entries at 8042F620; i is the low byte of r3. The float just after the three words
// that GetEntryWords2D8_80074960 copies (table_stores_r8c.c). Float registers: f1 only,
// the result. Time: 9. Callers: 8010732C, 8010B6B0 (a jump at its end).
void GetEntryFloat2EC_80074A54(void) {
    g_charge(9);
    uint32_t entry = TABLE_8042F620 + (G_ARG(0) & 0xFF) * 0xFC;
    g_set_fpr_single(1, load_single(entry + 0x2EC));
    g_set_gpr(3, entry);  // as the original leaves it; not known to be read
}

// 8007568C (out, transform, in) -> out (or what the callee returns, for kinds 5 to 8):
// out = the point in put through transform, whose first word, read signed, is its kind:
//   below 1, or 9 and above: nothing is done;
//   1: out = in, three words copied one after the other, unless out is in (nothing);
//   2: out = in + the triple at transform + 0x34, component by component;
//   3, 4: out = in * the triple at transform + 0x44, all three stored, then each read
//      back from out and the triple at + 0x34 added to it;
//   5 to 8: Vec3TimesMatrix4x4Point_Safe_80077764 (out, transform + 4, in).
// So +0x34 is a translation, +0x44 a scale per axis and +4 a 4x4 matrix whose fourth
// row is that translation; what the kinds are called is not known (identity,
// translation, scale and full matrix, by what is done). Each component is read, worked
// out and stored before the next is read, so out may overlap in or transform as in the
// original.
// Frame 0x10 on every path, as the original's: back chain and return address, r1 at the
// frame until the end. So for kinds 5 to 8 the callee's frame is below it, as in the
// original: when out is in, the callee copies the point to a temporary
// in its own frame, and the address of that temporary is what comes back in r3. (So the
// result is of no use to a caller then; it is returned as the original returns it.)
// Float registers: kind 2 and kinds 3, 4 leave f1 = the single at transform + 0x3C as
// read and f0 = the last value stored at out + 8; the other kinds touch none here (for
// 5 to 8 the callee leaves its own).
// Time: 24 for kind 2; 15 below 1; 16 for kind 1 with out = in, 23 for the copy; 14 for
// 9 and above; 42 for 3 and 4; for 5 to 8, 13 before the call and 5 after.
// 82 direct call sites, the first 80028B8C.
void Vec3_ThroughTransformByKind_8007568C(void) {
    uint32_t out = G_ARG(0), transform = G_ARG(1), in = G_ARG(2);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    int32_t kind = (int32_t)g_read32(transform);
    if (kind == 2) {
        g_charge(24);
        double offset = 0;
        float sum = 0;
        for (uint32_t k = 0; k < 3; k++) {
            offset = load_single(transform + 0x34 + 4 * k);
            sum = g_single(offset + load_single(in + 4 * k));
            store_float(out + 4 * k, sum);
        }
        g_set_fpr_single(1, offset);
        g_set_fpr_single(0, (double)sum);
    } else if (kind < 2) {
        if (kind < 1) {
            g_charge(15);
        } else if (out == in) {
            g_charge(16);
        } else {
            g_charge(23);
            for (uint32_t k = 0; k < 3; k++)
                g_write32(out + 4 * k, g_read32(in + 4 * k));
        }
    } else if (kind >= 9) {
        g_charge(14);
    } else if (kind >= 5) {
        g_charge(13);
        g_set_gpr(4, transform + 4);
        g_call(VEC3_TIMES_MATRIX_SAFE_80077764);
        g_charge(5);
    } else {
        g_charge(42);
        for (uint32_t k = 0; k < 3; k++) {
            double v = load_single(in + 4 * k);
            store_float(out + 4 * k, g_single(v * load_single(transform + 0x44 + 4 * k)));
        }
        double offset = 0;
        float sum = 0;
        for (uint32_t k = 0; k < 3; k++) {
            offset = load_single(transform + 0x34 + 4 * k);
            sum = g_single(offset + load_single(out + 4 * k));
            store_float(out + 4 * k, sum);
        }
        g_set_fpr_single(1, offset);
        g_set_fpr_single(0, (double)sum);
    }
    g_set_gpr(1, sp);
}

// 8007FBB8 (p, a, b, c): unless bit 0x80 of the word at p + 0xC is set (then nothing is
// done), the float triples at a, b and c are copied to p + 0x120, p + 0x12C and
// p + 0x138, word by word in that order, and bit 0x20000000 is set in the word at
// p + 8, which is stored twice, as in the original. r3 is left as it came.
// Float registers: after a copy f0 = the third single of c, as read; none touched
// otherwise.
// Time: 3 when the bit is set, 27 for a copy. Caller: 80125614.
void SetThreeVecs120_8007FBB8(void) {
    uint32_t p = G_ARG(0);
    uint32_t from[3] = {G_ARG(1), G_ARG(2), G_ARG(3)};
    if (g_read32(p + 0xC) & 0x80) {
        g_charge(3);
        return;
    }
    g_charge(27);
    uint32_t bits = 0;
    for (uint32_t k = 0; k < 9; k++) {
        bits = g_read32(from[k / 3] + 4 * (k % 3));
        g_write32(p + 0x120 + 4 * k, bits);
    }
    uint32_t flags = g_read32(p + 8) | 0x20000000u;
    g_write32(p + 8, flags);
    g_write32(p + 8, flags);
    g_set_fpr_single(0, single_from_bits(bits));
}

// 800803D0 (p, f1): when the word at p is 1 it becomes 2; then, either way, f1 is
// stored as a single at p + 0x3C (stfs: bits picked from the register, no rounding).
// r3 is left as it came. Float registers: f1 is read, none is changed. Time: 7 when the
// word was 1, 5 otherwise. Callers: 8007E970, 8008714C, 80087C1C.
void SetFloat3CAndKind2_800803D0(void) {
    uint32_t p = G_ARG(0);
    if (g_read32(p) == 1) {
        g_charge(7);
        g_write32(p, 2);
    } else {
        g_charge(5);
    }
    g_write32(p + 0x3C, store_single_bits(g_fpr(1)));
}

// 80085564 (p) -> f1 = the single at p + 0x18. Float registers: f1 only, the result.
// Callers: 8008053C (twice), 80084998 (twice), 80085D14, 80088A40, 80088AA4.
void GetFloat18_80085564(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(G_ARG(0) + 0x18));
}

// 8008556C (p) -> f1 = minus the single at p + 0x18. Float registers: f0 = the single
// as read; f1 = that with its sign bit turned over (fneg: only the register's first
// half is set, the second is left as it was, as in the reference). Time: 3. Callers:
// 8008053C, 80084998, 80085D14, 80088A40, 80088AE4.
void GetMinusFloat18_8008556C(void) {
    g_charge(3);
    double value = load_single(G_ARG(0) + 0x18);
    g_set_fpr_single(0, value);
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    bits ^= 0x8000000000000000ull;
    memcpy(&value, &bits, sizeof value);
    g_set_fpr(1, value);
}
