// A word of a structure chosen by a small kind number (the low byte of r3), read or
// written: kind 0 the word at +0x10 (read) or +0x20 (written), 1 at +0x18 or +0x2C, 2 at
// +0x14 or +0x24, 3 at +0x1C or +0x28. Other kinds read 0 and write nothing. The read
// and the write offsets are not paired the same way (kind 1 reads the third word but
// writes the fourth), as the code has it. What the kinds and the structure are is not
// known.
//
// Time: the compare chains as the generated code charges them, per kind (below).
#include "guest/guest.h"
#include "native.h"

// 80049EA8 (kind, p) -> the word of p for the kind, or 0. Time: kind 0, 8; 1, 9; 2, 5;
// 3, 9; 4 and up, 8. Caller (only): 80049E8C.
void GetWordByKind_80049EA8(void) {
    uint32_t kind = G_ARG(0) & 0xFF, p = G_ARG(1);
    switch (kind) {
    case 0: g_charge(8); G_RETURN(g_read32(p + 0x10)); break;
    case 1: g_charge(9); G_RETURN(g_read32(p + 0x18)); break;
    case 2: g_charge(5); G_RETURN(g_read32(p + 0x14)); break;
    case 3: g_charge(9); G_RETURN(g_read32(p + 0x1C)); break;
    default: g_charge(8); G_RETURN(0); break;
    }
}

// 8004A1E8 (kind, p, value): stores value at the word of p for the kind; other kinds
// store nothing. r3 is not changed. Time: kind 0, 8; 1, 9; 2, 5; 3, 9; 4 and up, 6.
// Callers (all direct, all in 80044934, each followed by a load of r3): 800449DC,
// 800449F0, 80044A38, 80044A4C, 80044A94, 80044AA8, 80044AF0, 80044B04.
void SetWordByKind_8004A1E8(void) {
    uint32_t kind = G_ARG(0) & 0xFF, p = G_ARG(1), value = G_ARG(2);
    switch (kind) {
    case 0: g_charge(8); g_write32(p + 0x20, value); break;
    case 1: g_charge(9); g_write32(p + 0x2C, value); break;
    case 2: g_charge(5); g_write32(p + 0x24, value); break;
    case 3: g_charge(9); g_write32(p + 0x28, value); break;
    default: g_charge(6); break;
    }
}
