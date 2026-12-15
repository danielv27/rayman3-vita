// Small helpers of 8004E000-8004EF00. Four of them follow the same chain from their
// argument: q = word at ((word at p + 4) + 4), and read q's bytes at +0x28, +0x2A, +0x2B
// or a 12-byte entry of a table at q + 0x4C. What p and q are (an object and its model
// or type record?) is not known; the names say only what is read.
//
// Time: per path, as the generated code charges it (gen/dolrecomp/generated/chunks/).
// None of these calls another function. Callers named are every `bl` site in the
// binary.
#include "guest/guest.h"
#include "native.h"

// q = word at ((word at p + 4) + 4).
static uint32_t chain(uint32_t p) { return g_read32(g_read32(p + 4) + 4); }

// 8004E084 (p, value): stores the word value at p. 2. Callers: 800315DC, 80031AEC,
// 800327A8, 8003699C, 80037268, 80100DE0, 8012E3B0; none reads r3 afterwards.
void StoreWord_8004E084(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 8004ED9C (p) -> 1 if the byte at q + 0x28 is 1, else 0 (q as above). No null check:
// q is followed as it is. 7.
void ChainByte28IsOne_8004ED9C(void) {
    g_charge(7);
    G_RETURN(g_read8(chain(G_ARG(0)) + 0x28) == 1);
}

// 8004EDB8 (p) -> the byte at q + 0x2A, or 0x46 (70) when q is null. 8 when q is set,
// 7 when null. Why 70 is the fallback (a default value of the field) is not known.
void ChainByte2AOr70_8004EDB8(void) {
    uint32_t q = chain(G_ARG(0));
    if (q != 0) {
        g_charge(8);
        G_RETURN(g_read8(q + 0x2A));
    } else {
        g_charge(7);
        G_RETURN(0x46);
    }
}

// 8004EDDC (p) -> the byte at q + 0x2B, or 0x50 (80) when q is null. 8 when q is set,
// 7 when null. As 8004EDB8, one byte further, with another fallback.
void ChainByte2BOr80_8004EDDC(void) {
    uint32_t q = chain(G_ARG(0));
    if (q != 0) {
        g_charge(8);
        G_RETURN(g_read8(q + 0x2B));
    } else {
        g_charge(7);
        G_RETURN(0x50);
    }
}

// 8004EEB0 (p, i, out): for i = 0 or 1 (signed) and out not null, copies three words
// from q + 0x4C + 12 * i to out, one word read and written at a time. Otherwise it does
// nothing. The entries may be three-float vectors (a guess from the size). Time: i >= 2
// 2; i < 0 4; out null 6; copy 20 (`mulli` counts 3). Caller: 801109B4, which does not
// read r3 afterwards.
void CopyChainEntry4C_8004EEB0(void) {
    uint32_t p = G_ARG(0), out = G_ARG(2);
    int32_t i = (int32_t)G_ARG(1);
    if (i >= 2) {
        g_charge(2);
        return;
    }
    if (i < 0) {
        g_charge(4);
        return;
    }
    if (out == 0) {
        g_charge(6);
        return;
    }
    g_charge(20);
    uint32_t src = chain(p) + 0x4C + 12 * (uint32_t)i;
    for (uint32_t k = 0; k < 12; k += 4)
        g_write32(out + k, g_read32(src + k));
}
