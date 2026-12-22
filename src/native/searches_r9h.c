// Functions of 801AA004-801D82A8 with more than one path: a list search that marks the
// node found, the count of a range of words, a search of a table of 8-byte entries for
// the first key above a value, a search of a fixed table that fills the entry found, and
// one that copies a word and calls a native copy for the rest. None uses a float register.
//
// Time: each block as the generated code charges it (tools/blocks.py); none of these
// loops is moved into a loop helper. For the one with a call (docs/NATIVE.md, "A function
// that calls other functions"), its own blocks only: the block with the call is charged
// before it and the callee passes its own time. It builds the original's stack frame
// around its call (since round 12; docs/NATIVE.md, "The stack frame"). Callers named are all the direct `bl` sites in the binary
// (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

enum {
    COPY_TWO_WORDS_AND_BYTE_801AB09C = 0x801AB09C,  // (dst, src): 2 words and a byte
    COUNT_805D993C = 0x805D993C,                    // .sbss, r13 - 0x5644: entries in use
    TABLE_803B6690 = 0x803B6690,                    // entries of 0x24 bytes (.bss)
};

// 801AA004 (owner, key) -> node: walks the list whose first node is the word at
// owner + 0x28, each node linking to the next through its word at +0x18, to the first
// node whose word at +0 equals key; stores the byte 1 at node + 0xE and returns node.
// When no node matches (or the list is empty) the byte is stored at 0 + 0xE, outside
// RAM, and 0 is returned, as the original does (a logged access; docs/NATIVE.md, "Known
// limits"). Field28ByteEIsZero_801AA1C0 reads the same list's byte at +0xE: a flag set
// on one member found by key (a guess). Caller: 801A6970 (in 801A68AC).
// Time: 2, then 2 for each test of a node pointer, 3 for each node's key test, 1 to step
// on: 10 + 6k when the node at index k matches, 7 + 6m when the m nodes all fail.
void List28_MarkByteE_801AA004(void) {
    uint32_t owner = G_ARG(0), key = G_ARG(1);
    g_charge(2);
    uint32_t node = g_read32(owner + 0x28);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(3);
        if (g_read32(node) == key)
            break;
        g_charge(1);
        node = g_read32(node + 0x18);
    }
    g_charge(3);
    g_write8(node + 0xE, 1);
    G_RETURN(node);
}

// 801AD4D8 (dst, src) -> dst: the word at src to dst, then CopyTwoWordsAndByte_801AB09C
// (dst + 4, src + 4) copies the next two words and the byte after them. r3 comes back as
// dst. Caller: 801AD41C (in 801AD290). Time: 10 before the call, 7 after.
// Frame 0x10 bytes (since round 12): r31 saved at +0xC and = dst during the call.
void CopyWordThenRecord_801AD4D8(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x10, saved31 = g_gpr(31);
    g_charge(10);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, dst);
    g_set_gpr(1, frame);
    g_write32(dst, g_read32(src));
    g_set_gpr(3, dst + 4);
    g_set_gpr(4, src + 4);
    g_call(COPY_TWO_WORDS_AND_BYTE_801AB09C);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(dst);
}

// 801CC424 (p) -> 0 when the word at p + 4 is 0; otherwise (the word at p + 8 minus the
// word at p + 4) / 4, the difference taken as signed and the quotient rounded towards 0
// (the original's shift with carry). A begin and an end pointer to an array of words, and
// the result its length, is the obvious reading (a guess). Callers: 801CBF34, 801CBF44,
// 801CBF58, 801CBFF8 (all in 801CBEEC). Time: 5 for a null begin, 8 otherwise.
void WordRangeCount04_801CC424(void) {
    uint32_t p = G_ARG(0);
    g_charge(3);
    uint32_t begin = g_read32(p + 4);
    if (begin == 0) {
        g_charge(2);
        G_RETURN(0);
        return;
    }
    g_charge(5);
    int32_t difference = (int32_t)(g_read32(p + 8) - begin);
    G_RETURN((uint32_t)(difference / 4));
}

// 801CD480 (p, key, strict) -> the first of the count (the word at p + 0xC) 8-byte
// entries that the word at p + 0x10 points to whose first word is above key (unsigned;
// when the low byte of strict is not 0) or not below it (when it is 0): that first
// word. -1 when there is none or the count is 0. The entries' pointer is read again for
// each entry and the word again for the result, as the original does. The entries'
// second words are not read: entries sorted by a key, searched for the first above a
// value, is a guess. Caller: 801C50C4 (in 801C4D90).
// Time: 2 + 7, then 4 for each entry tested and 3 more for each that fails; 3 for the
// one found; at the end 3 (strict) or 2. So 16 + 7k when the entry at index k is
// returned, 11 for a count of 0, 12 + 7n (strict) or 11 + 7n when n entries all fail.
void EntriesFirstKeyAbove_801CD480(void) {
    uint32_t p = G_ARG(0), key = G_ARG(1);
    int strict = (G_ARG(2) & 0xFF) != 0;
    g_charge(2 + 7);
    uint32_t count = g_read32(p + 0xC);
    if (count != 0) {
        for (uint32_t i = 0; i != count; i++) {
            g_charge(4);
            uint32_t entries = g_read32(p + 0x10);
            uint32_t word = g_read32(entries + i * 8);
            if (strict ? word > key : word >= key) {
                g_charge(3);
                G_RETURN(g_read32(entries + i * 8));
                return;
            }
            g_charge(3);
        }
        if (strict)
            g_charge(1);
    }
    g_charge(2);
    G_RETURN(0xFFFFFFFFu);
}

// 801D82A8 (a, key, c, d, e): looks through the first n entries of the table at 803B6690
// (0x24 bytes each; n is the word at 805D993C) for the first whose word at +0 equals key,
// and fills it: the word a at +4, the byte 0 at +0x14, c at +0xC, d at +0x10, the word 0
// at +0x18, the byte 0 at +0x1C and e at +0x20, in that order. Nothing when no entry has
// key. r3 is left as it came (a). What the table is, is not known. Callers: 801D9800,
// 801D9830 (both in 801D9670).
// Time: 8, then 3 for each entry tested and 3 more for each that fails; 15 to fill the
// one found, or 1 at the end when none matches (none for n = 0): 26 + 6k when the entry
// at index k is filled, 8 for n = 0, 9 + 6n when none of n matches.
void Table803B6690_FillEntry_801D82A8(void) {
    uint32_t a = G_ARG(0), key = G_ARG(1), c = G_ARG(2), d = G_ARG(3), e = G_ARG(4);
    g_charge(8);
    uint32_t count = g_read32(COUNT_805D993C);
    if (count == 0)
        return;
    for (uint32_t i = 0; i != count; i++) {
        g_charge(3);
        uint32_t entry = TABLE_803B6690 + i * 0x24;
        if (key == g_read32(entry)) {
            g_charge(15);
            g_write32(entry + 4, a);
            g_write8(entry + 0x14, 0);
            g_write32(entry + 0xC, c);
            g_write32(entry + 0x10, d);
            g_write32(entry + 0x18, 0);
            g_write8(entry + 0x1C, 0);
            g_write32(entry + 0x20, e);
            return;
        }
        g_charge(3);
    }
    g_charge(1);
}
