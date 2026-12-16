// Small functions of 801A6448-801D92FC that call nothing: copies of a word (and of a
// byte, or of a word behind a pointer), setters of one word or of seven, getters of a
// word or of a word plus 4, a constant address, a lazily cleared static byte, and a step
// of a counter that skips one record. What the records are is not known unless a comment
// says so; the names say what is read and written.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers). r3 is left alone by every VOID function here, as the original leaves it.
// No function here makes a stack frame. Time: each block as the generated code charges
// it.
#include "guest/guest.h"
#include "native.h"

enum {
    PAIR_805D9730 = 0x805D9730,    // two words (.sbss, r13-relative) compared with a record's +4, +8
    GUARD_805D9830 = 0x805D9830,   // byte (.sbss): set to 1 once 805D9834 has been cleared
    BYTE_805D9834 = 0x805D9834,    // byte (.sbss) whose address 801AC6B8 returns
    BSS_803B5E54 = 0x803B5E54,     // an address in .bss, returned by 801BF974
};

// 801A6448 (dst, wsrc, bsrc): the word at dst = the word at wsrc, then the byte at
// dst + 4 = the byte at bsrc (read after the word is written). Caller: 801A6424 (in
// 801A63E0). Time: 5.
void CopyWordAndByte_801A6448(void) {
    uint32_t dst = G_ARG(0), wsrc = G_ARG(1), bsrc = G_ARG(2);
    g_charge(5);
    g_write32(dst, g_read32(wsrc));
    g_write8(dst + 4, g_read8(bsrc));
}

// 801A645C (dst, src): the word at dst = the word at src, then the byte at dst + 4 = the
// byte at src + 4 (read after the word is written). Caller: 801A6414 (in 801A63E0).
// Time: 5.
void CopyWordAndByte4_801A645C(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(src + 4));
}

// 801A7534 (it, src): the word at it = the word at src (a record's address). Then,
// unless the record's words at +4 and +8 equal the two words at 805D9730 and 805D9734
// (unsigned compares; for +4 the global is read first, for +8 the record's word), the word
// at the record's +0 grows by 1. A count of records that are not one particular record,
// by the look of it; what the pair at 805D9730 names is not known. Callers: 801A651C,
// 801A6634, 801A67C0 (all in 801A6470). Time: 14 if +4 differs, 19 if +4 is equal and
// +8 differs, 16 if both are equal (no increment).
void StoreAndCountUnlessPair_801A7534(void) {
    uint32_t it = G_ARG(0), src = G_ARG(1);
    g_charge(8);
    g_write32(it, g_read32(src));
    uint32_t rec = g_read32(it);
    uint32_t first = g_read32(PAIR_805D9730);
    bool same = false;
    if (first == g_read32(rec + 4)) {
        g_charge(5);
        uint32_t at8 = g_read32(rec + 8);
        uint32_t second = g_read32(PAIR_805D9730 + 4);
        if (second == at8) {
            g_charge(1);
            same = true;
        }
    }
    g_charge(2);
    if (same)
        return;
    g_charge(4);
    g_write32(rec, g_read32(rec) + 1);
}

// 801AC6B8 () -> 805D9834. On the first call (the signed byte at 805D9830 is 0) the byte
// at 805D9834 is set to 0 and then the byte at 805D9830 to 1: a static byte cleared once,
// guarded by a flag, as a compiler does for a function-local static. Caller: 801946D4
// (in 8019468C). Time: 9 on the first call, 5 after.
void LazyByte805D9834_801AC6B8(void) {
    g_charge(3);
    if ((int8_t)g_read8(GUARD_805D9830) == 0) {
        g_charge(4);
        g_write8(BYTE_805D9834, 0);
        g_write8(GUARD_805D9830, 1);
    }
    g_charge(2);
    G_RETURN(BYTE_805D9834);
}

