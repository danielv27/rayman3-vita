// Small reads and writes of globals, and one field test, of 80050000-80074000. Each has
// one path unless noted; none calls another function. What the globals are is not
// known: the names give their addresses (r13 = 805DEF80). Time as the generated code
// charges it (gen/dolrecomp/generated/chunks/).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

// lfs: a single widened to double exactly; a NaN keeps its payload (and stays
// signalling), which a C float-to-double conversion would not guarantee. As load_single
// in float_fields_r2e.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    uint32_t exponent = (bits >> 23) & 0xFF;
    if (exponent != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

// 80050334: stores the halfword 0 at 805D8648. 3. Caller: 80035E64 (does not read r3).
void ClearHalf805D8648_80050334(void) {
    g_charge(3);
    g_write16(0x805D8648, 0);
}

// 80054470: returns the byte at 803E9746 (offset 0x1B3A in a structure at 803E7C0C,
// .bss). 4.
void GetByte803E9746_80054470(void) {
    g_charge(4);
    G_RETURN(g_read8(0x803E9746));
}

// 80058CDC (p) -> if the word at p is 2: 1 if the word at
// ((word at (word at p + 4)) + 0xB4) is not 0, else 0; if the word at p is anything
// else: 0. The word at p looks like a kind tag (a guess). Time: kind 2 10, otherwise 5.
void Kind2FieldB4NonZero_80058CDC(void) {
    uint32_t p = G_ARG(0);
    if (g_read32(p) == 2) {
        g_charge(10);
        uint32_t q = g_read32(g_read32(p + 4));
        G_RETURN(g_read32(q + 0xB4) != 0);
    } else {
        g_charge(5);
        G_RETURN(0);
    }
}

// 800593BC: stores 0 in the words at 805D86D0 and 805D86D4, in that order. 4. Caller:
// 80035E38 (does not read r3).
void ClearWords805D86D0_800593BC(void) {
    g_charge(4);
    g_write32(0x805D86D0, 0);
    g_write32(0x805D86D4, 0);
}

// 8005E9E8: returns the byte at 805D8794. 2.
void GetByte805D8794_8005E9E8(void) {
    g_charge(2);
    G_RETURN(g_read8(0x805D8794));
}

// 8006B1D8: returns, in f1, the single at 805D8980. 2.
void GetFloat805D8980_8006B1D8(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(0x805D8980));
}

// 8006B1E8: returns, in f1, the single at 805D7360. 2.
void GetFloat805D7360_8006B1E8(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(0x805D7360));
}

// 8006F708: returns 1 if the byte at 805D89C8 is not 0, else 0. 6.
void Byte805D89C8IsSet_8006F708(void) {
    g_charge(6);
    G_RETURN(g_read8(0x805D89C8) != 0);
}

// 80073CDC: returns the byte at 805D73CC. 2.
void GetByte805D73CC_80073CDC(void) {
    g_charge(2);
    G_RETURN(g_read8(0x805D73CC));
}
