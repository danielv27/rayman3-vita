// Helpers of a few instructions each of 80192xxx-80198xxx: reading a word or byte of a
// structure, comparing two words, copying a word (and a byte). None calls another
// function; each has one path except where said. They sit next to the wrappers in
// word_wrappers_r5d.c and look like the accessors of small handle or iterator objects
// (one word, sometimes a word and a byte), but what the objects are is a guess from
// their shape, not known.
//
// Time: the instructions of the single block, as the generated code charges them
// (tools/blocks.py). Callers listed are all direct `bl` sites in the binary.
#include "guest/guest.h"
#include "native.h"

enum { GLOBAL_805D83A8 = 0x805D83A8 };  // r13 - 0x6BD8, in .sdata

static void read_word_at(uint32_t offset, unsigned charge) {
    g_charge(charge);
    G_RETURN(g_read32(G_ARG(0) + offset));
}

// (p) -> the word at p. Time 2. Six copies, each called from its own neighbours:
// 8019292C. Callers: 801928BC, 80192D48, 801931B0, 801932A0.
void ReadWord_8019292C(void) { read_word_at(0, 2); }
// 80192C7C. Callers: 14 sites in 8019276C-801940D8.
void ReadWord_80192C7C(void) { read_word_at(0, 2); }
// 80195C10. Callers: 80195BA0, 8019627C, 801963A8.
void ReadWord_80195C10(void) { read_word_at(0, 2); }
// 80195F94. Callers: 12 sites in 80195A50-8019652C.
void ReadWord_80195F94(void) { read_word_at(0, 2); }
// 80197C10. Callers: 80197EE0, 80197EF8, 8019858C, 80198864, 8019887C, 80198920.
void ReadWord_80197C10(void) { read_word_at(0, 2); }
// 80197F68. Callers: 80197EEC, 80198870.
void ReadWord_80197F68(void) { read_word_at(0, 2); }

// 80196604: (p) -> the word at p + 4. Time 2. Callers: four sites in 80195694.
void ReadField4_80196604(void) { read_word_at(4, 2); }

// 801980AC: (p) -> the word at p + 8. Time 2. Callers: 80197E14, 80198798, which test
// it against 0.
void ReadField8_801980AC(void) { read_word_at(8, 2); }

// 80197B10: (p) -> the byte at p + 0x1C, zero-extended. Time 2. Callers: 104 sites in
// 80198A5C-801CF8C8.
void ReadByte1C_80197B10(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x1C));
}

// 80197F5C: (p) -> (the word at p) + 8, an address inside what p points to. Time 3.
// Callers: 80197F04, 80198888.
void ReadWordPlus8_80197F5C(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 8);
}

// 80197F70: (p) -> (the word at p) + 4. Time 3. Callers: 80197EAC, 80198830.
void ReadWordPlus4_80197F70(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 80195900: (unused, value) -> value. Time 2. Callers: 80195AAC, 80195B94, 80195D70,
// 80195F80.
void ReturnSecondArg_80195900(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 80197DC0: (dst, src): the word at src stored at dst. r3 is left as it came. Time 3.
// Callers: 80197E48, 801987CC (neither reads r3 afterwards).
void CopyWord_80197DC0(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 80197DCC: (dst, src): q = the word at src; the word at q stored at dst. r3 is left as
// it came (the original leaves q in r4, a register a caller may not rely on). Time 4.
// Callers: 80197E28, 80197F14, 801987AC, 80198898.
void CopyDerefWord_80197DCC(void) {
    g_charge(4);
    g_write32(G_ARG(0), g_read32(g_read32(G_ARG(1))));
}

// 801933A4: (unused, a, b) -> 1 if the word at a is below the word at b, compared
// unsigned, else 0 (equal words give 0). r3 is not read: the pointers come in r4 and r5,
// which looks like a member function whose object is not used (a comparison object's
// operator()?), a guess. The word at a is read first. Time 7. Callers: 801927D8,
// 801928D0, 80192A9C, 80192D5C, 80192E40.
void WordBelowUnsigned_801933A4(void) {
    uint32_t a = g_read32(G_ARG(1));
    uint32_t b = g_read32(G_ARG(2));
    g_charge(7);
    G_RETURN(a < b);
}

// 801941D8: (p) -> 1 if the word at p equals the word at 805D83A8, else 0. The word at
// p is read first. What the global holds is not known. Time 6. Callers: 8019417C,
// 80194194, 80194F10.
void WordEqualsGlobal805D83A8_801941D8(void) {
    uint32_t value = g_read32(G_ARG(0));
    uint32_t global = g_read32(GLOBAL_805D83A8);
    g_charge(6);
    G_RETURN(value == global);
}

// 8019811C: (dst, word, byte): the word at `word` stored at dst, then the byte at `byte`
// stored at dst + 4; a five-byte record (a word and a flag?) built from two parts. r3 is
// left as it came. Time 5. Caller: 80198108 (in 801980C4).
void BuildWordAndByte_8019811C(void) {
    uint32_t dst = G_ARG(0);
    g_charge(5);
    g_write32(dst, g_read32(G_ARG(1)));
    g_write8(dst + 4, g_read8(G_ARG(2)));
}

// 80198130: (dst, src): the same five-byte record copied, the word at +0 then the byte at
// +4. r3 is left as it came. Time 5. Caller: 801980F8 (in 801980C4).
void CopyWordAndByte_80198130(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(src + 4));
}
