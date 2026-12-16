// Small functions of 80026A9C-80049560 that call nothing: field and global getters and
// setters, a counter, a clamped index, a table lookup, a fill with one single and a list
// walk. What the records and globals are is not known unless a comment says so; the
// names say what is read and written.
// Callers named are all the direct callers (tools/blocks.py --callers).
//
// Time: each block as the generated code charges it (tools/blocks.py); loops moved
// into a helper by the generated code are charged per pass as that helper charges.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    BYTE_8023FEE0 = 0x8023FEE0,     // .bss
    RECORDS_80240078 = 0x80240078,  // .bss: 0x50-byte records, a count at +0, an index at +4
    BYTE_805D84E0 = 0x805D84E0,     // .sbss, r13 - 0x6AA0: a counter
    RECORD_803DDB8C = 0x803DDB8C,   // .bss: halfwords at +0, +8, +0x10, words at +4, +0xC, +0x14
    WORD_801FA430 = 0x801FA430,     // the address of a table of words (801FA418 + 0x18)
    FLOATS_803F23E4 = 0x803F23E4,   // .bss: 256 singles
};

// stfs of a register that may hold a double: picks bits, does not round. As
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

// 80026A9C () -> the byte at 8023FEE0. Callers: 80026AD4, 80026B90. Time: 4.
void GetByte8023FEE0_80026A9C(void) {
    g_charge(4);
    G_RETURN(g_read8(BYTE_8023FEE0));
}

// 8002C2EC (p, i, out) -> e: e is word i (a signed halfword) of the table whose address
// is the word at p + 0x10; the word at e is stored at out. r3 is left at e. Callers:
// 800275D4, 8002793C, 8004478C, 80095BC8. Time: 7.
void StoreEntryWordOfTable10_8002C2EC(void) {
    uint32_t p = G_ARG(0), out = G_ARG(2);
    int32_t i = (int16_t)G_ARG(1);
    g_charge(7);
    uint32_t table = g_read32(p + 0x10);
    uint32_t e = g_read32(table + (uint32_t)(i * 4));
    g_write32(out, g_read32(e));
    G_RETURN(e);
}

// 800306E8 () -> the counter byte at 805D84E0 before it is counted up by one (wrapping
// at 256). When the counter is 0 first, the record at 803DDB8C is cleared: its
// halfwords at +0, +8, +0x10 and words at +4, +0xC, +0x14, in that order. The counter
// is read again after the clearing, as the original does. That it is a nesting count of
// something begun, with the record cleared at the outermost begin, is a guess. Callers:
// 8000F91C, 8000F930, 80030AD0, 80038460, 8003C0EC, 80046688, 8006BE04, 8006CD54,
// 8006D468, 80073998, 8008E888, 8008EB28, 8009F134, 8009F480, 80133F08, 8013C4D8.
// Time: 3, then 8 when the record is cleared, then 4.
void CountUp805D84E0ClearFirst_800306E8(void) {
    g_charge(3);
    if (g_read8(BYTE_805D84E0) == 0) {
        g_charge(8);
        g_write16(RECORD_803DDB8C + 0x00, 0);
        g_write32(RECORD_803DDB8C + 0x04, 0);
        g_write16(RECORD_803DDB8C + 0x08, 0);
        g_write32(RECORD_803DDB8C + 0x0C, 0);
        g_write16(RECORD_803DDB8C + 0x10, 0);
        g_write32(RECORD_803DDB8C + 0x14, 0);
    }
    g_charge(4);
    uint8_t count = g_read8(BYTE_805D84E0);
    g_write8(BYTE_805D84E0, (uint8_t)(count + 1));
    G_RETURN(count);
}

