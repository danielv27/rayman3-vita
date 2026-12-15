// Setters and a reset over one structure type with float slots at +0x138 and small
// per-index arrays at +0x44 and +0x4C (batch r3a of decision 0004). What the structure
// is, and what the slots hold, is not known; the names describe offsets only.
//
// Where the original leaves a changed r3 behind (a VOID function that moved its pointer
// argument), the native version leaves the same value, so no caller can see a
// difference.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FLOAT_ZERO = 0x805DA1D8,     // .sdata2 constant 0.0
    FLOAT_0_03 = 0x805DA204,     // .sdata2 constant 0.03
};

static float bits_to_float(uint32_t bits) {
    float f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

// 80048FE8: takes a structure (r3). If any of the eight floats at +0x138..+0x154 is not
// equal to 0.0 (a NaN counts as not equal; -0.0 as equal), does nothing. If all eight
// are zero, sets them to 0.03 and, for each of the eight slots k: the three floats at
// +0x78 + 12k to 0.0 and the three words at +0xD8 + 12k to a copy of the three words at
// +0x34 of the structure reached by r3 -> word +0xC -> word +0x68 -> word +0x24 (the
// chain is followed once; the three words are read again for every slot). The slots are
// written in the original's order: per slot, its float first, then its zeros, then its copy.
// Time: 5 to the first test and 4 per further test (eight in all), 1 when all eight are
// zero, 2 for the final test; then 9 to set up, 43 for each of the two passes of the
// loop, and 1 to return.
void Floats138_ResetIfAllZero_80048FE8(void) {
    uint32_t obj = G_ARG(0);
    float zero = bits_to_float(g_read32(FLOAT_ZERO));
    unsigned index = 0;
    while (index < 8 && bits_to_float(g_read32(obj + 0x138 + 4 * index)) == zero) index++;
    unsigned tests = index < 8 ? index + 1 : 8;
    g_charge(5 + 4 * (tests - 1) + (index == 8 ? 1 : 0) + 2);
    if (index < 8) return;

    uint32_t source = g_read32(g_read32(g_read32(obj + 0xC) + 0x68) + 0x24);
    uint32_t small = g_read32(FLOAT_0_03);
    uint32_t zero_bits = g_read32(FLOAT_ZERO);
    g_charge(9);
    for (unsigned pass = 0; pass < 2; pass++) {
        g_charge(43);
        for (unsigned j = 0; j < 4; j++) {
            unsigned k = pass * 4 + j;
            g_write32(obj + 0x138 + 4 * k, small);
            g_write32(obj + 0x78 + 12 * k, zero_bits);
            g_write32(obj + 0x7C + 12 * k, zero_bits);
            g_write32(obj + 0x80 + 12 * k, zero_bits);
            g_write32(obj + 0xD8 + 12 * k, g_read32(source + 0x34));
            g_write32(obj + 0xDC + 12 * k, g_read32(source + 0x38));
            g_write32(obj + 0xE0 + 12 * k, g_read32(source + 0x3C));
        }
    }
    g_charge(1);
    G_RETURN(obj + 0x20);  // r3 as the original leaves it
}

// 80049D64: stores the low byte of r4 at +0x6D of the structure at r3.
void SetByte6D_80049D64(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 0x6D, (uint8_t)G_ARG(1));
}

// 80049D6C: stores the low byte of r4 at +0x6C of the structure at r3.
void SetByte6C_80049D6C(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 0x6C, (uint8_t)G_ARG(1));
}

// 80049D74: takes a structure (r3), an index (r4, as a signed halfword) and a source
// (r5). For index 0 or 1, copies the three words at r5 to the 12-byte entry `index` of
// the array at +0x4C (reads two words, writes two, reads the third, writes it); for any
// other index does nothing. The three words look like a float vector, a guess.
// Time: 2 for a negative index, 5 for one of 2 or more, 16 for a copy.
void SetVec4CByIndex_80049D74(void) {
    int32_t index = (int16_t)G_ARG(1);
    if (index < 0) { g_charge(2); return; }
    if (index >= 2) { g_charge(5); return; }
    g_charge(16);
    uint32_t src = G_ARG(2);
    uint32_t dst = G_ARG(0) + (uint32_t)index * 12;
    uint32_t a = g_read32(src);
    uint32_t b = g_read32(src + 4);
    g_write32(dst + 0x4C, a);
    g_write32(dst + 0x50, b);
    g_write32(dst + 0x54, g_read32(src + 8));
    G_RETURN(dst);  // r3 as the original leaves it
}

// 80049DAC: takes a structure (r3), an index (r4, as a signed halfword) and a word (r5).
// For index 0 or 1, stores the word at +0x44 + 4 * index; for any other index does
// nothing.
// Time: 2 for a negative index, 5 for one of 2 or more, 9 for a store.
void SetWord44ByIndex_80049DAC(void) {
    int32_t index = (int16_t)G_ARG(1);
    if (index < 0) { g_charge(2); return; }
    if (index >= 2) { g_charge(5); return; }
    g_charge(9);
    uint32_t dst = G_ARG(0) + (uint32_t)index * 4;
    g_write32(dst + 0x44, G_ARG(2));
    G_RETURN(dst);  // r3 as the original leaves it
}
