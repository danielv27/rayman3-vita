// 800736D4: steps a global cursor over two 0x18-byte records and tests the first.
//
// Takes a pointer (r3). Stores r3 + 0x18 in the word at 805D8A04 (.sbss, r13-relative),
// calls IsNonNullAndField28Positive (800713F8) on the word at +0xC of that address, reads
// the global again and stores it advanced by another 0x18. Returns 1 if the call's
// result, as a byte, is 1, and 0 otherwise. What the records and the global are is not
// known; "cursor" is a guess from the two steps of 0x18.
//
// The first native function that calls another game function (docs/NATIVE.md, "A
// function that calls other functions"). Time: 7 before the call and 12 after it (the
// `mtlr` counts 2); the callee passes its own.
#include "guest/guest.h"
#include "native.h"

enum { CURSOR = 0x805D8A04, IS_NON_NULL_AND_FIELD28_POSITIVE = 0x800713F8 };

void Cursor805D8A04_StepAndTest(void) {
    g_charge(7);
    uint32_t at = G_ARG(0) + 0x18;
    g_write32(CURSOR, at);
    g_set_gpr(3, g_read32(at + 0xC));
    g_call(IS_NON_NULL_AND_FIELD28_POSITIVE);
    g_charge(12);
    uint32_t result = g_gpr(3) & 0xFF;
    g_write32(CURSOR, g_read32(CURSOR) + 0x18);
    G_RETURN(result == 1);
}
