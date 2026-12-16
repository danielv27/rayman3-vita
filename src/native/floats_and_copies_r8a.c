// Six leaf functions of 80027278-8002E3CC that move floats and three-word vectors: a
// vector minus and plus one number, a float stored into a table entry, a vector stored
// into and read from an array of 12-byte entries, and a pair of functions that swap a
// record's current values with a saved copy. Which structures they serve is not known;
// only the offsets are.
//
// Floats that are only moved (lfs then stfs) are copied as 32 bits. Every float register
// the original touches is left as the original leaves it (docs/NATIVE.md, "Scratch
// registers"); each function's comment says which.
//
// Time: as the generated code charges the blocks (tools/blocks.py; a multiply by a
// constant counts 3). Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

// What lfs leaves in a register for these 32 bits: the single widened to double exactly;
// a NaN keeps its payload. As load_single in float_fields_r2e.c.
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

// 80027278 (out_low, out_high, v, f1 = d): out_low = v - d and out_high = v + d,
// component by component (three floats each; fsubs and fadds, one rounding each). All of
// out_low is written before v is read again for out_high, and each component is read
// just before its result is stored, as in the original. That is a box around a point
// from a half-width (a guess from the shape; the callers were not read). r3 is not
// touched. Float registers: f0 = the last result (v[2] + d); f1 is not changed.
// Callers: 8002C82C, 8002F698, 8002FBEC, 8002FCFC. Time: 19.
void Vec3_MinusAndPlusScalar_80027278(void) {
    uint32_t out_low = G_ARG(0), out_high = G_ARG(1), v = G_ARG(2);
    double d = g_fpr(1);
    g_charge(19);
    float result = 0;
    for (uint32_t k = 0; k < 12; k += 4) {
        result = g_single(load_single(v + k) - d);
        store_float(out_low + k, result);
    }
    for (uint32_t k = 0; k < 12; k += 4) {
        result = g_single(load_single(v + k) + d);
        store_float(out_high + k, result);
    }
    g_set_fpr_single(0, (double)result);
}

// 8002C448 (p, i, j, f1 = value): value is stored as a single (stfs: no rounding) at +0
// of the 12-byte entry j of row i; rows are the words at (the word at p + 0x10) + 4 * i,
// and a row's first word points to its entries (as 8002C408 in small_getters_r8a.c reads
// them). i and j are signed halfwords. The original leaves the address of the row's
// entries in r3, and so does this; the one direct caller (8012F428) sets r3 again right
// after the call. No float register is changed. Time: 11.
void RowEntry_SetFloat0_8002C448(void) {
    uint32_t p = G_ARG(0);
    int32_t i = (int16_t)G_ARG(1), j = (int16_t)G_ARG(2);
    double value = g_fpr(1);
    g_charge(11);
    uint32_t rows = g_read32(p + 0x10);
    uint32_t row = g_read32(rows + ((uint32_t)i << 2));
    uint32_t entries = g_read32(row);
    g_write32(entries + (uint32_t)j * 0xC, store_single_bits(value));
    G_RETURN(entries);
}

// 8002D93C (p, v, i): the three words at v go to the 12-byte entry i of the array the
// word at p + 8 points to; i is a signed halfword. The first two words are read before
// any is written, the third after the first two are stored. The original leaves v's
// first word in r3, and so does this; the callers (80127AF4, 80127BA0, 80127BB0) set r3
// again after the call. Time: 13.
void Vec3Array08_Set_8002D93C(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    int32_t i = (int16_t)G_ARG(2);
    g_charge(13);
    uint32_t array = g_read32(p + 8);
    uint32_t x = g_read32(v + 0);
    uint32_t y = g_read32(v + 4);
    uint32_t entry = array + (uint32_t)i * 0xC;
    g_write32(entry + 0, x);
    g_write32(entry + 4, y);
    g_write32(entry + 8, g_read32(v + 8));
    G_RETURN(x);
}

// 8002DAD4 (out_v, out_f, p): q = the word at (the word at (the word at p + 0x10));
// out_v gets the three words of the 12-byte entry (the signed halfword at q + 8) of the
// array the word at p + 8 points to (the array 8002D93C writes), each read and then
// written; then out_f gets the float at q + 0, as 32 bits. In the terms of 8002C408, q
// is the first entry of the first row. r3 is not touched. Float registers: f0 = the
// float at q + 0. Callers: 8010D268, 80112CF0. Time: 18.
void FirstRowEntry_GetVec3AndFloat_8002DAD4(void) {
    uint32_t out_v = G_ARG(0), out_f = G_ARG(1), p = G_ARG(2);
    g_charge(18);
    uint32_t rows = g_read32(p + 0x10);
    uint32_t array = g_read32(p + 8);
    uint32_t q = g_read32(g_read32(rows));
    int32_t index = (int16_t)g_read16(q + 8);
    uint32_t entry = array + (uint32_t)index * 0xC;
    g_write32(out_v + 0, g_read32(entry + 0));
    g_write32(out_v + 4, g_read32(entry + 4));
    g_write32(out_v + 8, g_read32(entry + 8));
    uint32_t bits = g_read32(q);
    g_write32(out_f, bits);
    g_set_fpr_single(0, single_from_bits(bits));
}

// The swap both functions below make: the float at +0x20 with the float at +0x244, and
// the three words at +0x14 with the three at +0x230, then the byte at +0x248 = flag.
// Reads and writes in the original's order. The original also keeps the three old words
// at +0x14 in its own stack frame, which is dead when it returns and is not reproduced.
// Float registers: f1 = the old float at +0x20, f0 = the old float at +0x244.
static void swap_saved(uint32_t p, uint8_t flag) {
    uint32_t current = g_read32(p + 0x20);
    uint32_t saved = g_read32(p + 0x244);
    g_write32(p + 0x20, saved);
    g_write32(p + 0x244, current);
    uint32_t x = g_read32(p + 0x14);
    uint32_t y = g_read32(p + 0x18);
    uint32_t z = g_read32(p + 0x1C);
    g_write32(p + 0x14, g_read32(p + 0x230));
    g_write32(p + 0x18, g_read32(p + 0x234));
    g_write32(p + 0x1C, g_read32(p + 0x238));
    g_write32(p + 0x230, x);
    g_write32(p + 0x234, y);
    g_write32(p + 0x238, z);
    g_write8(p + 0x248, flag);
    g_set_fpr_single(1, single_from_bits(current));
    g_set_fpr_single(0, single_from_bits(saved));
}

// 8002E360 (p): when the byte at p + 0x248 is not 0, makes the swap above and clears the
// byte; else nothing (and no float register is touched). With 8002E3CC, the byte says
// whether the record holds its other set of values; which set is which is not known.
// r3 is not touched. Callers: 8002E4D8, 8002EA8C, 8002F16C, 80030104. Time: 6 when the
// byte is 0, else 27.
void SwapSavedWhenFlagSet_8002E360(void) {
    uint32_t p = G_ARG(0);
    if (g_read8(p + 0x248) == 0) {
        g_charge(6);
        return;
    }
    g_charge(27);
    swap_saved(p, 0);
}

// 8002E3CC (p): when the byte at p + 0x248 is 0, makes the swap above and sets the byte
// to 1; else nothing (and no float register is touched). r3 is not touched.
// Callers: 8002E468, 8002EA00. Time: 6 when the byte is not 0, else 27.
void SwapSavedWhenFlagClear_8002E3CC(void) {
    uint32_t p = G_ARG(0);
    if (g_read8(p + 0x248) != 0) {
        g_charge(6);
        return;
    }
    g_charge(27);
    swap_saved(p, 1);
}
