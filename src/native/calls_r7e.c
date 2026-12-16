// Functions of 801C0xxx-801D1xxx that call one other game function: a counter at +0x44
// lowered unless a flag bit is set, a record initialised after its base part, a word at
// +8 released and cleared or set from a call, and a record of three halfwords filled from
// a kind at +2. What the records are is not known.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py --callers).
// Each function is INT and returns what the original leaves in r3 on every path (on
// some paths that is a callee's result or a value loaded on the way). The stack frame
// and the saved r30/r31 are not reproduced (docs/NATIVE.md). Time: the caller's blocks
// as the generated code charges them, the block with the `bl` before the call; the
// callee passes its own.
#include "guest/guest.h"
#include "native.h"

enum {
    READ_INDIRECT_C_801C0F18 = 0x801C0F18,  // native: ReadIndirectC_801C0F18
    INIT_BASE_801CFE14 = 0x801CFE14,        // native: InitWord80238B28_801CFE14
    WORD_802389EC = 0x802389EC,             // stored at +0 by 801CE854
    RETURN_ZERO_801976A8 = 0x801976A8,      // native: ReturnZero_801976A8
    ADDRESS_8019769C = 0x8019769C,         // native: Address805D6F1C_8019769C
    CONST_805DC1C0 = 0x805DC1C0,            // r2 - 0x5820, passed as its second argument
    GLOBAL_801D8164 = 0x801D8164,           // native: Global805D9940Field8_801D8164
};

// 801C0B80 (obj): calls 801C0F18 with obj + 0x40; when bit 0x02 of the byte at +0x2C of
// the address it returns is clear, the word at obj + 0x44 is lowered by 1. Returns the
// callee's result, or, when the word was lowered, its old value (what the original leaves
// in r3). Time: 7 before the call, then 3 for the test, 3 for the store, 6 at the end:
// 9 or 12 after the call. Caller: 801C147C (in 801C13E4).
void LowerCount44UnlessFlag_801C0B80(void) {
    uint32_t obj = G_ARG(0);
    g_charge(7);
    g_set_gpr(3, obj + 0x40);
    g_call(READ_INDIRECT_C_801C0F18);
    uint32_t r = g_gpr(3);
    if ((g_read8(r + 0x2C) & 0x02) == 0) {
        uint32_t old = g_read32(obj + 0x44);
        g_write32(obj + 0x44, old - 1);
        r = old;
        g_charge(3 + 3 + 6);
    } else {
        g_charge(3 + 6);
    }
    G_RETURN(r);
}

// 801CE854 (obj): calls 801CFE14 with obj (which sets the word at +0), then stores
// 802389EC at +0, 0 at +0x10, a halfword 0 at +0x14 and bytes 0 at +0x16 to +0x19, in
// that order; returns obj. Looks like a constructor that runs its base's first and then
// sets its own table of virtual functions (a guess from the shape). Time: 6 before the
// call, 17 after. Callers: 801C7D30 (in 801C7CEC), 801C7DCC (in 801C7D74).
void Init802389EC_801CE854(void) {
    uint32_t obj = G_ARG(0);
    g_charge(6);
    g_call(INIT_BASE_801CFE14);
    g_charge(17);
    g_write32(obj, WORD_802389EC);
    g_write32(obj + 0x10, 0);
    g_write16(obj + 0x14, 0);
    g_write8(obj + 0x16, 0);
    g_write8(obj + 0x17, 0);
    g_write8(obj + 0x18, 0);
    g_write8(obj + 0x19, 0);
    G_RETURN(obj);
}

// 801D13D0 (obj): when the word at +8 is not 0, calls 801976A8 with it and then sets the
// word at +8 to 0. Returns 0 when there was nothing (the word loaded), else the callee's
// result. Time: 8 for the test; with nothing 6 more (14); else 1 before the call, then
// 2 and 6 after it (8). Caller: 801C9988 (in 801C9698).
void ReleaseField8_801D13D0(void) {
    uint32_t obj = G_ARG(0);
    uint32_t v = g_read32(obj + 8);
    if (v == 0) {
        g_charge(8 + 6);
        G_RETURN(0);
        return;
    }
    g_charge(8 + 1);
    g_set_gpr(3, v);
    g_call(RETURN_ZERO_801976A8);
    g_charge(2 + 6);
    g_write32(obj + 8, 0);
}

