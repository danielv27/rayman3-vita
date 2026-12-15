// One-load accessors: (pointer r3) -> the 32-bit word at a fixed offset, returned in r3
// (or, for Float48_Get, the single at +0x48 returned in f1). Two instructions each.
//
// Several sit at different addresses with the same offset; they are kept apart because
// they may serve different structures. What the structures and fields are is not
// established; the callers seen in the scripted run are noted with each.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

static void get_word(uint32_t offset) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + offset));
}

// 8007D8E8: +0x24. Called from 8010E68C and 80130498.
void GetField24_8007D8E8(void) { get_word(0x24); }

// 8007D8F0: +0x20. Called from 80115E50, 80115E64, 80115EB0.
void GetField20_8007D8F0(void) { get_word(0x20); }

// 8008B24C: +0x1C. Called from 800968AC.
void GetField1C_8008B24C(void) { get_word(0x1C); }

// 8008E858: +0x00. Called from 800970F8, on an address 0xD0 into an object.
void GetField00_8008E858(void) { get_word(0x00); }

// 8008E868: +0x08. Called from 80097088, on the same kind of address as 8008E858.
void GetField08_8008E868(void) { get_word(0x08); }

// 80090040: +0x34. Called from 8008F880 and 800938AC.
void GetField34_80090040(void) { get_word(0x34); }

// 80090048: +0x2C. Called from 800904F0 and 80093814.
void GetField2C_80090048(void) { get_word(0x2C); }

// 8009738C: (pointer) -> the single at +0x48, in f1. Called from 80096E70, which
// multiplies it with another float. Loading a single into a register widens it to a
// double exactly; a NaN keeps its bits (not quieted), which a C float-to-double
// conversion would not guarantee, so infinities and NaNs are widened by hand.
void GetFloat48_8009738C(void) {
    g_charge(2);
    uint32_t bits = g_read32(G_ARG(0) + 0x48);
    double result;
    if ((bits & 0x7F800000u) == 0x7F800000u) {
        uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                        ((uint64_t)(bits & 0x007FFFFFu) << 29);
        memcpy(&result, &wide, sizeof result);
    } else {
        float single;
        memcpy(&single, &bits, sizeof single);
        result = (double)single;  // exact for zeros, denormals and normal numbers
    }
    g_set_fpr_single(1, result);
}

// 800937BC: (pointer) -> 1 if the word at +0x00 is exactly 1, else 0. Called from
// 800938E0.
void Field00_IsOne(void) {
    g_charge(5);
    G_RETURN(g_read32(G_ARG(0)) == 1 ? 1 : 0);
}

// 80096138: (value) -> 1 if value is not zero, else 0. Called from 80096830 with
// pointers.
void IsNonZero(void) {
    g_charge(4);
    G_RETURN(G_ARG(0) != 0 ? 1 : 0);
}
