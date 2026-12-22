// Functions of 80029358-80033AD0: clears before a call, a record of parameters filled in
// before a call, the reset of a record holding a halfword array and four floats, setters
// and getters of globals in the structure at 803E7C0C and in .sbss, walks of two object
// lists, a bit setter by kind, and a push and a pop of a stack of halfword states around
// 80032BCC. What the records and the states are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged before
// it, and the callee passes its own time. The functions that call others build the
// original's stack frame around their calls (back chain, return address, saved registers
// in their slots, the callee-saved registers holding during each call what the original
// has in them; docs/NATIVE.md, "The stack frame"); each comment says which. Each callee gets the argument
// registers the original sets and the others as they stand. Callers named are every
// direct `bl` site (tools/blocks.py --callers).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALLEE_800291CC = 0x800291CC,                // (the word at p, ...): not known
    CALLEE_80029424 = 0x80029424,                // (the word at p, ...): not known
    USE_PARAMS_8002C9B8 = 0x8002C9B8,            // (the record at 803DC4F4)
    COUNT_UP_800306E8 = 0x800306E8,              // native: () -> a byte
    GLOBAL_803E8204_80030F5C = 0x80030F5C,       // native: () -> the first of a chain
    CHAIN_FIRST_MARKED10_80030F6C = 0x80030F6C,  // native: (p, 0) -> the next, or 0
    LOOKUP_TABLE_801FA430_80031D00 = 0x80031D00, // native: (x) -> a word
    SET_STATE_80032BCC = 0x80032BCC,             // (state, a halfword): changes the state
    CHAIN_BYTE90_WORD4_IS88_80058C64 = 0x80058C64,  // native: (p) -> 0/1
    CALLEE_8003FD3C = 0x8003FD3C,                // (object, ...): not known
    PARAMS_803DC4F4 = 0x803DC4F4,                // a record of parameters (.bss)
    BIG_STRUCT_803E7C0C = 0x803E7C0C,            // global_state_r4a.c
    BYTE_803E7C2B = 0x803E7C2B,                  // 803E7C0C + 0x1F
    NAMED_LIST_803E9760 = 0x803E9760,            // 803E7C0C + 0x1B54
    STATE_STACK_803E5BC0 = 0x803E5BC0,           // words; the depth is at 805D84F8
    TABLE_80240078 = 0x80240078,                 // 20 records of 0x50 bytes (.data)
    LIST_COUNT_801FA418 = 0x801FA418,            // a count; +0x10 and +0x18: two arrays
    HALF_805D84CC = 0x805D84CC,                  // .sbss, r13 - 0x6AB4
    HALF_805D84CE = 0x805D84CE,                  // .sbss, r13 - 0x6AB2
    WORD_805D84E4 = 0x805D84E4,                  // .sbss, r13 - 0x6A9C
    BYTE_805D84E8 = 0x805D84E8,                  // .sbss, r13 - 0x6A98
    STATE_805D84F4 = 0x805D84F4,                 // .sbss, r13 - 0x6A8C: the current state
    STATE_DEPTH_805D84F8 = 0x805D84F8,           // .sbss, r13 - 0x6A88
    BYTE_805D7010 = 0x805D7010,                  // .sdata, r13 - 0x7F70
    ZERO_805D9FB0 = 0x805D9FB0,                  // the single 0.0 (.sdata2, r2 - 0x7A30)
};

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp, which the epilogue puts back
// in r1.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz rN back from it.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// small_fields_r8f.c.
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

