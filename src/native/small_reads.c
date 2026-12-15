// Small functions that read a value and return it, or round one up.
//
// What the structures and the global are is not established; only the offsets are.
//
// Originals: 80053A74 (4 instructions), 8005AE34 (9), 8006FFDC (3), 80071450 (11). None
// calls another function.
#include "guest/guest.h"
#include "native.h"

// (): returns the 32-bit word at 803E7C70 (field +0x64 of something at 803E7C0C).
// Called from several places (80035E48, 8005AD44, 8005B13C, 80174FB8, 801750C0).
void GetWord803E7C70(void) {
    g_charge(4);
    G_RETURN(g_read32(0x803E7C0C + 0x64));
}

// (p, n): rounds the unsigned word at p up to a multiple of n. Nothing is written when
// it already is one. With n = 0 the hardware's quotient is undefined; the recompiled
// original takes it as 0 (which ends in writing 0 when the word is not 0), and this does
// the same. The scripted run only passes n = 4. Returns nothing.
void RoundUpWordToMultiple(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t value = g_read32(p);
    uint32_t quotient = n == 0 ? 0 : value / n;
    uint32_t remainder = value - quotient * n;
    g_charge(remainder != 0 ? 52 : 48);
    if (remainder != 0)
        g_write32(p, value + (n - remainder));
}

// (p): returns the word at +0x04 of the structure whose address is at p + 0x0C.
void GetFieldC_Field4(void) {
    g_charge(3);
    G_RETURN(g_read32(g_read32(G_ARG(0) + 0x0C) + 0x04));
}

// (p): returns 1 if p is null or the signed word at p + 0x28 is negative, else 0.
void IsNullOrField28Negative(void) {
    uint32_t p = G_ARG(0);
    bool negative = p != 0 && (int32_t)g_read32(p + 0x28) < 0;
    g_charge(p == 0 ? 8 : negative ? 11 : 10);
    G_RETURN(p == 0 || negative ? 1 : 0);
}
