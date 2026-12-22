// Round 14 batch p, part 2: functions of 801D2490-801DC4D4 that call other game
// functions. They work on two tables of slots (0x10-byte entries at 803B6290, as many
// as the word at 805D9938; 0x24-byte entries at 803B6690, as many as the word at
// 805D993C; each with a handle at +0, an object at +4 and a state at +8), on objects
// that own a handle at +4 and a child at +0xC, and on objects that hand out data in
// blocks (a position at +0x3C, an end at +0x1C). That they are the game's sound
// channels and streams is a guess from their callees (800A6320, 800A884C, 800A8B40,
// 800BD8DC and the others in 800A-800C, the SDK range; 801DAC38 next to them posts ARAM
// requests), not checked. Callees are named by address unless a comment says more.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3, `mullw` 5,
// `divwu` 40, `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Frames: each function builds the original's stack frame on every path (the back
// chain at sp - size, the return address g_lr() at sp + 4, the saved registers in their
// slots, r1 at the frame during the calls); the callee-saved registers hold during each
// call what the original has in them; temporaries are written where the original writes
// them; at the end the saved registers are loaded back from their slots, as the
// original does, and r1 is put back. Every call names its site (g_call_from). Argument
// registers the original does not set before a call are left as the previous callee
// left them. Functions whose r3 is whatever the last callee or load leaves are declared
// INT and leave it so. A division by 0 (divwu) gives 0, as in the reference.
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_800A6320 = 0x800A6320,         // (n, callback, 0) -> a handle or 0
    CALL_800A7038 = 0x800A7038,         // (mode)
    RELEASE_800A884C = 0x800A884C,      // (handle, 0)
    SET_FLOAT_800A8B40 = 0x800A8B40,    // (handle, f1)
    CALL_800BCA38 = 0x800BCA38,         // (mode)
    CALL_800BD8DC = 0x800BD8DC,         // (handle, 0 or -0x3C0)
    NEW_80196878 = 0x80196878,          // (n) -> a new block of n bytes (by its use here)
    COPY_8019699C = 0x8019699C,         // (to, from, n)
    CALL_801D2DFC = 0x801D2DFC,         // (child)
    SET_FLOAT_CHAIN_801D2490 = 0x801D2490,  // in this batch (calls itself)
    CALL_801D744C = 0x801D744C,         // (object)
    CALL_801D82A8 = 0x801D82A8,
    CLAIM_SLOT_801D8314 = 0x801D8314,   // in this batch
    CALL_801D8424 = 0x801D8424,         // (object)
    CALL_801D931C = 0x801D931C,         // (a) -> a word
    CALL_801D9324 = 0x801D9324,         // (a) -> a word
    CALL_801D986C = 0x801D986C,
    CALL_801D9AE4 = 0x801D9AE4,
    READ_801D9C1C = 0x801D9C1C,         // (word +0x28, buffer, position, size) -> bytes
    CALL_801D9F28 = 0x801D9F28,         // (p, to, n) -> bytes
    CALL_801D9FE4 = 0x801D9FE4,         // (p, to, n) -> bytes
    CALL_801DABF4 = 0x801DABF4,         // (block, byte)
    UNLOCK_801DC300 = 0x801DC300,       // (the word at 805D9944), after 801DC32C
    LOCK_801DC32C = 0x801DC32C,         // (the word at 805D9944)
    CALL_801DC3B4 = 0x801DC3B4,         // (p + 0x78, ...)

    SLOTS_803B6290 = 0x803B6290,        // 0x10-byte entries
    SLOTS_803B6690 = 0x803B6690,        // 0x24-byte entries
    COUNT_805D9938 = 0x805D9938,        // entries at 803B6290
    COUNT_805D993C = 0x805D993C,        // entries at 803B6690
    LOCK_WORD_805D9944 = 0x805D9944,
    MODE_805D9948 = 0x805D9948,
    CALLBACK_801D7B84 = 0x801D7B84,     // passed to 800A6320 (a function's address)
};

// ---------------------------------------------------------------------------------
// Frames and floats

