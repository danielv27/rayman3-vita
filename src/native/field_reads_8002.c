// Small functions that return a field of a structure, or the field's address, given a
// pointer to the structure in r3. None calls another function.
//
// Only the offsets are established: what the structures are is not. Callers seen in
// the scripted run are noted with each.
//
// Originals: 8002CB28, 8002DACC, 8002DB18, 8003CE24, 8003CE3C, 80041FB0, 8004AC4C
// (2 instructions each), 8004ED44 (6, two paths), 8004ED7C (4).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

// A single loaded into a register as the CPU's "load floating-point single" does it
// (PowerPC ISA, Book I): the value is widened exactly, and NaNs keep their payload
// (a signalling NaN stays signalling), which a C conversion would not guarantee.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    uint32_t exponent = (bits >> 23) & 0xFF;
    if (exponent != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;  // exact for zero, denormals and normal numbers
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

// 8002CB28: (p) returns p + 0x34. Callers include 80106D90-80106DB0 and 80093950-80093968.
void FieldAddress34(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x34);
}

// 8002DACC: (p) returns p + 0x0C. Callers include 800938C8 and 8008F8C4.
void FieldAddress0C(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x0C);
}

// 8002DB18: (p) returns, in f1, the single at p + 0x0C. Callers include 800970C0 and
// 800940D0.
void GetFloatField0C(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(G_ARG(0) + 0x0C));
}

// 8003CE24: (p) returns the word at p + 0x04.
void GetField04(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x04));
}

// 8003CE3C: (p) returns the word at p + 0x08.
void GetField08(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x08));
}

// 80041FB0: (p) returns the word at p + 0x5C. Callers include 80036788 and 8005A178.
void GetField5C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x5C));
}

// 8004AC4C: (p) returns the word at p.
void GetField00(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8004ED44: (p) returns the word at p + 0x0C, or 0 when p is null. Both paths take 4
// instructions.
void GetField0COrZero(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    G_RETURN(p == 0 ? 0 : g_read32(p + 0x0C));
}

// 8004ED7C: (p) follows p + 0x04, then + 0x04 again, and returns the word at + 0x20 of
// what that points to. No null checks.
void GetField04_04_20(void) {
    g_charge(4);
    G_RETURN(g_read32(g_read32(g_read32(G_ARG(0) + 0x04) + 0x04) + 0x20));
}
