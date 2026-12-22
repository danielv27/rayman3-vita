// Functions of 80105000-80121000: a word read, a setter of two words of a result
// record, two float setters and a step of a stack of counters.
//
// Time: each path charges what the generated code charges for its blocks
// (gen/dolrecomp/generated/chunks/); the block with a `bl` is charged before the call,
// and the callee passes its own time.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    SELECTED_INDEX = 0x805D9260,             // a byte (.sbss, r13-relative)
    TABLE_FC_GET_HALF_2E4 = 0x800749AC,      // (index) -> signed half (native)
    FLOAT_805D9214 = 0x805D9214,
    FLOAT_805D9218 = 0x805D9218,
    COUNTER_DEPTH = 0x805D927C,
    COUNTERS = 0x805061F8,                   // words, one per level, from depth 1
    TARGETS = 0x805062C0,                    // words, one per level, from depth 1
};

// The bits stfs stores for a register value (PowerPC ISA, Book I): picked out of the
// double without rounding; denormal singles are shifted into place. As in
// float_matrix_vector.c.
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

// 80105724 (p) -> the word at p. Caller: 8010499C (the only direct one). Time 2.
void ReadWord_80105724(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801071D8 (unused, out) -> 1. Takes the byte at 805D9260, looks it up with
// TableFC_GetHalf2E4 (800749AC; r4 still holds out, as the original leaves it), and
// stores the signed half it returns, widened to a word, at out, then 6 at out + 0xC.
// The same shape as 80134B24 and 80134BE4 (a value and a type code 6 in a result record,
// returning success); what the record is, is a guess. No direct caller (reached through
// a pointer). Time: 7 before the call, 11 after. Frame 0x10: the back chain at
// sp - 0x10, the return address at sp + 4, r31 saved at sp - 4 and holding out during
// the call.
void StoreTableFCHalfType6_801071D8(void) {
    uint32_t out = G_ARG(1);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(7);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, out);
    g_set_gpr(3, g_read8(SELECTED_INDEX));
    g_call(TABLE_FC_GET_HALF_2E4);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(11);
    g_write32(out, (uint32_t)(int32_t)(int16_t)g_gpr(3));
    g_write32(out + 0xC, 6);
    G_RETURN(1);
}

// 80111F9C (f1): stores f1 as a single at 805D9214. Called from 8012E98C. Time 2.
void SetFloat805D9214_80111F9C(void) {
    g_charge(2);
    g_write32(FLOAT_805D9214, store_single_bits(g_fpr(1)));
}

// 80111FA4 (f1): stores f1 as a single at 805D9218. Called from 8012E9A8. Time 2.
void SetFloat805D9218_80111FA4(void) {
    g_charge(2);
    g_write32(FLOAT_805D9218, store_single_bits(g_fpr(1)));
}

// 801207E8 (unused, next) -> an address. With d the word at 805D927C (a depth):
//   d == 0: returns next (time 5);
//   otherwise the counter word at 805061F8 + 4 * (d - 1) is decremented (written, then
//   read again); while it stays above 0 (signed), returns the word at
//   805062C0 + 4 * (d - 1) (time 18); when it reaches 0 or below, the depth becomes
//   d - 1 and next is returned (time 17).
// A stack of repeat counts with a jump target per level, as a script interpreter's
// "repeat" would have, is a guess from the shape. No direct caller.
void RepeatStackStep_801207E8(void) {
    uint32_t next = G_ARG(1);
    uint32_t depth = g_read32(COUNTER_DEPTH);
    if (depth == 0) {
        g_charge(5);
        G_RETURN(next);
        return;
    }
    uint32_t counter = COUNTERS + 4 * depth - 4;
    g_write32(counter, g_read32(counter) - 1);
    if ((int32_t)g_read32(counter) > 0) {
        g_charge(18);
        G_RETURN(g_read32(TARGETS + 4 * depth - 4));
    } else {
        g_charge(17);
        g_write32(COUNTER_DEPTH, depth - 1);
        G_RETURN(next);
    }
}
