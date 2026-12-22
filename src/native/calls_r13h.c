// Round 13 batch h: short functions of 8013B73C-8017B6B8 that call other game functions,
// most of them functions whose callees can make the thread sleep or switch to another
// (tools/g_call_check.py: `switch`), or call through a pointer (`pointer`). They free
// lists of blocks (80010688 by its use here: it takes a block that 800105E4 or 8006D044
// handed out, and the pointer to it is cleared afterwards), give records new blocks and
// clear their fields, or pass their arguments on. What the records are is not known
// unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `lmw`/`stmw` 11, `fdivs`
// 17. Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Stack frames: every function here builds its original's frame around its calls, on
// every path (the prologue runs on every path): the back chain at sp - size, the return
// address g_lr() at sp + 4, each register the original saves written to its slot in the
// original's order, r1 at the frame during the calls, each callee-saved register holding
// during a call what the original has in it, temporaries written where the original
// writes them; at the end the saved registers are loaded back from their slots, as the
// original does, and r1 is put back. Each callee gets the argument registers as the
// original leaves them; registers the original does not set before a call are left as
// the previous callee left them. A callee called from more than one place (two sites, or
// a loop) is called with g_call_from and the site of its bl. Functions whose r3 is
// whatever the last callee leaves are declared INT and leave it so.
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRCMP_80018504 = 0x80018504,       // (a, b) -> <0, 0, >0 (strcmp, by what it does)
    ALLOC_800105E4 = 0x800105E4,        // (size) -> block: hands out memory (by its use)
    FREE_80010688 = 0x80010688,         // (block): gives a block back (by its use)
    CALL_8005F064 = 0x8005F064,         // (word) -> byte
    ALLOC_8006D044 = 0x8006D044,        // (size, r4) -> block (by its use)
    FREE_LINK_8006D160 = 0x8006D160,    // (&pointer, 1): by its use, frees a list node
    CALL_80075618 = 0x80075618,
    CALL_8009E9D0 = 0x8009E9D0,
    CALL_8009EE04 = 0x8009EE04,
    CALL_8013A78C = 0x8013A78C,         // (record) -> nonzero / 0
    CALL_801401D8 = 0x801401D8,
    CALL_801403BC = 0x801403BC,         // in this batch
    CALL_80140C58 = 0x80140C58,         // in this batch
    CALL_80140D38 = 0x80140D38,
    CALL_80141170 = 0x80141170,         // in this batch
    CALL_8014121C = 0x8014121C,         // in this batch
    CALL_801413F8 = 0x801413F8,
    CALL_80147E80 = 0x80147E80,
    CALL_80154950 = 0x80154950,
    CALL_8015C55C = 0x8015C55C,
    CALL_8016644C = 0x8016644C,         // in this batch
    CALL_801685C4 = 0x801685C4,
    CALL_8016AFA0 = 0x8016AFA0,
    CALL_8017929C = 0x8017929C,
    CALL_8017B494 = 0x8017B494,         // in this batch

    GAME_STATE_805D9328 = 0x805D9328,   // a pointer to a large block; fields at +0x5xxxx
};

// ---------------------------------------------------------------------------------
// Helpers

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

static double load_single(uint32_t addr) { return single_from_bits(g_read32(addr)); }

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stwu alone (the return address is saved later in some prologues).
static uint32_t push_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_set_gpr(1, sp - size);
    return sp;
}

static void save_lr(uint32_t sp) { g_write32(sp + 4, g_lr()); }

// stw rN to its slot.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }

// lwz rN from its slot, as the epilogue does.
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

static uint32_t game_state(void) { return g_read32(GAME_STATE_805D9328); }

// ---------------------------------------------------------------------------------
// The functions

