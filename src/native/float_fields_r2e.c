// Float helpers: three getters of a single in one structure, adding that structure's
// four-float offset to a four-float value by a mode byte, and setting a three-float
// vector from f1-f3.
//
// What the structure behind 80152DE8-80152EFC is, what the mode byte at +0xB3 means and
// what the four floats at +0x9C..+0xA8 stand for are not established; only the offsets.
//
// Originals: 80152DE8, 80152DF0, 80152DF8 (2 instructions each), 80152EFC (32, four
// paths), 801863A0 (4). None calls another function.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

// A single loaded into a register as "load floating-point single" does it (PowerPC
// ISA, Book I): widened exactly, NaNs keep their payload. As load_single in
// field_reads_8002.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    uint32_t exponent = (bits >> 23) & 0xFF;
    if (exponent != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;  // exact for zero, denormals and normal numbers
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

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

// Storing a double register as a single, as "store floating-point single" defines it:
// no rounding, bits picked out of the double (denormal range shifted). As
// store_single_bits in float_matrix_vector.c.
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

// 80152DE8: (p) returns, in f1, the single at p + 0x14. Seen in the scripted run
// called from 8008F7C0.
void GetFloat14_80152DE8(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(G_ARG(0) + 0x14));
}

// 80152DF0: (p) returns, in f1, the single at p + 0x18. Seen called from 8008F7F0.
void GetFloat18_80152DF0(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(G_ARG(0) + 0x18));
}

// 80152DF8: (p) returns, in f1, the single at p + 0xF4. Seen called from 8008F7D8.
void GetFloatF4_80152DF8(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(G_ARG(0) + 0xF4));
}

// 80152EFC: (p, unused, out). By the byte at p + 0xB3 (unsigned):
//   0: out[3] += p[+0xA8], then out[0..2] += p[+0x9C..+0xA4]   (23 instructions)
//   1: out[3] += p[+0xA8] only                                    (8)
//   2: out[0..2] += p[+0x9C..+0xA4] only                           (20)
//   3 and above: nothing                                          (6)
// out is four singles; each sum is one single-precision add, stored before the next
// is read. r4 is not read. Returns nothing. Seen called from 801534A0 and 80153654.
void AddOffsetByModeB3_80152EFC(void) {
    uint32_t p = G_ARG(0), out = G_ARG(2);
    uint8_t mode = g_read8(p + 0xB3);
    if (mode >= 3) {
        g_charge(6);
        return;
    }
    g_charge(mode == 0 ? 23 : mode == 1 ? 8 : 20);
    if (mode != 2)
        store_float(out + 0xC, g_single((double)load_float(out + 0xC) + load_float(p + 0xA8)));
    if (mode != 1)
        for (uint32_t i = 0; i < 3; i++)
            store_float(out + 4 * i, g_single((double)load_float(out + 4 * i) + load_float(p + 0x9C + 4 * i)));
}

// 801863A0: (v, f1, f2, f3) stores f1, f2, f3 as singles at v + 0, 4, 8, in that order.
// Returns nothing. Seen called from 8018623C, 80186294 and 80186308.
void Vec3_SetFromF1F2F3_801863A0(void) {
    g_charge(4);
    uint32_t v = G_ARG(0);
    g_write32(v + 0, store_single_bits(g_fpr(1)));
    g_write32(v + 4, store_single_bits(g_fpr(2)));
    g_write32(v + 8, store_single_bits(g_fpr(3)));
}
