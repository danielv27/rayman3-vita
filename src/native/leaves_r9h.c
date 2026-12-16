// Small functions of 801AB3E8-801DABF4 that read, store or copy a field or two, or fill
// a record with constants. None calls another function, none uses a float register, and
// each has one path. What the records are is not known; the names say what is read and
// written, and guesses are said where made.
//
// Time: each charges the one block the generated code charges it (tools/blocks.py), all
// its instructions. Callers named are all the direct `bl` sites in the binary
// (tools/blocks.py --callers); "no direct caller" means it is reached through a pointer
// (each such one starts right after another function's blr). The VOID ones leave r3 as
// it came: none of them writes it.
#include "guest/guest.h"
#include "native.h"

enum {
    WORD_805D994C = 0x805D994C,     // .sbss, r13 - 0x5634
    CLASS_80238D1C = 0x80238D1C,    // stored at +0 by 801DABF4, then overwritten
    CLASS_80238FAC = 0x80238FAC,    // stored at +0 by 801DABF4 over the one above
};

// (p, a, b): the word at a to p, then the byte at b to p + 4. 5 instructions.
static void store_word_and_byte(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(5);
    g_write32(p, g_read32(a));
    g_write8(p + 4, g_read8(b));
}

// (p, q): the word at q to p, then the byte at q + 4 to p + 4. 5 instructions.
static void copy_word_and_byte(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(5);
    g_write32(p, g_read32(q));
    g_write8(p + 4, g_read8(q + 4));
}

// 801AB3E8 (p) -> the word at p, plus 4. Caller: 801AD7D4 (in 801AD758). 3 instructions.
void ReadWordPlus4_801AB3E8(void) {
    uint32_t p = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read32(p) + 4);
}

// 801AB4BC (p) -> p + 0x10. Callers: 801ABE84, 801ABF8C (both in 801ABE38).
// 2 instructions.
void AddressPlus10_801AB4BC(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(p + 0x10);
}

// 801ABE2C (p) -> the word at p, plus 0x10. Callers: 801ABCD4, 801ABD34 (both in
// 801ABC14). 3 instructions.
void ReadWordPlus10_801ABE2C(void) {
    uint32_t p = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read32(p) + 0x10);
}

// 801AC098 (p, v): the word at p = v. Caller: 801ABF08 (in 801ABE38). 2 instructions.
void StoreWord_801AC098(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(2);
    g_write32(p, v);
}

// 801AC0A0: store_word_and_byte. Callers: 801ABEF8, 801ABF64, 801ABFCC, 801ABFE0 (all in
// 801ABE38).
void StoreWordAndByte_801AC0A0(void) { store_word_and_byte(); }

// 801AC1DC (a, b) -> b. Callers: 801ABE94, 801ABF7C (both in 801ABE38). 2 instructions.
void ReturnSecondArg_801AC1DC(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 801AC1E4 (p, a, b): the word at a to p, then the word at b to p + 4. Callers:
// 801ABCB0, 801ABD10 (both in 801ABC14). 5 instructions.
void StoreTwoWords_801AC1E4(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(5);
    g_write32(p, g_read32(a));
    g_write32(p + 4, g_read32(b));
}

// 801ACD7C (p, v): the word at p = v. Callers: 801ACA28, 801ACB80, 801ACD44 (in
// 801AC890), 801ADA44 (in 801ADA18). 2 instructions.
void StoreWord_801ACD7C(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(2);
    g_write32(p, v);
}

// 801ACDB4 (p) -> the word at p. Callers: six in 801AC890, 801ADD0C and 801ADD24 (in
// 801ADC08), 801AE654 (in 801AE600). 2 instructions.
void ReadWord_801ACDB4(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read32(p));
}

// 801B73C8 (p): fills the 0x64 bytes at p: the word 0x18 at +0, 8 at +4, 0 in the six
// words from +8 to +0x1C, then eight pairs from +0x20 to +0x5C of the word -1 and the
// word 0, and 0 at +0x60, in that order. What the record is, and whether 0x18 and 8 are
// sizes or counts, is not known; the -1 / 0 pairs look like eight empty slots (a guess).
// Caller: 801B74A8 (in 801B7440). 30 instructions.
void InitRecord64_801B73C8(void) {
    uint32_t p = G_ARG(0);
    g_charge(30);
    g_write32(p, 0x18);
    g_write32(p + 4, 8);
    for (uint32_t offset = 8; offset <= 0x1C; offset += 4)
        g_write32(p + offset, 0);
    for (uint32_t offset = 0x20; offset <= 0x58; offset += 8) {
        g_write32(p + offset, 0xFFFFFFFFu);
        g_write32(p + offset + 4, 0);
    }
    g_write32(p + 0x60, 0);
}

