// Functions of 800EE528-8011C0B0 that call one or two other game functions: a record
// copy into a field, three reads through the same chain of two pointers, two setters of
// a value-and-type record that get the value from a call, and the cached "entry after
// this one's subtree" of a table of 12-byte entries. What the records are is not known.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers); "no direct caller" means reached through a pointer. Each builds the
// original's stack frame on every path (docs/NATIVE.md, "The stack frame"). Time: the function's own blocks as the generated code charges
// them, the block with the `bl` before the call; the callee passes its own.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    RECORD84_COPY_800787DC = 0x800787DC,       // native: Record84_Copy (dst, src)
    GET_WORD4_8006C4CC = 0x8006C4CC,           // native: GetWord4_8006C4CC (p) -> word at p + 4
    GET_WORD0_8004AC4C = 0x8004AC4C,           // native: GetField00 (p) -> word at p
    GET_FLOAT_2E8_80074A1C = 0x80074A1C,       // native: Record252_GetFloat2E8_80074A1C (index) -> f1
    SET_VEC_COMPONENT_8011C070 = 0x8011C070,   // native: SetVecComponent_8011C070 (which, vec, f1)
    NEXT_SHALLOWER_80135F6C = 0x80135F6C,      // native: NextShallowerEntry_80135F6C (entry) -> entry
    ZERO_805DB548 = 0x805DB548,                // the single 0.0 (.sdata2, r2 - 0x6498)
    ZERO_805DB660 = 0x805DB660,                // the single 0.0 (.sdata2, r2 - 0x6380)
    INDEX_805D9260 = 0x805D9260,               // a byte (.sbss, r13 - 0x5D20): a record number
};

// stwu r1, -size(r1) and the return address at sp + 4, as the prologue writes them;
// r1 = the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }

