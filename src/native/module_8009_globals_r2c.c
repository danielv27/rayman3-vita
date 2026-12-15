// Two small functions on globals of the module around 80093000-80097000 (the one of
// state_stacks.c).
//
// 800952C8 returns the word at 805D8AB8, which state_stacks.c reads as the address of the
// top record of the record stack; it belongs with that file. In the scripted run it is
// called from 800937DC.
//
// 80096D60 stores its arguments into a group of r13-relative globals: three bytes at
// 805D8B1C-805D8B1E and a float at 805D8B24. What they hold is not known. In the scripted
// run it is called from 80094498 (with 0, 0xBF, 0x80) and from 800946C8 (with 0, 0, 0).
//
// Originals: 800952C8 (2 instructions), 80096D60 (7). Neither calls another function.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    RECORD_TOP = 0x805D8AB8,
    BYTE_A = 0x805D8B1C,
    BYTE_B = 0x805D8B1D,
    BYTE_C = 0x805D8B1E,
    FLOAT_D = 0x805D8B24,
};

// Storing a double register as a single, as the PowerPC "store floating-point single"
// instruction defines it (PowerPC ISA, Book I): no rounding. In the single's normal
// range (and for zero, infinity and NaN) the 32 bits are picked out of the double; in
// the single's denormal range the significand is shifted right. Below that the ISA
// leaves the result undefined; this picks bits as in the normal case. (The same as
// store_single_bits in float_matrix_vector.c.)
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

// 800952C8: () -> the word at 805D8AB8.
void RecordStack_Top(void) {
    g_charge(2);
    G_RETURN(g_read32(RECORD_TOP));
}

// 80096D60: (a, b, c, f1) -> nothing. Stores the low byte of a at 805D8B1C, of b - 1 at
// 805D8B1D and of c - 1 at 805D8B1E, then f1 as a single at 805D8B24, in that order.
// r3 is left as it came, as in the original.
void SetBytes805D8B1C_Float805D8B24(void) {
    g_charge(7);
    g_write8(BYTE_A, (uint8_t)G_ARG(0));
    g_write8(BYTE_B, (uint8_t)(G_ARG(1) - 1));
    g_write8(BYTE_C, (uint8_t)(G_ARG(2) - 1));
    g_write32(FLOAT_D, store_single_bits(g_fpr(1)));
}
