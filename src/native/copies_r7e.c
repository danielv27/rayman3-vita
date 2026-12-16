// Small copies and setters of records of 801ABxxx-801D9xxx, and one keyed store into a
// table of 0x10-byte entries (801D84C4). What the records are is not known; several of
// these functions are the same code at different addresses (the compiler emits one
// copy per class), said where so.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py --callers);
// 801D4628 has none (it is reached through a pointer). None of these writes r3, so all
// are VOID and leave r3 as it came. Every function has one path except 801D84C4.
// Time: what the generated code charges.
#include "guest/guest.h"
#include "native.h"

enum {
    ENTRY_COUNT_805D9938 = 0x805D9938,  // number of entries of the table below (.sbss)
    TABLE_803B6290 = 0x803B6290,        // entries of 0x10 bytes: key at +0, set +4, +0xC
};

// (p, q): the word at q to p. 3 instructions.
static void copy_word(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(3);
    g_write32(p, g_read32(q));
}

// 801AB09C (p, q): copies two words and a byte (+0, +4, +8) from q to p, in that order.
// 7 instructions. Callers: 801AB74C, 801AB880, 801AB99C, 801ABB2C, 801AD25C, 801AD480,
// 801AD4FC, 801AD548.
void CopyTwoWordsAndByte_801AB09C(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(7);
    g_write32(p, g_read32(q));
    g_write32(p + 4, g_read32(q + 4));
    g_write8(p + 8, g_read8(q + 8));
}

// 801AB790 (p, a, b): the word at a to p, then the byte at b to p + 4. 5 instructions.
// The same code as StoreWordAndByte_801BEB48 (record_setters_r6e.c). Caller: 801AB778.
void StoreWordAndByte_801AB790(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(5);
    g_write32(p, g_read32(a));
    g_write8(p + 4, g_read8(b));
}

// 801AB7A4 (p, q): the word at q to p, then the byte at q + 4 to p + 4. 5 instructions.
// The same code as CopyWordAndByte_801BEB5C (record_setters_r6e.c). Caller: 801AB768.
void CopyWordAndByte_801AB7A4(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(5);
    g_write32(p, g_read32(q));
    g_write8(p + 4, g_read8(q + 4));
}

// 801BF2DC: copy_word. Callers: 801BF084, 801BF598.
void CopyWord_801BF2DC(void) { copy_word(); }

// 801C7B0C: copy_word. Callers: 801C5960, 801C5C2C, 801C81D8.
void CopyWord_801C7B0C(void) { copy_word(); }

// 801C7B18: copy_word. Callers: 801C5950, 801C5C1C, 801C717C, 801C81C8.
void CopyWord_801C7B18(void) { copy_word(); }

// 801CDEFC: copy_word. Callers: 801CD8B4, 801CDB54.
void CopyWord_801CDEFC(void) { copy_word(); }

// 801D30A8 (p, v): the low byte of v to p + 0x20. 2 instructions. Caller: 801C13C4.
void SetByte20_801D30A8(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(2);
    g_write8(p + 0x20, (uint8_t)v);
}

// 801D4628 (p, a, b): a to p + 0x24, then b to p + 4. 3 instructions. No direct caller
// (called through a pointer).
void SetWords24And4_801D4628(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(3);
    g_write32(p + 0x24, a);
    g_write32(p + 4, b);
}

// 801D84C4 (a, key, c): looks for the first entry of the table at 803B6290 whose word at
// +0 equals key (unsigned compare), over as many entries as the word at 805D9938 says;
// on a match stores a at the entry's +4 and c at its +0xC, in that order. No match, or
// no entries: nothing is written. Time: 8 on entry (the `mtctr` counts 2); per entry 3
// for the test, then 7 on a match, or 3 to go on; 1 when the count runs out. So 8 with
// no entries, 18 + 6i on a match at entry i, 9 + 6n with no match among n.
// Callers: 801D39B4, 801D3A50 (both in 801D391C).
void SetTableEntryByKey_801D84C4(void) {
    uint32_t a = G_ARG(0), key = G_ARG(1), c = G_ARG(2);
    uint32_t n = g_read32(ENTRY_COUNT_805D9938);
    unsigned charge = 8;
    if (n == 0) {
        g_charge(charge);
        return;
    }
    for (uint32_t i = 0; i < n; i++) {
        uint32_t entry = TABLE_803B6290 + i * 0x10;
        charge += 3;
        if (key == g_read32(entry)) {
            g_charge(charge + 7);
            g_write32(entry + 4, a);
            g_write32(entry + 0xC, c);
            return;
        }
        charge += 3;
    }
    g_charge(charge + 1);
}
