// Small stores into records of 801A2xxx-801CDxxx: a word and a byte set from two places
// or copied from another record of the same layout, a word copied from a record or
// from the record a pointer names, two words and a byte set from arguments, a word
// cleared, a word copied and a count in its target raised, and a cursor moved on by one
// 8-byte entry. What the records are is not known. The word-and-byte pairs come in
// three identical groups (801A2AC8/801A2ADC, 801A4168/801A417C, 801B6F84/801B6F98), each
// called from one function, which looks like one piece of generic code built for three
// types: a guess from the shape.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py --callers);
// 801B7538 has none (it is reached through a pointer). None of the originals changes r3,
// so all are VOID. Reads and writes are in the original's order. Every function has one
// path except 801B5230. Time: what the generated code charges.
#include "guest/guest.h"
#include "native.h"

enum {
    PAIR_805D9730 = 0x805D9730,  // two words (.sbss, r13 - 0x5850), compared in 801B5230
};

// (dst, src_word, src_byte): the word at src_word goes to dst, then the byte at src_byte
// to dst + 4. The byte is read after the word is written, as in the original.
static void set_word_and_byte(void) {
    uint32_t dst = G_ARG(0), src_word = G_ARG(1), src_byte = G_ARG(2);
    g_write32(dst, g_read32(src_word));
    g_write8(dst + 4, g_read8(src_byte));
}

// (dst, src): the word at src goes to dst, then the byte at src + 4 to dst + 4. The byte
// is read after the word is written, as in the original. The third argument is not read.
static void copy_word_and_byte(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(src + 4));
}

// 801A2AC8 (dst, src_word, src_byte): word from src_word to dst, byte from src_byte to
// dst + 4. 5 instructions. Caller: 801A2AB4 (in 801A2A78).
void SetWordAndByte_801A2AC8(void) {
    g_charge(5);
    set_word_and_byte();
}

// 801A2ADC (dst, src): word from src to dst, byte from src + 4 to dst + 4.
// 5 instructions. Caller: 801A2AA4 (in 801A2A78).
void CopyWordAndByte_801A2ADC(void) {
    g_charge(5);
    copy_word_and_byte();
}

// 801A4168 (dst, src_word, src_byte): word from src_word to dst, byte from src_byte to
// dst + 4. 5 instructions. Caller: 801A4134 (in 801A40D0).
void SetWordAndByte_801A4168(void) {
    g_charge(5);
    set_word_and_byte();
}

// 801A417C (dst, src): word from src to dst, byte from src + 4 to dst + 4.
// 5 instructions. Caller: 801A4124 (in 801A40D0).
void CopyWordAndByte_801A417C(void) {
    g_charge(5);
    copy_word_and_byte();
}

// 801AB0B8 (dst, a, b, c): a goes to the word at dst, b to the word at dst + 4, the low
// byte of c to dst + 8, in that order (no memory read). 4 instructions. Caller:
// 801AC210 (in 801AC1F8).
void SetTwoWordsAndByte_801AB0B8(void) {
    uint32_t dst = G_ARG(0);
    g_charge(4);
    g_write32(dst, G_ARG(1));
    g_write32(dst + 4, G_ARG(2));
    g_write8(dst + 8, (uint8_t)G_ARG(3));
}

// 801B5230 (dst, src): the word at src goes to dst and is read back from dst as a
// pointer n. Unless the words at n + 4 and n + 8 equal the two words at 805D9730 and
// 805D9734 (the second pair is only read when the first is equal), the word at n is
// raised by 1. It looks like a handle being copied and the count of what it names
// going up, with one fixed pair of words marking a target that is not counted: a guess;
// the code shows only the compare and the count. Time: 8; then 2 + 4 = 14 in all when
// the first words differ; 5 more and 2 + 4 = 19 when only the second differ; 5 + 1 + 2
// = 16 when both are equal and nothing is counted. Caller: 801B4710 (in 801B3BAC).
void CopyWordAndCountUp_801B5230(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(8);
    g_write32(dst, g_read32(src));
    uint32_t n = g_read32(dst);
    uint32_t a = g_read32(PAIR_805D9730);
    if (a == g_read32(n + 4)) {
        g_charge(5);
        uint32_t b = g_read32(n + 8);
        if (g_read32(PAIR_805D9730 + 4) == b) {
            g_charge(1 + 2);
            return;
        }
    }
    g_charge(2 + 4);
    g_write32(n, g_read32(n) + 1);
}

// 801B6F84 (dst, src_word, src_byte): word from src_word to dst, byte from src_byte to
// dst + 4. 5 instructions. Caller: 801B6970 (in 801B68EC).
void SetWordAndByte_801B6F84(void) {
    g_charge(5);
    set_word_and_byte();
}

// 801B6F98 (dst, src): word from src to dst, byte from src + 4 to dst + 4.
// 5 instructions. Caller: 801B6960 (in 801B68EC).
void CopyWordAndByte_801B6F98(void) {
    g_charge(5);
    copy_word_and_byte();
}

// 801B7538 (p): moves a cursor on by one 8-byte entry and lowers a count by that
// entry's second word. cur is the word at p + 0x10 and base the word at p + 0x24; the
// word at base + cur + 4 is read, cur + 8 is stored at p + 0x10, and then the word at
// p + 0xC is lowered by the word read. So the cursor is an offset from base, not an
// address. What the count measures is not known. 10 instructions. No direct caller
// (called through a pointer).
void SkipEntryAndLowerCount_801B7538(void) {
    uint32_t p = G_ARG(0);
    g_charge(10);
    uint32_t cur = g_read32(p + 0x10);
    uint32_t base = g_read32(p + 0x24);
    uint32_t amount = g_read32(cur + base + 4);
    g_write32(p + 0x10, cur + 8);
    g_write32(p + 0xC, g_read32(p + 0xC) - amount);
}

// 801BF40C (dst, src): the word at src goes to dst. 3 instructions. Callers: 801BF02C,
// 801BF540, 801BF740.
void CopyWord_801BF40C(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801BF418 (dst, pp): the word at (the word at pp) goes to dst. 4 instructions.
// Callers: 801BF00C, 801BF0F8, 801BF520, 801BF60C, 801BF74C.
void CopyWordOfWord_801BF418(void) {
    g_charge(4);
    g_write32(G_ARG(0), g_read32(g_read32(G_ARG(1))));
}

// 801C5690 (p): 0 goes to the word at p + 0x30 (the word 801C569C reads).
// 3 instructions. Caller: 801C0C18 (in 801C0BC8).
void ClearField30_801C5690(void) {
    g_charge(3);
    g_write32(G_ARG(0) + 0x30, 0);
}

// 801CDED8 (dst, src): the word at src goes to dst. 3 instructions. Callers: 801CDAFC,
// 801CEA30.
void CopyWord_801CDED8(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801CDEE4 (dst, pp): the word at (the word at pp) goes to dst. 4 instructions.
// Callers: 801CDADC, 801CDBC8, 801CEA3C.
void CopyWordOfWord_801CDEE4(void) {
    g_charge(4);
    g_write32(G_ARG(0), g_read32(g_read32(G_ARG(1))));
}
