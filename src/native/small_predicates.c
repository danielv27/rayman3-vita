// Small functions that check a structure and return 0 or 1, or an entry address of a
// five-entry table. None calls another function.
//
// What the structures are is not established; only the offsets and the tests are.
//
// Originals: 80043CA0 (12 instructions, three paths), 80043EC4 (11, two paths),
// 8004731C (13, three paths).
#include "guest/guest.h"
#include "native.h"

enum {
    BIG_STRUCT = 0x803E7C0C,
    TABLE_POINTER = 0x5D8,  // field of BIG_STRUCT: address of 16-byte entries
};

// 80043CA0: (i) returns the address of the i-th 16-byte entry of the table whose
// address is the word at 803E81E4 (field +0x5D8 of the structure at 803E7C0C), for
// i from 0 to 4 (signed compare); returns 0 for any other i.
void Table5D8_EntryAddress(void) {
    int32_t i = (int32_t)G_ARG(0);
    if (i > 4) {
        g_charge(4);
        G_RETURN(0);
        return;
    }
    if (i < 0) {
        g_charge(6);
        G_RETURN(0);
        return;
    }
    g_charge(10);
    G_RETURN(g_read32(BIG_STRUCT + TABLE_POINTER) + ((uint32_t)i << 4));
}

// 80043EC4: (p) returns 0 unless the word at p is 2; then follows the pointer at p + 4
// and returns 1 if the word at + 0x10 of what it points to is non-zero, else 0.
// Callers: 80036DAC, 800369C8.
void Kind2_Field4_Field10_IsSet(void) {
    uint32_t p = G_ARG(0);
    if (g_read32(p) != 2) {
        g_charge(5);
        G_RETURN(0);
        return;
    }
    g_charge(9);
    G_RETURN(g_read32(g_read32(p + 4) + 0x10) != 0 ? 1 : 0);
}

// 8004731C: (p) returns 1 when p is null, or when the pointer reached by p + 4 and then
// + 0 is null; otherwise returns 1 if the signed byte at + 0x157 of that structure is
// zero, else 0. Called from 8003B070.
void IsNullOrByte157Zero(void) {
    uint32_t p = G_ARG(0);
    if (p == 0) {
        g_charge(4);
        G_RETURN(1);
        return;
    }
    uint32_t q = g_read32(g_read32(p + 4));
    if (q == 0) {
        g_charge(8);
        G_RETURN(1);
        return;
    }
    g_charge(11);
    G_RETURN(g_read8(q + 0x157) == 0 ? 1 : 0);
}
