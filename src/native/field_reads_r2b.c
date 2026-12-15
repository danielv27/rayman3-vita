// Small functions that return one field of a structure. None calls another function.
//
// What the structures are is not established; only the offsets are. The names carry the
// address of the original because several other functions read the same offsets.
//
// Originals: 8005BE68 (2 instructions), 8006FFD0 (3), 8007147C (6, two paths),
// 8007E66C (2), 80091968 (2), 80091970 (2).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum { ZERO_CONSTANT = 0x805DA720 };  // .sdata2, 0.0f; read from memory as the original does

// A single loaded by lfs: the value as a double, the bits kept. A NaN keeps its payload
// and is not made quiet (a host float-to-double conversion would quiet a signalling NaN).
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if ((bits & 0x7F800000u) == 0x7F800000u && (bits & 0x007FFFFFu) != 0) {
        uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                        ((uint64_t)(bits & 0x007FFFFFu) << 29);
        double value;
        memcpy(&value, &wide, sizeof value);
        return value;
    }
    float f;
    memcpy(&f, &bits, sizeof f);
    return (double)f;
}

// 8005BE68: (p) returns the word at p + 0x54. In the scripted run called from 8005A198.
void GetWord54_8005BE68(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x54));
}

// 8006FFD0: (p) returns the unsigned halfword at +0x02 of the structure whose address is
// the word at p + 0x0C. In the scripted run called from 80071764 and 8007177C.
void GetFieldC_Half2_8006FFD0(void) {
    g_charge(3);
    G_RETURN(g_read16(g_read32(G_ARG(0) + 0x0C) + 2));
}

// 8007147C: (p) returns (in f1) the float at p + 0x2C, or 0.0 when p is null. In the
// scripted run called from 8010A684, 8012AC88 and 8012ACAC.
void GetFloat2COrZero_8007147C(void) {
    g_charge(4);
    uint32_t p = G_ARG(0);
    g_set_fpr_single(1, load_single(p != 0 ? p + 0x2C : ZERO_CONSTANT));
}

// 8007E66C: (p) returns the word at p. In the scripted run called from 8003B1B4 and
// 8003B224.
void ReadWord_8007E66C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 80091968: (p) returns the word at p + 0x08. In the scripted run called from 80090564
// and 80113D4C.
void GetWord08_80091968(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x08));
}

// 80091970: (p) returns the word at p + 0x04. In the scripted run called from 800904EC,
// 80090524 and 80113CF0.
void GetWord04_80091970(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x04));
}
