// Functions of round 10 batch h that call nothing and use no float register: stores of
// three words into two records of 80512xxx, a three-word copy, two constants, a switch
// from one small number to another, and a store of two zero words. What the records and numbers
// are is not known unless a comment says so. Callers named are every direct `bl` site
// in the binary (tools/blocks.py --callers).
//
// Time: each block as the generated code charges it (tools/blocks.py).
#include "guest/guest.h"
#include "native.h"

enum {
    RECORD_80512870 = 0x80512870,  // three words, set by 80140550
    RECORD_80512B18 = 0x80512B18,  // three words, set by 80140564
    RECORD_80512B24 = 0x80512B24,  // three words, copied in by 80140578
    WORD_805D9484 = 0x805D9484,    // .sbss, r13 - 0x5AFC
    WORD_805D9488 = 0x805D9488,    // .sbss, r13 - 0x5AF8 (a running count; 8015525C)
};

static void store_three(uint32_t at) {
    g_charge(5);
    g_write32(at, G_ARG(0));
    g_write32(at + 4, G_ARG(1));
    g_write32(at + 8, G_ARG(2));
}

// 80140550 (a, b, c): the words at 80512870, 80512874, 80512878 = a, b, c, in that
// order. r3 is left as it came. Callers: 80050E00 (in 80050D58), 8012013C and 80120168
// (in 801200A8). Time: 5.
void SetThreeWords80512870_80140550(void) { store_three(RECORD_80512870); }

// 80140564 (a, b, c): the words at 80512B18, 80512B1C, 80512B20 = a, b, c, in that
// order. r3 is left as it came. Callers: 80050E10 (in 80050D58), 8012014C and 80120184
// (in 801200A8). Time: 5.
void SetThreeWords80512B18_80140564(void) { store_three(RECORD_80512B18); }

// 80140578 (src): copies the three words at src to 80512B24, word by word (each read
// just before its write). r3 is left as it came. Callers: 80050E34 (in 80050D58),
// 80120290 (in 80120230). Time: 8.
void CopyThreeWordsTo80512B24_80140578(void) {
    uint32_t src = G_ARG(0);
    g_charge(8);
    g_write32(RECORD_80512B24, g_read32(src));
    g_write32(RECORD_80512B24 + 4, g_read32(src + 4));
    g_write32(RECORD_80512B24 + 8, g_read32(src + 8));
}

// 80154C0C () -> 1. Caller: 80032E34 (in 80032E20). Time: 2.
void ReturnOne_80154C0C(void) {
    g_charge(2);
    G_RETURN(1);
}

// 8015C560 (): the words at 805D9488 and then 805D9484 = 0. r3 is left as it came.
// Caller: 80154250 (in 801541CC). Time: 4.
void ClearWords805D9488And805D9484_8015C560(void) {
    g_charge(4);
    g_write32(WORD_805D9488, 0);
    g_write32(WORD_805D9484, 0);
}

// 80167ADC () -> 2. Caller: 80167CE0 (in 80167C48). Time: 2.
void ReturnTwo_80167ADC(void) {
    g_charge(2);
    G_RETURN(2);
}

// 80167AE4 (n) -> a number for n, n compared signed: 0 -> 4, 1 -> 0, 2 -> 1, 3 -> 3,
// 4 -> 2, anything else (negative or above 4) -> 1. A mapping of one numbering onto
// another; of what is not known. Caller: 8016808C (in 80167C48). Time, by the tests the
// original makes: 2 -> 4; 0 and 4 -> 7; 1 and above 4 -> 8; 3 and below 0 -> 9.
void MapSmallNumber_80167AE4(void) {
    int32_t n = (int32_t)G_ARG(0);
    uint32_t result;
    if (n == 2) {
        g_charge(4);
        result = 1;
    } else if (n > 2) {
        if (n == 4) {
            g_charge(7);
            result = 2;
        } else if (n > 4) {
            g_charge(8);
            result = 1;
        } else {
            g_charge(9);
            result = 3;
        }
    } else if (n == 0) {
        g_charge(7);
        result = 4;
    } else if (n > 0) {
        g_charge(8);
        result = 0;
    } else {
        g_charge(9);
        result = 1;
    }
    G_RETURN(result);
}
