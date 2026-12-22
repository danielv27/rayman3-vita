// Small setters and copies of records of 801Axxxx-801Dxxxx: store a constant word (an
// address in .data) at +0 and fill the rest, copy a word, a word and a byte, or a
// 0x1C-byte record, and clear one. What the records are is not known. A constant
// address stored at +0 of a record, with the record's other fields set next to it, is
// the shape of a C++ constructor storing its class's table of virtual functions; that
// is a guess from the shape (no table here is read). Where a function stores several
// such addresses and offsets between parts of the record (801D1598), the same reading
// applies: objects with base parts whose tables and offsets are set up.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py --callers).
// The VOID functions do not write r3, so it is left as it came. Every function here has
// one path except InitWithParts_801D1598 (two). Time: what the generated code charges.
// Several functions are the same code as ones in record_setters_r5e.c (said where so).
#include "guest/guest.h"
#include "native.h"

enum {
    WORD_80237970 = 0x80237970,  // stored at +0 by 801AC72C
    WORD_803B58C8 = 0x803B58C8,  // stored at +0 by 801BF980
    WORD_80238B28 = 0x80238B28,  // stored at +0 by 801CFE14
    // stored by 801D1598:
    WORD_80238BE0 = 0x80238BE0,
    WORD_80238884 = 0x80238884,
    WORD_80238C18 = 0x80238C18,
    COPY_PAIR_80199064 = 0x80199064,  // (dst, src): the two words at src to dst (native)
    NOTHING_80199078 = 0x80199078,    // returns at once (native)
};

// (p, a, b): the word at a to p, then the byte at b to p + 4. 5 instructions. The same
// code as StoreWordAndByte_8019964C and _801CB188 (record_setters_r5e.c).
static void store_word_and_byte(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(5);
    g_write32(p, g_read32(a));
    g_write8(p + 4, g_read8(b));
}

// (p, q): the word at q to p, then the byte at q + 4 to p + 4. 5 instructions. The same
// code as CopyWordAndByte_80199660 and _801CB19C (record_setters_r5e.c).
static void copy_word_and_byte(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(5);
    g_write32(p, g_read32(q));
    g_write8(p + 4, g_read8(q + 4));
}

// (p, q): the word at q to p. 3 instructions.
static void copy_word(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(3);
    g_write32(p, g_read32(q));
}

// 801AC72C (p, a, b): 80237970 at p, then b at p + 4 and a at p + 8 (in that order; the
// arguments' order is swapped in the record). 6 instructions. Callers: 801A8354,
// 801AF25C, 801BCB94, 801C0858.
void InitWord80237970_801AC72C(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(6);
    g_write32(p, WORD_80237970);
    g_write32(p + 4, b);
    g_write32(p + 8, a);
}

// 801BEB48: store_word_and_byte. Caller: 801BEA30 (in 801BE120).
void StoreWordAndByte_801BEB48(void) { store_word_and_byte(); }

// 801BEB5C: copy_word_and_byte. Caller: 801BEA20 (in 801BE120).
void CopyWordAndByte_801BEB5C(void) { copy_word_and_byte(); }

// 801C9B64: store_word_and_byte. Callers: 801C9A84 (in 801C9698), 801CB078 (in 801CAC88).
void StoreWordAndByte_801C9B64(void) { store_word_and_byte(); }

// 801C9B78: copy_word_and_byte. Callers: 801C9A74 (in 801C9698), 801CB068 (in 801CAC88).
void CopyWordAndByte_801C9B78(void) { copy_word_and_byte(); }

// 801BF980 (p): 803B58C8 at p. 4 instructions. Caller: 801BF6F0 (in 801BF654).
void SetWord803B58C8_801BF980(void) {
    g_charge(4);
    g_write32(G_ARG(0), WORD_803B58C8);
}

