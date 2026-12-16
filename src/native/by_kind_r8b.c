// Readers and one writer that pick a word of a structure by a kind (0 to 3) or by an
// index (0 or 1): neighbours of GetWordByKind_80049EA8 and SetWordByKind_8004A1E8
// (kind_fields_r6a.c) and of SetWord44ByIndex_80049DAC and SetFloat64Slot_80049DD0.
// They belong with those; they are here because files are not shared between batches.
//
// The kind is the low byte of r3, compared through the same chain of tests in each
// function. The offsets per kind are as the code has them, and they are not in the
// same order in every function. What the kinds and the structures are is not known.
//
// Time: the blocks as the generated code charges them, per path (given per function).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ZERO_805DA218 = 0x805DA218,  // the single 0.0 (.sdata2, r2 - 0x77C8)
};

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// float_fields_r2e.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF) {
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

// 80049C64 (p, index) -> the word at p + 0x44 + 4 * index when index (the low 16 bits
// of r4, signed) is 0 or 1; otherwise 0. The reader of what SetWord44ByIndex_80049DAC
// stores. Callers (all direct, all in 8010E2B0): 8010E370, 8010E38C, 8010E3AC.
// Time: 7 for a negative index, 10 for one of 2 or more, 14 for a read.
void GetWord44ByIndex_80049C64(void) {
    uint32_t p = G_ARG(0);
    int32_t index = (int16_t)G_ARG(1);
    if (index < 0) {
        g_charge(7);
        G_RETURN(0);
    } else if (index >= 2) {
        g_charge(10);
        G_RETURN(0);
    } else {
        g_charge(14);
        G_RETURN(g_read32(p + (uint32_t)index * 4 + 0x44));
    }
}

// 80049D24 (p, index) -> in f1, the single at p + 0x64 + 4 * index when index (the low
// 16 bits of r4, signed) is 0 or 1; otherwise the single 0.0 read from 805DA218. The
// reader of what SetFloat64Slot_80049DD0 stores. Caller (the only direct one):
// 8010E468. The only float register touched is f1, left holding the result (loaded by
// lfs on both paths). r3 is left as the original leaves it: p + 4 * index after a
// read, unchanged otherwise. Time: 7 for a negative index, 10 for one of 2 or more, 14
// for a read.
void GetFloat64ByIndex_80049D24(void) {
    uint32_t p = G_ARG(0);
    int32_t index = (int16_t)G_ARG(1);
    if (index < 0) {
        g_charge(7);
        g_set_fpr_single(1, load_single(ZERO_805DA218));
    } else if (index >= 2) {
        g_charge(10);
        g_set_fpr_single(1, load_single(ZERO_805DA218));
    } else {
        uint32_t slot = p + (uint32_t)index * 4;
        g_charge(14);
        g_set_gpr(3, slot);
        g_set_fpr_single(1, load_single(slot + 0x64));
    }
}

// 80049DF4 (kind, q) -> a word of t, where t is the word at (the word at q + 4) + 0x14:
// kind 0 the word at t + 0, 1 at t + 8, 2 at t + 4, 3 at t + 0xC; 0 for other kinds and
// when t is null (the kind is not looked at then). q is not tested. Callers (all
// direct): 80035084, 80044634, 800446DC, 80044FC4, 80046564. Time: 6 for a null t;
// else kind 0, 12; 1, 13; 2, 9; 3, 13; 4 and up, 12. (The chain has one more exit, for
// a kind below 0, that the low byte of a register cannot reach.)
void Field4_14_WordByKind_80049DF4(void) {
    uint32_t kind = G_ARG(0) & 0xFF, q = G_ARG(1);
    uint32_t t = g_read32(g_read32(q + 4) + 0x14);
    if (t == 0) {
        g_charge(6);
        G_RETURN(0);
        return;
    }
    switch (kind) {
    case 0: g_charge(12); G_RETURN(g_read32(t + 0)); break;
    case 1: g_charge(13); G_RETURN(g_read32(t + 8)); break;
    case 2: g_charge(9); G_RETURN(g_read32(t + 4)); break;
    case 3: g_charge(13); G_RETURN(g_read32(t + 0xC)); break;
    default: g_charge(12); G_RETURN(0); break;
    }
}

// 8004A234 (kind, p) -> the word of p for the kind: kind 0 the word at p + 0x20, 1 at
// + 0x2C, 2 at + 0x24, 3 at + 0x28; 0 for other kinds. These are the words
// SetWordByKind_8004A1E8 stores, kind for kind. Caller (the only direct one): 80044918.
// Time: kind 0, 8; 1, 9; 2, 5; 3, 9; 4 and up, 8.
void GetWord20ByKind_8004A234(void) {
    uint32_t kind = G_ARG(0) & 0xFF, p = G_ARG(1);
    switch (kind) {
    case 0: g_charge(8); G_RETURN(g_read32(p + 0x20)); break;
    case 1: g_charge(9); G_RETURN(g_read32(p + 0x2C)); break;
    case 2: g_charge(5); G_RETURN(g_read32(p + 0x24)); break;
    case 3: g_charge(9); G_RETURN(g_read32(p + 0x28)); break;
    default: g_charge(8); G_RETURN(0); break;
    }
}

// 8004A288 (kind, p) -> the word of p for the kind: kind 0 the word at p + 0x30, 1 at
// + 0x38, 2 at + 0x34, 3 at + 0x3C; 0 for other kinds. Callers (all direct): 80046534,
// 8004A35C, 8004A410. Time: kind 0, 8; 1, 9; 2, 5; 3, 9; 4 and up, 8.
void GetWord30ByKind_8004A288(void) {
    uint32_t kind = G_ARG(0) & 0xFF, p = G_ARG(1);
    switch (kind) {
    case 0: g_charge(8); G_RETURN(g_read32(p + 0x30)); break;
    case 1: g_charge(9); G_RETURN(g_read32(p + 0x38)); break;
    case 2: g_charge(5); G_RETURN(g_read32(p + 0x34)); break;
    case 3: g_charge(9); G_RETURN(g_read32(p + 0x3C)); break;
    default: g_charge(8); G_RETURN(0); break;
    }
}

// 8004A2DC (kind, p, value): stores value at the word of p that GetWord30ByKind_8004A288
// reads for the kind (0: + 0x30, 1: + 0x38, 2: + 0x34, 3: + 0x3C); other kinds store
// nothing. r3 is not changed on any path. Caller (the only direct one): 8004A3D8.
// Time: kind 0, 8; 1, 9; 2, 5; 3, 9; 4 and up, 6.
void SetWord30ByKind_8004A2DC(void) {
    uint32_t kind = G_ARG(0) & 0xFF, p = G_ARG(1), value = G_ARG(2);
    switch (kind) {
    case 0: g_charge(8); g_write32(p + 0x30, value); break;
    case 1: g_charge(9); g_write32(p + 0x38, value); break;
    case 2: g_charge(5); g_write32(p + 0x34, value); break;
    case 3: g_charge(9); g_write32(p + 0x3C, value); break;
    default: g_charge(6); break;
    }
}