// 80029358 (p, r4, r5, r6, out): the halfwords at out, 805D84CC and 805D84CE are set to
// 0, then, when p is not null, 800291CC is called with the word at p and r4-r10 as they
// came. r3 is left at p (0) or as the call leaves it. Frame (on both paths): 0x10 bytes,
// no saved register. Caller: 8002F6B0. Time: 9; 2 before the call; 5.
void ClearThenCall800291CC_80029358(void) {
    uint32_t p = G_ARG(0), out = G_ARG(4);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    g_write16(out, 0);
    g_write16(HALF_805D84CC, 0);
    g_write16(HALF_805D84CE, 0);
    if (p != 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(p));
        g_call(CALLEE_800291CC);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 800295D0 (p, r4, r5, r6, r7, out): as 80029358, with out in r8 and 80029424 called.
// Frame (on both paths): 0x10 bytes, no saved register. Callers: 80027834, 80028598.
// Time: 9; 2 before the call; 5.
void ClearThenCall80029424_800295D0(void) {
    uint32_t p = G_ARG(0), out = G_ARG(5);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    g_write16(out, 0);
    g_write16(HALF_805D84CC, 0);
    g_write16(HALF_805D84CE, 0);
    if (p != 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(p));
        g_call(CALLEE_80029424);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8002CA7C (a, b, c, d, e, f, g, h, plus a ninth argument on the stack) fills the record
// at 803DC4F4: byte +0x68 = h (r10), byte +0x69 = the ninth argument's low byte (the byte
// at the caller's r1 + 0xB), +0x6C = a, +0x70 = c, +0x74 = b, +0x50 = d, +0x24 = e, +0x58 =
// 0x01FFFFFF, +0x48 = f, halfword +0x4C = g; then, when a and d are not null and the
// signed halfwords at a, d, a + 2 and d + 2 are all non-zero, calls 8002C9B8 with the
// record and r4-r10 as they came. That a and d hold a width and a height (two rectangles
// or images) is a guess from the tests. r3 is left at a, or as the call leaves it.
// Frame (on every path): 0x10 bytes, r31 at +0xC, r31 = the ninth argument's byte
// during the call. Callers: 800351BC, 800353C0, 800358A0. Time: 21; then 2, 3, 3, 3 and
// 3 for the tests passed; 1 when the last fails, 2 before the call; 6.
void FillParams803DC4F4_8002CA7C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    uint32_t e = G_ARG(4), f = G_ARG(5), g = G_ARG(6), h = G_ARG(7);
    g_charge(21);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    uint8_t ninth = g_read8(sp + 0xB);
    g_set_gpr(31, ninth);
    g_write8(PARAMS_803DC4F4 + 0x68, (uint8_t)h);
    g_write8(PARAMS_803DC4F4 + 0x69, ninth);
    g_write32(PARAMS_803DC4F4 + 0x6C, a);
    g_write32(PARAMS_803DC4F4 + 0x70, c);
    g_write32(PARAMS_803DC4F4 + 0x74, b);
    g_write32(PARAMS_803DC4F4 + 0x50, d);
    g_write32(PARAMS_803DC4F4 + 0x24, e);
    g_write32(PARAMS_803DC4F4 + 0x58, 0x01FFFFFFu);
    g_write32(PARAMS_803DC4F4 + 0x48, f);
    g_write16(PARAMS_803DC4F4 + 0x4C, (uint16_t)g);
    if (a == 0)
        goto out;
    g_charge(2);
    if (d == 0)
        goto out;
    g_charge(3);
    if ((int16_t)g_read16(a) == 0)
        goto out;
    g_charge(3);
    if ((int16_t)g_read16(d) == 0)
        goto out;
    g_charge(3);
    if ((int16_t)g_read16(a + 2) == 0)
        goto out;
    g_charge(3);
    if ((int16_t)g_read16(d + 2) == 0) {
        g_charge(1);
        goto out;
    }
    g_charge(2);
    g_set_gpr(3, PARAMS_803DC4F4);
    g_call(USE_PARAMS_8002C9B8);
out:
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8002D24C (p) resets a record: the n halfwords of the array at the word at p + 0xC (n
// the signed halfword at p + 2; none when n <= 0) are set to 0, the word at p + 0xC being
// read again for every halfword; then the word at p + 0x14 = 0, the halfword at p + 4 = 0,
// the word at p + 0x18 = 0 and the singles at p + 0x1C, +0x20, +0x24, +0x28 = 0.0 (the
// constant at 805D9FB0). The original clears eight halfwords a pass while more than eight
// are left, then one a pass. f0 is left holding that 0.0 (lfs: both halves), on every
// path; no other float register is touched. Caller: 8002D9BC. Time: 8; 14 for n <= 0;
// otherwise 3, and for n > 8 also 3, 3 for the first test and 26 for each pass of eight;
// then 4, 3 for the first test and 4 for each halfword left; 14.
void ResetHalfArrayRecord_8002D24C(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    int32_t n = (int16_t)g_read16(p + 2);
    int32_t i = 0;
    if (n > 0) {
        g_charge(3);
        if (n > 8) {
            g_charge(3);
            int32_t stop = (int16_t)(n - 8);
            uint32_t offset = 0;
            g_charge(3);
            while ((int16_t)i < stop) {
                g_charge(26);
                for (uint32_t k = 0; k < 16; k += 2)
                    g_write16(g_read32(p + 0xC) + offset + k, 0);
                offset += 16;
                i += 8;
            }
        }
        g_charge(4);
        uint32_t offset = (uint32_t)(int32_t)(int16_t)i << 1;
        g_charge(3);
        while ((int16_t)i < n) {
            g_charge(4);
            g_write16(g_read32(p + 0xC) + offset, 0);
            i++;
            offset += 2;
        }
    }
    g_charge(14);
    uint32_t zero_bits = g_read32(ZERO_805D9FB0);
    double zero = load_single(ZERO_805D9FB0);
    g_write32(p + 0x14, 0);
    g_write16(p + 4, 0);
    g_write32(p + 0x18, 0);
    g_write32(p + 0x1C, zero_bits);
    g_write32(p + 0x20, zero_bits);
    g_write32(p + 0x24, zero_bits);
    g_write32(p + 0x28, zero_bits);
    g_set_fpr_single(0, zero);
}

// 800306E0 (value): the word at 805D84E4 = value. Caller: 8013C4C8. Time: 2.
void SetWord805D84E4_800306E0(void) {
    g_charge(2);
    g_write32(WORD_805D84E4, G_ARG(0));
}

// 80030AB8 (): when the byte at 805D7010 is 0xFF, it is set to the low byte of
// CountUp805D84E0ClearFirst_800306E8 (); then the byte at 805D84E8 = 0xFF. r3 is left as
// it came, or as the call leaves it. Frame (on both paths): 0x10 bytes, no saved
// register. Caller: 8003C118. Time: 6; 1 before the call and 1 after; 7.
void InitByte805D7010_80030AB8(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read8(BYTE_805D7010) == 0xFF) {
        g_charge(1);
        g_call(COUNT_UP_800306E8);
        g_charge(1);
        g_write8(BYTE_805D7010, (uint8_t)g_gpr(3));
    }
    g_charge(7);
    g_write8(BYTE_805D84E8, 0xFF);
    g_set_gpr(1, sp);
}

// 80030AF8 () -> 80240078: the word at +0x10 of each of the 20 records of 0x50 bytes at
// 80240078 = -1 (perhaps "none"; a guess). Caller: 80010200. Time: 24.
void ClearTable80240078_80030AF8(void) {
    g_charge(24);
    for (uint32_t k = 0; k < 20; k++)
        g_write32(TABLE_80240078 + 0x10 + k * 0x50, 0xFFFFFFFFu);
    G_RETURN(TABLE_80240078);
}

// 8003107C () -> 0: for each p of the chain that Global803E8204_80030F5C () starts and
// Chain_FirstMarked10_80030F6C (p, 0, with r5 = o as the original leaves it) continues, sets bit 0x40 of the byte at o + 0x29, o
// being the word at (the word at (the word at p + 0xC) + 4) + 4. Caller: 8003C24C.
// Frame: 0x10 bytes, no saved register. Time: 4 before the first call; 1; for each p 2
// (the test) and 8 before the call; 2 and 5 at the end.
void MarkChainObjects_8003107C(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(GLOBAL_803E8204_80030F5C);
    g_charge(1);
    for (;;) {
        g_charge(2);
        uint32_t p = g_gpr(3);
        if (p == 0)
            break;
        g_charge(8);
        uint32_t o = g_read32(g_read32(g_read32(p + 0xC) + 4) + 4);
        g_write8(o + 0x29, g_read8(o + 0x29) | 0x40);
        g_set_gpr(4, 0);
        g_set_gpr(5, o);
        g_call(CHAIN_FIRST_MARKED10_80030F6C);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80031BD8 () walks n entries (n the word at 801FA418) of two arrays at once: words w at
// the word at 801FA430, and records r of 0x80 bytes at the word at 801FA428. For each,
// with o the word at r + 4 and q the word at o + 4: when q is not null and its first word
// is not -1, 8003FD3C (o) is called when either the byte at q + 0x10 is 7 and the bit of value 4 of
// the byte at x + 0x29 is clear (x the word at (the word at w + 4) + 4), or bit 0x20000 of
// the word at q + 0x20 is set and ChainByte90AndWord4Is88_80058C64 (r) is not 0 (tested
// in that order: the second when the first does not hold, or for another byte). Then,
// when w (read again after any call) is null, the word at r + 0x14 = 0. The calls get q
// in r4 (or as 80058C64 leaves it). r3 is left as the original leaves it: 801FA418, x,
// or the last call's result. Caller: 80037110. Time: 14; for each entry 2 (the test) and
// 4, then 3 and 3 for the tests on q passed; byte 7: 7, then 2 before the call; then 3,
// and for the bit set 2 before the call of 80058C64, 2 after, 2 before the call of
// 8003FD3C; then 3, and 2 more for a null w; 2; 2 and 9 at the end. Frame: 0x20 bytes,
// r31 at +0x1C, r30 at +0x18, r29 at +0x14, r28 at +0x10; during the calls r31 = o, r30
// = the address of w, r29 = the end of the words and r28 = r. 8003FD3C can switch
// threads (tools/g_call_check.py).
void WalkObjectRecords_80031BD8(void) {
    g_charge(14);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    save_reg(28, frame + 0x10);
    uint32_t count = g_read32(LIST_COUNT_801FA418);
    g_set_gpr(3, LIST_COUNT_801FA418);
    uint32_t w_at = g_read32(LIST_COUNT_801FA418 + 0x18);
    uint32_t r = g_read32(LIST_COUNT_801FA418 + 0x10);
    uint32_t w_end = w_at + (count << 2);
    g_set_gpr(29, w_end);
    for (;;) {
        g_charge(2);
        if (!(w_at < w_end))
            break;
        g_charge(4);
        g_set_gpr(30, w_at);
        g_set_gpr(28, r);
        uint32_t o = g_read32(r + 4);
        g_set_gpr(31, o);
        uint32_t q = g_read32(o + 4);
        g_set_gpr(4, q);
        if (q == 0)
            goto next;
        g_charge(3);
        if ((int32_t)g_read32(q) == -1)
            goto next;
        g_charge(3);
        if (g_read8(q + 0x10) == 7) {
            g_charge(7);
            uint32_t x = g_read32(g_read32(g_read32(w_at) + 4) + 4);
            g_set_gpr(3, x);
            if (((g_read8(x + 0x29) >> 2) & 1) != 1)
                goto call;
        }
        g_charge(3);
        if ((g_read32(q + 0x20) & 0x20000u) == 0)
            goto next;
        g_charge(2);
        g_set_gpr(3, r);
        g_call(CHAIN_BYTE90_WORD4_IS88_80058C64);
        g_charge(2);
        if (g_gpr(3) == 0)
            goto next;
    call:
        g_charge(2);
        g_set_gpr(3, o);
        g_call(CALLEE_8003FD3C);
    next:
        g_charge(3);
        if (g_read32(w_at) == 0) {
            g_charge(2);
            g_write32(r + 0x14, 0);
        }
        g_charge(2);
        r += 0x80;
        w_at += 4;
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 80031CBC (x, y) -> 1 when y is not null and LookupTable801FA430_80031D00 (x, with y
// still in r4) is y, else 0. Caller: 80105370. Time: 6; 2 for a null y; else 1 before
// the call, 3 after; 6. Frame (on both paths): 0x10 bytes, r31 at +0xC, r31 = y during
// the call.
void LookupIs_80031CBC(void) {
    uint32_t y = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, y);
    uint32_t result;
    if (y == 0) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(1);
        g_call(LOOKUP_TABLE_801FA430_80031D00);
        g_charge(3);
        result = g_gpr(3) == y ? 1 : 0;
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 80031EE0 () -> 803E7C49, the address of the byte at +0x3D of the structure at 803E7C0C.
// Caller: 8003B704. Time: 4.
void Address803E7C49_80031EE0(void) {
    g_charge(4);
    G_RETURN(BIG_STRUCT_803E7C0C + 0x3D);
}

// 80032030 () -> 803E7C2B, the address of the byte at +0x1F of the structure at 803E7C0C.
// Callers: 80035B74, 8003B6F4. Time: 4.
void Address803E7C2B_80032030(void) {
    g_charge(4);
    G_RETURN(BYTE_803E7C2B);
}

// 80032040 () -> 803E7C0C: the byte at 803E7C2B (+0x1F) = 0. Callers: 80035980,
// 800359CC, 8003B6FC. Time: 5.
void ClearByte803E7C2B_80032040(void) {
    g_charge(5);
    g_write8(BYTE_803E7C2B, 0);
    G_RETURN(BIG_STRUCT_803E7C0C);
}

// 80032054 () -> 1 when the byte at 803E7C2B (+0x1F of 803E7C0C) is not 0, else 0.
// Caller: 8003B6E8. Time: 8.
void Byte803E7C2BIsSet_80032054(void) {
    g_charge(8);
    G_RETURN((int8_t)g_read8(BYTE_803E7C2B) != 0 ? 1 : 0);
}

// 800320A8 (p, kind, on): sets or clears one bit (or all) of the word at p by kind
// (unsigned), on being the low byte of its argument. kind 0: on == 1 sets every bit,
// otherwise the word = 0 (written without a read); kind 1: bit 2, set when on == 1;
// kind 2: bit 1, set when on == 1; kind 3: bit 0x8000, set when on == 0; kind 4: bit
// 0x1000, set when on == 1; kind 5: bit 4, set when on == 0; kind 6: bit 0x400000, set
// when on == 0; other kinds: nothing. The inverted kinds suggest flags that mean
// "disabled" (a guess). r3 is never changed. Caller: 80032094. Time: 2 for each kind
// tested before the one matched (kinds tested in the order 0, 2, 1, 3, 4, 5, 6), then 3
// and (5 set, 3 cleared) for kind 0; 3 and (4 set, 5 cleared) for kinds 2, 1 and 4; 2
// and 6 for kind 3; 2 and (4 set, 5 cleared) for kind 5; 2 and (5 set, 6 cleared) for
// kind 6; 14 for any other.
void SetFlagByKind_800320A8(void) {
    uint32_t p = G_ARG(0), kind = G_ARG(1);
    uint8_t on = (uint8_t)G_ARG(2);
    static const uint32_t order[7] = {0, 2, 1, 3, 4, 5, 6};
    int tested;
    for (tested = 0; tested < 7; tested++) {
        g_charge(2);
        if (kind == order[tested])
            break;
    }
    switch (tested == 7 ? 7u : kind) {
    case 0:
        g_charge(3);
        if (on == 1) {
            g_charge(5);
            g_write32(p, g_read32(p) | 0xFFFFFFFFu);
        } else {
            g_charge(3);
            g_write32(p, 0);
        }
        break;
    case 2:
    case 1:
    case 4: {
        uint32_t bit = kind == 2 ? 1u : kind == 1 ? 2u : 0x1000u;
        g_charge(3);
        if (on == 1) {
            g_charge(4);
            g_write32(p, g_read32(p) | bit);
        } else {
            g_charge(5);
            g_write32(p, g_read32(p) & ~bit);
        }
        break;
    }
    case 3:
        g_charge(2 + 6);
        if (on == 0)
            g_write32(p, g_read32(p) | 0x8000u);
        else
            g_write32(p, g_read32(p) & 0xFFFF7FFFu);
        break;
    case 5:
        g_charge(2);
        if (on == 0) {
            g_charge(4);
            g_write32(p, g_read32(p) | 4u);
        } else {
            g_charge(5);
            g_write32(p, g_read32(p) & 0xFFFFFFFBu);
        }
        break;
    case 6:
        g_charge(2);
        if (on == 0) {
            g_charge(5);
            g_write32(p, g_read32(p) | 0x400000u);
        } else {
            g_charge(6);
            g_write32(p, g_read32(p) & 0xFFBFFFFFu);
        }
        break;
    default:
        break;
    }
}

// 80032D0C (state) -> SetState_80032BCC (state's low halfword) as it comes, after the
// current state (the word at 805D84F4) is pushed on the stack of words at 803E5BC0 (the
// depth, the word at 805D84F8, is incremented). The callee gets r4 = 803E5BC0, r5 = the
// new depth, r6 = the old one and r7 = the state pushed, as the original leaves them.
// That 80032BCC switches the game between modes is a guess. Callers: 8005F1E4, 8005F1F0,
// 8005F224, 80137BB8. Frame: 0x10 bytes, no saved register. Time: 13 before the call, 5
// after. 80032BCC can switch threads (tools/g_call_check.py).
void PushStateAndSet_80032D0C(void) {
    uint32_t state = G_ARG(0) & 0xFFFF;
    g_charge(13);
    uint32_t sp = enter_frame(0x10);
    uint32_t depth = g_read32(STATE_DEPTH_805D84F8);
    uint32_t current = g_read32(STATE_805D84F4);
    g_write32(STATE_DEPTH_805D84F8, depth + 1);
    g_write32(STATE_STACK_803E5BC0 + (depth << 2), current);
    g_set_gpr(3, state);
    g_set_gpr(4, STATE_STACK_803E5BC0);
    g_set_gpr(5, depth + 1);
    g_set_gpr(6, depth);
    g_set_gpr(7, current);
    g_call(SET_STATE_80032BCC);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80032D50 () -> SetState_80032BCC (the state popped, its low halfword) as it comes: the
// depth at 805D84F8 is decremented and the word at 803E5BC0 + depth * 4 is the state.
// The callee gets r4 = the new depth, as the original leaves it. Callers: 19 (80046EB8,
// 80047858, 80047A14, 8004A9E0, 8004D294, 8004DD40, 8005C1A0, 8008CD14, 8008CE40,
// 8008CF7C, 8008D2E4, 8008D41C, 8008D448, 8008D6F0, 8008D828, 8008D854, 8008DF7C,
// 8008E33C, 80137BD8). Frame: 0x10 bytes, no saved register. Time: 12 before the call,
// 5 after. 80032BCC can switch threads (tools/g_call_check.py).
void PopState_80032D50(void) {
    g_charge(12);
    uint32_t sp = enter_frame(0x10);
    uint32_t depth = g_read32(STATE_DEPTH_805D84F8) - 1;
    g_write32(STATE_DEPTH_805D84F8, depth);
    uint32_t state = g_read32(STATE_STACK_803E5BC0 + (depth << 2)) & 0xFFFF;
    g_set_gpr(3, state);
    g_set_gpr(4, depth);
    g_call(SET_STATE_80032BCC);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80033AD0 () -> 803E7C0C: the word at 803E9760 (+0x1B54 of 803E7C0C: the list
// FindNamedRecord_80033A48 searches) = 0. Caller: 8003C69C. Time: 5.
void ClearNamedList_80033AD0(void) {
    g_charge(5);
    g_write32(NAMED_LIST_803E9760, 0);
    G_RETURN(BIG_STRUCT_803E7C0C);
}