// 801ACD84 (p) -> the word at p. Callers: 801AC9C8, 801AC9DC, 801ACB20, 801ACB34,
// 801ACCE4, 801ACCF8 (in 801AC890), 801ADD18 (in 801ADC08). Time: 2.
void GetWord_801ACD84(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801ACD98 (pp) -> (the word at pp) + 4. Callers: 801AC9AC, 801ACB04, 801ACCC8 (in
// 801AC890), 801ADCD8 (in 801ADC08). Time: 3.
void ReadWordPlus4_801ACD98(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801B49F0 (p, value): the word at p = value. Caller: 801B49B8 (in 801B494C). Time: 2.
void SetWord_801B49F0(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 801B4D78 (dst, src): the word at dst = the word at src. Callers: 801B4978 (in
// 801B494C), 801B4EE0 (in 801B4E74). Time: 3.
void CopyWord_801B4D78(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801B4D84 (dst, pp): the word at dst = the word at (the word at pp). Callers: 801B4984
// (in 801B494C), 801B4EC0, 801B4FAC (in 801B4E74). Time: 4.
void CopyWordBehind_801B4D84(void) {
    uint32_t dst = G_ARG(0), pp = G_ARG(1);
    g_charge(4);
    uint32_t p = g_read32(pp);
    g_write32(dst, g_read32(p));
}

// 801BD1C4 (dst, src): the word at dst = the word at src. Callers: 801BD0E8 (in
// 801BD024), 801BDB18 (in 801BD95C). Time: 3.
void CopyWord_801BD1C4(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801BD318 (p) -> the word at p + 8. Callers: 801BD05C (in 801BD024), 801BDA8C (in
// 801BD95C). Time: 2.
void GetField08_801BD318(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 801BF974 () -> 803B5E54, an address in .bss (what is there is not known). Callers:
// 801AA7EC (in 801AA778), 801AA9E8 (in 801AA998). Time: 3.
void Address803B5E54_801BF974(void) {
    g_charge(3);
    G_RETURN(BSS_803B5E54);
}

// 801C7270 (p) -> the word at p. Caller: 801C71F0 (in 801C70A0). Time: 2.
void GetWord_801C7270(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801C7300 (dst, pp): the word at dst = the word at (the word at pp). Callers: 801C7190
// (in 801C70A0), 801C8950 (in 801C8918), 801D0C20 (in 801D0BF8). Time: 4.
void CopyWordBehind_801C7300(void) {
    uint32_t dst = G_ARG(0), pp = G_ARG(1);
    g_charge(4);
    uint32_t p = g_read32(pp);
    g_write32(dst, g_read32(p));
}

// 801C74C4 (p) -> the word at p. Callers: 801C70CC (in 801C70A0), 801C896C (in
// 801C8918). Time: 2.
void GetWord_801C74C4(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801C74CC (pp) -> (the word at pp) + 4. Caller: 801C70C0 (in 801C70A0). Time: 3.
void ReadWordPlus4_801C74CC(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801C77B0 (p) -> the word at p. Caller: 801C7730 (in 801C75E0). Time: 2.
void GetWord_801C77B0(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801C7850 (dst, src): the word at dst = the word at src. Caller: 801C76BC (in
// 801C75E0). Time: 3.
void CopyWord_801C7850(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801C785C (p, value): the word at p = value. Callers: 801C76B0 (in 801C75E0), 801CCF8C
// (in 801CCF60), 801CD0A8 (in 801CD04C), 801CD228, 801CD378 (in 801CD1A8). Time: 2.
void SetWord_801C785C(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 801C79EC (p) -> the word at p. Callers: 801C760C (in 801C75E0), 801C8E3C (in
// 801C8DE8), 801CE354 (in 801CE31C), 801CE474 (in 801CE43C). Time: 2.
void GetWord_801C79EC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801C79F4 (pp) -> (the word at pp) + 4. Caller: 801C7600 (in 801C75E0). Time: 3.
void ReadWordPlus4_801C79F4(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801D0C98 (p, a, b, c, d, e, f, g): the words at p + 0, 4, 8, 0xC, 0x10, 0x14, 0x18 =
// a, b, e, f, g, c, d (r4, r5, r8, r9, r10, r6, r7), in that order. Caller: 801946B8
// (in 8019468C). Time: 8.
void SetSevenWords_801D0C98(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    g_write32(p, G_ARG(1));
    g_write32(p + 4, G_ARG(2));
    g_write32(p + 8, G_ARG(5));
    g_write32(p + 0xC, G_ARG(6));
    g_write32(p + 0x10, G_ARG(7));
    g_write32(p + 0x14, G_ARG(3));
    g_write32(p + 0x18, G_ARG(4));
}

// 801D92FC: the same as 801D0C98 (seven words from r4, r5, r8, r9, r10, r6, r7 at p + 0
// to 0x18, in that order). Caller: 801D0C7C (in 801D0C4C). Time: 8.
void SetSevenWords_801D92FC(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    g_write32(p, G_ARG(1));
    g_write32(p + 4, G_ARG(2));
    g_write32(p + 8, G_ARG(5));
    g_write32(p + 0xC, G_ARG(6));
    g_write32(p + 0x10, G_ARG(7));
    g_write32(p + 0x14, G_ARG(3));
    g_write32(p + 0x18, G_ARG(4));
}
