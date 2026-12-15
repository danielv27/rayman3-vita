// Small setters and copies of records of 8019xxxx-801Dxxxx: copy two words, a word and a
// byte, fill a record from a global pair, store a constant word, store three floats and a
// flag, and two getters of fixed addresses. None calls another function. What the records
// hold is not known; the guesses are said where made.
//
// Every function here has one path except SetHandleNextSerial_80199030 (two). Each charges
// what the generated code charges it (one block, all its instructions). Callers named are
// all the direct `bl` sites in the binary (tools/blocks.py --callers); the VOID ones leave
// r3 as it came (none of them writes it).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    PAIR_805D9730 = 0x805D9730,         // two words, copied into records by 80199228
    SERIAL_805D9738 = 0x805D9738,       // a counter: the next serial number
    SERIAL_READY_805D973C = 0x805D973C, // a byte: nonzero once the counter is set
    WORD_80236FB0 = 0x80236FB0,         // stored at +0 by 8019BD78 (a class table, a guess)
    ADDRESS_803B5EEC = 0x803B5EEC,
    TABLE_POINTER_803B5FE8 = 0x803B5FE8, // a pointer to a table of words
};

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

// (dst, src): the word at src to dst, then the word at src + 4 to dst + 4, each read just
// before its write. 5 instructions.
static void copy_pair(uint32_t dst, uint32_t src) {
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write32(dst + 4, g_read32(src + 4));
}

// (p, a, b): the word at a to p, then the byte at b to p + 4. 5 instructions.
static void store_word_and_byte(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(5);
    g_write32(p, g_read32(a));
    g_write8(p + 4, g_read8(b));
}

// (p, q): the word at q to p, then the byte at q + 4 to p + 4. 5 instructions.
static void copy_word_and_byte(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(5);
    g_write32(p, g_read32(q));
    g_write8(p + 4, g_read8(q + 4));
}

// 80198C0C: (dst, src): the two words at src to dst + 4 and dst + 8. Caller: 801990D0.
void CopyPairToField4_80198C0C(void) { copy_pair(G_ARG(0) + 4, G_ARG(1)); }

// 80199030: (p). The first time (the byte at 805D973C is 0) sets the counter at 805D9738
// to 1 and that byte to 1 (the word first). Then stores FFFF0000 at p, takes the counter
// and stores it plus 1 back, and stores the value taken at p + 4. So each call gives p a
// new serial number, from 1. Time: 3 for the test, 3 for the first-time block, 7 for the
// rest: 13 the first time, 10 after. Caller: 80198CD4 (in 80198CA4, a constructor by its
// shape, which first calls 8019BD78 below).
void SetHandleNextSerial_80199030(void) {
    uint32_t p = G_ARG(0);
    bool ready = g_read8(SERIAL_READY_805D973C) != 0;
    if (!ready) {
        g_charge(3 + 3 + 7);
        g_write32(SERIAL_805D9738, 1);
        g_write8(SERIAL_READY_805D973C, 1);
    } else {
        g_charge(3 + 7);
    }
    g_write32(p, 0xFFFF0000u);
    uint32_t serial = g_read32(SERIAL_805D9738);
    g_write32(SERIAL_805D9738, serial + 1);
    g_write32(p + 4, serial);
}

// 80199064: (dst, src): the two words at src to dst. 23 callers, in 80195E84,
// 80199250, 80199320, 80199674, 801A0ACC, 801BDDDC, 801BE120, 801BEB70, 801C9698,
// 801C9B8C, 801CAC88, 801CB1B0, 801CC7A0.
void CopyPair_80199064(void) { copy_pair(G_ARG(0), G_ARG(1)); }

// 80199228: (p): p + 4 = the word at 805D9730, p + 8 = the word at 805D9734 (read after
// the first write), p + 0xC = 0, p + 0 = -1, in that order. Callers: 80199538, 8019A17C,
// 8019AAC0. 10 instructions.
void InitFromPair805D9730_80199228(void) {
    uint32_t p = G_ARG(0);
    g_charge(10);
    g_write32(p + 4, g_read32(PAIR_805D9730));
    g_write32(p + 8, g_read32(PAIR_805D9730 + 4));
    g_write32(p + 0xC, 0);
    g_write32(p, 0xFFFFFFFFu);
}

// 8019964C: store_word_and_byte. Caller: 80199630 (in 80199320).
void StoreWordAndByte_8019964C(void) { store_word_and_byte(); }

// 80199660: copy_word_and_byte. Caller: 80199620 (in 80199320).
void CopyWordAndByte_80199660(void) { copy_word_and_byte(); }

// 8019BD78: (p): stores 80236FB0 at p. Caller: 80198CB8 (in 80198CA4, which then stores
// another such address over it: a class table pointer set by a base constructor, a guess).
// 4 instructions.
void SetWord80236FB0_8019BD78(void) {
    g_charge(4);
    g_write32(G_ARG(0), WORD_80236FB0);
}

// 801A7EA0: (p, f1, f2, f3): stores f1, f2, f3 as singles at p + 0xC, + 0x10, + 0x14,
// then the byte 1 at p + 0x7C (a "changed" flag, a guess). No direct caller: reached
// through a pointer. 6 instructions.
void SetVec3CAndFlag7C_801A7EA0(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    g_write32(p + 0xC, store_single_bits(g_fpr(1)));
    g_write32(p + 0x10, store_single_bits(g_fpr(2)));
    g_write32(p + 0x14, store_single_bits(g_fpr(3)));
    g_write8(p + 0x7C, 1);
}

// 801C0B3C: () -> 803B5EEC, the address of a global object. No direct caller: reached
// through a pointer. 3 instructions.
void Address803B5EEC_801C0B3C(void) {
    g_charge(3);
    G_RETURN(ADDRESS_803B5EEC);
}

// 801CB188: store_word_and_byte. Caller: 801CAEF0 (in 801CAC88).
void StoreWordAndByte_801CB188(void) { store_word_and_byte(); }

// 801CB19C: copy_word_and_byte. Caller: 801CAEE0 (in 801CAC88).
void CopyWordAndByte_801CB19C(void) { copy_word_and_byte(); }

// 801CBD3C: (i) -> the word at index i of the table that the word at 803B5FE8 points to
// (i times 4 wraps at 32 bits). Callers: 801C995C, 801C9978, 801CB9BC. 6 instructions.
void TableWord803B5FE8_801CBD3C(void) {
    uint32_t i = G_ARG(0);
    g_charge(6);
    G_RETURN(g_read32(g_read32(TABLE_POINTER_803B5FE8) + (i << 2)));
}
