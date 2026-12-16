// Small readers: a word or byte of a structure, a bit of a flag byte, a global, a
// constant. One path each; the time is the original's instruction count.
//
// What the structures are is not known for any of them; the names say what is read.
#include "guest/guest.h"
#include "native.h"

enum {
    WORD_803E8204 = 0x803E8204,  // a word (.data), +0x5F8 of 803E7C0C
    BYTE_805D877F = 0x805D877F,  // a byte (small data, r13 - 0x6801)
};

// 80030EC0 (p) -> the word at p + 0xC. Caller (only): 80038334. Time: 2.
void GetWord0C_80030EC0(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0xC));
}

// 80030F5C () -> the word at 803E8204. Callers (all direct): 80030F0C, 80030FBC,
// 80031048, 80031088, 80038324. Time: 4.
void Global803E8204_80030F5C(void) {
    g_charge(4);
    G_RETURN(g_read32(WORD_803E8204));
}

// 800311F8 (p) -> bit 0x10 of the byte at (the word at p + 4) + 0x29, as 0 or 1.
// 13 direct callers, the first 800352BC. Time: 4.
void Field4Byte29Bit4_800311F8(void) {
    uint32_t q = g_read32(G_ARG(0) + 4);
    g_charge(4);
    G_RETURN((g_read8(q + 0x29) >> 4) & 1);
}

// 80040920 (p) -> the word at p + 0x10. Callers (all direct): 80046D54, 8011E204.
// Time: 2.
void GetWord10_80040920(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x10));
}

// 80041FF8 (p) -> the word at p + 0xC. Caller (only): 80042034. Time: 2.
void GetWord0C_80041FF8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0xC));
}

// 80049F18 (p) -> the byte at p + 0x42 masked with 2 (0 or 2). Callers (all direct):
// 80035270, 800352D4, 800355D4, 80106460. Time: 3.
void Byte42Bit1_80049F18(void) {
    g_charge(3);
    G_RETURN(g_read8(G_ARG(0) + 0x42) & 2);
}

// 80049F24 (p) -> the byte at p + 0x42 masked with 4 (0 or 4). Callers (all direct):
// 800352AC, 80035310, 800355E4, 80106470. Time: 3.
void Byte42Bit2_80049F24(void) {
    g_charge(3);
    G_RETURN(g_read8(G_ARG(0) + 0x42) & 4);
}

// 8005A71C (a, b) -> the byte at +6 of the record of the 20-byte entry that a and b
// select, as the readers in chain_reads_r6a.c (8005A6C4 and its neighbours) find it:
// p the word at b + 4, h the halfword at a + 4 (unsigned), the entry at
// (((word at p) + 0x14) + 0x28) + 0xC (each a word read) + h * 0x14, the record the word
// at entry + 4. It belongs with those; it is here because files are not shared between
// batches. Caller (only): 8005A824. Time: 13 (11 instructions, `mulli` counting 3).
void EntryRecordByte6_8005A71C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t p = g_read32(b + 4);
    uint32_t h = g_read16(a + 4);
    uint32_t q = g_read32(p);
    q = g_read32(q + 0x14);
    q = g_read32(q + 0x28);
    q = g_read32(q + 0xC);
    uint32_t record = g_read32(q + h * 0x14 + 4);
    g_charge(13);
    G_RETURN(g_read8(record + 6));
}

// 8005E9D8 () -> the byte at 805D877F. 12 direct callers, the first 800326F4. Time: 2.
void Global805D877F_8005E9D8(void) {
    g_charge(2);
    G_RETURN(g_read8(BYTE_805D877F));
}

// 8005E9F0 () -> 1. Callers (all direct): 8004D3E0, 80137710, 80137C60, 80139390.
// Time: 2.
void ReturnOne_8005E9F0(void) {
    g_charge(2);
    G_RETURN(1);
}
