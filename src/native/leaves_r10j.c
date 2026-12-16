// Functions of 8018B840-80194634 that call nothing: a float stored at +4, a word stored
// at a pointer, an empty function, the getter and the two setters of two .sbss words,
// the word at +8, and a word read through a pointer that falls back on a global. What
// the records are is not known unless a comment says so. Callers named are all the
// direct callers (tools/blocks.py --callers).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    WORD_805D96B4 = 0x805D96B4,  // a word (.sbss, r13 - 0x58CC); set by 800EC780
    WORD_805D96B8 = 0x805D96B8,  // a word (.sbss, r13 - 0x58C8); set by 800EC780
    QUEUE_805D9670 = 0x805D9670, // a word (.sbss, r13 - 0x5910); the default of 80194634
};

// stfs: picks the single's bits out of the double; no rounding. As store_single_bits
// in float_matrix_vector.c.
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

// 8018B840 (p, f1): stores f1 as a single at p + 4. No float register is changed.
// Caller: 80188670 (in 8018860C). Time: 2.
void StoreFloat4_8018B840(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    g_write32(p + 4, store_single_bits(g_fpr(1)));
}

// 8018D2A8 (p, value): the word at p = value; r3 is left as p. Callers: 8018D270 (in
// 8018D208), 8018D7E8 (in 8018D7B8). Time: 2.
void StoreWord_8018D2A8(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 8018D524: a single return instruction (belongs with the others in
// empty_functions.c). Every register and all memory are left as they were. Caller:
// 8018D510 (in 8018D500; the only direct one). Time: 1.
void Nothing_8018D524(void) { g_charge(1); }

// 80190410 () -> the word at 805D96B8. Callers: 800ECFA8 and 800ECFBC (in 800EC780),
// 800EF6E8 (in 800EF688), 800F0468 (in 800F042C). Time: 2.
void GetWord805D96B8_80190410(void) {
    g_charge(2);
    G_RETURN(g_read32(WORD_805D96B8));
}

// 80190418 (value): the word at 805D96B4 = value; r3 is left as value. Caller:
// 800ECFB8 (in 800EC780). Time: 2.
void SetWord805D96B4_80190418(void) {
    g_charge(2);
    g_write32(WORD_805D96B4, G_ARG(0));
}

// 80190420 (value): the word at 805D96B8 = value; r3 is left as value. Caller:
// 800ECFA4 (in 800EC780). Time: 2.
void SetWord805D96B8_80190420(void) {
    g_charge(2);
    g_write32(WORD_805D96B8, G_ARG(0));
}

// 8019320C (p) -> the word at p + 8. Caller: 80192FA0 (in 80192F70). Time: 2.
void ReadWord8_8019320C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 80194634 (p) -> the word at p, or the word at 805D9670 when p is null (compared
// unsigned with 0). Callers: 80193770 and 80193784 (in 801935C4). Time: 4 on either path.
void ReadWordOr805D9670_80194634(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    G_RETURN(p != 0 ? g_read32(p) : g_read32(QUEUE_805D9670));
}
