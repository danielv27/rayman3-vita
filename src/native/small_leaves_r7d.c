// Leaf functions of 8018E618-801A9CC4 (none calls another function): one-word readers,
// a pair compare, a clamped float table lookup, two links of a doubly linked list, a
// lazily set word, and two record setters. Which structures they serve is not known;
// only the offsets are. Several belong with the one-word helpers of word_wrappers_r5c.c,
// word_wrappers_r5d.c and word_wrappers_r6d.c.
//
// Time: one amount per path, as the generated code charges the blocks
// (tools/blocks.py). Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FLOAT_TABLE_80236AF8 = 0x80236AF8,  // 128 singles (what they hold is not known)
    WORD_80236E68 = 0x80236E68,         // stored at +0 by 80190480 (a class table, a guess)
    READY_805D9750 = 0x805D9750,        // a byte: nonzero once the word below is set
    WORD_805D9754 = 0x805D9754,         // set once to 656E2020 ("en  " in ASCII)
    WORD_656E2020 = 0x656E2020,
};

// A single loaded by lfs: the value as a double, the bits kept. A NaN keeps its payload
// and is not made quiet. As load_single in field_reads_r2b.c.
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

// 8018E618 (a, b) -> 1 if the two words at a equal the two words at b, else 0. The first
// words are read (b's, then a's) and compared; only if equal are the second ones read.
// Time: 7 if the first words differ, 11 if the second do, 12 if both agree. Callers:
// 8018E3C0, 801919D8, 80194C3C.
void WordPairEqual_8018E618(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t b0 = g_read32(b), a0 = g_read32(a);
    if (b0 != a0) {
        g_charge(7);
        G_RETURN(0);
        return;
    }
    uint32_t b1 = g_read32(b + 4), a1 = g_read32(a + 4);
    if (b1 != a1) {
        g_charge(11);
        G_RETURN(0);
        return;
    }
    g_charge(12);
    G_RETURN(1);
}

// 8018E7C4 (i) -> f1 = the single at 80236AF8 + 4 * i, with i (signed) clamped to 0..127.
// Time: 9 for i in range, 10 when it is clamped either way. Callers: 801886AC, 8018E978,
// 80190C84, 801911E8.
void FloatTableClamped_8018E7C4(void) {
    int32_t i = (int32_t)G_ARG(0);
    unsigned charge = 9;
    if (i < 0) {
        i = 0;
        charge = 10;
    } else if (i > 0x7F) {
        i = 0x7F;
        charge = 10;
    }
    g_charge(charge);
    g_set_fpr_single(1, load_single(FLOAT_TABLE_80236AF8 + 4 * (uint32_t)i));
}

// 8018F9F4 (unused, value) -> value. Caller: 8018FBEC.
void ReturnSecondArg_8018F9F4(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 8018FACC (p) -> the word at p. Callers: 8018FA78, 8018FC64, 8018FCD4, 801B49A0,
// 801B4F78, 801B4F90.
void ReadWord_8018FACC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 80190480 (p): stores 80236E68 at p (a class table, by the shape of its callers; a
// guess). r3 is left as p. Callers: 8019043C, 80191F18.
void SetWord80236E68_80190480(void) {
    g_charge(4);
    g_write32(G_ARG(0), WORD_80236E68);
}

// 80190674 (node): takes node out of a doubly linked list whose links are at +0 (the
// one before) and +4 (the one after): if there is a next node, its +0 gets node's +0; if
// there is a previous node (+0 read again), its +4 gets node's +4 (read again); then both
// links of node are cleared. Time: 10, plus 2 for each neighbour present. Callers:
// 80185768, 80191A80.
void DListUnlink_80190674(void) {
    uint32_t node = G_ARG(0);
    unsigned charge = 10;
    uint32_t next = g_read32(node + 4);
    if (next != 0) {
        g_write32(next, g_read32(node));
        charge += 2;
    }
    uint32_t prev = g_read32(node);
    if (prev != 0) {
        g_write32(prev + 4, g_read32(node + 4));
        charge += 2;
    }
    g_charge(charge);
    g_write32(node, 0);
    g_write32(node + 4, 0);
}

// 801906AC (node, at): puts node into the list before at (links as in 80190674): node's
// +0 gets at's +0, node's +4 gets at; if node's +0 (read again) is not null, that node's
// +4 gets node; at's +0 gets node. Time: 8 without a node before, 9 with one. Callers:
// 801858FC, 80191ADC, 80191AEC.
void DListInsertBefore_801906AC(void) {
    uint32_t node = G_ARG(0), at = G_ARG(1);
    g_write32(node, g_read32(at));
    g_write32(node + 4, at);
    uint32_t prev = g_read32(node);
    if (prev != 0) {
        g_write32(prev + 4, node);
        g_charge(9);
    } else {
        g_charge(8);
    }
    g_write32(at, node);
}

// 8019A7B8 (unused, value) -> value. Callers: 8019A258, 8019A2A0.
void ReturnSecondArg_8019A7B8(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 8019B96C (p) -> the word at p. Callers: 8019B674, 8019BA88.
void ReadWord_8019B96C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8019BA58 (p) -> the word at p, plus 4. Caller: 8019BA7C.
void ReadWordPlus4_8019BA58(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 8019BDDC (p) -> the word at p. Caller: 801BEA48.
void ReadWord_8019BDDC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8019BDEC () -> 805D9754, a word that is set on the first call: if the byte at 805D9750
// (signed) is 0, it becomes 1 and the word becomes 656E2020 ("en  " in ASCII, which reads
// as a language code; a guess). Time: 10 on the first call, 5 after. Callers: 8018E9D8,
// 801BEA44.
void LazyWordEn_8019BDEC(void) {
    if ((int8_t)g_read8(READY_805D9750) == 0) {
        g_charge(10);
        g_write8(READY_805D9750, 1);
        g_write32(WORD_805D9754, WORD_656E2020);
    } else {
        g_charge(5);
    }
    G_RETURN(WORD_805D9754);
}

// 8019E6B4 (p, f1, f2, f3): stores f2, f1, f3 as singles at p, p + 4, p + 8 (in that
// order; a vector whose first two parts come swapped). r3 is left as p. Callers: 8018B050,
// 80190C9C.
void StoreFloatsF2F1F3_8019E6B4(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    g_write32(p, store_single_bits(g_fpr(2)));
    g_write32(p + 4, store_single_bits(g_fpr(1)));
    g_write32(p + 8, store_single_bits(g_fpr(3)));
}

// 801A0454 (p) -> p + 0x10. Callers: 801A03A0, 801AA3A4.
void AddressPlus10_801A0454(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x10);
}

// 801A9CC4 (p): sets up a record: the word at +0 = 0, bytes +0xB and +0xC = 1, bytes
// +0xD and +0xE = 0, words +0x10, +0x14, +0x18, +0x1C and +0x24 = 0, in that order
// (+0x4..+0xA and +0x20 are left as they are). r3 is left as p. Callers: 801A492C,
// 801A4A34, 801AAF04.
void InitRecord_801A9CC4(void) {
    uint32_t p = G_ARG(0);
    g_charge(13);
    g_write32(p, 0);
    g_write8(p + 0xB, 1);
    g_write8(p + 0xC, 1);
    g_write8(p + 0xD, 0);
    g_write8(p + 0xE, 0);
    g_write32(p + 0x10, 0);
    g_write32(p + 0x14, 0);
    g_write32(p + 0x18, 0);
    g_write32(p + 0x1C, 0);
    g_write32(p + 0x24, 0);
}
