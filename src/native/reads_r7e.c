// Small reads and compares of records of 801ABxxx-801D9xxx: a word at a fixed offset, an
// address inside a record, unsigned compares of two words, and a test whether two pairs
// of words are equal. What the records are is not known.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py --callers);
// 801D0F80 has none (it is reached through a pointer). All return a value in r3 (INT).
// Every function has one path except 801C0FF4. Time: what the generated code charges.
#include "guest/guest.h"
#include "native.h"

enum {
    PAIR_805D9730 = 0x805D9730,  // two words (.sbss), compared when 801C0FF4 gets no pair
};

// 801AB0C8 (unused, p, q): 1 if the word at p is below the word at q (unsigned), else 0.
// The original finds the first bit in which the two differ and returns that bit of q's
// word. The first argument is not read. 7 instructions. Callers: 801BEA88, 801C764C,
// 801C7744, 801CE388, 801CE4A8.
void WordBelow_801AB0C8(void) {
    uint32_t a = g_read32(G_ARG(1));
    uint32_t b = g_read32(G_ARG(2));
    g_charge(7);
    G_RETURN(a < b);
}

// 801B3308 (p): the word at p + 0x124. 2 instructions. Callers: 801BBC84, 801BBE10,
// 801BBFAC, 801BC860, 801BCC50.
void GetField124_801B3308(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x124));
}

// 801BEB2C (p): p + 0x10 (no memory read). 2 instructions. Caller: 801BEA78.
void AddressPlus10_801BEB2C(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x10);
}

// 801BEB34 (p): the word at p. 2 instructions. Callers: 801BEA60, 801BF0C4, 801BF0DC,
// 801BF5D8, 801BF5F0, 801BF768.
void GetWord_801BEB34(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801BEB3C (p): the word at p, plus 4. 3 instructions. Caller: 801BEA54.
void GetWordPlus4_801BEB3C(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801BF428 (p): the word at p + 8. 2 instructions. Callers: 801BEFF8, 801BF50C.
void GetField8_801BF428(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 801C7B00 (p): the word at p, plus 0x10. 3 instructions. Callers: 801C597C, 801C5C48,
// 801C81F4.
void GetWordPlus10_801C7B00(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 0x10);
}

// 801D932C (p): the word at p + 0x10. 2 instructions. Callers: 801D1F90, 801D1FB4,
// 801D66BC, 801D66F4, 801D6C14, 801D6C4C.
void GetField10_801D932C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x10));
}

// 801D0F80 (p): 1 if the word at p + 0x10 is at least the word at p + 0xC (unsigned),
// else 0; the words are read in that order. The original computes it without a branch,
// as the sign of (a | ~b) - ((a - b) >> 1), which is the carry of a - b; written here
// the same way. 8 instructions. No direct caller (called through a pointer).
void Field10AtLeastFieldC_801D0F80(void) {
    uint32_t p = G_ARG(0);
    uint32_t a = g_read32(p + 0x10);
    uint32_t b = g_read32(p + 0xC);
    g_charge(8);
    G_RETURN(((a | ~b) - ((a - b) >> 1)) >> 31);
}

// 801C0FF4 (obj, pair): 0 if the two words of pair (at +4 and +8) equal the words at +4
// and +8 of the record that obj's word at +0 points to, else 1 (unsigned compares; +8 is
// compared only when +4 is equal). With pair 0 the two words at 805D9730 are used
// instead. Reads: obj's +0, the pair's first word, the record's +4; then the second
// words, the pair's before the record's, but the record's first with pair 0. Time: 2 for the test of pair, then with pair 0: 6, and 2
// (unequal first words: 10) or 5 then 2 if unequal (15) or none (13); with a pair: 6,
// and 2 (10) or 4 then 2 (14) or none (12). Caller: 801C0D54 (in 801C0CF4).
void PairDiffers_801C0FF4(void) {
    uint32_t obj = G_ARG(0), pair = G_ARG(1);
    uint32_t a1, a2, r;
    unsigned charge = 2 + 6, second;
    if (pair == 0) {
        a1 = PAIR_805D9730;
        a2 = PAIR_805D9730 + 4;
        second = 5;
    } else {
        a1 = pair + 4;
        a2 = pair + 8;
        second = 4;
    }
    r = g_read32(obj);
    uint32_t ours = g_read32(a1), theirs = g_read32(r + 4);
    if (ours != theirs) {
        g_charge(charge + 2);
        G_RETURN(1);
        return;
    }
    charge += second;
    if (pair == 0) {
        theirs = g_read32(r + 8);
        ours = g_read32(a2);
    } else {
        ours = g_read32(a2);
        theirs = g_read32(r + 8);
    }
    if (ours != theirs) {
        g_charge(charge + 2);
        G_RETURN(1);
        return;
    }
    g_charge(charge);
    G_RETURN(0);
}
