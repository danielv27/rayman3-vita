// Round 10 batch b: functions of 80035FC4-80049CA4 that call no other game function.
// What the structures and their fields are is not known unless a comment says so; the
// names say what is read and written.
//
// Time: each block as the generated code charges it (tools/blocks.py). Callers named
// are every direct `bl` site in the binary (tools/blocks.py --callers).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STATE_803E7C0C = 0x803E7C0C,     // a large structure of globals (as in other files)
    LIST_HEAD_803E81F8 = 0x803E81F8, // its word at +0x5EC: the first node of a list
    WORDS_803E7BD8 = 0x803E7BD8,     // nine words
    RECORD_803E9764 = 0x803E9764,    // a record whose +0x68..+0x73 are set from globals
    WORD_TABLE_803F0B08 = 0x803F0B08, // a table of words, indexed by r4
    DEFAULT_THREE_WORDS_801F4F00 = 0x801F4F00, // three words (read-only data)
    BYTE_805D921C = 0x805D921C,      // r13 - 0x5D64
    BYTE_805D71C8 = 0x805D71C8,      // r13 - 0x7DB8
    WORD_805D88A8 = 0x805D88A8,      // r13 - 0x66D8
    WORD_805D88AC = 0x805D88AC,      // r13 - 0x66D4
    FLOAT_805D9414 = 0x805D9414,     // r13 - 0x5B6C
    FLOAT_805D9418 = 0x805D9418,     // r13 - 0x5B68
    ZERO_805DA1D8 = 0x805DA1D8,      // the single 0.0 (.sdata2, r2 - 0x7808)
    F255_805DA208 = 0x805DA208,      // the single 255.0 (r2 - 0x77D8)
    CODE_8007D714 = 0x8007D714,      // two code addresses stored by 8003AF4C
    CODE_8007E9D8 = 0x8007E9D8,
};

