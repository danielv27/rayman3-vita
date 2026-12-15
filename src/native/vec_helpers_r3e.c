// Small helpers that call nothing: two one-word getters, a field address, a three-float
// inequality test and a six-float copy. Callers listed are all direct `bl` sites in the
// binary.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

static float load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

// 8018C094: (p) -> the word at p. Callers: 8018C038, 8018C36C, 8018C534, 8018C848.
void ReadWord_8018C094(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8018D618: (p) -> the word at p. Callers: 8018D5BC, 8018D89C, 8018D978, 8018DC4C.
void ReadWord_8018D618(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801A7EB8: (p) -> p + 0x0C, the address of a field. Caller: 801910F4.
void FieldAddress0C_801A7EB8(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x0C);
}

// 80191FEC: (a, b) -> 1 if the three floats at a and at b differ (compared in order
// x, y, z; the first unequal pair ends the test), 0 if all three are equal. A float
// comparison that raises nothing for a quiet NaN (`fcmpu`): +0 equals -0, and a NaN on either side counts as different. That
// the floats are a 3-vector is a guess from the layout. Callers: 80191118, 80191190.
// Paths (time): x differs 8; y differs 12; z differs 16; all equal 15.
void Vec3NotEqual_80191FEC(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    unsigned charge = 5;
    int differ = 1;
    if (load_single(a) == load_single(b)) {
        charge += 4;
        if (load_single(a + 4) == load_single(b + 4)) {
            charge += 4;
            if (load_single(a + 8) == load_single(b + 8)) differ = 0;
        }
    }
    g_charge(differ ? charge + 3 : charge + 2);
    G_RETURN(differ);
}

// 8019BE14: (dst, src) copies six floats (24 bytes) from src to dst, one word at a
// time in order, each read before it is written: as 32-bit copies, so the bits are
// kept. Returns nothing (r3 is left as dst, as in the original). What the six floats
// are is not known. Caller: 8019DE68.
void CopySixFloats_8019BE14(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(13);
    for (uint32_t off = 0; off < 0x18; off += 4) g_write32(dst + off, g_read32(src + off));
}