// 8013B73C (name) -> record or 0: walks 0x400 slots of two parallel tables of words,
// 8050A040 (A) and 8050C040 (B). A slot is skipped when its A word is C0DE0005 (compared
// as A + 0x3F220000 == 5, unsigned), or when 8005F064 (A word) returns, as a byte, the
// A word again (compared signed, after the call, the A word read again); otherwise the
// string at B word + 0x4A is compared with name (80018504), and on a match the B word is
// returned. 0 when no slot matches. What the tables hold is not known (a list of named
// records, by the string compare; a guess). Frame 0x20, r27-r31 saved by stmw at frame +
// 0xC; during the calls r27 = name, r28 = the B word of the slot (at 8005F064, the one
// of the last slot that got to 80018504, or r28 as it came), r29 = the slot number, r30
// = the B slot's address, r31 = the A slot's address. r4 and r5 hold 80510000 from the
// prologue's lis until a callee or the name changes them. Caller: 8013B488 (in
// 8013B454). Time: 20; per slot 4, then 5 when skipped by the first test, else 1, the
// call, 4, then 5 when skipped by the second, else 4, the call, 2, then 5 when the names
// differ or 2 + 16 on a match; 1 + 16 after the last slot.
void FindNamedSlot_8013B73C(void) {
    enum { TABLE_A = 0x8050A040, TABLE_B = 0x8050C040 };
    uint32_t name = G_ARG(0);
    g_charge(20);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_regs_from(27, frame + 0xC);
    g_set_gpr(5, 0x80510000);
    g_set_gpr(4, 0x80510000);
    uint32_t a = TABLE_A, b = TABLE_B;
    g_set_gpr(31, a);
    g_set_gpr(27, name);
    g_set_gpr(30, b);
    uint32_t result = 0;
    int found = 0;
    for (int32_t i = 0; i < 0x400; i++) {
        g_set_gpr(29, (uint32_t)i);
        g_set_gpr(30, b);
        g_set_gpr(31, a);
        g_charge(4);
        uint32_t word = g_read32(a);
        if (word + 0x3F220000u != 5) {
            g_charge(1);
            g_set_gpr(3, word);
            g_call_from(CALL_8005F064, 0x8013B774);
            g_charge(4);
            uint32_t again = g_read32(a);
            uint32_t byte = g_gpr(3) & 0xFF;
            if ((int32_t)again != (int32_t)byte) {
                g_charge(4);
                uint32_t record = g_read32(b);
                g_set_gpr(28, record);
                g_set_gpr(4, name);
                g_set_gpr(3, record + 0x4A);
                g_call_from(STRCMP_80018504, 0x8013B794);
                g_charge(2);
                if ((int32_t)g_gpr(3) == 0) {
                    g_charge(2);
                    result = record;
                    found = 1;
                    break;
                }
            }
        }
        g_charge(5);
        a += 4;
        b += 4;
    }
    if (!found) g_charge(1);
    g_charge(16);
    load_regs_from(27, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 8013CE24 () -> 1: sets the word at 805D9348 to 1 and counts the word at 805D9340 up
// by one; then, when the word at 805D9344 is not 0, the original loops for ever (it
// tests a register it never loads again; the runs never get there) and the native ends
// the run (g_dead_end); else calls 80154950 (0),
// sets 805D9348 back to 0, and calls 8009EE04 and 8009E9D0 each with the halfword at
// 805D7848, sign-extended and read again before each. Frame 0x10, no saved register.
// Caller: 80035D10 (in 80035BD4). Time: 9, 2 for the loop's test, 1, the
// call, 5, the call, 3, the call, 6.
void CountAndCall_8013CE24(void) {
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    uint32_t count = g_read32(0x805D9340);
    g_write32(0x805D9348, 1);
    g_write32(0x805D9340, count + 1);
    uint32_t busy = g_read32(0x805D9344);
    g_charge(2);
    if (busy != 0) g_dead_end(0x8013CE48);  // the original never leaves its loop there
    g_charge(1);
    g_set_gpr(3, busy);
    g_call(CALL_80154950);
    g_charge(5);
    uint16_t half = g_read16(0x805D7848);
    g_write32(0x805D9348, 0);
    g_set_gpr(3, (uint32_t)(int32_t)(int16_t)half);
    g_call(CALL_8009EE04);
    g_charge(3);
    half = g_read16(0x805D7848);
    g_set_gpr(3, (uint32_t)(int32_t)(int16_t)half);
    g_call(CALL_8009E9D0);
    g_charge(6);
    g_set_gpr(1, sp);
    G_RETURN(1);
}

// 8013DE6C (p, kind) -> the new record or 0: 8006D044 (0xDC, 0) gives a record, stored
// at p; when it is not 0 its word +0 = kind, and by kind (signed): 0x64-0x65 both
// singles +0x58 and +0x5C = 1.0, 0x66-0x67 both = 0.7853982 (pi / 4), others leave
// them; then +0x60 = 0.25, +0x64 = 10000.0 and +0xCC = (+0x5C) / (+0x58) (fdivs). The
// pointer at p is read again before each store, as the original does. That the singles
// are angles or ratios is a guess from pi / 4. Floats left: f1 = the single at +0x5C,
// f0 = the quotient (both single), on the path with a record; none on the other. Frame
// 0x10, r31 at +0xC (= kind during the call), r30 at +8 (= p). r3 is left as the word at
// p. Callers: 8003C2A8 (in 8003C160), 8003EAC4 (in 8003EAA8), 80043E54 (in 80043DF4).
// Time: 10, the call, 4; then 7 when 0; else 5, then 2 + 1 (kind < 0x64), 2 + 5
// (0x64-0x65), 2 + 1 + 4 (0x66-0x67) or 2 (>= 0x68), then 27 and 7.
void NewRecordDC_8013DE6C(void) {
    uint32_t p = G_ARG(0), kind = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, kind);
    g_set_gpr(4, 0);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_set_gpr(3, 0xDC);
    g_call(ALLOC_8006D044);
    g_charge(4);
    g_write32(p, g_gpr(3));
    uint32_t rec = g_read32(p);
    if (rec != 0) {
        g_write32(rec, kind);
        rec = g_read32(p);
        int32_t k = (int32_t)g_read32(rec);
        g_charge(5);
        if (k >= 0x66) {
            g_charge(2);
            if (k < 0x68) {
                g_charge(1 + 4);
                g_write32(rec + 0x58, 0x3F490FDB);
                rec = g_read32(p);
                g_write32(rec + 0x5C, 0x3F490FDB);
            }
        } else {
            g_charge(2);
            if (k >= 0x64) {
                g_charge(5);
                g_write32(rec + 0x58, 0x3F800000);
                rec = g_read32(p);
                g_write32(rec + 0x5C, 0x3F800000);
            } else {
                g_charge(1);
            }
        }
        g_charge(27);
        rec = g_read32(p);
        g_write32(rec + 0x60, 0x3E800000);
        rec = g_read32(p);
        g_write32(rec + 0x64, 0x461C4000);
        rec = g_read32(p);
        double num = load_single(rec + 0x5C);
        double den = load_single(rec + 0x58);
        float q = g_single(num / den);
        g_write32(rec + 0xCC, float_bits(q));
        g_set_fpr_single(1, num);
        g_set_fpr_single(0, (double)q);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(rec);
}

// 801403BC (v): sets the word at state + 0x5A59C to the word at state + 0x5A650 plus 4,
// the word at state + 0x1C to 0 and at state + 4 to v (state: the pointer at 805D9328,
// read again before each), then 801401D8 (v, state, state + 0x60000). r3 is left as
// 801401D8 leaves it. Frame 0x10. Caller: 80140434 (in 80140404). Time: 14, 5.
void SetStateAndCall801401D8_801403BC(void) {
    uint32_t v = G_ARG(0);
    g_charge(14);
    uint32_t sp = enter_frame(0x10);
    uint32_t hi = game_state() + 0x60000;
    g_write32(hi - 0x5A64, g_read32(hi - 0x59B0) + 4);
    uint32_t st = game_state();
    g_write32(st + 0x1C, 0);
    st = game_state();
    g_write32(st + 4, v);
    g_set_gpr(4, st);
    g_set_gpr(5, hi);
    g_call(CALL_801401D8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80140404 (p): copies the word at 805D8AC8 to state + 0x5A5A0 (state: the pointer at
// 805D9328); then, when the halfword at p + 6 is 0 (signed), 801403BC with the word at
// the pointer at p + 0xC. r3 is left as p, or as 801403BC leaves it. Frame 0x10.
// Caller: 80093BE8 (in 80093B4C). Time: 10, then 5; or 3, the call, 5.
void CopyWordAndMaybeCall_80140404(void) {
    uint32_t p = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    uint32_t st = game_state();
    uint32_t w = g_read32(0x805D8AC8);
    uint32_t hi = st + 0x60000;
    g_write32(hi - 0x5A60, w);
    g_set_gpr(4, hi);
    if ((int16_t)g_read16(p + 6) == 0) {
        g_charge(3);
        g_set_gpr(3, g_read32(g_read32(p + 0xC)));
        g_call(CALL_801403BC);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80140C58 (obj, src): when the word at obj + 0x80 is 0, gives obj a 0xC-byte block
// there (800105E4): words +0 and +4 = 0, and +8 = 0 when src is 0; else
// 80075618 (src, 0) gives a pointer q, and +8 = a block of 8 * count bytes (count:
// the halfword at obj + 0x24, signed, read again at each pass) holding pairs of singles
// (0.5, 1.0 - the single at q + 4 * i). The obj + 0x80 word is written last. What the
// pairs are is not known. Floats left: on the path with the pairs, f2 = 0.5, f1 = 1.0
// and f0 = the last difference (when there is a pair), all single; none on the others.
// Frame 0x20, r31 at +0x1C (= the block after the first call), r30 at +0x18 (= src,
// then q), r29 at +0x14 (= obj). r3 is left as obj, the block (src 0) or the pair
// block. Caller: 801412C0 (in 8014129C). Time: 11, then 8 when set already; else 2, the
// call, 6, then 1 + 1 + 8 when src is 0; else 3, the call, 4, the call, 7, 3 for each
// test of the loop and 10 for each pass, 1 + 1 + 8.
void GivePairBlock_80140C58(void) {
    uint32_t obj = G_ARG(0), src = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, src);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, obj);
    uint32_t r3 = obj;
    if (g_read32(obj + 0x80) == 0) {
        g_charge(2);
        g_set_gpr(3, 0xC);
        g_call_from(ALLOC_800105E4, 0x80140C88);
        g_charge(6);
        uint32_t block = g_gpr(3);
        r3 = block;
        g_set_gpr(31, block);
        g_write32(block, 0);
        g_write32(block + 4, 0);
        if (src == 0) {
            g_charge(1);
            g_write32(block + 8, 0);
        } else {
            g_charge(3);
            g_set_gpr(3, src);
            g_set_gpr(4, 0);
            g_call(CALL_80075618);
            g_charge(4);
            uint32_t q = g_gpr(3);
            int16_t count = (int16_t)g_read16(obj + 0x24);
            g_set_gpr(30, q);
            g_set_gpr(3, (uint32_t)((int32_t)count << 3));
            g_call_from(ALLOC_800105E4, 0x80140CBC);
            g_charge(7);
            r3 = g_gpr(3);
            g_write32(block + 8, r3);
            g_set_fpr_single(2, 0.5);
            g_set_fpr_single(1, 1.0);
            uint32_t off = 0, from = q;
            for (int32_t i = 0;; i++) {
                g_charge(3);
                if (!(i < (int32_t)(int16_t)g_read16(obj + 0x24))) break;
                g_charge(10);
                r3 = g_read32(block + 8);
                g_write32(r3 + off, 0x3F000000);
                double v = load_single(from);
                r3 = g_read32(block + 8);
                float d = g_single(1.0 - v);
                g_write32(r3 + off + 4, float_bits(d));
                g_set_fpr_single(0, (double)d);
                off += 8;
                from += 4;
            }
            g_charge(1);
        }
        g_charge(1);
        g_write32(obj + 0x80, block);
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 80141170 (obj, index) -> 1 or a new block: the record e at slot index (signed
// halfword) of the table at the word obj + 0x14; when e's word +0x30 is set, or
// 8013A78C (e's word +0) returns nonzero, returns 1; else gives e a 0x50-byte block at
// +0x30 (800105E4) with its words +0xC to +0x44 cleared (in the original's order) and
// +8 = e's word +0x1C, and returns the block. Frame 0x10, r31 at +0xC (= e). Caller:
// 80141260 (in 8014121C). Time: 11; 2 + 6 when +0x30 is set; else 2, the call, 2, then
// 2 + 6 when nonzero; else 2, the call, 19, 6.
void GiveSlotBlock50_80141170(void) {
    uint32_t obj = G_ARG(0), index = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    uint32_t off = (uint32_t)((int32_t)(int16_t)index << 2);
    save_reg(31, frame + 0xC);
    uint32_t e = g_read32(g_read32(obj + 0x14) + off);
    g_set_gpr(31, e);
    uint32_t result = 1;
    if (g_read32(e + 0x30) == 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(e));
        g_call(CALL_8013A78C);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_charge(2);
            g_set_gpr(3, 0x50);
            g_call(ALLOC_800105E4);
            g_charge(19);
            uint32_t blk = g_gpr(3);
            static const uint8_t order[15] = {0x0C, 0x34, 0x20, 0x10, 0x38, 0x24, 0x14, 0x3C,
                                              0x28, 0x18, 0x40, 0x2C, 0x1C, 0x44, 0x30};
            for (int k = 0; k < 15; k++) g_write32(blk + order[k], 0);
            g_write32(blk + 8, g_read32(e + 0x1C));
            g_write32(e + 0x30, blk);
            result = blk;
        } else {
            g_charge(2);
        }
    } else {
        g_charge(2);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 8014121C (obj) -> 1: for each index i below the halfword at obj + 0x26 (signed, read
// again at each test; i compared as a signed halfword), when the halfword i of the
// table at the word obj + 0x10 is 1, 80141170 (obj, i). Frame 0x20, r31 at +0x1C (= 2i),
// r30 at +0x18 (= i), r29 at +0x14 (= obj). Caller: 80147FDC (in 80147FD0). Time: 10;
// 4 for each test; per index 4, then 3, the call, 2 or 1 + 2; 9 at the end.
void GiveBlocksToFlaggedSlots_8014121C(void) {
    uint32_t obj = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, 0);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, 0);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, obj);
    for (uint32_t i = 0;; i++) {
        g_charge(4);
        if (!((int32_t)(int16_t)i < (int32_t)(int16_t)g_read16(obj + 0x26))) break;
        g_charge(4);
        if ((int16_t)g_read16(g_read32(obj + 0x10) + 2 * i) == 1) {
            g_charge(3);
            g_set_gpr(31, 2 * i);
            g_set_gpr(30, i);
            g_set_gpr(3, obj);
            g_set_gpr(4, i);
            g_call_from(CALL_80141170, 0x80141260);
        } else {
            g_charge(1);
        }
        g_charge(2);
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(1);
}

// 8014129C (obj, b) -> 1: 80140C58 (obj, b), then for each index i below the halfword
// at obj + 0x26 (as in 8014121C), when the halfword i of the table at the word obj +
// 0x10 is 1, 80140D38 (obj, b, i). Frame 0x20, r31 at +0x1C (= 2i), r30 at +0x18 (= i),
// r29 at +0x14 (= b), r28 at +0x10 (= obj). Callers: 801549BC (in 80154954), 80154A58
// (in 801549F0). Time: 10, the call, 3; 4 for each test; per index 4, then 4, the call,
// 2 or 1 + 2; 10 at the end.
void SetUpFlaggedSlots_8014129C(void) {
    uint32_t obj = G_ARG(0), b = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, b);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, obj);
    g_call(CALL_80140C58);
    g_charge(3);
    g_set_gpr(30, 0);
    g_set_gpr(31, 0);
    for (uint32_t i = 0;; i++) {
        g_charge(4);
        if (!((int32_t)(int16_t)i < (int32_t)(int16_t)g_read16(obj + 0x26))) break;
        g_charge(4);
        if ((int16_t)g_read16(g_read32(obj + 0x10) + 2 * i) == 1) {
            g_charge(4);
            g_set_gpr(31, 2 * i);
            g_set_gpr(30, i);
            g_set_gpr(3, obj);
            g_set_gpr(4, b);
            g_set_gpr(5, i);
            g_call_from(CALL_80140D38, 0x801412F0);
        } else {
            g_charge(1);
        }
        g_charge(2);
    }
    g_charge(10);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    G_RETURN(1);
}

// 80141330 (obj, index): the record e at slot index (signed halfword) of the table at
// the word obj + 0x14; when its block at +0x30 (as 80141170 gives it) is set: keep =
// the word at (e's word +0) + 0x64, or 1 when that is 0; 8013A78C (e's word +0); when it
// returns 0, for k = 0..4: frees the word +0x34 + 4k of the block when set, sets the
// word +0x20 + 4k to 0, and frees the word +0xC + 4k when set and k != keep (unsigned);
// then frees the block. In every case the word +0x30 of the slot's record (read again
// from the table) is set to 0. r3 is left as that record. Frame 0x30, r25-r31 by stmw
// at +0x14; during the calls r25 = obj, r26 = the block, r27 = k, r28 = 4 * index, r29
// = block + 4k, r30 = keep, r31 = 0 (r27, r29, r31 as they came at 8013A78C and the
// last free when 8013A78C returned nonzero). Caller: 801414AC (in 801413F8). Time: 22,
// then 20 when there is no block; else 5 (+ 1 when the word +0x64 is set), 1, the call,
// 2, then (when 0) 3 and per k 3 (+ 1, the call), 4 (+ 2 (+ 1, the call) when +0xC + 4k
// is set), 4; then 2, the call, 20.
void FreeSlotBlock_80141330(void) {
    uint32_t obj = G_ARG(0), index = G_ARG(1);
    g_charge(22);
    uint32_t sp = enter_frame(0x30);
    uint32_t frame = sp - 0x30;
    save_regs_from(25, frame + 0x14);
    g_set_gpr(25, obj);
    uint32_t off = (uint32_t)((int32_t)(int16_t)index << 2);
    g_set_gpr(28, off);
    uint32_t e = g_read32(g_read32(obj + 0x14) + off);
    uint32_t block = g_read32(e + 0x30);
    g_set_gpr(26, block);
    if (block != 0) {
        g_charge(5);
        uint32_t inner = g_read32(e);
        uint32_t keep = 1;
        g_set_gpr(30, 1);
        uint32_t w = g_read32(inner + 0x64);
        if (w != 0) {
            g_charge(1);
            keep = w;
            g_set_gpr(30, w);
        }
        g_charge(1);
        g_set_gpr(3, inner);
        g_call(CALL_8013A78C);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_charge(3);
            uint32_t q = block;
            g_set_gpr(29, q);
            g_set_gpr(27, 0);
            g_set_gpr(31, 0);
            for (uint32_t k = 0; k < 5; k++) {
                g_set_gpr(27, k);
                g_set_gpr(29, q);
                g_charge(3);
                uint32_t x = g_read32(q + 0x34);
                if (x != 0) {
                    g_charge(1);
                    g_set_gpr(3, x);
                    g_call_from(FREE_80010688, 0x8014139C);
                }
                g_charge(4);
                g_write32(q + 0x20, 0);
                uint32_t y = g_read32(q + 0xC);
                if (y != 0) {
                    g_charge(2);
                    if (k != keep) {
                        g_charge(1);
                        g_set_gpr(3, y);
                        g_call_from(FREE_80010688, 0x801413B8);
                    }
                }
                g_charge(4);
                q += 4;
            }
            g_set_gpr(27, 5);
            g_set_gpr(29, q);
        }
        g_charge(2);
        g_set_gpr(3, block);
        g_call_from(FREE_80010688, 0x801413D0);
    }
    g_charge(20);
    uint32_t rec = g_read32(g_read32(obj + 0x14) + off);
    g_write32(rec + 0x30, 0);
    load_regs_from(25, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(rec);
}

// 80146618 (): with h, the word at state + 0x5A66C (state: the pointer at 805D9328),
// not 0: frees the chain that starts at the word h + 0x3D800 (each node's next at its
// + 0x3D800, the head kept at h + 0x3D804 while it is freed), clears h + 0x3D80C,
// 0x3D814 and 0x3D810, sets h + 0x3D804 and 0x3D808 to h; then frees the chain that
// starts at the word h + 0x497E8 (next at + 0xC000, head at h + 0x497EC), clears h +
// 0x497F4, 0x497FC and 0x497F8, sets h + 0x497EC = h + 0x3D818 and h + 0x497F0 = h +
// 0x3D7D8, clears h + 0x52850, and calls 80147E80 (h + 0x3D818, h + 0x40000, 0) and
// 8015C55C (). What h is (a pool of 0xC000-byte nodes, by the offsets) is a guess. r3 is
// left as state + 0x60000 when h is 0, else as 8015C55C leaves it. Frame 0x20, r31 at
// +0x1C (= h + 0x50000 from the second chain on), r30 at +0x18 (= h + 0x40000), r29 at
// +0x14 (= h). Callers: 7 (800365A0, 800544B8, 800910C8, 800915C4, 80143300, 8014351C,
// 80154228). Time: 11, then 8 when h is 0; else 4, 3 for each test and 4 for each node
// of the first chain, 10, 3 and 4 likewise for the second, 11, the call, 1, the call, 8.
// NOT LISTED in natives.def: every compared call found both pool chains empty (84
// instructions), so only the trivial path was compared, and whether its stores change
// anything then was not settled (round 13; the freeing loops read against the original).
void ResetPools_80146618(void) {
    g_charge(11);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    uint32_t hi = game_state() + 0x60000;
    uint32_t h = g_read32(hi - 0x5994);
    g_set_gpr(29, h);
    if (h != 0) {
        g_charge(4);
        uint32_t r30 = h + 0x40000;
        g_set_gpr(30, r30);
        g_write32(r30 - 0x27FC, g_read32(r30 - 0x2800));
        for (;;) {
            g_charge(3);
            uint32_t node = g_read32(r30 - 0x27FC);
            if (node == 0) break;
            g_charge(4);
            uint32_t r4 = node + 0x40000;
            g_set_gpr(4, r4);
            g_write32(r30 - 0x27FC, g_read32(r4 - 0x2800));
            g_set_gpr(3, node);
            g_call_from(FREE_80010688, 0x80146660);
        }
        g_charge(10);
        uint32_t r31 = h + 0x50000;
        g_set_gpr(31, r31);
        g_write32(r30 - 0x27F4, 0);
        g_write32(r30 - 0x27EC, 0);
        g_write32(r30 - 0x27F0, 0);
        g_write32(r30 - 0x27FC, h);
        g_write32(r30 - 0x27F8, h);
        g_write32(r31 - 0x67E4, g_read32(r31 - 0x67E8));
        for (;;) {
            g_charge(3);
            uint32_t node = g_read32(r31 - 0x67E4);
            if (node == 0) break;
            g_charge(4);
            uint32_t r4 = node + 0x10000;
            g_set_gpr(4, r4);
            g_write32(r31 - 0x67E4, g_read32(r4 - 0x4000));
            g_set_gpr(3, node);
            g_call_from(FREE_80010688, 0x801466A4);
        }
        g_charge(11);
        uint32_t r4 = h + 0x40000;
        g_write32(r31 - 0x67DC, 0);
        g_write32(r31 - 0x67D4, 0);
        g_write32(r31 - 0x67D8, 0);
        g_write32(r31 - 0x67E4, r4 - 0x27E8);
        g_write32(r31 - 0x67E0, r4 - 0x2828);
        g_write32(r31 + 0x2850, 0);
        g_set_gpr(3, r4 - 0x27E8);
        g_set_gpr(4, r4);
        g_set_gpr(5, 0);
        g_call(CALL_80147E80);
        g_charge(1);
        g_call(CALL_8015C55C);
    } else {
        G_RETURN(hi);
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 80147FD0 (obj): 8014121C (obj); r3 as it leaves it. Frame 0x10. Caller: 800927F8 (in
// 800926C0). Time: 4, the call, 5.
void Call8014121C_80147FD0(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_8014121C);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80152688 (p): frees the block at the word p (80010688). r3 as it leaves it. Frame
// 0x10. Callers: 80097548 (in 800973F4), 800975C4 and 800975CC (in 800975B4), 80152200
// (in 801520C8). Time: 5, the call, 5.
void FreeWord0_80152688(void) {
    uint32_t p = G_ARG(0);
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, g_read32(p));
    g_call(FREE_80010688);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80154B7C (): for each word w of the table at the word 805D943C (its length the word
// at 805D9438; the table's end worked out once, compared unsigned) whose flag byte (the
// byte i of the table at the word 805D9440, read again for each) is set, and w not 0:
// 801413F8 (w). r3 is left as the original leaves it (the last value read into it, or
// as 801413F8 leaves it). Frame 0x20, r31 at +0x1C (= the slot's address), r30 at +0x18
// (= the end), r29 at +0x14 (= i). Caller: 8005EE14 (in 8005EDD4). Time: 13, 2 for each
// test, per slot 4 (+ 3 when the flag is set (+ 1, the call, when w is set)) + 2; 8.
void CallForFlaggedWords_80154B7C(void) {
    g_charge(13);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, 0);
    uint32_t n = g_read32(0x805D9438);
    uint32_t table = g_read32(0x805D943C);
    uint32_t r3 = table;
    uint32_t end = table + (n << 2);
    g_set_gpr(31, table);
    g_set_gpr(30, end);
    uint32_t at = table, i = 0;
    for (;;) {
        g_charge(2);
        if (!(at < end)) break;
        g_charge(4);
        r3 = g_read32(0x805D9440);
        if (g_read8(r3 + i) != 0) {
            g_charge(3);
            r3 = g_read32(at);
            if (r3 != 0) {
                g_charge(1);
                g_set_gpr(31, at);
                g_set_gpr(29, i);
                g_set_gpr(3, r3);
                g_call_from(CALL_801413F8, 0x80154BCC);
                r3 = g_gpr(3);
            }
        }
        g_charge(2);
        at += 4;
        i++;
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 8016644C (pp): when the word at pp is set, frees it (80010688) and clears it. r3 is
// left as 0 or as 80010688 leaves it. Frame 0x10, r31 at +0xC (= pp). Callers:
// 801664B8, 801664C0, 801664C8, 801664D0 (in 8016648C), 80168084 (in 80167C48),
// 801681CC (in 801680D8). Time: 8, then 6; or 1, the call, 2, 6.
void FreeAndClear_8016644C(void) {
    uint32_t pp = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, pp);
    uint32_t w = g_read32(pp);
    if (w != 0) {
        g_charge(1);
        g_set_gpr(3, w);
        g_call(FREE_80010688);
        g_charge(2);
        g_write32(pp, 0);
    } else {
        G_RETURN(0);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8016648C (p, n) -> p: when p is set: its word +0 = 0, 8016644C on p + 4, + 0x10, + 8
// and + 0xC (frees and clears those words), frees the word at 805D9514 when set and
// clears it, and frees p itself when n (signed halfword) > 0. Frame 0x10, r31 at +0xC
// (= n), r30 at +8 (= p). Caller: 801679C8 (in 801678A4). Time: 8, then 8 when p is 0;
// else 4, the call, 2, the call, 2, the call, 2, the call, 3 (+ 1, the call), 4 (+ 2,
// the call), 8.
void FreeRecord_8016648C(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, n);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(4);
        g_write32(p, 0);
        g_set_gpr(3, p + 4);
        g_call_from(CALL_8016644C, 0x801664B8);
        g_charge(2);
        g_set_gpr(3, p + 0x10);
        g_call_from(CALL_8016644C, 0x801664C0);
        g_charge(2);
        g_set_gpr(3, p + 8);
        g_call_from(CALL_8016644C, 0x801664C8);
        g_charge(2);
        g_set_gpr(3, p + 0xC);
        g_call_from(CALL_8016644C, 0x801664D0);
        g_charge(3);
        uint32_t w = g_read32(0x805D9514);
        if (w != 0) {
            g_charge(1);
            g_set_gpr(3, w);
            g_call_from(FREE_80010688, 0x801664E0);
        }
        g_charge(4);
        g_write32(0x805D9514, 0);
        if ((int16_t)n > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call_from(FREE_80010688, 0x801664F8);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 8016959C (obj, a, b): unless the words obj + 0x2C and + 0x30 are a and b already,
// frees the word at obj + 0x20 when set and clears it; then stores a and b there in any
// case. r3 is left as obj, 0, or as 80010688 leaves it. Frame 0x20, r31 at +0x1C (= b),
// r30 at +0x18 (= a), r29 at +0x14 (= obj). Callers: 15 in 801696CC-80170ED4. Time: 12,
// then 3 + 10 when a and b match; else (3 when a matches) 3, then 10 when +0x20 is 0,
// else 1, the call, 2, 10.
// NOT LISTED in natives.def: on every compared call the pair is already what is being
// set, so the two stores change nothing and the result is the argument (round 13; the
// freeing path and a new pair read against the original).
void SetPairFreeingOld_8016959C(void) {
    uint32_t obj = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(12);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, b);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, a);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, obj);
    int same = 0;
    if ((int32_t)g_read32(obj + 0x2C) == (int32_t)a) {
        g_charge(3);
        if ((int32_t)g_read32(obj + 0x30) == (int32_t)b) same = 1;
    }
    if (!same) {
        g_charge(3);
        uint32_t w = g_read32(obj + 0x20);
        if (w != 0) {
            g_charge(1);
            g_set_gpr(3, w);
            g_call(FREE_80010688);
            g_charge(2);
            g_write32(obj + 0x20, 0);
        } else {
            G_RETURN(0);
        }
    }
    g_charge(10);
    g_write32(obj + 0x2C, a);
    g_write32(obj + 0x30, b);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 8016D23C (): 801685C4 (), then 8016AFA0 (). r3 as the last leaves it. Frame 0x10.
// Caller: 80036414 (in 80036354). Time: 4, the call, 1, the call, 5.
// NOT LISTED in natives.def: on every compared call both callees return at once
// (nothing to do), only stack frames are written and r3 is a constant (round 13).
void Call801685C4And8016AFA0_8016D23C(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_801685C4);
    g_charge(1);
    g_call(CALL_8016AFA0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80172030 (): clears the byte at 805D9528 and the single at 805D9534 (0.0), then frees
// the word at 8023620C (+0x20 of 802361EC) when set and clears it. f0 is left as 0.0
// (lfs, before the call). r3 is left as the word read, or as 80010688 leaves it. Frame
// 0x10, r31 at +0xC (= 802361EC). Caller: 80154B50 (in 80154A94). Time: 13, then 6;
// or 1, the call, 2, 6.
// NOT LISTED in natives.def: every compared call took the path with nothing to free
// (19 instructions, two stores of zeros), so only the trivial path was compared, and
// whether the stores change anything then was not settled (round 13; the free path read
// against the original).
void ResetAndFreeWord20_80172030(void) {
    g_charge(13);
    uint32_t sp = push_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_set_fpr_single(0, 0.0);
    save_lr(sp);
    save_reg(31, frame + 0xC);
    g_set_gpr(31, 0x802361EC);
    uint32_t w = g_read32(0x802361EC + 0x20);
    g_write8(0x805D9528, 0);
    g_write32(0x805D9534, 0);
    if (w != 0) {
        g_charge(1);
        g_set_gpr(3, w);
        g_call(FREE_80010688);
        g_charge(2);
        g_write32(0x802361EC + 0x20, 0);
    } else {
        G_RETURN(0);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80174EC8 (obj) -> sum: with b, the word at obj + 0x30, set: 8013A78C (obj's word +0);
// when that returns nonzero, frees b and clears obj + 0x30, and returns 0; else for k =
// 0..4 frees b's word +0x34 + 4k when set, then adds b's word +0x20 + 4k to the sum and
// clears both words (+0x34 first), and returns the sum (b itself stays). 0 when b is 0.
// What the words +0x20 are (sizes, by the sum) is a guess. Frame 0x20, r31 at +0x1C
// (= 0 in the loop), r30 at +0x18 (= obj, then b + 4k), r29 at +0x14 (= b, then k), r28
// at +0x10 (= the sum). Caller: 80174FD0 (in 80174F7C). Time: 12, then 10 when b is 0;
// else 2, the call, 2, then 2, the call, 2, 10 when nonzero; else 3, per k 3 (+ 1, the
// call) + 8, 1, 10.
void FreeAndSumWords_80174EC8(void) {
    uint32_t obj = G_ARG(0);
    g_charge(12);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, obj);
    save_reg(29, frame + 0x14);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, 0);
    uint32_t b = g_read32(obj + 0x30);
    g_set_gpr(29, b);
    uint32_t sum = 0;
    if (b != 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(obj));
        g_call(CALL_8013A78C);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(2);
            g_set_gpr(3, b);
            g_call_from(FREE_80010688, 0x80174F4C);
            g_charge(2);
            g_write32(obj + 0x30, 0);
        } else {
            g_charge(3);
            g_set_gpr(31, 0);
            uint32_t q = b;
            for (uint32_t k = 0; k < 5; k++) {
                g_set_gpr(30, q);
                g_set_gpr(29, k);
                g_set_gpr(28, sum);
                g_charge(3);
                uint32_t x = g_read32(q + 0x34);
                if (x != 0) {
                    g_charge(1);
                    g_set_gpr(3, x);
                    g_call_from(FREE_80010688, 0x80174F20);
                }
                g_charge(8);
                uint32_t add = g_read32(q + 0x20);
                g_write32(q + 0x34, 0);
                sum += add;
                g_write32(q + 0x20, 0);
                q += 4;
            }
            g_set_gpr(30, q);
            g_set_gpr(29, 5);
            g_charge(1);
        }
    }
    g_charge(10);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    G_RETURN(sum);
}

// 8017B494 (pp) -> 0: walks the list at the word pp (a node's word +0 a value, +4 the
// next node), for each node 8017929C (its word +0, 1) and 8006D160 (&cur, 1) with cur
// a word at frame + 8 that holds the node (by its use, 8006D160 frees the node), then
// cur = the next node, read before the calls; at the end the word at pp is cleared.
// Frame 0x20, r31 at +0x1C (= the next node during the calls), r30 at +0x18 (= pp), the
// current node at +8. Callers: 8017B464 (in 8017B444), 8017B6C8 (in 8017B6B8). Time:
// 9, 3 for each test, per node 4, the call, 3, the call, 1; 9.
void FreeList_8017B494(void) {
    uint32_t pp = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, pp);
    g_write32(frame + 8, g_read32(pp));
    for (;;) {
        g_charge(3);
        uint32_t node = g_read32(frame + 8);
        if (node == 0) break;
        g_charge(4);
        uint32_t next = g_read32(node + 4);
        g_set_gpr(31, next);
        g_set_gpr(4, 1);
        g_set_gpr(3, g_read32(node));
        g_call_from(CALL_8017929C, 0x8017B4C4);
        g_charge(3);
        g_set_gpr(3, frame + 8);
        g_set_gpr(4, 1);
        g_call_from(FREE_LINK_8006D160, 0x8017B4D0);
        g_charge(1);
        g_write32(frame + 8, next);
    }
    g_charge(9);
    g_write32(pp, 0);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
    G_RETURN(0);
}

// 8017B504 (pp, v) -> the new node: 8006D044 (8, 1) gives a node {v, 0}, appended at the
// end of the list at the word pp (a node's word +4 the next). r4 is left as the last
// node when the list was not empty. Frame 0x10, r31 at +0xC (= v), r30 at +8 (= pp).
// Caller: 8017B78C (in 8017B720). Time: 10, the call, 6, then 2 + 7 when the list is
// empty; else 2, 3, 1 for each further node, 1, 7.
void AppendNode_8017B504(void) {
    uint32_t pp = G_ARG(0), v = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, v);
    g_set_gpr(4, 1);
    save_reg(30, frame + 8);
    g_set_gpr(30, pp);
    g_set_gpr(3, 8);
    g_call(ALLOC_8006D044);
    g_charge(6);
    uint32_t node = g_gpr(3);
    g_write32(node, v);
    g_write32(node + 4, 0);
    uint32_t head = g_read32(pp);
    if (head == 0) {
        g_charge(2);
        g_write32(pp, node);
    } else {
        g_charge(2 + 3);
        uint32_t at = head;
        for (;;) {
            uint32_t next = g_read32(at + 4);
            if (next == 0) break;
            g_charge(1);
            at = next;
        }
        g_charge(1);
        g_write32(at + 4, node);
        g_set_gpr(4, at);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8017B6B8 (): 8017B494 (805D95B8): frees the list there. r3 as it leaves it (0). Frame
// 0x10. Caller: 8003C954 (in 8003C624). Time: 5, the call, 5.
void FreeList805D95B8_8017B6B8(void) {
    g_charge(5);
    uint32_t sp = push_frame(0x10);
    g_set_gpr(3, 0x805D95B8);
    save_lr(sp);
    g_call(CALL_8017B494);
    g_charge(5);
    g_set_gpr(1, sp);
}