// lfs: a single's bits widened to double exactly; a NaN keeps its payload (a
// signalling one stays signalling). As load_single in small_fields_r8f.c.
static double widen_single(uint32_t bits) {
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

// 80035FC4 (kind): walks the list whose first node is the word at 803E81F8 (next at
// +0, previous at +4, owner at +8) and takes out every node whose byte at +0x4C equals
// the low byte of kind: its neighbours are linked to each other (the next node's +4 =
// its +4, the previous node's +0 = its +0, each only when not 0); when it has an owner,
// the owner's count at +8 goes down by one, the owner's word at +0 (first) becomes its
// next when it was this node and the owner's +4 (last) its previous when it was this
// node; then its +0, +4 and +8 are cleared. The next node is read before a node is
// taken out. That +8 is an owning list with first, last and count is a reading of the
// code; what the kinds are is not known. r3 is left as the original leaves it: the
// argument when no node matched, else the last word it loaded into r3 (declared INT).
// Caller: 8003C6A8 (in 8003C624).
// Time: 5, then 2 when the list is not empty (1 when empty), 2; per node 2 (the test)
// and 3, then for a match 3 (+2 with a next) + 3 (+2 with a previous) + 3, with an
// owner 7 (+2 when it was first) + 4 (+2 when it was last), and 4; then 3 and 2 (or 1
// at the end of the list). 2 for the last test and 1 for the return.
void TakeOutNodesOfKind_80035FC4(void) {
    uint32_t r3 = G_ARG(0);
    uint32_t kind = r3 & 0xFF;
    g_charge(5);
    uint32_t node = g_read32(LIST_HEAD_803E81F8), next;
    if (node != 0) {
        g_charge(2);
        next = g_read32(node);
    } else {
        g_charge(1);
        next = 0;
    }
    g_charge(2);
    while (g_charge(2), node != 0) {
        g_charge(3);
        if (g_read8(node + 0x4C) == kind) {
            g_charge(3);
            r3 = g_read32(node);
            if (r3 != 0) {
                g_charge(2);
                g_write32(r3 + 4, g_read32(node + 4));
            }
            g_charge(3);
            r3 = g_read32(node + 4);
            if (r3 != 0) {
                g_charge(2);
                g_write32(r3, g_read32(node));
            }
            g_charge(3);
            uint32_t owner = g_read32(node + 8);
            if (owner != 0) {
                g_charge(7);
                g_write32(owner + 8, g_read32(owner + 8) - 1);
                r3 = g_read32(node + 8);
                if (g_read32(r3) == node) {
                    g_charge(2);
                    g_write32(r3, g_read32(node));
                }
                g_charge(4);
                r3 = g_read32(node + 8);
                if (g_read32(r3 + 4) == node) {
                    g_charge(2);
                    g_write32(r3 + 4, g_read32(node + 4));
                }
            }
            g_charge(4);
            g_write32(node, 0);
            g_write32(node + 4, 0);
            g_write32(node + 8, 0);
        }
        g_charge(3);
        node = next;
        if (next != 0) {
            g_charge(2);
            next = g_read32(next);
        } else {
            g_charge(1);
            next = 0;
        }
    }
    g_charge(1);
    G_RETURN(r3);
}

// 8003881C (p, a, b, c): the byte at p + 0x10 = c | (a << 4 & 0xFF0) | b * 0x30, its low
// eight bits (three small fields packed into one byte: a guess from the shifts). r3 is
// left as it came. Caller: 800389B4 (in 8003894C). Time: 8 (mulli counts 3).
void PackByte10_8003881C(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    g_charge(8);
    uint32_t value = (c | ((a << 4) & 0xFF0u)) | (b * 0x30u);
    g_write8(p + 0x10, (uint8_t)value);
}

// 8003AA78 () -> the word at 805D88A8: copies globals into the record at 803E9764: the
// singles at 805D9414 and 805D9418 to +0x68 and +0x6C (bit copies), then the low bytes
// of the words at 805D921C, 805D71C8, 805D88A8 and 805D88AC to +0x70..+0x73. All six
// are read before anything is written, in that order. r3 is left at the word at
// 805D88A8 (declared INT). Float registers: f1 = the single at 805D9414, f0 = the
// single at 805D9418 (both halves, as lfs leaves them); nothing else changed.
// Caller: 800396D4 (in 80039688). Time: 15.
void CopyGlobalsToRecord9764_8003AA78(void) {
    g_charge(15);
    uint32_t b0 = g_read32(BYTE_805D921C);
    uint32_t b1 = g_read32(BYTE_805D71C8);
    uint32_t b2 = g_read32(WORD_805D88A8);
    uint32_t b3 = g_read32(WORD_805D88AC);
    uint32_t bits1 = g_read32(FLOAT_805D9414);
    uint32_t bits0 = g_read32(FLOAT_805D9418);
    g_write32(RECORD_803E9764 + 0x68, bits1);
    g_write32(RECORD_803E9764 + 0x6C, bits0);
    g_write8(RECORD_803E9764 + 0x70, (uint8_t)b0);
    g_write8(RECORD_803E9764 + 0x71, (uint8_t)b1);
    g_write8(RECORD_803E9764 + 0x72, (uint8_t)b2);
    g_write8(RECORD_803E9764 + 0x73, (uint8_t)b3);
    g_set_fpr_single(1, widen_single(bits1));
    g_set_fpr_single(0, widen_single(bits0));
    G_RETURN(b2);
}

// 8003AE0C (p, v) -> the word at p + 4: the byte at (the word at p + 4) + 0x34 = v.
// r3 is left at that word (declared INT). Caller: 8011D938 (in 8011D89C). Time: 3.
void SetByte34OfWord4_8003AE0C(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(3);
    uint32_t q = g_read32(p + 4);
    g_write8(q + 0x34, (uint8_t)v);
    G_RETURN(q);
}

// 8003AF4C (p): the word at p = 8007D714 and the word at p + 4 = 8007E9D8, two code
// addresses (a pair of handlers, by the look of it; what they do is not read here). r3
// is left as it came. Caller: 8003C444 (in 8003C160). Time: 7.
void SetHandlerPair_8003AF4C(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    g_write32(p, CODE_8007D714);
    g_write32(p + 4, CODE_8007E9D8);
}

// 8003DDCC (v, i): the word at 803F0B08 + 4 * i = v (i not checked; the multiply wraps
// at 32 bits). r3 is left as it came. Callers: 8003BB74 (in 8003BA34), 8003C418 (in
// 8003C160), 800F02BC (in 800F026C). Time: 5.
void SetWordTable0B08_8003DDCC(void) {
    uint32_t v = G_ARG(0), i = G_ARG(1);
    g_charge(5);
    g_write32(WORD_TABLE_803F0B08 + (i << 2), v);
}

// 80040934 () -> 803E7BD8: clears the nine words at 803E7BD8..803E7BF8, in order. r3 is
// left at 803E7BD8 (declared INT). Caller: 8003BFE4 (in 8003BDE4). Time: 12.
void ClearNineWords7BD8_80040934(void) {
    g_charge(12);
    for (uint32_t i = 0; i < 9; i++)
        g_write32(WORDS_803E7BD8 + 4 * i, 0);
    G_RETURN(WORDS_803E7BD8);
}

// 80049568 (p): sets the ten 0x14-byte records at p + 0x180..p + 0x247 to: +0 and +4
// the word 0, +8 the single 0.0 and +0xC the single 255.0 (bits copied from the
// constants at 805DA1D8 and 805DA208), +0x10 the byte 0, record by record; then the
// halfword at p + 0x248 = 0. The count is (0xC8 + 0x13) / 0x14 = 10 by an unsigned
// divide, done eight records at a time and then the rest; nothing is set (only the
// halfword) when p + 0x180 is not below p + 0x248 unsigned, which wraps only for p at
// the top of the address space. A value and an alpha of 255 per record perhaps (a
// guess). r3 is left as it came. Float registers: f1 = 0.0 and f0 = 255.0 (both
// halves, as lfs leaves them). Callers: 80048654 (in 800483E0), 80048908 (in
// 80048860). Time: 50 (the divide counts 40); then, with the records, 4, 42 per pass
// of eight, 2, and 2 + 7 per record of the rest; 3 at the end. 117 for any p in RAM.
void ClearRecords180_80049568(void) {
    uint32_t p = G_ARG(0);
    uint32_t at = p + 0x180, end = at + 0xC8;
    g_charge(50);
    uint32_t zero_bits = g_read32(ZERO_805DA1D8);
    uint32_t full_bits = g_read32(F255_805DA208);
    g_set_fpr_single(1, widen_single(zero_bits));
    g_set_fpr_single(0, widen_single(full_bits));
    uint32_t count = ((end + 0x13) - at) / 0x14;
    if (at < end) {
        g_charge(4);
        uint32_t eights = count >> 3, rest = count;
        if (eights != 0) {
            for (uint32_t pass = 0; pass < eights; pass++) {
                g_charge(42);
                for (uint32_t r = 0; r < 8; r++, at += 0x14) {
                    g_write32(at, 0);
                    g_write32(at + 4, 0);
                    g_write32(at + 8, zero_bits);
                    g_write32(at + 0xC, full_bits);
                    g_write8(at + 0x10, 0);
                }
            }
            g_charge(2);
            rest = count & 7;
        }
        if (rest != 0) {
            g_charge(2);
            for (uint32_t r = 0; r < rest; r++, at += 0x14) {
                g_charge(7);
                g_write32(at, 0);
                g_write32(at + 4, 0);
                g_write32(at + 8, zero_bits);
                g_write32(at + 0xC, full_bits);
                g_write8(at + 0x10, 0);
            }
        }
    }
    g_charge(3);
    g_write16(p + 0x248, 0);
}

// 80049CA4 (out, base, index): copies three words to out: from base + 0x4C + 12 * index
// when index (the low halfword of r5, signed) is 0 or 1, else the three words at
// 801F4F00 (a default, perhaps a zero vector: not read here). As the original does, the
// default is first copied to a temporary in this function's stack frame (r1 - 0x20 + 8)
// on every call and read from there; the words at the source are read two, then one,
// each pair before its writes. r3 is left as it came. Caller: 8010E404 (in 8010E2B0).
// Time: 23 for a negative index, 26 for 2 and up, 33 for 0 and 1 (mulli counts 3).
void CopyVecByIndexOrDefault_80049CA4(void) {
    uint32_t out = G_ARG(0), base = G_ARG(1);
    int32_t index = (int16_t)G_ARG(2);
    uint32_t temp = g_gpr(1) - 0x20 + 8;
    uint32_t w0 = g_read32(DEFAULT_THREE_WORDS_801F4F00);
    uint32_t w1 = g_read32(DEFAULT_THREE_WORDS_801F4F00 + 4);
    uint32_t w2 = g_read32(DEFAULT_THREE_WORDS_801F4F00 + 8);
    g_write32(temp, w0);
    g_write32(temp + 4, w1);
    g_write32(temp + 8, w2);
    g_charge(12);
    uint32_t from;
    if (index < 0) {
        g_charge(2 + 1);
        from = temp;
    } else if (g_charge(3), index >= 2) {
        g_charge(2 + 1);
        from = temp;
    } else {
        g_charge(1 + 2 + 7);
        from = base + (uint32_t)(index * 12) + 0x4C;
    }
    g_charge(8);
    uint32_t a = g_read32(from), b = g_read32(from + 4);
    g_write32(out, a);
    g_write32(out + 4, b);
    g_write32(out + 8, g_read32(from + 8));
}
