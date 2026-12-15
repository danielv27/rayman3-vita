// Small functions that take no argument and return a global: a word of the large
// structure at 803E7C0C, two bytes and a float in the r13 data area (805D...). None
// calls another function.
//
// What the globals hold is not established. GetWord803E7C70 (small_reads.c) reads the
// same structure at 803E7C0C and belongs with GetWord803E8210.
//
// Originals: 8003CE2C (4 instructions), 8005E99C, 8005E9D0, 8006B210 (2 each).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    BIG_STRUCT = 0x803E7C0C,
    BYTE_805D8778 = 0x805D8778,  // r13 - 0x6808
    BYTE_805D877C = 0x805D877C,  // r13 - 0x6804
    FLOAT_805D7368 = 0x805D7368, // r13 - 0x7C18
};

// 8003CE2C: () returns the word at 803E8210 (field +0x604 of the structure at
// 803E7C0C). Callers include 80036CBC, 80036AB4 and 80116CA0/80116CBC.
void GetWord803E8210(void) {
    g_charge(4);
    G_RETURN(g_read32(BIG_STRUCT + 0x604));
}

// 8005E99C: () returns the byte at 805D8778, zero-extended. Mostly called from 8017507C.
void GetByte805D8778(void) {
    g_charge(2);
    G_RETURN(g_read8(BYTE_805D8778));
}

// 8005E9D0: () returns the byte at 805D877C, zero-extended.
void GetByte805D877C(void) {
    g_charge(2);
    G_RETURN(g_read8(BYTE_805D877C));
}

// 8006B210: () returns, in f1, the single at 805D7368. Called from 80096E64.
// The widening keeps a NaN's bits as the CPU's single load does.
void GetFloat805D7368(void) {
    g_charge(2);
    uint32_t bits = g_read32(FLOAT_805D7368);
    double value;
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        value = (double)f;
    } else {
        uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                        ((uint64_t)(bits & 0x007FFFFFu) << 29);
        memcpy(&value, &wide, sizeof value);
    }
    g_set_fpr_single(1, value);
}
