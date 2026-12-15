// Two small fixed-size tables in .bss next to each other, each with its count in .sbss.
//
// 80093694 fills a list of up to 10 words at 802593F8 (count at 805D8A8C). 800936BC
// keeps up to 10 (key word, float) pairs: keys at 80259420, floats at 80259448, count at
// 805D8A90. Both are called once each in the binary, from 8008FCA4 and 80092AAC. What the
// words and keys are (they are compared as plain words, so likely pointers to objects)
// is not known.
//
// Neither calls another function. 800936BC stores its float argument as a single:
// that picks bits out of the double in f1, it does not round (store_single_bits, as in
// float_matrix_vector.c).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    LIST_COUNT_805D8A8C = 0x805D8A8C,  // signed word (.sbss)
    LIST_WORDS = 0x802593F8,           // 10 words (.bss)
    PAIR_COUNT_805D8A90 = 0x805D8A90,  // signed word (.sbss)
    PAIR_KEYS = 0x80259420,            // 10 words (.bss)
    PAIR_VALUES = 0x80259448,          // 10 singles (.bss)
    TABLE_SIZE = 10,
};

// The single that stfs stores for a double register value: bits picked, denormal
// results shifted, no rounding (PowerPC Book I).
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

// 80093694 (word): appends word to the list at 802593F8 unless its count is already 10;
// the count is written (count + 1) before the word. Nothing when full. Its only direct
// caller: 8008FE18 (in 8008FCA4). Time: 3 when full, 10 otherwise.
void AppendWord802593F8_80093694(void) {
    int32_t n = (int32_t)g_read32(LIST_COUNT_805D8A8C);
    if (n == TABLE_SIZE) {
        g_charge(3);
        return;
    }
    g_charge(10);
    g_write32(LIST_COUNT_805D8A8C, (uint32_t)(n + 1));
    g_write32(LIST_WORDS + ((uint32_t)n << 2), G_ARG(0));
}

// 800936BC (key, f1) -> r3: looks key up among the first count keys (count a signed
// word; nothing is searched when it is 0 or less). Found at i: the float at i is set
// to f1 (as a single) and r3 is left at 80259448, the float table. Not found: when
// count is 10, nothing; otherwise key and f1 go to slot count and count is read again
// and stored plus one (key, float, count, in that order); r3 is left holding key.
// Its only direct caller, 80092FEC in 80092AAC, does not read r3 afterwards; the
// function is declared INT so that r3 is held to the original anyway.
// Time: found at i, 16 + 6i; not found with count n > 0, 10 + 6n, plus 11 unless n is
// 10; count 0 or less, 21.
void SetOrAddKeyedFloat_800936BC(void) {
    uint32_t key = G_ARG(0);
    int32_t n = (int32_t)g_read32(PAIR_COUNT_805D8A90);
    unsigned charge = 8;
    if (n > 0) {
        for (int32_t i = 0; i < n; i++) {
            uint32_t at = (uint32_t)i << 2;
            if (g_read32(PAIR_KEYS + at) == key) {
                g_charge(charge + 3 + 5);
                g_write32(PAIR_VALUES + at, store_single_bits(g_fpr(1)));
                G_RETURN(PAIR_VALUES);
                return;
            }
            charge += 6;
        }
    }
    charge += 2;
    if (n == TABLE_SIZE) {
        g_charge(charge);
        return;
    }
    g_charge(charge + 11);
    uint32_t count = g_read32(PAIR_COUNT_805D8A90);
    uint32_t at = (uint32_t)n << 2;
    g_write32(PAIR_KEYS + at, key);
    g_write32(PAIR_VALUES + at, store_single_bits(g_fpr(1)));
    g_write32(PAIR_COUNT_805D8A90, count + 1);
}
