// Small stores, reads and constants of round 7 batch b. None calls another function.
// What the structures behind them are is not known; only the offsets. Callers named are
// all the direct `bl` sites in the binary (tools/blocks.py --callers); functions with
// none are reached through a pointer.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    TABLE_8042EA08 = 0x8042EA08,  // records of 0x2E0 bytes, each with 32-byte slots
    WORD_805D8B84 = 0x805D8B84,   // .sbss (r13 - 0x63FC)
    BYTE_805D85B5 = 0x805D85B5,   // .sbss (r13 - 0x69CB)
    WORD_805D8B54 = 0x805D8B54,   // .sbss (r13 - 0x642C)
};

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

// 8006EC4C (value, record, slot): slot is the low byte of r5, sign-extended; -1 and
// anything from 3 up do nothing; otherwise value goes to the word at 8042EA08 +
// record * 0x2E0 + slot * 32 + 4, record being the low halfword of r4, sign-extended
// (a slot below -1 is not checked and lands before the record, as in the original).
// r3 is left as it came. Caller: 8006ECBC (in 8006EC88).
// Time: 3 for slot -1, 6 for slot 3 and up, 16 when it stores.
void StoreRecordSlotWord_8006EC4C(void) {
    uint32_t value = G_ARG(0);
    int32_t record = (int16_t)(uint16_t)G_ARG(1);
    int32_t slot = (int8_t)(uint8_t)G_ARG(2);
    if (slot == -1) {
        g_charge(3);
        return;
    }
    if (slot >= 3) {
        g_charge(6);
        return;
    }
    g_charge(16);
    g_write32(TABLE_8042EA08 + (uint32_t)record * 0x2E0u + ((uint32_t)slot << 5) + 4, value);
}

// 80073BD8 (p): clears the halfwords at p + 0xC and + 0xE, the floats at p + 0x10, + 0x18
// and + 0x14 (in that order; 0.0 from the constant at 805DA750, stored as its bits) and
// the word at p + 0x1C. Caller: 80073C68 (in 80073BFC). Time: 9.
void ClearFields0CTo1C_80073BD8(void) {
    uint32_t p = G_ARG(0);
    g_charge(9);
    g_write16(p + 0xC, 0);
    g_write16(p + 0xE, 0);
    g_write32(p + 0x10, 0);
    g_write32(p + 0x18, 0);
    g_write32(p + 0x14, 0);
    g_write32(p + 0x1C, 0);
}

// 80073D48 (p): nothing for a null p; otherwise the byte at p + 0x30 = 1 and the word at
// p + 0x28 = -2. Callers: 80073D14 (in 80073CE4), 8011EE68 (in 8011EE18).
// Time: 2 for null, 7 otherwise.
void SetFlag30AndMinus2_80073D48(void) {
    uint32_t p = G_ARG(0);
    if (p == 0) {
        g_charge(2);
        return;
    }
    g_charge(7);
    g_write8(p + 0x30, 1);
    g_write32(p + 0x28, 0xFFFFFFFEu);
}

// 80091AF8 (p, v): the word at p = v. Callers: 8004DCEC (in 8004DB90), 8004DE88 (in
// 8004DE30). Time: 2.
void StoreWord0_80091AF8(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 80123C44 (p, v): the word at p + 0x24 = v. Callers: 80123D9C, 80123E00 (in 80123CA0).
// Time: 2.
void StoreWord24_80123C44(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x24, G_ARG(1));
}

// 80123C54 (p, v): the byte at p + 0x37 = the low byte of v. Caller: 8012F898 (in
// 8012F810). Time: 2.
void StoreByte37_80123C54(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 0x37, (uint8_t)G_ARG(1));
}

// 80116D80 (unused, x, out) -> x: the word at out = -1, the word at out + 0xC = 0x24 (a
// value and its type, going by ValueByType_800F05F0, where 0x24 is a type). No direct
// caller. Time: 6.
void SetMinus1Type24_80116D80(void) {
    uint32_t x = G_ARG(1), out = G_ARG(2);
    g_charge(6);
    g_write32(out + 0x0, 0xFFFFFFFFu);
    g_write32(out + 0xC, 0x24);
    G_RETURN(x);
}

// 80116DE0 (unused, x, out) -> x: the word at out = 0, the word at out + 0xC = 0x27. As
// 80116D80 with another value and type. No direct caller. Time: 6.
void SetZeroType27_80116DE0(void) {
    uint32_t x = G_ARG(1), out = G_ARG(2);
    g_charge(6);
    g_write32(out + 0x0, 0);
    g_write32(out + 0xC, 0x27);
    G_RETURN(x);
}

// 8011C070 (index, v, f1): by the low byte of index, f1 is stored as a single at v + 0
// (1), v + 4 (2) or v + 8 (3); 0 and 4 and up store nothing. Sets one coordinate of a
// three-float vector, by the look of it. Callers: 8011C0D4 (in 8011C0B0), 8011C2F0 (in
// 8011C0F4). Time: 7 for 0, 8 for 1, 5 for 2, 9 for 3, 6 for 4 and up.
void SetVecComponent_8011C070(void) {
    uint32_t index = G_ARG(0) & 0xFF, v = G_ARG(1);
    switch (index) {
    case 0:
        g_charge(7);
        return;
    case 1:
        g_charge(8);
        g_write32(v + 0, store_single_bits(g_fpr(1)));
        return;
    case 2:
        g_charge(5);
        g_write32(v + 4, store_single_bits(g_fpr(1)));
        return;
    case 3:
        g_charge(9);
        g_write32(v + 8, store_single_bits(g_fpr(1)));
        return;
    default:
        g_charge(6);
        return;
    }
}

// 800EE520 (p) -> the byte at p + 0x39 (zero-extended). Caller: 800EE148 (in 800ED3D0).
// Time: 2.
void GetByte39_800EE520(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x39));
}

// 800997BC () -> the word at 805D8B84. Caller: 80063BF0 (in 80063BBC). Time: 2.
void GetWord805D8B84_800997BC(void) {
    g_charge(2);
    G_RETURN(g_read32(WORD_805D8B84));
}

// 8009D158 () -> 1 when the byte at 805D85B5 is 2 and the word at 805D8B54 is not zero,
// else 0 (the word is read only when the byte is 2). What the two globals are is not
// known (a mode and a pointer or count?). Callers: 8005F40C (in 8005F348), 8016733C,
// 801674EC (in 80167270), 80167980 (in 801678A4). Time: 5 when the byte is not 2, 8
// otherwise.
void Mode2AndWordSet_8009D158(void) {
    if (g_read8(BYTE_805D85B5) != 2) {
        g_charge(5);
        G_RETURN(0);
        return;
    }
    g_charge(8);
    G_RETURN(g_read32(WORD_805D8B54) != 0 ? 1 : 0);
}

// 80134980 () -> 4. No direct caller. Time: 2.
void Return4_80134980(void) {
    g_charge(2);
    G_RETURN(4);
}

// 80134988 () -> 1. No direct caller. Time: 2.
void Return1_80134988(void) {
    g_charge(2);
    G_RETURN(1);
}