// 801B74C4 (p): with cur the word at p + 0x10, reads the word at cur + (the word at
// p + 0x24) + 4, then stores cur + 8 at p + 0x10, and at p + 0x40 the word at p + 0xC
// minus the word read, in that order. A cursor stepping over 8-byte entries, with a
// difference from a base kept at +0xC (a guess). No direct caller. 10 instructions.
void StepCursor10_801B74C4(void) {
    uint32_t p = G_ARG(0);
    g_charge(10);
    uint32_t cur = g_read32(p + 0x10);
    uint32_t offset = g_read32(p + 0x24);
    uint32_t word = g_read32(cur + offset + 4);
    g_write32(p + 0x10, cur + 8);
    uint32_t base = g_read32(p + 0xC);
    g_write32(p + 0x40, base - word);
}

// 801B7754 (p): the word at p + 0x10 = the word at p + 0x2C, plus 0x100. No direct
// caller. 4 instructions.
void SetWord10From2CPlus100_801B7754(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    g_write32(p + 0x10, g_read32(p + 0x2C) + 0x100);
}

// 801C562C (p) -> the word at p + 4. No direct caller. 2 instructions.
void ReadField04_801C562C(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read32(p + 4));
}

// 801C5678 (p) -> the word at (the word at p + 0x34) + 4. Caller: 801C4E64 (in
// 801C4D90). 3 instructions.
void ReadField34Field04_801C5678(void) {
    uint32_t p = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read32(g_read32(p + 0x34) + 4));
}

// 801C5684 (p) -> the word at (the word at p + 0x34) + 8. Caller: 801C4E58 (in
// 801C4D90). 3 instructions.
void ReadField34Field08_801C5684(void) {
    uint32_t p = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read32(g_read32(p + 0x34) + 8));
}

// 801C64A8: store_word_and_byte. Callers: 801C646C (in 801C6274), 801C7160, 801C71CC,
// 801C7234, 801C7248 (in 801C70A0), 801CE6EC (in 801CE550).
void StoreWordAndByte_801C64A8(void) { store_word_and_byte(); }

// 801C64BC: copy_word_and_byte. Callers: 801C645C (in 801C6274), 801CE6DC (in 801CE550).
void CopyWordAndByte_801C64BC(void) { copy_word_and_byte(); }

// 801C6AB0: store_word_and_byte. Callers: 801C63D0 (in 801C6274), 801C76A0, 801C770C,
// 801C7774, 801C7788 (in 801C75E0), 801CE784 (in 801CE550).
void StoreWordAndByte_801C6AB0(void) { store_word_and_byte(); }

// 801C6AC4: copy_word_and_byte. Callers: 801C63C0 (in 801C6274), 801CE774 (in 801CE550).
void CopyWordAndByte_801C6AC4(void) { copy_word_and_byte(); }

// 801D815C () -> the word at 805D994C. Callers: 801C332C (in 801C32BC), 801C5008,
// 801C5068 (in 801C4D90). 2 instructions.
void GetWord805D994C_801D815C(void) {
    g_charge(2);
    G_RETURN(g_read32(WORD_805D994C));
}

// 801D931C (p) -> the word at p + 0x18. Caller: 801D980C (in 801D9670). 2 instructions.
void ReadField18_801D931C(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read32(p + 0x18));
}

// 801D9324 (p) -> the word at p + 0x14. Callers: 801D97E8, 801D9818 (both in 801D9670).
// 2 instructions.
void ReadField14_801D9324(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read32(p + 0x14));
}

// 801D95A4 (p, v): the word at p + 0x74 = v. Callers: 801C1C80 (in 801C1AB0), 801C343C
// (in 801C32BC), 801C4B54 (in 801C4988). 2 instructions.
void SetField74_801D95A4(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(2);
    g_write32(p + 0x74, v);
}

// 801DA89C (p, v): the word at p + 0x1C = v. No direct caller. 2 instructions.
void SetField1C_801DA89C(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(2);
    g_write32(p + 0x1C, v);
}

// 801DABF4 (p, b): fills the 0x20 bytes at p: the word 80238D1C at +0 and then 80238FAC
// over it, the byte 1 at +4, 0 at +8, -1 at +0xC and +0x10, the low byte of b at +0x14,
// 0 at +0x18 and +0x1C, in that order. Two addresses in .data stored in turn at +0 is
// what a C++ constructor does with a base class's table of virtual functions and then
// its own (a guess; what the tables hold is not checked). Caller: 801D72DC (in
// 801D71C8). 17 instructions.
void InitRecord20_801DABF4(void) {
    uint32_t p = G_ARG(0), b = G_ARG(1);
    g_charge(17);
    g_write32(p, CLASS_80238D1C);
    g_write32(p, CLASS_80238FAC);
    g_write8(p + 4, 1);
    g_write32(p + 8, 0);
    g_write32(p + 0xC, 0xFFFFFFFFu);
    g_write32(p + 0x10, 0xFFFFFFFFu);
    g_write8(p + 0x14, (uint8_t)b);
    g_write32(p + 0x18, 0);
    g_write32(p + 0x1C, 0);
}