// 80030C34 (index, value, mode) -> the new index: r is record index of the 0x50-byte
// records at 80240078 (index times 0x50, wrapping at 32 bits), with a count at r + 0 and
// an index at r + 4. Mode (signed) 0: index = value; 1: index += value; 2: index =
// count - value - 1 (counted from the end); any other mode leaves it. Then the index is
// clamped (signed compares): below 0 it becomes 0, and when not below the count it
// becomes count - 1. Every step reads the index again from memory, as the original
// does. That the records are lists with a cursor (menus?) is a guess. Callers:
// 8008C2A8, 8008C2EC, 800EC460, 8011181C, 80111B5C, 80111BC4.
// Time: 8; then mode 1, 4; mode 0, 5; mode 2, 8; mode below 0, 4; mode 3 and up, 3; then
// 3, 2 more when the index is below 0, 4, 2 more when it is not below the count, 2.
void SetClampedIndex_80030C34(void) {
    uint32_t value = G_ARG(1);
    int32_t mode = (int32_t)G_ARG(2);
    uint32_t r = RECORDS_80240078 + G_ARG(0) * 0x50u;
    g_charge(8);
    if (mode == 1) {
        g_charge(4);
        g_write32(r + 4, g_read32(r + 4) + value);
    } else if (mode < 1) {
        g_charge(3);
        if (mode >= 0) {
            g_charge(2);
            g_write32(r + 4, value);
        } else {
            g_charge(1);
        }
    } else {
        g_charge(3);
        if (mode < 3) {
            g_charge(5);
            g_write32(r + 4, g_read32(r) - value - 1);
        }
    }
    g_charge(3);
    if ((int32_t)g_read32(r + 4) < 0) {
        g_charge(2);
        g_write32(r + 4, 0);
    }
    g_charge(4);
    int32_t index = (int32_t)g_read32(r + 4);
    uint32_t count = g_read32(r);
    if (!(index < (int32_t)count)) {
        g_charge(2);
        g_write32(r + 4, count - 1);
    }
    g_charge(2);
    G_RETURN(g_read32(r + 4));
}

// 80031D00 (p) -> 0 when p is null, when the word at q + 4 is null (q the word at
// p + 4; read before q is tested, as the original does) or when q is null; else word
// (the word at (that word) + 8) - 0x10000 of the table whose address is the word at
// 801FA430 (the index wraps at 32 bits, times 4). The 0x10000 looks like a base for
// identifiers; a guess. Caller: 80031CDC. Time: 4 for a null p, 8 for a null word at
// q + 4, 10 for a null q, 16 for a lookup.
void LookupTable801FA430_80031D00(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    if (p == 0) {
        g_charge(2);
        G_RETURN(0);
        return;
    }
    g_charge(4);
    uint32_t q = g_read32(p + 4);
    uint32_t w = g_read32(q + 4);
    if (w == 0) {
        g_charge(2);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    if (q == 0) {
        g_charge(2);
        G_RETURN(0);
        return;
    }
    g_charge(8);
    uint32_t id = g_read32(w + 8);
    uint32_t offset = (id + 0xFFFF0000u) << 2;
    uint32_t table = g_read32(WORD_801FA430);
    G_RETURN(g_read32(table + offset));
}

// 80033334 (p, i) -> r3: a is the word at (the word at p) + 0x94; when a is null the
// result is 0 and nothing is written; else the byte at a + i * 0x8C + 0x8A is cleared,
// i being the low halfword of its argument, and r3 is left at a + i * 0x8C. Callers:
// 800F03C4, 800F03F8. Time: 4 for a null a, 12 else.
void ClearByte8AOfEntry94_80033334(void) {
    uint32_t p = G_ARG(0), i = G_ARG(1) & 0xFFFF;
    g_charge(4);
    uint32_t a = g_read32(g_read32(p) + 0x94);
    if (a == 0) {
        G_RETURN(0);
        return;
    }
    g_charge(8);
    uint32_t entry = a + i * 0x8C;
    g_write8(entry + 0x8A, 0);
    G_RETURN(entry);
}

// 8003AE00 (p) -> the byte at (the word at p + 4) + 0x1D. Callers: 80109FEC, 8010A040.
// Time: 3.
void GetByte1DOfField4_8003AE00(void) {
    uint32_t p = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read8(g_read32(p + 4) + 0x1D));
}

// 8003AE18 (p, value) -> q: the byte at q + 0x1D = the low byte of value, q being the
// word at p + 4; r3 is left at q. The byte 8003AE00 reads. Caller: 8011CBB4. Time: 3.
void SetByte1DOfField4_8003AE18(void) {
    uint32_t p = G_ARG(0), value = G_ARG(1);
    g_charge(3);
    uint32_t q = g_read32(p + 4);
    g_write8(q + 0x1D, (uint8_t)value);
    G_RETURN(q);
}

// 8003AEA0 (p, value) -> q: the byte at q + 0x1E = the low byte of value, q being the
// word at p + 4; r3 is left at q. Caller: 8011CD04. Time: 3.
void SetByte1EOfField4_8003AEA0(void) {
    uint32_t p = G_ARG(0), value = G_ARG(1);
    g_charge(3);
    uint32_t q = g_read32(p + 4);
    g_write8(q + 0x1E, (uint8_t)value);
    G_RETURN(q);
}

