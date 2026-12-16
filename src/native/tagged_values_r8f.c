// Twelve functions of 80134D78-80135CD0. Ten fill a 16-byte output record, a value
// word at +0 and a tag word at +0xC (the same records as CopyWordTag18_801359A8 and its
// neighbours in small_fields_r7c.c, where these belong); two copy one word. None has a
// direct caller: they are reached through pointers. What the tags mean, and what the
// records are (typed values of a script interpreter is a guess), is not shown by this
// code.
//
// Time: each block as the generated code charges it (tools/blocks.py).
#include "guest/guest.h"
#include "native.h"

// (unused, src, out) -> src + 0xC: out[0] = the word at src, then out[3] (+0xC) = tag.
// r3 on entry is not read. Time: 6.
static void copy_word_tag(uint32_t tag) {
    uint32_t src = G_ARG(1), out = G_ARG(2);
    g_charge(6);
    uint32_t word = g_read32(src);
    g_write32(out + 0, word);
    g_write32(out + 0xC, tag);
    G_RETURN(src + 0xC);
}

// 80134D78 (src, unused, out) -> 1 or 0: out[0] = the word at src, out[3] (+0xC) =
// 0x27; returns 0 when the word is 0, else 1. No direct caller. Time: 8.
void CopyWordTag27NotZero_80134D78(void) {
    uint32_t src = G_ARG(0), out = G_ARG(2);
    g_charge(8);
    uint32_t word = g_read32(src);
    g_write32(out + 0, word);
    g_write32(out + 0xC, 0x27);
    G_RETURN(word != 0 ? 1 : 0);
}

// 80134F64 (dst, unused, src) -> 1: the word at dst = the word at src. The original
// tests the word and stores 0 by another instruction when it is 0; both ways store the
// word read and take the same time. No direct caller. Time: 7.
void CopyWordTestedReturn1_80134F64(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(2);
    g_charge(7);
    g_write32(dst, g_read32(src));
    G_RETURN(1);
}

// 80134FBC (dst, unused, src) -> 1: the word at dst = the word at src. No direct
// caller. Time: 4.
void CopyWordReturn1_80134FBC(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(2);
    g_charge(4);
    g_write32(dst, g_read32(src));
    G_RETURN(1);
}

// 8013584C, 80135948, 80135978, 80135B38, 80135B50, 80135B80, 80135BC8, 80135BE0,
// 80135CD0 (unused, src, out) -> src + 0xC: out[0] = the word at src, out[3] (+0xC) =
// the tag in the name. As CopyWordTag18_801359A8. No direct caller of any. Time: 6.
void CopyWordTag29_8013584C(void) { copy_word_tag(0x29); }
void CopyWordTag1E_80135948(void) { copy_word_tag(0x1E); }
void CopyWordTag1D_80135978(void) { copy_word_tag(0x1D); }
void CopyWordTag0A_80135B38(void) { copy_word_tag(0x0A); }
void CopyWordTag16_80135B50(void) { copy_word_tag(0x16); }
void CopyWordTag1A_80135B80(void) { copy_word_tag(0x1A); }
void CopyWordTag21_80135BC8(void) { copy_word_tag(0x21); }
void CopyWordTag20_80135BE0(void) { copy_word_tag(0x20); }
void CopyWordTag2C_80135CD0(void) { copy_word_tag(0x2C); }