static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// small_fields_r8f.c.
static double single_from_bits(uint32_t bits) {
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

// stfs of a register that holds a double: the bits are picked out, not rounded. As
// store_single_bits in float_matrix_vector.c.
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

// stfd / lfd: a double's bits, high word first.
static void store_double(uint32_t addr, double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, (uint32_t)(bits >> 32));
    g_write32(addr + 4, (uint32_t)bits);
}
static double load_double(uint32_t addr) {
    uint64_t bits = ((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// ---------------------------------------------------------------------------------
// A float through a chain of objects

// 801D2490 (p, f1): sets the single at +0x20 of p and of every object after it in the
// chain through word +0xC (to a null word) to f1, and gives each object's handle at +4,
// when not null, to 800A8B40 (handle, f1). The original has the walk unrolled: p and
// eight more objects, then it calls itself for the rest. Float registers: f31 = f1 (its
// first half; fmr) during the calls and loaded back from its slot at the end, so left as
// it came; f1 set to the value (first half) before each call but the first, as the
// original does, and left as the last callee leaves it. r3 is left as the last load or
// callee leaves it. Frame 0x20: f31 saved by stfd at +0x18, r31 (= the object) at +0x14.
// Callers: 801D2470 (in 801D2404), itself (801D25F0), 801D4C90, 801D4CC8 (in 801D4C1C).
// Time: 11, (1,) 3; per later object 4 (+ 2) + 3; then 7.
void SetFloatChain_801D2490(void) {
    static const uint32_t sites[9] = {
        0x801D24BCu, 0x801D24E0u, 0x801D2504u, 0x801D2528u, 0x801D254Cu,
        0x801D2570u, 0x801D2594u, 0x801D25B8u, 0x801D25DCu,
    };
    uint32_t p = G_ARG(0);
    double value = g_fpr(1);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    store_double(fr + 0x18, g_fpr(31));
    g_set_fpr(31, value);
    save_reg(31, fr + 0x14);
    g_set_gpr(31, p);
    uint32_t bits = store_single_bits(value);
    g_write32(p + 0x20, bits);
    uint32_t h = g_read32(p + 4);
    g_set_gpr(3, h);
    g_charge(11);
    if (h != 0) {
        g_charge(1);
        g_call_from(SET_FLOAT_800A8B40, sites[0]);
    }
    g_charge(3);
    uint32_t o = g_read32(p + 0xC);
    g_set_gpr(31, o);
    if (o != 0) {
        for (int i = 1; i <= 8; i++) {
            g_charge(4);
            g_write32(o + 0x20, bits);
            h = g_read32(o + 4);
            g_set_gpr(3, h);
            if (h != 0) {
                g_charge(2);
                g_set_fpr(1, value);
                g_call_from(SET_FLOAT_800A8B40, sites[i]);
            }
            g_charge(3);
            if (i < 8) {
                o = g_read32(o + 0xC);
                g_set_gpr(31, o);
                if (o == 0) break;
            } else {
                uint32_t next = g_read32(o + 0xC);
                g_set_gpr(3, next);
                if (next != 0) {
                    g_charge(2);
                    g_set_fpr(1, value);
                    g_call_from(SET_FLOAT_CHAIN_801D2490, 0x801D25F0u);
                }
            }
        }
    }
    g_charge(7);
    g_set_fpr(31, load_double(fr + 0x18));
    load_reg(31, fr + 0x14);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Releasing objects

// The end of each release below: byte +0x2D counted up, word +0x28 = 0, byte +0x2D
// (read again) counted down; returns the byte read again, as r3 holds it.
static uint32_t bump_and_clear(uint32_t o) {
    g_write8(o + 0x2D, (uint8_t)(g_read8(o + 0x2D) + 1));
    g_write32(o + 0x28, 0);
    uint32_t b = g_read8(o + 0x2D);
    g_write8(o + 0x2D, (uint8_t)(b - 1));
    return b;
}

// 801D2D80 (_, o): releases o: 801D2DFC (o's child at +0xC, o) when there is one; when
// the handle at +4 is not null, 800A884C (handle, 0), 801D8424 (o) and the handle word =
// 0; then bump_and_clear (o). r3 = the byte bump_and_clear reads. Frame 0x10: r31 (= o)
// at +0xC. No direct caller (through a pointer). Time: 8, (1,) 3, (2, 2, 2,) 14.
void Release_801D2D80(void) {
    uint32_t o = G_ARG(1);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, o);
    uint32_t c = g_read32(o + 0xC);
    g_set_gpr(3, c);
    g_charge(8);
    if (c != 0) {
        g_charge(1);
        g_call_from(CALL_801D2DFC, 0x801D2DA0u);
    }
    g_charge(3);
    uint32_t h = g_read32(o + 4);
    g_set_gpr(3, h);
    if (h != 0) {
        g_charge(2);
        g_set_gpr(4, 0);
        g_call_from(RELEASE_800A884C, 0x801D2DB4u);
        g_charge(2);
        g_set_gpr(3, o);
        g_call_from(CALL_801D8424, 0x801D2DBCu);
        g_charge(2);
        g_write32(o + 4, 0);
    }
    g_charge(14);
    G_RETURN(bump_and_clear(o));
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 801D4FE8 (q): for the object at q's +0x30 (not tested for null) and then, when not
// null, the one at +0x34: 801D2DFC (child) when it has a child at +0xC, 800A884C
// (handle, 0) when its handle at +4 is not null, then bump_and_clear. 801D2DFC gets r4
// as it comes. r3 = the byte the last bump_and_clear reads. Frame 0x10: r31 (= the
// object) at +0xC, r30 (= q) at +8. No direct caller (through a pointer). Time: 10, (1,)
// 3, (2,) 11; second object 3, (1,) 3, (2,) 8; then 7.
void ReleasePair_801D4FE8(void) {
    uint32_t q = G_ARG(0);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    save_reg(30, fr + 8);
    g_set_gpr(30, q);
    uint32_t o = g_read32(q + 0x30);
    g_set_gpr(31, o);
    uint32_t c = g_read32(o + 0xC);
    g_set_gpr(3, c);
    g_charge(10);
    if (c != 0) {
        g_charge(1);
        g_call_from(CALL_801D2DFC, 0x801D5010u);
    }
    g_charge(3);
    uint32_t h = g_read32(o + 4);
    g_set_gpr(3, h);
    if (h != 0) {
        g_charge(2);
        g_set_gpr(4, 0);
        g_call_from(RELEASE_800A884C, 0x801D5024u);
    }
    g_charge(11);
    G_RETURN(bump_and_clear(o));
    o = g_read32(q + 0x34);
    g_set_gpr(31, o);
    if (o != 0) {
        g_charge(3);
        c = g_read32(o + 0xC);
        g_set_gpr(3, c);
        if (c != 0) {
            g_charge(1);
            g_call_from(CALL_801D2DFC, 0x801D5060u);
        }
        g_charge(3);
        h = g_read32(o + 4);
        g_set_gpr(3, h);
        if (h != 0) {
            g_charge(2);
            g_set_gpr(4, 0);
            g_call_from(RELEASE_800A884C, 0x801D5074u);
        }
        g_charge(8);
        G_RETURN(bump_and_clear(o));
    }
    g_charge(7);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 801D53DC (q): when q has a child object at +0xC, releases it as 801D2D80 does (its
// child, its handle with 801D8424, bump_and_clear); then 800A884C (q's handle at +4, 0)
// when not null, and bump_and_clear (q). 801D2DFC gets r4 as it comes. r3 = the byte
// the last bump_and_clear reads. Frame 0x10: r31 (= the child) at +0xC, r30 (= q) at +8.
// Callers: 801D5244, 801D5304 (in 801D51AC), 801D5F40 (in 801D54A0). Time: 9; child: 3,
// (1,) 3, (2, 2, 2,) 8; then 3, (2,) 15.
void ReleaseChildAndSelf_801D53DC(void) {
    uint32_t q = G_ARG(0);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    save_reg(30, fr + 8);
    g_set_gpr(30, q);
    uint32_t o = g_read32(q + 0xC);
    g_set_gpr(31, o);
    g_charge(9);
    if (o != 0) {
        g_charge(3);
        uint32_t c = g_read32(o + 0xC);
        g_set_gpr(3, c);
        if (c != 0) {
            g_charge(1);
            g_call_from(CALL_801D2DFC, 0x801D540Cu);
        }
        g_charge(3);
        uint32_t h = g_read32(o + 4);
        g_set_gpr(3, h);
        if (h != 0) {
            g_charge(2);
            g_set_gpr(4, 0);
            g_call_from(RELEASE_800A884C, 0x801D5420u);
            g_charge(2);
            g_set_gpr(3, o);
            g_call_from(CALL_801D8424, 0x801D5428u);
            g_charge(2);
            g_write32(o + 4, 0);
        }
        g_charge(8);
        G_RETURN(bump_and_clear(o));
    }
    g_charge(3);
    uint32_t h = g_read32(q + 4);
    g_set_gpr(3, h);
    if (h != 0) {
        g_charge(2);
        g_set_gpr(4, 0);
        g_call_from(RELEASE_800A884C, 0x801D5464u);
    }
    g_charge(15);
    G_RETURN(bump_and_clear(q));
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Construction

// 801D71C8 (p, a, src) -> p: a constructor. Word +0 is set four times (80238D1C,
// 8023852C, 80238580, 80238DF4: by the look the table addresses of a class and its
// bases, in order); +4, +8, +0xC = src's three words, byte +0x10 = src's byte +0xC, half
// +0x12 = src's half +0xE, +0x14 = a; words +0x18 to +0x38, +0x40 to +0x58 = 0, byte
// +0x3C = 0, +0x5C = -1, bytes +0x60, +0x61 = 0, words +0x64 to +0x6C = 0; byte +0x3C =
// 1 when word +4 is 4 (the word at 805DC224); then a 0x20-byte block from 80196878, which
// when not null gets 801DABF4 (block, src's first byte (the low byte of its first word,
// read again)), stored at +0x64. Frame 0x20: r29 (= src), r30 (= the block), r31 (= p)
// saved at +0x14..+0x1C. Callers: 801C3310, 801C333C (in 801C32BC). Time: 65, 2, (3,)
// 10.
void Construct_801D71C8(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), src = G_ARG(2);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, p);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, src);
    g_write32(p, 0x80238D1C);
    g_write32(p, 0x8023852C);
    g_write32(p, 0x80238580);
    uint32_t four = g_read32(0x805DC224);
    g_write32(p, 0x80238DF4);
    g_write32(p + 4, g_read32(src));
    g_write32(p + 8, g_read32(src + 4));
    g_write32(p + 0xC, g_read32(src + 8));
    g_write8(p + 0x10, g_read8(src + 0xC));
    uint16_t half = g_read16(src + 0xE);
    g_write16(p + 0x12, half);
    g_write32(p + 0x14, a);
    for (uint32_t at = 0x18; at <= 0x38; at += 4) g_write32(p + at, 0);
    g_write8(p + 0x3C, 0);
    for (uint32_t at = 0x40; at <= 0x58; at += 4) g_write32(p + at, 0);
    g_write32(p + 0x5C, 0xFFFFFFFF);
    g_write8(p + 0x60, 0);
    g_write8(p + 0x61, 0);
    g_write32(p + 0x64, 0);
    g_write32(p + 0x68, 0);
    g_write32(p + 0x6C, 0);
    uint32_t w4 = g_read32(p + 4);
    g_write8(p + 0x3C, four == w4 ? 1 : 0);
    g_set_gpr(3, 0x20);
    g_set_gpr(4, w4);
    g_set_gpr(5, 0xFFFFFFFF);
    g_set_gpr(6, 0);
    g_set_gpr(7, half);
    g_charge(65);
    g_call_from(NEW_80196878, 0x801D72C8u);
    uint32_t blk = g_gpr(3);
    g_set_gpr(30, blk);
    g_charge(2);
    if (blk != 0) {
        g_charge(3);
        g_set_gpr(4, g_read32(src) & 0xFF);
        g_call_from(CALL_801DABF4, 0x801D72DCu);
    }
    g_charge(10);
    g_write32(p + 0x64, blk);
    G_RETURN(p);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// The two slot tables

// 801D8314 () -> a handle or 0: under 801DC32C / 801DC300 (the word at 805D9944, kept
// at frame + 8 and read from there for each), finds the first entry of the 0x24-byte
// table at 803B6690 whose word +4 is 0 and whose state +8 is 0 (taken as it is) or 2
// (800A6320 (0x1E, 801D7B84, 0) is asked for a handle first, stored at +0, and the entry
// passed over when it gives 0); marks it with state 1 and returns its handle (word +0).
// Returns 0 when no entry qualifies. A pool of sound voices is a guess. Frame 0x20: r29
// (= the index), r30 (= the entry), r31 (= 801D7B84, then the handle) saved at
// +0x14..+0x1C. Caller: 801D9694 (in 801D9670). Time: 9, 6; per entry 3 (test), 3, then
// state 0: 3 + 11, 2; state 2: 3 + 2 + 4 + 4 (+ 11, 2); other or word +4 set: 2 after;
// none found: 3, 2 + 1; then 8.
void ClaimSlot803B6690_801D8314(void) {
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    uint32_t lock = g_read32(LOCK_WORD_805D9944);
    g_set_gpr(3, lock);
    g_write32(fr + 8, lock);
    g_charge(9);
    g_call_from(LOCK_801DC32C, 0x801D8334u);
    g_charge(6);
    g_set_gpr(4, 0x803B0000);
    g_set_gpr(3, 0x801D0000);
    uint32_t e = SLOTS_803B6690, i = 0;
    g_set_gpr(30, e);
    g_set_gpr(29, i);
    g_set_gpr(31, CALLBACK_801D7B84);
    for (;;) {
        g_charge(3);
        if (!(i < g_read32(COUNT_805D993C))) break;
        g_charge(3);
        if (g_read32(e + 4) == 0) {
            g_charge(3);
            int32_t state = (int32_t)g_read32(e + 8);
            uint32_t site = 0;
            if (state == 0) {
                site = 0x801D8388u;
            } else {
                g_charge(2);
                if (state == 2) {
                    g_charge(4);
                    g_set_gpr(4, CALLBACK_801D7B84);
                    g_set_gpr(3, 0x1E);
                    g_set_gpr(5, 0);
                    g_call_from(CALL_800A6320, 0x801D83A8u);
                    g_charge(4);
                    g_write32(e, g_gpr(3));
                    if (g_read32(e) != 0) site = 0x801D83DCu;
                }
            }
            if (site != 0) {
                g_charge(11);
                uint32_t off = i * 0x24;
                g_set_gpr(6, off);
                g_set_gpr(3, g_read32(fr + 8));
                g_set_gpr(5, SLOTS_803B6690);
                g_set_gpr(4, SLOTS_803B6690 + off);
                g_write32(SLOTS_803B6690 + off + 8, 1);
                uint32_t handle = g_read32(SLOTS_803B6690 + off);
                g_set_gpr(31, handle);
                g_call_from(UNLOCK_801DC300, site);
                g_charge(2);
                G_RETURN(handle);
                goto done;
            }
        }
        g_charge(2);
        e += 0x24;
        i += 1;
        g_set_gpr(30, e);
        g_set_gpr(29, i);
    }
    g_charge(2);
    g_set_gpr(3, g_read32(fr + 8));
    g_call_from(UNLOCK_801DC300, 0x801D8400u);
    g_charge(1);
    G_RETURN(0);
done:
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 801D8518 () -> a handle or 0: 801D8314 for the 0x10-byte table at 803B6290 (as many
// entries as the word at 805D9938), with 800A6320 (0xA, 801D7B84, 0). Frame and
// registers as there. Callers: 801D3938, 801D39D4 (in 801D391C). Time as 801D8314's but
// 9 for each found-entry block (a shift where that has a multiply).
void ClaimSlot803B6290_801D8518(void) {
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    uint32_t lock = g_read32(LOCK_WORD_805D9944);
    g_set_gpr(3, lock);
    g_write32(fr + 8, lock);
    g_charge(9);
    g_call_from(LOCK_801DC32C, 0x801D8538u);
    g_charge(6);
    g_set_gpr(4, 0x803B0000);
    g_set_gpr(3, 0x801D0000);
    uint32_t e = SLOTS_803B6290, i = 0;
    g_set_gpr(30, e);
    g_set_gpr(29, i);
    g_set_gpr(31, CALLBACK_801D7B84);
    for (;;) {
        g_charge(3);
        if (!(i < g_read32(COUNT_805D9938))) break;
        g_charge(3);
        if (g_read32(e + 4) == 0) {
            g_charge(3);
            int32_t state = (int32_t)g_read32(e + 8);
            uint32_t site = 0;
            if (state == 0) {
                site = 0x801D858Cu;
            } else {
                g_charge(2);
                if (state == 2) {
                    g_charge(4);
                    g_set_gpr(4, CALLBACK_801D7B84);
                    g_set_gpr(3, 0xA);
                    g_set_gpr(5, 0);
                    g_call_from(CALL_800A6320, 0x801D85ACu);
                    g_charge(4);
                    g_write32(e, g_gpr(3));
                    if (g_read32(e) != 0) site = 0x801D85E0u;
                }
            }
            if (site != 0) {
                g_charge(9);
                uint32_t off = i << 4;
                g_set_gpr(6, off);
                g_set_gpr(5, SLOTS_803B6290);
                g_set_gpr(4, SLOTS_803B6290 + off);
                g_set_gpr(3, g_read32(fr + 8));
                g_write32(SLOTS_803B6290 + off + 8, 1);
                uint32_t handle = g_read32(SLOTS_803B6290 + off);
                g_set_gpr(31, handle);
                g_call_from(UNLOCK_801DC300, site);
                g_charge(2);
                G_RETURN(handle);
                goto done;
            }
        }
        g_charge(2);
        e += 0x10;
        i += 1;
        g_set_gpr(30, e);
        g_set_gpr(29, i);
    }
    g_charge(2);
    g_set_gpr(3, g_read32(fr + 8));
    g_call_from(UNLOCK_801DC300, 0x801D8604u);
    g_charge(1);
    G_RETURN(0);
done:
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 801D8D7C (mode): when mode differs from the word at 805D9948 (signed compare), stores
// it there; mode 2: 800A7038 (2), 800BCA38 (3), any other: 800A7038 (0), 800BCA38 (1);
// then for each entry of the 803B6290 table with an object at +4: 801D744C (object) and
// 800BD8DC (the entry's handle, 0 for mode 2, -0x3C0 otherwise); then 801D744C (object)
// for each entry of the 803B6690 table with one. A switch between two output modes
// (stereo / surround?) is a guess. r3 is left as the last load or callee leaves it (the
// original's `lis` of the table's high half included). Frame 0x20: r29 (= mode), r30 (=
// the index), r31 (= the entry) saved at +0x14..+0x1C. Callers: 8018F684, 8018F698 (in
// 8018F668), 8018F6C4 (in 8018F6B4), 8018F6F0 (in 8018F6E0), 8018F71C (in 8018F70C).
// Time: 10; same mode: 8. Else 3, 2 + 2 (+ 1), 4; per entry 3 (test), 3, (1, 2, 3 (+ 1)
// or 3,) 2; the last test 3; 4; per entry 3, 3, (1,) 2; the last test 3; 8.
void SetMode805D9948_801D8D7C(void) {
    uint32_t mode = G_ARG(0);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, mode);
    g_charge(10);
    if (g_read32(MODE_805D9948) != mode) {
        g_charge(3);
        g_write32(MODE_805D9948, mode);
        bool two = (int32_t)mode == 2;
        if (two) {
            g_charge(2);
            g_set_gpr(3, 2);
            g_call_from(CALL_800A7038, 0x801D8DB4u);
            g_charge(2);
            g_set_gpr(3, 3);
            g_call_from(CALL_800BCA38, 0x801D8DBCu);
            g_charge(1);
        } else {
            g_charge(2);
            g_set_gpr(3, 0);
            g_call_from(CALL_800A7038, 0x801D8DC8u);
            g_charge(2);
            g_set_gpr(3, 1);
            g_call_from(CALL_800BCA38, 0x801D8DD0u);
        }
        g_charge(4);
        g_set_gpr(3, 0x803B0000);
        uint32_t e = SLOTS_803B6290, i = 0;
        g_set_gpr(30, i);
        g_set_gpr(31, e);
        for (;;) {
            g_charge(3);
            if (!(i < g_read32(COUNT_805D9938))) break;
            g_charge(3);
            uint32_t o = g_read32(e + 4);
            g_set_gpr(3, o);
            if (o != 0) {
                g_charge(1);
                g_call_from(CALL_801D744C, 0x801D8DF0u);
                g_charge(2);
                if (two) {
                    g_charge(3);
                    g_set_gpr(3, g_read32(e));
                    g_set_gpr(4, 0);
                    g_call_from(CALL_800BD8DC, 0x801D8E04u);
                    g_charge(1);
                } else {
                    g_charge(3);
                    g_set_gpr(3, g_read32(e));
                    g_set_gpr(4, (uint32_t)-0x3C0);
                    g_call_from(CALL_800BD8DC, 0x801D8E14u);
                }
            }
            g_charge(2);
            e += 0x10;
            i += 1;
            g_set_gpr(31, e);
            g_set_gpr(30, i);
        }
        g_charge(4);
        g_set_gpr(3, 0x803B0000);
        e = SLOTS_803B6690;
        i = 0;
        g_set_gpr(30, i);
        g_set_gpr(31, e);
        for (;;) {
            g_charge(3);
            if (!(i < g_read32(COUNT_805D993C))) break;
            g_charge(3);
            uint32_t o = g_read32(e + 4);
            g_set_gpr(3, o);
            if (o != 0) {
                g_charge(1);
                g_call_from(CALL_801D744C, 0x801D8E48u);
            }
            g_charge(2);
            e += 0x24;
            i += 1;
            g_set_gpr(31, e);
            g_set_gpr(30, i);
        }
    }
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 801D9670 (a, b, c, d, e) -> a new object or 0: claims a handle with 801D8314 (0 when
// none: returns 0); makes a 0x80-byte object with 80196878 and, when that is not null,
// fills it: +0 = 80238EE0 then 80238EFC (table addresses, by the look), +4 = the handle,
// +8 = a, +0x18 = 1.0, +0x1C = 0.5, +0x20 = +0x24 = 1.0, +0x34 = +0x50 = 0x7FFFFFFF,
// +0x44 = b, +0x4C = c, byte +0x60 = d, +0x58, +0x5C, +0x64, +0x68 = -1, the other
// words and bytes up to +0x74 = 0; 801DC3B4 (object + 0x78, ...); +0x7C = -1; then from
// a's four words (copied to frame + 8..+0x14 and the last two read back there as
// halves, as the original does): +0x3C = +0x38 = a's +0xC, +0x40 = a's +0xC + (a's +8 -
// a's +0xC) / 2 (unsigned). Then, with e: 801D82A8 (object, handle, 801D9324 (a), 0, e);
// without: 801D82A8 (object, handle, 801D9324 (a), 801D931C (a), 0). (A null object
// goes on to 801D82A8 all the same, as in the original.) Float registers: on the path
// that fills the object, f1 = 1.0 and f0 = 0.5 (both halves) at the call of 801DC3B4;
// afterwards, as the callees leave them. Frame 0x40: r24-r31 saved by stmw at +0x20;
// r25-r29 = a-e (r26 = 801D931C's result once it is called), r30 = the handle, r31 =
// r24 = the object. Callers: 801D5AC0, 801D5C9C, 801D5F08 (in 801D54A0). Time: 20, 2;
// no handle: 2; else 2, 3, (45, 27,) 2, with e 2 + 6 + 1, without 2 + 3 + 6; 1; then 16.
void Create_801D9670(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3), e = G_ARG(4);
    uint32_t sp = enter_frame(0x40), fr = sp - 0x40;
    save_regs_from(24, fr + 0x20);
    g_set_gpr(25, a);
    g_set_gpr(26, b);
    g_set_gpr(27, c);
    g_set_gpr(28, d);
    g_set_gpr(29, e);
    g_charge(20);
    g_call_from(CLAIM_SLOT_801D8314, 0x801D9694u);
    uint32_t handle = g_gpr(3);
    g_set_gpr(30, handle);
    g_charge(2);
    if (handle == 0) {
        g_charge(2);
        G_RETURN(0);
        goto done;
    }
    g_charge(2);
    g_set_gpr(3, 0x80);
    g_call_from(NEW_80196878, 0x801D96ACu);
    uint32_t p = g_gpr(3);
    g_set_gpr(31, p);
    g_set_gpr(24, p);
    g_charge(3);
    if (p != 0) {
        g_charge(45);
        uint32_t one = g_read32(0x805DC22C), half = g_read32(0x805DC230);
        g_write32(p, 0x80238EE0);
        g_write32(p + 4, handle);
        g_write32(p + 8, a);
        g_write32(p + 0xC, 0);
        g_write32(p + 0x10, 0);
        g_write32(p + 0x14, 0);
        g_write32(p + 0x18, one);
        g_write32(p + 0x1C, half);
        g_write32(p + 0x20, one);
        g_write32(p + 0x24, one);
        g_write32(p + 0x28, 0);
        g_write8(p + 0x2C, 0);
        g_write8(p + 0x2D, 0);
        g_write8(p + 0x2E, 0);
        g_write32(p, 0x80238EFC);
        g_write32(p + 0x30, 0);
        g_write32(p + 0x34, 0x7FFFFFFF);
        g_write32(p + 0x38, 0);
        g_write32(p + 0x3C, 0);
        g_write32(p + 0x40, 0);
        g_write32(p + 0x44, b);
        g_write8(p + 0x48, 0);
        g_write32(p + 0x4C, c);
        g_write32(p + 0x50, 0x7FFFFFFF);
        g_write32(p + 0x54, 0);
        g_write32(p + 0x58, 0xFFFFFFFF);
        g_write32(p + 0x5C, 0xFFFFFFFF);
        g_write8(p + 0x60, (uint8_t)d);
        g_write32(p + 0x64, 0xFFFFFFFF);
        g_write32(p + 0x68, 0xFFFFFFFF);
        g_write8(p + 0x6C, 0);
        g_write32(p + 0x70, 0);
        g_write32(p + 0x74, 0);
        g_set_fpr_single(1, single_from_bits(one));
        g_set_fpr_single(0, single_from_bits(half));
        g_set_gpr(3, p + 0x78);
        g_set_gpr(4, 0x7FFFFFFF);
        g_set_gpr(5, 0x80238EFC);
        g_set_gpr(6, 0);
        g_call_from(CALL_801DC3B4, 0x801D976Cu);
        g_charge(27);
        g_write32(p + 0x7C, 0xFFFFFFFF);
        uint32_t s = g_read32(p + 8);
        uint32_t wc = g_read32(s + 0xC);
        uint32_t w8 = g_read32(s + 8);
        g_write32(fr + 0x14, wc);
        uint32_t w0 = g_read32(s);
        uint32_t hi = g_read16(fr + 0x14);
        uint32_t lo = g_read16(fr + 0x16);
        g_write32(fr + 0x10, w8);
        uint32_t w4 = g_read32(s + 4);
        g_write32(p + 0x3C, (hi << 16) + lo);
        hi = g_read16(fr + 0x10);
        lo = g_read16(fr + 0x12);
        uint32_t start = g_read32(p + 0x3C);
        uint32_t end = (hi << 16) + lo;
        g_write32(fr + 8, w0);
        g_write32(fr + 0xC, w4);
        g_write32(p + 0x40, start + ((end - start) >> 1));
        g_write32(p + 0x38, g_read32(p + 0x3C));
        g_set_gpr(3, hi << 16);
        g_set_gpr(4, w4);
        g_set_gpr(5, w0);
        g_set_gpr(6, start);
    }
    g_charge(2);
    if (e != 0) {
        g_charge(2);
        g_set_gpr(3, a);
        g_call_from(CALL_801D9324, 0x801D97E8u);
        g_charge(6);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(3, p);
        g_set_gpr(4, handle);
        g_set_gpr(7, e);
        g_set_gpr(6, 0);
        g_call_from(CALL_801D82A8, 0x801D9800u);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, a);
        g_call_from(CALL_801D931C, 0x801D980Cu);
        g_charge(3);
        uint32_t r26 = g_gpr(3);
        g_set_gpr(26, r26);
        g_set_gpr(3, a);
        g_call_from(CALL_801D9324, 0x801D9818u);
        g_charge(6);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(3, p);
        g_set_gpr(4, handle);
        g_set_gpr(6, r26);
        g_set_gpr(7, 0);
        g_call_from(CALL_801D82A8, 0x801D9830u);
    }
    g_charge(1);
    G_RETURN(p);
done:
    g_charge(16);
    load_regs_from(24, fr + 0x20);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Handing out data in blocks

// 801DA164 (p, q, _, &done): fills q's buffer (q: +0 the buffer, +4 a count of units,
// +8 a format whose half +0xE is the unit size) from p. Byte +0x70 of p is a "started"
// flag: set when p's +0x1C <= +0x2C, or when +0x1C > +0x2C and p's +0x4C is 2; while
// not set, q's count = 0 and nothing else. Then p's +0x40 = 0 when it equals +0x2C,
// +0x44 is not -1, +0x4C is 2 and +0x50 is 0. When p's +0x5C >= +0x1C: *done = 1 (if
// &done is not null), q's count = 0. Otherwise it reads count * unit size bytes: with
// +0x40 below +0x2C and +0x4C = 2 through 801D9FE4 (p, to, n), the rest (when short and
// +0x50 = 2) through 801D9F28; else with +0x50 = 2 through 801D9F28 first and 801D9FE4
// for the rest (+0x4C = 2); q's count = the bytes read / the unit size (0 for a unit of
// 0), and *done = 1 when +0x5C >= +0x1C now. That it feeds a sound stream from two
// sources is a guess. r3 is left as the last load or callee leaves it. Frame 0x20:
// r26-r31 saved by stmw at +8; r26 = the bytes read, r27 = the buffer, r28 = the bytes
// wanted, r29 = p, r30 = q, r31 = &done. No direct caller (through a pointer). Time: 20,
// then the flag: 4, 2 or 2 + 3 (+ 3), 3, (3 and out); 4, (4, (3, (3, (2)))); 4; ended:
// 2, (2,) 3; else 14, 3, (4, 3, (3, (4, 2))) or (4, 3, (3, (4, 1))), 47, (2, (2)); 16.
void ReadBlock_801DA164(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1), done = G_ARG(3);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_regs_from(26, fr + 8);
    g_set_gpr(30, q);
    g_set_gpr(29, p);
    g_set_gpr(31, done);
    uint32_t started = g_read8(p + 0x70);
    g_set_gpr(4, started);
    g_charge(20);
    if (started == 0) {
        uint32_t x = g_read32(p + 0x1C), y = g_read32(p + 0x2C);
        g_set_gpr(3, x);
        g_charge(4);
        if (x <= y) {
            g_charge(2);
            g_write8(p + 0x70, 1);
        } else {
            g_charge(2);
            g_charge(3);
            if ((int32_t)g_read32(p + 0x4C) == 2) {
                g_charge(3);
                g_write8(p + 0x70, 1);
            }
        }
        g_charge(3);
        if (g_read8(p + 0x70) == 0) {
            g_charge(3);
            g_write32(q + 4, 0);
            goto out;
        }
    }
    {
        uint32_t x = g_read32(p + 0x40), y = g_read32(p + 0x2C);
        g_set_gpr(3, x);
        g_charge(4);
        if (x == y) {
            uint32_t w = g_read32(p + 0x44);
            g_set_gpr(3, w);
            g_charge(4);
            if (w != 0xFFFFFFFF) {
                g_charge(3);
                if ((int32_t)g_read32(p + 0x4C) == 2) {
                    g_charge(3);
                    if (g_read32(p + 0x50) == 0) {
                        g_charge(2);
                        g_write32(p + 0x40, 0);
                    }
                }
            }
        }
    }
    {
        uint32_t x = g_read32(p + 0x5C), y = g_read32(p + 0x1C);
        g_set_gpr(3, x);
        g_charge(4);
        if (x >= y) {
            g_charge(2);
            if (done != 0) {
                g_charge(2);
                g_write32(done, 1);
            }
            g_charge(3);
            g_write32(q + 4, 0);
            goto out;
        }
    }
    {
        uint32_t fmt = g_read32(q + 8);
        uint32_t got = 0;
        uint32_t count = g_read32(q + 4);
        uint32_t unit = g_read16(fmt + 0xE);
        uint32_t x = g_read32(p + 0x40), y = g_read32(p + 0x2C);
        uint32_t want = count * unit;
        uint32_t buf = g_read32(q);
        g_set_gpr(26, got);
        g_set_gpr(27, buf);
        g_set_gpr(28, want);
        g_set_gpr(3, x);
        g_set_gpr(4, unit);
        g_set_gpr(5, count);
        g_charge(14);
        if (x < y) {
            g_charge(3);
            if ((int32_t)g_read32(p + 0x4C) == 2) {
                g_charge(4);
                g_set_gpr(3, p);
                g_set_gpr(4, buf);
                g_set_gpr(5, want);
                g_call_from(CALL_801D9FE4, 0x801DA288u);
                got = g_gpr(3);
                g_set_gpr(26, got);
                g_charge(3);
                if (got != want) {
                    g_charge(3);
                    if ((int32_t)g_read32(p + 0x50) == 2) {
                        g_charge(4);
                        g_set_gpr(3, p);
                        g_set_gpr(4, got + buf);
                        g_set_gpr(5, want - got);
                        g_call_from(CALL_801D9F28, 0x801DA2B0u);
                        g_charge(2);
                        got += g_gpr(3);
                        g_set_gpr(26, got);
                    }
                }
            }
        } else {
            g_charge(3);
            if ((int32_t)g_read32(p + 0x50) == 2) {
                g_charge(4);
                g_set_gpr(3, p);
                g_set_gpr(4, buf);
                g_set_gpr(5, want);
                g_call_from(CALL_801D9F28, 0x801DA2D4u);
                got = g_gpr(3);
                g_set_gpr(26, got);
                g_charge(3);
                if (got != want) {
                    g_charge(3);
                    if ((int32_t)g_read32(p + 0x4C) == 2) {
                        g_charge(4);
                        g_set_gpr(3, p);
                        g_set_gpr(4, got + buf);
                        g_set_gpr(5, want - got);
                        g_call_from(CALL_801D9FE4, 0x801DA2FCu);
                        g_charge(1);
                        got += g_gpr(3);
                        g_set_gpr(26, got);
                    }
                }
            }
        }
        uint32_t size = g_read16(g_read32(q + 8) + 0xE);
        g_write32(q + 4, size == 0 ? 0 : got / size);
        x = g_read32(p + 0x5C);
        y = g_read32(p + 0x1C);
        g_set_gpr(3, x);
        g_charge(47);
        if (x >= y) {
            g_charge(2);
            if (done != 0) {
                g_charge(2);
                g_write32(done, 1);
            }
        }
    }
out:
    g_charge(16);
    load_regs_from(26, fr + 8);
    g_set_gpr(1, sp);
}

// 801DA348 (p) -> 1 when it read more data, else 0. Only when neither +0x44 nor +0x48
// is set (both -1), and neither of the two sources is done (+0x4C, +0x50 not 1): with
// source 0 not started (+0x4C = 0), 801D9C1C (+0x28, +0x30, +0x20, +0x2C) reads into it;
// otherwise, with source 1 not started (+0x50 = 0), 801D9C1C (+0x28, +0x34, +0x20,
// +0x2C). When that gives n > 0: the position +0x20 and the total +0x6C grow by n, the
// source's state = 1, and when +0x6C + n reached +0x58 (unsigned) the source's end mark
// is set (+0x44 = +0x58 - +0x6C for source 0; +0x48 = +0x2C + +0x58 - +0x6C for source
// 1, both from before the growth). Two halves of a double buffer is a guess. Frame 0x10:
// r31 (= p) at +0xC, r30 (= the result) at +8. No direct caller (through a pointer).
// Time: 10, (4,) then not both -1: 2 + 7; else 4, (3,) (2,) and one of: 1 + 7 (no read),
// 5 + 2 (+ 5 (+ 2) + 10) + 1 + 7 (source 0), 2 (+ 5 + 2 (+ 5 (+ 4) + 9)) + 1 + 7
// (source 1).
void ReadMore_801DA348(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    save_reg(30, fr + 8);
    uint32_t w = g_read32(p + 0x44);
    g_set_gpr(3, w);
    g_charge(10);
    if (w == 0xFFFFFFFF) {
        w = g_read32(p + 0x48);
        g_set_gpr(3, w);
        g_charge(4);
    }
    if (w != 0xFFFFFFFF) {
        g_charge(2);
        G_RETURN(0);
        goto done;
    }
    {
        uint32_t result = 0;
        int32_t s0 = (int32_t)g_read32(p + 0x4C);
        g_set_gpr(30, 0);
        g_charge(4);
        if (s0 != 1) {
            int32_t s1 = (int32_t)g_read32(p + 0x50);
            g_set_gpr(3, (uint32_t)s1);
            g_charge(3);
            if (s1 != 1) {
                g_charge(2);
                if (s0 == 0) {
                    g_charge(5);
                    g_set_gpr(3, g_read32(p + 0x28));
                    g_set_gpr(4, g_read32(p + 0x30));
                    g_set_gpr(5, g_read32(p + 0x20));
                    g_set_gpr(6, g_read32(p + 0x2C));
                    g_call_from(READ_801D9C1C, 0x801DA3BCu);
                    uint32_t n = g_gpr(3);
                    g_charge(2);
                    if (n != 0) {
                        uint32_t total = g_read32(p + 0x6C), end = g_read32(p + 0x58);
                        g_set_gpr(4, total);
                        g_set_gpr(5, end);
                        g_charge(5);
                        if (total + n >= end) {
                            g_charge(2);
                            g_write32(p + 0x44, end - total);
                        }
                        g_charge(10);
                        g_write32(p + 0x20, g_read32(p + 0x20) + n);
                        total = g_read32(p + 0x6C);
                        g_set_gpr(4, total);
                        g_write32(p + 0x6C, total + n);
                        g_write32(p + 0x4C, 1);
                        result = 1;
                    }
                } else {
                    g_charge(2);
                    if (s1 == 0) {
                        g_charge(5);
                        g_set_gpr(3, g_read32(p + 0x28));
                        g_set_gpr(4, g_read32(p + 0x34));
                        g_set_gpr(5, g_read32(p + 0x20));
                        g_set_gpr(6, g_read32(p + 0x2C));
                        g_call_from(READ_801D9C1C, 0x801DA424u);
                        uint32_t n = g_gpr(3);
                        g_charge(2);
                        if (n != 0) {
                            uint32_t total = g_read32(p + 0x6C), end = g_read32(p + 0x58);
                            g_set_gpr(5, total);
                            g_set_gpr(6, end);
                            g_charge(5);
                            if (total + n >= end) {
                                g_charge(4);
                                uint32_t size = g_read32(p + 0x2C);
                                g_set_gpr(4, size);
                                g_write32(p + 0x48, size + (end - total));
                            }
                            g_charge(9);
                            g_write32(p + 0x20, g_read32(p + 0x20) + n);
                            total = g_read32(p + 0x6C);
                            g_set_gpr(4, total);
                            g_write32(p + 0x6C, total + n);
                            g_write32(p + 0x50, 1);
                            result = 1;
                        }
                    }
                }
            }
        }
        g_charge(1);
        g_set_gpr(30, result);
        G_RETURN(result);
    }
done:
    g_charge(7);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 801DC4D4 (p, q, _, &done): copies the next count * unit size bytes (q's +4 and its
// format's half +0xE, as in 801DA164) from p's data (the address +0x34 plus the position
// +0x3C) into q's buffer at +0. *done = 0 first (if &done is not null). When the byte at
// +0x40 is set: with p's state +0x30 = 2, 801D9AE4 (registers as they come: r3 = the
// position, r4 = the count) and 801D986C (its result, p), and the byte cleared;
// otherwise q's count = 0 and nothing else. When the bytes wanted run past the end
// +0x1C: only the bytes up to it are copied (none when none are left), q's count = those
// bytes / the unit size (0 for a unit of 0), and *done = 1. The position grows by the
// bytes copied. r3 is left as the last load or callee leaves it. Frame 0x20: r27-r31
// saved by stmw at +0xC; r27 = the data address, r28 = the byte count, r29 = p, r30 = q,
// r31 = &done. No direct caller (through a pointer). Time: 29, (2,) 3, (3, then state 2:
// 1 + 2 + 3, else 3 and out,) 5, then within: 4 + 1, past the end: 2, (4,) 45, (2,);
// then 3, 16.
void CopyBlock_801DC4D4(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1), done = G_ARG(3);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_regs_from(27, fr + 0xC);
    g_set_gpr(29, p);
    g_set_gpr(30, q);
    g_set_gpr(31, done);
    uint32_t fmt = g_read32(q + 8);
    uint32_t count = g_read32(q + 4);
    uint32_t unit = g_read16(fmt + 0xE);
    uint32_t pos = g_read32(p + 0x3C);
    uint32_t n = count * unit;
    uint32_t data = pos + g_read32(p + 0x34);
    g_set_gpr(3, pos);
    g_set_gpr(4, count);
    g_set_gpr(28, n);
    g_set_gpr(27, data);
    g_charge(29);
    if (done != 0) {
        g_charge(2);
        g_write32(done, 0);
    }
    g_charge(3);
    if (g_read8(p + 0x40) != 0) {
        g_charge(3);
        if ((int32_t)g_read32(p + 0x30) == 2) {
            g_charge(1);
            g_call_from(CALL_801D9AE4, 0x801DC530u);
            g_charge(2);
            g_set_gpr(4, p);
            g_call_from(CALL_801D986C, 0x801DC538u);
            g_charge(3);
            g_write8(p + 0x40, 0);
        } else {
            g_charge(3);
            g_write32(q + 4, 0);
            goto out;
        }
    }
    {
        pos = g_read32(p + 0x3C);
        uint32_t end = g_read32(p + 0x1C);
        g_set_gpr(3, pos);
        g_set_gpr(4, end);
        g_charge(5);
        if (n + pos < end) {
            g_charge(4);
            g_set_gpr(3, g_read32(q));
            g_set_gpr(4, data);
            g_set_gpr(5, n);
            g_call_from(COPY_8019699C, 0x801DC574u);
            g_charge(1);
        } else {
            n = end - pos;
            g_set_gpr(28, n);
            g_charge(2);
            if (n != 0) {
                g_charge(4);
                g_set_gpr(3, g_read32(q));
                g_set_gpr(4, data);
                g_set_gpr(5, n);
                g_call_from(COPY_8019699C, 0x801DC590u);
            }
            uint32_t f = g_read32(q + 8);
            g_set_gpr(3, f);
            uint32_t size = g_read16(f + 0xE);
            g_write32(q + 4, size == 0 ? 0 : n / size);
            g_charge(45);
            if (done != 0) {
                g_charge(2);
                g_write32(done, 1);
            }
        }
        g_charge(3);
        g_write32(p + 0x3C, g_read32(p + 0x3C) + n);
    }
out:
    g_charge(16);
    load_regs_from(27, fr + 0xC);
    g_set_gpr(1, sp);
}