// 8003CE44 (p, value): the word at p = value. r3 is left as it came. Callers: 800370F0,
// 8011D520. Time: 2.
void SetWord0_8003CE44(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 80041FB8 (p, value): the word at p + 0x5C = value (the word GetField5C at 80041FB0
// reads). r3 is left as it came. Caller: 800342FC. Time: 2.
void SetWord5C_80041FB8(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x5C, G_ARG(1));
}

// 80041FC8 (p, value): the word at p + 0x78 = value (the word ReadField78_80041FC0
// reads). r3 is left as it came. Callers: 80034310, 8003431C. Time: 2.
void SetWord78_80041FC8(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x78, G_ARG(1));
}

// 80041FD0 (p, value): the byte at p + 0x88 = the low byte of value. r3 is left as it
// came. Caller: 80034328. Time: 2.
void SetByte88_80041FD0(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 0x88, (uint8_t)G_ARG(1));
}

// 80041FE0 (p, value): the byte at p + 0x89 = the low byte of value (the byte
// GetByte89_80041FD8 reads). r3 is left as it came. Caller: 80034334. Time: 2.
void SetByte89_80041FE0(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 0x89, (uint8_t)G_ARG(1));
}

// 80042000 (p) -> the word at p + 0x10. Caller: 80057EE0. Time: 2.
void GetWord10_80042000(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x10));
}

// 80042008 (p) -> the byte at p + 0x14. Caller: 80057F08. Time: 2.
void GetByte14_80042008(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x14));
}

// 80043A38 (f1) -> 803F27E4: the 256 singles at 803F23E4 = f1 (stored as stfs stores,
// picking bits), in ascending order. r3 is left one past the end, 803F27E4, as the
// original's stepping leaves it. No float register is changed. Caller: 80042200.
// Time: 5, 34 for each of the eight passes of 32 stores, 1 (278).
void FillFloats803F23E4_80043A38(void) {
    g_charge(5);
    uint32_t bits = store_single_bits(g_fpr(1));
    uint32_t at = FLOATS_803F23E4;
    for (int pass = 0; pass < 8; pass++) {
        g_charge(34);
        for (int i = 0; i < 32; i++)
            g_write32(at + 4u * (uint32_t)i, bits);
        at += 0x80;
    }
    g_charge(1);
    G_RETURN(at);
}

// 80047BD4 (p, n) -> 1 or 0: s is the word at (the word at p + 4); k starts as the word
// at (the word at s + 0x14) + 0x1C and, when n (signed) is above 0, is replaced n times
// by the word at k (the n-th successor in a list linked through +0). The result is 1
// when the list at the word at s + 0x18C (linked through +0) has a node whose word at
// + 0xC equals k, else 0. Callers: 80047584, 801067EC, 80106820.
// Time: 6; when n is above 0, 4, then 9 for each eight steps and 2 after them when there
// were any, then (when n is not a multiple of 8) 2 and 2 for each remaining step; then
// 2, and for each node 2 + 3, plus 2 for a match or 1 to go on; at the end of the list
// 2 + 2.
// NOT LISTED in natives.def: every call in the recorded runs finds the list empty, so the
// search is not exercised (docs/NATIVE.md, "Paths the recorded runs never take").
void ListHasNodeWithC_80047BD4(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    g_charge(6);
    uint32_t s = g_read32(g_read32(p + 4));
    uint32_t k = g_read32(g_read32(s + 0x14) + 0x1C);
    if ((int32_t)n > 0) {
        g_charge(4);
        uint32_t eights = n >> 3, rest = n;
        if (eights != 0) {
            for (uint32_t i = 0; i < eights; i++) {
                g_charge(9);
                for (int j = 0; j < 8; j++)
                    k = g_read32(k);
            }
            g_charge(2);
            rest = n & 7;
        }
        if (rest != 0) {
            g_charge(2);
            for (uint32_t i = 0; i < rest; i++) {
                g_charge(2);
                k = g_read32(k);
            }
        }
    }
    g_charge(2);
    uint32_t node = g_read32(s + 0x18C);
    while (g_charge(2), node != 0) {
        g_charge(3);
        if (g_read32(node + 0xC) == k) {
            g_charge(2);
            G_RETURN(1);
            return;
        }
        g_charge(1);
        node = g_read32(node);
    }
    g_charge(2);
    G_RETURN(0);
}

// 80049560 (p, value): the word at p + 0x68 = value. r3 is left as it came. Callers:
// 8003DF7C, 80048C68. Time: 2.
void SetWord68_80049560(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x68, G_ARG(1));
}
