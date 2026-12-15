// Small counters of the 80096000-8009F000 code: a global value stepped past -1, and
// add and subtract on pairs of words that carry like one 64-bit number.
//
// Time: each path charges what the generated code charges for its blocks
// (gen/dolrecomp/generated/chunks/). None of these functions calls another.
#include "guest/guest.h"
#include "native.h"

enum { CURRENT_VALUE = 0x805D8B10 };

// 80096954 () -> the word at 805D8B10 (.sbss, r13-relative) plus 1, stored back. When
// that gives -1 it is stored again plus 1 (so 0 is left), and -1 is still returned.
// Field28_IsCurrentOrMinusOne (80096C78) compares against the same global and treats
// -1 as a match for anything, which is presumably why -1 is skipped here (a guess).
// Caller: 800370BC (the only direct one). Time: 5, and 3 more when -1 is skipped.
void CurrentValue_NextSkipMinusOne_80096954(void) {
    uint32_t value = g_read32(CURRENT_VALUE) + 1;
    g_write32(CURRENT_VALUE, value);
    if (value != 0xFFFFFFFFu) {
        g_charge(5);
    } else {
        g_charge(8);
        g_write32(CURRENT_VALUE, value + 1);
    }
    G_RETURN(value);
}

// 8009E78C (p, q): p += q, where each is two words, the low word at +0 and the high
// word at +4 (a 64-bit number stored low word first; what it counts is not known). When
// the low words' sum carries, the high word of p is incremented first (its own write),
// then the low sum is stored, then p's high word gets q's high word added.
// Caller: 8009EDE4 (the only direct one). Time: 11, or 14 with a carry.
void Pair64_Add_8009E78C(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t low = g_read32(p);
    uint32_t sum = low + g_read32(q);
    if (sum < low) {
        g_charge(14);
        g_write32(p + 4, g_read32(p + 4) + 1);
    } else {
        g_charge(11);
    }
    g_write32(p, sum);
    g_write32(p + 4, g_read32(p + 4) + g_read32(q + 4));
}

// 8009E7C4 (p, q): p -= q on the same two-word numbers as 8009E78C. When the high words
// are equal: low word = p.low - q.low, high word = 0 (11), also when p.low < q.low, where
// a true two-word subtraction would give a high word of all ones: the original's own
// behaviour, kept. Otherwise the low words are
// subtracted; when p.low < q.low (unsigned) p's high word is first decremented (its own
// write) (18, else 16); then p's high word gets q's high word subtracted.
// Callers: 8009ED7C, 8009EDAC (all direct ones).
void Pair64_Sub_8009E7C4(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    if (g_read32(p + 4) == g_read32(q + 4)) {
        g_charge(11);
        uint32_t q_low = g_read32(q);
        g_write32(p, g_read32(p) - q_low);
        g_write32(p + 4, 0);
        return;
    }
    uint32_t p_low = g_read32(p), q_low = g_read32(q);
    g_write32(p, p_low - q_low);
    if (p_low >= q_low) {
        g_charge(16);
    } else {
        g_charge(18);
        g_write32(p + 4, g_read32(p + 4) - 1);
    }
    uint32_t q_high = g_read32(q + 4);
    g_write32(p + 4, g_read32(p + 4) - q_high);
}