// 801C6FE8 (p, value): value at p. 2 instructions. Callers: 801C62AC, 801C7170, 801CE5B0.
void StoreWord_801C6FE8(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 801CA0DC: copy_word. Callers: 801C98FC (in 801C9698), 801CAA80 (in 801CA9BC).
void CopyWord_801CA0DC(void) { copy_word(); }

// 801CA9A0: copy_word. Callers: 801CA598 (in 801CA56C), 801CAA28 (in 801CA9BC).
void CopyWord_801CA9A0(void) { copy_word(); }

// 801CA9AC (p, q): the word at (the word at q) to p. 4 instructions. Callers: 801CA5A4,
// 801CAA08, 801CAAF4.
void StoreDeref_801CA9AC(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(4);
    g_write32(p, g_read32(g_read32(q)));
}

// 801CFE14 (p): 80238B28 at p, then 0 at p + 4, p + 8 and p + 0xC. 8 instructions.
// Caller: 801CE868 (in 801CE854).
void InitWord80238B28_801CFE14(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    g_write32(p, WORD_80238B28);
    g_write32(p + 4, 0);
    g_write32(p + 8, 0);
    g_write32(p + 0xC, 0);
}

// 801CC7A0 (p, q) -> p: copies a 0x1C-byte record: CopyPair_80199064 (p, q) for the
// words at +0 and +4, then the words at +8, +0xC, +0x10, the byte at +0x14 and the word
// at +0x18, each read just before its write. The three bytes after +0x14 are not
// copied (padding, by the look of it). Returns p. Time: 8 before the call, 18 after.
// Callers: 801C98CC, 801C98E0 (in 801C9698), 801CA1B0, 801CA2CC, 801CA45C (in 801CA0E8),
// 801CAEC4, 801CAF68 (in 801CAC88), 801CB2C4, 801CB43C, 801CB65C (in 801CB1B0).
// The original's frame (docs/NATIVE.md, "The stack frame"): 0x10 bytes, the back chain,
// the return address, r31 and r30 saved at sp - 4 and sp - 8 and holding q and p during
// the call.
void CopyRecord1C_801CC7A0(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(8);
    uint32_t sp = g_gpr(1), saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, q);
    g_write32(sp - 8, saved30);
    g_set_gpr(30, p);
    g_set_gpr(1, sp - 0x10);
    g_call(COPY_PAIR_80199064);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_write32(p + 0x8, g_read32(q + 0x8));
    g_write32(p + 0xC, g_read32(q + 0xC));
    g_write32(p + 0x10, g_read32(q + 0x10));
    g_write8(p + 0x14, g_read8(q + 0x14));
    g_write32(p + 0x18, g_read32(q + 0x18));
    g_charge(18);
    G_RETURN(p);
}

// 801CC804 (p) -> p: calls Nothing_80199078 (p), then clears the record's words at +8,
// +0xC, +0x10, its byte at +0x14 and its word at +0x18 (the fields CopyRecord1C_801CC7A0
// copies after the first two words, which are left as they are). Returns p. Time: 6
// before the call, 13 after. Caller: 801CAE9C (in 801CAC88).
// Frame 0x10: the back chain, the return address, r31 saved at sp - 4 and holding p
// during the call.
void ClearRecord1C_801CC804(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, p);
    g_set_gpr(1, sp - 0x10);
    g_call(NOTHING_80199078);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_write32(p + 0x8, 0);
    g_write32(p + 0xC, 0);
    g_write32(p + 0x10, 0);
    g_write8(p + 0x14, 0);
    g_write32(p + 0x18, 0);
    g_charge(13);
    G_RETURN(p);
}

// 801D1598 (p, flag): sets up a record of at least 0x20 bytes with parts at +0xC and
// +0x14. When the low halfword of flag is not 0: +0x14 = p + 0xC, +0 = p + 0x14,
// +0xC = 80238BE0, +0x18 = 80238884; then through the word at +0x14 (read again before
// each store): its +0 = 80238898 and its +4 = (p + 0x1C) - that word. Then, on both
// paths: +4 = 80238C18; through the word at +0 (read again each time): its +4 =
// 80238C48; through the word at its +0: that +0 = 80238C34 and that +4 = (p + 0xC) -
// that word; the word at +0's +8 = (p + 0x14) - it; and +8 = 0. With flag 0 the word at
// +0 is whatever the caller left (the first block does not run). The order of all reads
// and writes is the original's. Reading the flag as "this is the most derived object"
// (set up the shared parts only then) is a guess from the shape. Time: 2 for the test,
// 17 for the first block, 22 for the rest: 24 with flag 0, 41 otherwise. Callers:
// 80195068, 801C991C, 801CACAC, 801CB9B4.
void InitWithParts_801D1598(void) {
    uint32_t p = G_ARG(0);
    bool full = (uint16_t)G_ARG(1) != 0;
    if (full) {
        g_write32(p + 0x14, p + 0xC);
        g_write32(p + 0, p + 0x14);
        g_write32(p + 0xC, WORD_80238BE0);
        g_write32(p + 0x18, WORD_80238884);
        g_write32(g_read32(p + 0x14), WORD_80238884 + 0x14);
        uint32_t part = g_read32(p + 0x14);
        g_write32(part + 4, (p + 0x1C) - part);
    }
    g_write32(p + 4, WORD_80238C18);
    g_write32(g_read32(p) + 4, WORD_80238C18 + 0x30);
    g_write32(g_read32(g_read32(p)), WORD_80238C18 + 0x1C);
    uint32_t inner = g_read32(g_read32(p));
    g_write32(inner + 4, (p + 0xC) - inner);
    uint32_t outer = g_read32(p);
    g_write32(outer + 8, (p + 0x14) - outer);
    g_write32(p + 8, 0);
    g_charge(full ? 41 : 24);
}