// lwz rN from its slot, as the epilogue does.
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// What lfs leaves in a register for these 32 bits: the single widened to double
// exactly; a NaN keeps its payload. As load_single in float_fields_r2e.c, from the bits.
static double widen_single(uint32_t bits) {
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

// The 32 bits that `stfs` stores from a register holding a double: picked out of the
// double in the single's normal range (and for zero, infinity and NaN); the significand
// shifted right in its denormal range. As store_single_bits in float_matrix_vector.c.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// 800EE528 (obj, src): calls Record84_Copy (obj + 0x18, src): the 84 bytes at src are
// copied to obj + 0x18. r4 goes on as it comes. The original leaves in r3 what the
// callee leaves (a word of the copy); none of the four callers reads it (each loads
// r0 and r3 or r4 anew straight after), and the callee is declared VOID already, so
// this is VOID too. Callers: 800EDD50, 800EDE60, 800EDED4 (in 800ED3D0), 800EE4D0 (in
// 800EE49C). Time: 5 before the call, 5 after. Frame 0x10: back chain, return address.
void CopyRecord84ToField18_800EE528(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(5);
    g_set_gpr(3, G_ARG(0) + 0x18);
    g_call(RECORD84_COPY_800787DC);
    g_set_gpr(1, sp);
    g_charge(5);
}

// The chain the next three functions follow from their first argument x:
//   a = GetWord4_8006C4CC (x)     (the word at x + 4), called with r3 = x as it comes;
//   b = the word at a + 8; when it is 0 the chain ends;
//   c = GetField00 (b)            (the word at b); when it is 0 the chain ends.

// 800F0A20 (x) -> the word at c + 0x148, or 0 when the chain ends early. 15 direct
// callers, the first 800EEC9C. Time: 4 before the first call, 3 after; then 2 + 5 when
// b is 0; else 1 before the second call and 2 after, then 2 + 5 when c is 0, else
// 1 + 5. Frame 0x10: back chain, return address.
void ChainWord148_800F0A20(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(GET_WORD4_8006C4CC);
    uint32_t b = g_read32(g_gpr(3) + 8);
    if (b == 0) {
        g_charge(3 + 2 + 5);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(3 + 1);
    g_set_gpr(3, b);
    g_call(GET_WORD0_8004AC4C);
    uint32_t c = g_gpr(3);
    if (c == 0) {
        g_charge(2 + 2 + 5);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(2 + 1 + 5);
    G_RETURN(g_read32(c + 0x148));
    g_set_gpr(1, sp);
}

// 800FFAE0 (x, out) -> 1 or 0. d = the word at c + 0x148. When the chain ends early,
// or d is 0, or bit 0 of the word at d + 4 is clear, the result is 0 and nothing is
// written. Otherwise the three words at d + 0x34, + 0x38 and + 0x3C are copied to out,
// each read just before it is written (three floats, a vector, by the use other
// functions make of such triples; a guess), and the result is 1. Both callees are
// called with r4 = out, as it comes. Callers: 800F31CC (in 800F3194), 801020D0 (in
// 80101FEC). Time: 6 before the first call, 3 after; then 2 + 6 when b is 0; else 1
// before the second call and 2 after; then 2 + 6 when c is 0; else 3, then 2 + 6 when
// d is 0; else 3, then 2 + 6 when the bit is clear, else 7 + 6.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = out during the calls).
void ChainVec34IfBit0_800FFAE0(void) {
    uint32_t out = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    g_charge(6);
    g_call(GET_WORD4_8006C4CC);
    uint32_t b = g_read32(g_gpr(3) + 8);
    if (b == 0) {
        g_charge(3 + 2 + 6);
        G_RETURN(0);
        load_reg(31, frame + 0xC);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(3 + 1);
    g_set_gpr(3, b);
    g_call(GET_WORD0_8004AC4C);
    uint32_t c = g_gpr(3);
    if (c == 0) {
        g_charge(2 + 2 + 6);
        G_RETURN(0);
        load_reg(31, frame + 0xC);
        g_set_gpr(1, sp);
        return;
    }
    uint32_t d = g_read32(c + 0x148);
    if (d == 0) {
        g_charge(2 + 3 + 2 + 6);
        G_RETURN(0);
        load_reg(31, frame + 0xC);
        g_set_gpr(1, sp);
        return;
    }
    if ((g_read32(d + 4) & 1) == 0) {
        g_charge(2 + 3 + 3 + 2 + 6);
        G_RETURN(0);
        load_reg(31, frame + 0xC);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(2 + 3 + 3 + 7 + 6);
    g_write32(out + 0, g_read32(d + 0x34));
    g_write32(out + 4, g_read32(d + 0x38));
    g_write32(out + 8, g_read32(d + 0x3C));
    G_RETURN(1);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80106F14 (x, out) -> 1: fills the value-and-type record at out with three words and
// the type 0x15 (the type TaggedValue_SetThreeWordsTag15 stores with three words; a
// vector, a guess). The type is stored first, after b is read and before it is tested.
// With the whole chain there, the words at c + 0x3C and c + 0x40 are read, stored at
// out + 0 and out + 4, then the word at c + 0x44 is read and stored at out + 8. When
// the chain ends early (b or c is 0) the single 0.0 at 805DB548 is stored three times
// instead, and on that path f0 is left holding it (the only float register the
// original touches, and only there). Both callees are called with r4 = out, as it
// comes. No direct caller. Time: 6 before the first call, 5 after; then 5 + 6 when b
// is 0; else 1 before the second call and 2 after, then 5 + 6 when c is 0, else 8 + 6.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = out during the calls).
void TaggedValue_SetChainVec3C_80106F14(void) {
    uint32_t out = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    g_charge(6);
    g_call(GET_WORD4_8006C4CC);
    uint32_t b = g_read32(g_gpr(3) + 8);
    g_write32(out + 0xC, 0x15);
    uint32_t c = 0;
    if (b == 0) {
        g_charge(5);
    } else {
        g_charge(5 + 1);
        g_set_gpr(3, b);
        g_call(GET_WORD0_8004AC4C);
        c = g_gpr(3);
        g_charge(2);
    }
    if (c != 0) {
        g_charge(8 + 6);
        uint32_t w0 = g_read32(c + 0x3C), w1 = g_read32(c + 0x40);
        g_write32(out + 0, w0);
        g_write32(out + 4, w1);
        g_write32(out + 8, g_read32(c + 0x44));
    } else {
        g_charge(5 + 6);
        uint32_t zero = g_read32(ZERO_805DB548);
        g_write32(out + 0, zero);
        g_write32(out + 4, zero);
        g_write32(out + 8, zero);
        g_set_fpr_single(0, widen_single(zero));
    }
    G_RETURN(1);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 801072C0 (unused, out) -> 1: calls Record252_GetFloat2E8_80074A1C with the byte at
// 805D9260 (a record number), stores the float it returns at out + 0 as a single and 8
// at out + 0xC (a value and its type; 8 would then be the type of a float, a guess).
// The callee is called with r4 = out, as it comes. Float registers: f1 is left as the
// callee leaves it (the float stored); the original touches no other. No direct
// caller. Time: 7 before the call, 10 after.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = out during the call).
void TaggedValue_SetRecordFloat2E8_801072C0(void) {
    uint32_t out = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    g_charge(7);
    g_set_gpr(3, g_read8(INDEX_805D9260));
    g_call(GET_FLOAT_2E8_80074A1C);
    g_charge(10);
    g_write32(out + 0, store_single_bits(g_fpr(1)));
    g_write32(out + 0xC, 8);
    G_RETURN(1);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80116DF8 (owner, entry) -> entry: entry is a 12-byte entry of a table. When its
// halfword at +8 (unsigned) is not 0 the result is entry + 12 * that halfword.
// Otherwise NextShallowerEntry_80135F6C (owner + 0xC) is called, with r4 = entry as it
// comes; its result is returned, and (result - entry) / 12, a signed division that
// rounds towards zero, is stored in the halfword at entry + 8 (its low 16 bits).
// So the halfword caches how many entries on the result lies; the next call with this
// entry takes the first path. Callers: 80116E94 (in 80116E80), 80116EDC (in 80116EA8),
// 80116F40 (in 80116F0C), 80117040 (in 80117020), 801170B4 (in 80117074). Time: 8,
// then 5 + 6 for a set halfword (19); else 2 before the call and 12 + 6 after.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = entry), on both paths.
void EntryAfterSubtreeCached_80116DF8(void) {
    uint32_t owner = G_ARG(0), entry = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, entry);
    uint32_t skip = g_read16(entry + 8);
    if (skip != 0) {
        g_charge(8 + 5 + 6);
        G_RETURN(entry + skip * 12);
        load_reg(31, frame + 0xC);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(8 + 2);
    g_set_gpr(3, owner + 0xC);
    g_call(NEXT_SHALLOWER_80135F6C);
    g_charge(12 + 6);
    // (result - entry) / 12 as the original does it: the high word of the product with
    // 0x2AAAAAAB, shifted right by one (signed), plus 1 when that is negative.
    int32_t distance = (int32_t)(g_gpr(3) - entry);
    int32_t quotient = (int32_t)(((int64_t)0x2AAAAAAB * (int64_t)distance) >> 32) >> 1;
    quotient += (int32_t)((uint32_t)quotient >> 31);
    g_write16(entry + 8, (uint16_t)quotient);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8011C0B0 (which, out, f1 = value): the three words at out are set to the single 0.0
// read from 805DB660, then SetVecComponent_8011C070 (which, out, value) is called with
// the arguments as they come (it stores value in component which - 1 of out for which
// 1 to 3, else nothing), then 0x15 is stored at out + 0xC (the type of three floats in
// a value-and-type record, as in 80106F14 above). r3 is left as it came: the callee
// does not change it. Float registers: f0 is left holding the 0.0 (set before the
// call, as in the original); f1 is not changed. Callers: 8011C3E8, 8011C448 (in
// 8011C0F4). Time: 10 before the call, 8 after.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = out during the call).
void TaggedValue_SetOneVecComponent_8011C0B0(void) {
    uint32_t out = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    g_charge(10);
    uint32_t zero = g_read32(ZERO_805DB660);
    g_write32(out + 0, zero);
    g_write32(out + 4, zero);
    g_write32(out + 8, zero);
    g_set_fpr_single(0, widen_single(zero));
    g_call(SET_VEC_COMPONENT_8011C070);
    g_charge(8);
    g_write32(out + 0xC, 0x15);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}