// 801D145C (obj, x): calls 8019769C with (x, 805DC1C0), stores its result at obj + 8,
// reads it back and returns 1 if it is not 0, else 0. Time: 8 before the call, 11 after.
// Callers: 801950A0 (in 80195048), 801C9994 (in 801C9698), 801CACB8 (in 801CAC88),
// 801CB9D0 (in 801CB778).
void SetField8FromCall_801D145C(void) {
    uint32_t obj = G_ARG(0), x = G_ARG(1);
    g_charge(8);
    g_set_gpr(3, x);
    g_set_gpr(4, CONST_805DC1C0);
    g_call(ADDRESS_8019769C);
    g_charge(11);
    g_write32(obj + 8, g_gpr(3));
    G_RETURN(g_read32(obj + 8) != 0);
}

// 801D1EB0 (rec, flag): picks a value v by the halfword at rec + 2 (the kind) and the low
// byte of flag, then stores the high half of v at +4, its low half at +6, and (flag's low
// byte not 0) as a halfword at +0, twice; returns v.
//   kind 0:    flag set: the word at +0x14; else 801D8164's result * 2 + 2.
//   kind 10:   flag set: the word at +0x14; else 801D8164's result >> 1 (unsigned).
//   kind 0x19: flag set: the word at +0x14; else 801D8164's result.
//   any other kind: v is rec itself (r3 is not changed on that path; taken as found).
// 801D8164 is called with r3 = rec and r4 = flag as the original leaves them. Time (the
// call's block charged before it): kind 0: 10+1+2+2, then 2 (flag) or 1 / call / 2, then
// 16: 33 or 34; kind 10: 10+2, then 2 or 1 / call / 2, then 16: 30 or 31; kind 0x19:
// 10+1+2+2, then 2 or 1 / call / 1, then 16: 33 either way; another kind below 10:
// 10+1+2+1+16 = 30; above 10: 10+1+2+1+16 = 30.
// Callers: 801D1E68 (in 801D1A90), 801D32F8 (in 801D30B0).
void SetHalvesByKind_801D1EB0(void) {
    uint32_t rec = G_ARG(0), flag = G_ARG(1);
    uint32_t b = flag & 0xFF;
    int32_t kind = (int32_t)g_read16(rec + 2);
    uint32_t v = rec;
    unsigned charge = 10;
    if (kind == 10) {
        charge += 2;
        if (b != 0) {
            charge += 2;
            v = g_read32(rec + 0x14);
        } else {
            g_charge(charge + 1);
            g_call(GLOBAL_801D8164);
            charge = 2;
            v = g_gpr(3) >> 1;
        }
    } else if (kind < 10) {
        charge += 1 + 2;
        if (kind == 0) {
            charge += 2;
            if (b != 0) {
                charge += 2;
                v = g_read32(rec + 0x14);
            } else {
                g_charge(charge + 1);
                g_call(GLOBAL_801D8164);
                charge = 2;
                v = (g_gpr(3) << 1) + 2;
            }
        } else {
            charge += 1;
        }
    } else {
        charge += 1 + 2;
        if (kind == 0x19) {
            charge += 2;
            if (b != 0) {
                charge += 2;
                v = g_read32(rec + 0x14);
            } else {
                g_charge(charge + 1);
                g_call(GLOBAL_801D8164);
                charge = 1;
                v = g_gpr(3);
            }
        } else {
            charge += 1;
        }
    }
    g_charge(charge + 16);
    g_write16(rec + 4, (uint16_t)(v >> 16));
    g_write16(rec + 6, (uint16_t)v);
    g_write16(rec, b != 0);
    g_write16(rec, b != 0);
    G_RETURN(v);
}
