// Small functions of the module around 8008E000-80097000: field accessors, a key-to-float
// table lookup, and two more operations on the pointer stack of state_stacks.c (which
// they belong with: PtrStack_Push, PtrStack_Pop).
//
// Time: each function charges its own blocks as the generated code does
// (gen/dolrecomp/generated/chunks/); the block with a `bl` is charged before the call,
// and the callee passes its own time.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    TABLE168 = 0x80434854,       // 168-byte (0xA8) records
    HALF_8A9C = 0x805D8A9C,      // u16, r13 - 0x64E4
    KEY_COUNT = 0x805D8A90,      // s32, r13 - 0x64F0
    KEYS = 0x80259420,           // u32 keys ...
    KEY_VALUES = 0x80259448,     // ... and a float for each, 0x28 bytes further on
    PTR_STACK = 0x80436CB4,      // u32[50]
    PTR_DEPTH = 0x805D8AC0,      // s32
    PTR_TOP_A = 0x805D8AC8,      // u32: copy of the top entry
    PTR_TOP_B = 0x805D938C,      // u32: another copy of the top entry
    PTR_STACK_SIZE = 50,
    TRANSFORM_INIT = 0x80075648, // Transform_Init_80075648: (t)
    IS_NON_ZERO = 0x80096138,    // IsNonZero: (x) -> x != 0
};

// lfs: the single at addr widened to double exactly, a NaN keeping its payload (as
// load_single in float_fields_r2e.c).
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

// 8008E420 (i) -> the word at +0xA4 of the 168-byte record number i (the low half of
// r3, sign-extended) of the table at 80434854. What the records are is not known.
// No call; 9.
void Table80434854_FieldA4_8008E420(void) {
    g_charge(9);
    int32_t i = (int16_t)G_ARG(0);
    G_RETURN(g_read32(TABLE168 + (uint32_t)i * 0xA8 + 0xA4));
}

// 800919C0 (p, value): the word at p + 0x2C = value. No call; 2.
void SetField2C_800919C0(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x2C, G_ARG(1));
}

// 8009288C (): the halfword at 805D8A9C = 0. What it counts is not known. No call; 3.
void ClearHalf805D8A9C_8009288C(void) {
    g_charge(3);
    g_write16(HALF_8A9C, 0);
}

// 80093738 (key) -> f1: looks the word key up among the first n words at 80259420
// (n = the signed word at 805D8A90), first match wins, and returns the single at the
// same index of the table 0x28 bytes further on (80259448); 1000000.0 (the constant at
// 805DA9E0) when n <= 0 or nothing matches. Ten keys fit before the values start; n is
// not checked against that. What the keys and values are is not known. No call.
// Time: 8, then 6 for each key passed over; 8 more on a match, 2 more otherwise
// (16 + 6i for a match at index i, 10 + 6n with none).
void LookupFloatByKey_80093738(void) {
    uint32_t key = G_ARG(0);
    int32_t n = (int32_t)g_read32(KEY_COUNT);
    unsigned charge = 8;
    for (int32_t i = 0; i < n; i++) {
        if (g_read32(KEYS + 4 * (uint32_t)i) == key) {
            g_charge(charge + 8);
            g_set_fpr_single(1, load_single(KEY_VALUES + 4 * (uint32_t)i));
            return;
        }
        charge += 6;
    }
    g_charge(charge + 2);
    g_set_fpr_single(1, 1000000.0);
}

// 80093788 (p, value): the word at p + 0x30 = value. No call; 2.
void SetField30_80093788(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x30, G_ARG(1));
}

// 80093790 (p) -> the word at p + 0x30. No call; 2.
void GetField30_80093790(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x30));
}

// 800937A8 (p) -> the word at p + 0x38. No call; 2.
void GetField38_800937A8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x38));
}

// 80096114 (p) -> 2 if bit 0x200 of the word at p + 0x30 is set, else 0 (the bit moved
// down by 8). What the flag means is not known. No call; 3.
void Field30Bit200As2_80096114(void) {
    g_charge(3);
    G_RETURN((g_read32(G_ARG(0) + 0x30) >> 8) & 2);
}

// Copies entry depth - 1 into the two globals (as publish_top in state_stacks.c).
static void publish_top(int32_t depth) {
    uint32_t top = g_read32(PTR_STACK + 4 * (uint32_t)depth - 4);
    g_write32(PTR_TOP_A, top);
    g_write32(PTR_TOP_B, top);
}

// 80095070 (): resets the pointer stack to its bottom entry: depth = 0, then
// Transform_Init on the pointer in entry 0 (so the bottom entry points to a transform
// record), then depth = depth + 1 (read again after the call) and the top published.
// All six direct callers were checked: none reads r3 afterwards. Time: 9 before the
// call, 15 after. Frame 0x10: the back chain at sp - 0x10 and the return address at
// sp + 4.
void PtrStack_ResetToBase_80095070(void) {
    uint32_t sp = g_gpr(1);
    g_charge(9);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(PTR_DEPTH, 0);
    g_set_gpr(3, g_read32(PTR_STACK));
    g_set_gpr(1, sp - 0x10);
    g_call(TRANSFORM_INIT);
    g_set_gpr(1, sp);
    g_charge(15);
    int32_t depth = (int32_t)g_read32(PTR_DEPTH) + 1;
    g_write32(PTR_DEPTH, (uint32_t)depth);
    publish_top(depth);
}

// 800950CC () -> 0 if the stack is full (depth exactly 50), else 1: pushes the bottom
// entry (entry 0, read before anything is written) again and publishes it as the top.
// No call. Time: full 5, otherwise 17.
void PtrStack_PushBase_800950CC(void) {
    int32_t depth = (int32_t)g_read32(PTR_DEPTH);
    if (depth == PTR_STACK_SIZE) {
        g_charge(5);
        G_RETURN(0);
        return;
    }
    g_charge(17);
    uint32_t base = g_read32(PTR_STACK);
    g_write32(PTR_DEPTH, (uint32_t)(depth + 1));
    g_write32(PTR_STACK + 4 * (uint32_t)depth, base);
    publish_top(depth + 1);
    G_RETURN(1);
}

// 8009685C (p) -> the word at p + 0x18 if IsNonZero(p), else p (that is, 0). Time: 6
// before the call; after it 10 when p is not 0, 9 when it is. Frame 0x10: the back
// chain at sp - 0x10, the return address at sp + 4, r31 saved at sp - 4 and holding p
// during the call.
void Field18IfNonNull_8009685C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(6);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    g_call(IS_NON_ZERO);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    if (g_gpr(3) & 0xFF) {
        g_charge(10);
        G_RETURN(g_read32(p + 0x18));
    } else {
        g_charge(9);
        G_RETURN(p);
    }
}
