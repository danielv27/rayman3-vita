// Six small functions of the code around 8013A000-80141000: a float accumulator, a flag
// test, a table entry reset and three on globals.
//
// Originals: 8013A0B0 (8 instructions), 8013A78C (18), 8013CDE8 (15), 8013D174 (3),
// 8013EC30 (5), 80140448 (7).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    GET_HALF5A = 0x8013A0A8,           // GetHalf5A: (p) -> halfword at p + 0x5A
    TABLE_8050D040_GET = 0x8013C874,   // Table8050D040_Get: (i) -> word i of 8050D040

    FLOAT_SUM = 0x805D9300,            // r13 - 0x5C80, single
    SUM_COUNT = 0x805D9304,            // r13 - 0x5C7C
    FLOAT_LAST = 0x805D9318,           // r13 - 0x5C68, single
    WORD_805D9350 = 0x805D9350,        // r13 - 0x5C30
    WORD_805D9380 = 0x805D9380,        // r13 - 0x5C00
};

// stfs of a register: picks the single's bits out of the double, without rounding
// (a copy of store_single_bits in float_matrix_vector.c, which is static there).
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

// 8013A0B0: (f1) -> nothing. Adds f1 to the single sum at 805D9300 (fadds: one rounding
// to single, done as the reference does it, in double then to single), stores f1 as a
// single at 805D9318, adds 1 to the count at 805D9304, then stores the sum, in that
// order. A running sum with a count and the last value added; what is summed (a frame
// time?) is a guess. The original leaves the old count in r3; so does this (its one
// direct caller, 80037384, returns right after the call, and some paths of that caller
// return a value in r3).
void AccumulateFloat805D9300_8013A0B0(void) {
    g_charge(8);
    double sum = load_single(FLOAT_SUM);
    uint32_t count = g_read32(SUM_COUNT);
    double value = g_fpr(1);
    float total = g_single(sum + value);
    g_write32(FLOAT_LAST, store_single_bits(value));
    g_write32(SUM_COUNT, count + 1);
    g_write32(FLOAT_SUM, store_single_bits((double)total));
    g_set_gpr(3, count);
}

// 8013A78C: (p) -> 1 if p is not 0 and bit 0x4 of GetHalf5A(p) (p's halfword at +0x5A)
// is set, else 0. The halfword is read before p is tested, as in the original (so even
// for p = 0). What the flag means is not known.
// Frame 0x10 bytes: the back chain, the return address, r31 saved at +0xC; r31 = p
// during the call.
void NonNullAndHalf5ABit4_8013A78C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    g_charge(6);
    g_call(GET_HALF5A);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    if (p == 0) {
        g_charge(2 + 1 + 6);
        G_RETURN(0);
    } else if ((g_gpr(3) & 0x4) == 0) {
        g_charge(2 + 2 + 1 + 6);
        G_RETURN(0);
    } else {
        g_charge(2 + 2 + 2 + 6);
        G_RETURN(1);
    }
}

// 8013CDE8: (unused, n) -> 1. Takes the low halfword of n as signed, divides it by 16
// rounding toward zero, and clears the word at +0xA0 of the structure that entry n / 16 of the
// table at 8050D040 points to (Table8050D040_Get gives the entry's word). The first argument is not read. That n is an id of which
// 16 share one entry is a guess from the division.
// Frame 0x10 bytes: the back chain and the return address, no saved register.
void Table8050D040_ClearA0_8013CDE8(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_charge(8);
    int32_t n = (int16_t)(uint16_t)G_ARG(1);
    int32_t index = (int16_t)(n / 16);
    g_set_gpr(3, (uint32_t)index);
    g_call(TABLE_8050D040_GET);
    g_set_gpr(1, sp);
    g_charge(8);
    g_write32(g_gpr(3) + 0xA0, 0);
    G_RETURN(1);
}

// 8013D174: (unused, x) -> 1. Stores its second argument at 805D9350. The first is not
// read. What the global holds is not known.
void SetWord805D9350_8013D174(void) {
    g_charge(3);
    g_write32(WORD_805D9350, G_ARG(1));
    G_RETURN(1);
}

// 8013EC30: () -> 1 if the word at 805D9380 is 1, else 0.
void Word805D9380IsOne_8013EC30(void) {
    g_charge(5);
    G_RETURN(g_read32(WORD_805D9380) == 1);
}

// 80140448: () -> nothing. Stores 0 at 805D9398, 805D93AC, 805D93A4, 805D93A8 and
// 805D93A0, in that order. What the globals are is not known.
void ClearGlobals805D9398_80140448(void) {
    g_charge(7);
    g_write32(0x805D9398, 0);
    g_write32(0x805D93AC, 0);
    g_write32(0x805D93A4, 0);
    g_write32(0x805D93A8, 0);
    g_write32(0x805D93A0, 0);
}
