// Leaf functions of 80186794-8018B838 that clear, store or copy words (and two that
// store f1 as a single): small setters of records whose layout is not known. None makes
// a call or a stack frame, and none changes r3, so all are VOID. Callers named are
// every direct `bl` site in the binary (tools/blocks.py --callers). Time: one block
// each, the number of instructions.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

// stfs: the single picked out of the double's bits, not rounded. As store_single_bits
// in float_matrix_vector.c (a value below the single range is denormalised by shifting).
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// 80186794 (p): the 17 words from p to p + 0x40 = 0, in address order. Caller: 801863E0
// (in 801863B0). Time: 19.
void Clear17Words_80186794(void) {
    uint32_t p = G_ARG(0);
    g_charge(19);
    for (uint32_t off = 0; off <= 0x40; off += 4)
        g_write32(p + off, 0);
}

// 80186834 (dst, src): copies the words at src + 0 to + 0x2C and + 0x34 to + 0x40 to the
// same offsets of dst, word by word in address order (each read just before it is
// written); the word at + 0x30 is left alone. Caller: 80186610 (in 801865F0). Time: 33.
void CopyWordsSkip30_80186834(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(33);
    for (uint32_t off = 0; off <= 0x40; off += 4) {
        if (off == 0x30)
            continue;
        g_write32(dst + off, g_read32(src + off));
    }
}

// (p, value): the word at p = value. Time: 2. Two copies of the same code:
// 80186958. Callers: 80186920 (in 801868B8), 80186E98 (in 80186E68).
void StoreWord_80186958(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}
// 80188820. Callers: 801887E8 (in 80188780), 80188D60 (in 80188D30).
void StoreWord_80188820(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 8018ABEC (dst, src): the two words at src to dst, word by word (each read just before
// it is written). Callers: 801880E0, 801880FC (both in 80188044). Time: 5.
void CopyTwoWords_8018ABEC(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write32(dst + 4, g_read32(src + 4));
}

// 8018AEFC (p): the words at p and p + 0x38 = 0, in that order. Caller: 8018ADF4 (in
// 8018ADD0). Time: 4.
void ClearWords0And38_8018AEFC(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    g_write32(p, 0);
    g_write32(p + 0x38, 0);
}

// 8018B830 (p, f1): the single at p + 8 = f1 (stfs: the bits of the single picked out,
// no rounding). Reads f1 and sets no float register. Caller: 801886B8 (in 8018860C).
// Time: 2.
void StoreFloat8_8018B830(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    g_write32(p + 8, store_single_bits(g_fpr(1)));
}

// 8018B838 (p, f1): the single at p = f1, as 8018B830. Sets no float register. Caller:
// 801886A4 (in 8018860C). Time: 2.
void StoreFloat0_8018B838(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    g_write32(p, store_single_bits(g_fpr(1)));
}
