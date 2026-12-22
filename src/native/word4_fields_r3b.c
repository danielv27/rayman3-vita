// Five readers in the module around 80090000-80093000 that take a pointer, follow its
// word at +4 (GetWord4_8006C4CC, field_accessors_8006.c) and read one field of what it
// points to. They belong with the other readers of that module (module_8009_globals_r2c.c
// and its neighbours).
//
// What the structures and the fields are is not known.
//
// Time: 4 before the call; after it 7 for 80090050 (two loads and the halfword), 6 for
// the others. The callee passes its own.
#include "guest/guest.h"
#include "native.h"

enum { GET_WORD4 = 0x8006C4CC };

// The common start: GetWord4_8006C4CC(p) with p in r3 as it came; returns its result.
// Each original builds a 0x10-byte frame around the call (the back chain and the return
// address, no saved register), as here; r1 is back as it came after the call.
static uint32_t inner(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_charge(4);
    g_call(GET_WORD4);
    g_set_gpr(1, sp);
    return g_gpr(3);
}

// 80090050 (p) -> the signed halfword at +0xEC of the structure that the first word of
// p->+4 points to, sign-extended.
void Word4Word0_GetHalfEC_80090050(void) {
    uint32_t q = inner();
    g_charge(7);
    G_RETURN((int32_t)(int16_t)g_read16(g_read32(q) + 0xEC));
}

// 80091978 (p) -> the word at +0x24 of p->+4.
void Word4_GetWord24_80091978(void) {
    uint32_t q = inner();
    g_charge(6);
    G_RETURN(g_read32(q + 0x24));
}

// 8009199C (p) -> the word at +0x2C of p->+4.
void Word4_GetWord2C_8009199C(void) {
    uint32_t q = inner();
    g_charge(6);
    G_RETURN(g_read32(q + 0x2C));
}

// 80092634 (p) -> the float at +0x78 of p->+4 (in f1, as a single).
void Word4_GetFloat78_80092634(void) {
    uint32_t q = inner();
    g_charge(6);
    // The bits as `lfs` widens them: a float converted by the host would have a signalling
    // NaN made quiet.
    uint32_t bits = g_read32(q + 0x78);
    double value;
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        __builtin_memcpy(&f, &bits, sizeof f);
        value = (double)f;  // exact for zero, denormals and normal numbers
    } else {
        uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull | ((uint64_t)(bits & 0x007FFFFFu) << 29);
        __builtin_memcpy(&value, &wide, sizeof value);
    }
    g_set_fpr_single(1, value);
}

// 80092678 (p) -> the word at +0x30 of p->+4.
void Word4_GetWord30_80092678(void) {
    uint32_t q = inner();
    g_charge(6);
    G_RETURN(g_read32(q + 0x30));
}
