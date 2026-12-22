// Round 14 batch f: functions of 8007FADC-8009F564 that call other game functions, some
// of which can make the thread sleep or give way to another (tools/g_call_check.py says
// `switch` or `pointer` for them). Several work on the game's objects (records whose
// word at +0xC holds flags: 0x80 "skip", 4 "call 80087530 after a change", 0x10, 0x80000
// and 0x10000, by what these functions test and set); others on a pool of memory blocks
// guarded by the lock at 80431358 (80010B38 takes it, 80010BC0 gives it back, by the
// look of their pairing here). What the records and the pool are is not known beyond
// what the comments say.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2 and `lmw`/`stmw` 11.
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Stack frames: each function builds its original's frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot (float registers 8 bytes, high word first),
// r1 at the frame during the calls, each callee-saved register holding during a call
// what the original has in it there, temporaries written where the original writes
// them; at the end the saved registers are loaded back from their slots, as the
// original does, and r1 is put back. Each callee gets the argument registers as the
// original sets them; registers the original does not set before a call are left as
// the previous callee left them. Functions whose r3 is whatever the last callee or the
// last instruction leaves are declared INT and leave it so.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    LOCK_80010B38 = 0x80010B38,          // (lock): takes the lock at its argument (a guess)
    UNLOCK_80010BC0 = 0x80010BC0,        // (lock): gives it back (a guess)
    INIT_LOCK_80010AE4 = 0x80010AE4,     // (lock): sets the lock up (a guess)
    ALLOC_800105E4 = 0x800105E4,         // (size) -> address or 0: allocates (a guess)
    FIELD_ADDRESS34_8002CB28 = 0x8002CB28,  // FieldAddress34 (p) -> a vector of p (native)
    REPORT_800308B8 = 0x800308B8,        // (module 0x1D, byte, 0, code, -1, 0xFF, 0xFF, 0):
                                         // reports an error code (a guess from the args)
    BYTE40_8004A0A0 = 0x8004A0A0,        // Byte40OfField4_14OrOne_8004A0A0 (native)
    MATRIX_80075F08 = 0x80075F08,        // (out, a, b): not native
    BUILD_80076F50 = 0x80076F50,         // (out, 5, m, m + 0xC, m + 0x18, 0): not native
    RECORD84_COPY_800787DC = 0x800787DC, // Record84_Copy (to, from) (native)
    SET_VECTOR_80079494 = 0x80079494,    // (q, p + 0x120): not native
    CALL_8008053C = 0x8008053C,          // (p, q, f1, w, 805D73F8 word): not native
    IS_80085640 = 0x80085640,            // Callee80088AA4Plus4_80085640 (native)
    IS_NOT_99_80085664 = 0x80085664,     // Half2EIsNot99_80085664 (native)
    CALL_8008567C = 0x8008567C,          // (p, record): not native
    FIND_800856F8 = 0x800856F8,          // (&out, word, p, q, r, s, bit) -> byte: not native
    CALL_800867E8 = 0x800867E8,          // (p, w, 805D73F8 word, 0): not native
    CHANGED_80087530 = 0x80087530,       // (p): called after p changed when flag 4 is set
    TEST_80088AE4 = 0x80088AE4,          // (p, record) -> byte: not native
    TEST_80088B20 = 0x80088B20,          // (record) -> byte: not native

    WORD_805D73F8 = 0x805D73F8,          // a word passed on to 800856F8 and others (r13)
    POOL_LOCK_80431358 = 0x80431358,     // the lock taken around the pool functions
};

// ---------------------------------------------------------------------------------
// Helpers

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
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

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp, which the epilogue puts back.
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

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

// stfd fN to its slot (8 bytes, high word first) / lfd fN back (the first half only).
static void save_fpr(int n, uint32_t slot) {
    double d = g_fpr(n);
    uint64_t bits;
    memcpy(&bits, &d, sizeof bits);
    g_write32(slot, (uint32_t)(bits >> 32));
    g_write32(slot + 4, (uint32_t)bits);
}
static void load_fpr(int n, uint32_t slot) {
    g_set_fpr(n, double_from_bits(((uint64_t)g_read32(slot) << 32) | g_read32(slot + 4)));
}

// 800308B8 (module, a byte, 0, code, -1, 0xFF, 0xFF, 0): an error report (module 0x1D
// with the byte at 805D7400 for the pool functions, 8 with the byte at 805D7420 for
// 8008EC64). Every argument register r3-r10 is set, as the original does.
static void report(uint32_t module, uint32_t byte_at, uint32_t code, uint32_t site) {
    g_set_gpr(4, g_read8(byte_at));
    g_set_gpr(3, module);
    g_set_gpr(5, 0);
    g_set_gpr(6, code);
    g_set_gpr(7, 0xFFFFFFFFu);
    g_set_gpr(8, 0xFF);
    g_set_gpr(9, 0xFF);
    g_set_gpr(10, 0);
    g_call_from(REPORT_800308B8, site);
}

// ---------------------------------------------------------------------------------
// Objects

// 8007FADC (p, q): unless p is 0 or has flag 0x80 in its word +0xC: sets bit 0x20000000
// in its word +8 (stored twice, as the original does), calls 80079494 (q, p + 0x120),
// then stores at p + 0x6C..0x74 the vector of q (FieldAddress34) minus the vector of
// p + 0xCC, componentwise in single precision, and calls 80087530 (p) when flag 4 is
// set. A position relative to a parent's, by the shape (a guess). The three differences
// pass through a temporary at frame + 8..0x10, as the original's stfs/lwz do.
// Frame 0x30: r31 at +0x2C, r30 = q at +0x28, r29 = p at +0x24; r31 = the first vector
// during the last two calls. Float registers left on the full path: f3 = the x
// difference, f2 = the y difference, f0 = the z difference, f1 = q's z (all singles);
// untouched on the others. r3: p on the early paths, the y difference's bits or what
// 80087530 leaves (INT). Callers: 10 (80033CF0, 80034160, 80116828, 80125258, 80125CF8,
// 80125E98, 80125F50, 80127030, 8012BA90, 8012CDBC). Time: 9; 3; 8, 2, 3, 21, 2; 8.
void SetRelativeVector_8007FADC(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_reg(31, fr + 0x2C);
    save_reg(30, fr + 0x28);
    g_set_gpr(30, q);
    save_reg(29, fr + 0x24);
    g_set_gpr(29, p);
    if (p != 0) {
        g_charge(3);
        if ((g_read32(p + 0xC) & 0x80) == 0) {
            g_charge(8);
            uint32_t w8 = g_read32(p + 8);
            uint32_t v = w8 | 0x20000000u;
            g_write32(p + 8, v);
            g_write32(p + 8, v);
            g_set_gpr(3, q);
            g_set_gpr(4, p + 0x120);
            g_set_gpr(5, w8);
            g_call(SET_VECTOR_80079494);
            g_charge(2);
            g_set_gpr(3, p + 0xCC);
            g_call_from(FIELD_ADDRESS34_8002CB28, 0x8007FB30);
            g_charge(3);
            uint32_t b = g_gpr(3);
            g_set_gpr(31, b);
            g_set_gpr(3, q);
            g_call_from(FIELD_ADDRESS34_8002CB28, 0x8007FB3C);
            g_charge(21);
            uint32_t a = g_gpr(3);
            double ax = load_single(a);
            double bx = load_single(b);
            double ay = load_single(a + 4);
            float dx = g_single(ax - bx);
            double by = load_single(b + 4);
            double az = load_single(a + 8);
            float dy = g_single(ay - by);
            double bz = load_single(b + 8);
            g_write32(fr + 8, float_bits(dx));
            float dz = g_single(az - bz);
            g_write32(fr + 0xC, float_bits(dy));
            uint32_t wx = g_read32(fr + 8);
            g_write32(fr + 0x10, float_bits(dz));
            uint32_t wy = g_read32(fr + 0xC);
            g_write32(p + 0x6C, wx);
            uint32_t wz = g_read32(fr + 0x10);
            g_write32(p + 0x70, wy);
            g_write32(p + 0x74, wz);
            g_set_fpr_single(3, (double)dx);
            g_set_fpr_single(2, (double)dy);
            g_set_fpr_single(1, az);
            g_set_fpr_single(0, (double)dz);
            g_set_gpr(3, wy);
            if (g_read32(p + 0xC) & 4) {
                g_charge(2);
                g_set_gpr(3, p);
                g_call(CHANGED_80087530);
            }
        }
    }
    g_charge(8);
    load_reg(31, fr + 0x2C);
    load_reg(30, fr + 0x28);
    load_reg(29, fr + 0x24);
    g_set_gpr(1, sp);
}

// 8007FC24 (p, m): unless p has flag 0x80 in its word +0xC: 80076F50 (frame + 8, 5, m,
// m + 0xC, m + 0x18, 0) builds a temporary in this function's frame from the three
// vectors at m, then 80075F08 (p + 0xCC, p + 0xCC, frame + 8) combines it into p + 0xCC
// in place, and 80087530 (p) is called when flag 4 is set. By the shape a transform
// applied to the object's matrix (a guess). Frame 0x70: r31 at +0x6C (= p + 0xCC from
// the first call on), r30 = p at +0x68, the temporary from +8. r3: p when skipped, else
// what the last callee leaves (INT). Caller: 8003B030 (in 8003AFA4), the only one.
// Time: 9; 8, 4, 3; 2; 7.
void TransformObject_8007FC24(void) {
    uint32_t p = G_ARG(0), m = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x70), fr = sp - 0x70;
    save_reg(31, fr + 0x6C);
    save_reg(30, fr + 0x68);
    g_set_gpr(30, p);
    if ((g_read32(p + 0xC) & 0x80) == 0) {
        g_charge(8);
        g_set_gpr(5, m);
        g_set_gpr(31, p + 0xCC);
        g_set_gpr(3, fr + 8);
        g_set_gpr(6, m + 0xC);
        g_set_gpr(7, m + 0x18);
        g_set_gpr(4, 5);
        g_set_gpr(8, 0);
        g_call(BUILD_80076F50);
        g_charge(4);
        g_set_gpr(3, p + 0xCC);
        g_set_gpr(4, p + 0xCC);
        g_set_gpr(5, fr + 8);
        g_call(MATRIX_80075F08);
        g_charge(3);
        if (g_read32(p + 0xC) & 4) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(CHANGED_80087530);
        }
    }
    g_charge(7);
    load_reg(31, fr + 0x6C);
    load_reg(30, fr + 0x68);
    g_set_gpr(1, sp);
}

// 80081B64 (p, q, f1): sets flag 0x10 in p's word +0xC (stored twice); when
// Byte40OfField4_14OrOne (q) is above 1, copies p's record at +0x78 into a temporary at
// frame + 0xC (Record84_Copy) and hands it to 8008567C (p, temporary), and uses the
// temporary, else p + 0x78 itself; then 800856F8 (frame + 8, the word at 805D73F8, p, q,
// that record, p + 0xCC, bit 0x400000 of p's word +0xC as 0 or 1). When that returns
// nonzero: 800867E8 (p, the word it left at frame + 8, the 805D73F8 word, 0) and
// 8008053C (p, q, f1, that word, the 805D73F8 word); else flag 0x10000 of p's word +0xC
// is cleared (stored twice). Frame 0x80: f31 at +0x78 (= f1 during the calls, as fmr),
// r31 = p + 0xCC at +0x74, r30 = the record used at +0x70, r29 = q at +0x6C, r28 = p at
// +0x68. r3: 0xFFFF0000 on the clearing path (the original's `lis`), else what 8008053C
// leaves (INT). f1 is set from f31 before 8008053C, as the original does. Callers:
// 8007E860, 8007E880 (in 8007E808), 8008089C (in 8008053C), 80083808 (in 800832FC).
// Time: 18; 3; either 4, 3, 1 or 1; 9; 2; then 5, 6, 1 or 6; 10.
void UpdateObjectRecord_80081B64(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(18);
    uint32_t sp = enter_frame(0x80), fr = sp - 0x80;
    save_fpr(31, fr + 0x78);
    g_set_fpr(31, g_fpr(1));
    save_reg(31, fr + 0x74);
    save_reg(30, fr + 0x70);
    save_reg(29, fr + 0x6C);
    g_set_gpr(29, q);
    save_reg(28, fr + 0x68);
    g_set_gpr(28, p);
    g_set_gpr(31, p + 0xCC);
    uint32_t w = g_read32(p + 0xC) | 0x10;
    g_set_gpr(3, q);
    g_write32(p + 0xC, w);
    g_write32(p + 0xC, w);
    g_call(BYTE40_8004A0A0);
    g_charge(3);
    uint32_t record;
    if ((g_gpr(3) & 0xFF) > 1) {
        g_charge(4);
        record = fr + 0xC;
        g_set_gpr(30, record);
        g_set_gpr(4, p + 0x78);
        g_set_gpr(3, record);
        g_call(RECORD84_COPY_800787DC);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, record);
        g_call(CALL_8008567C);
        g_charge(1);
    } else {
        g_charge(1);
        record = p + 0x78;
        g_set_gpr(30, record);
    }
    g_charge(9);
    uint32_t flags = g_read32(p + 0xC);
    g_set_gpr(5, p);
    g_set_gpr(4, g_read32(WORD_805D73F8));
    g_set_gpr(6, q);
    g_set_gpr(9, (flags >> 22) & 1);
    g_set_gpr(7, record);
    g_set_gpr(8, p + 0xCC);
    g_set_gpr(3, fr + 8);
    g_call(FIND_800856F8);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(5);
        g_set_gpr(4, g_read32(fr + 8));
        g_set_gpr(3, p);
        g_set_gpr(5, g_read32(WORD_805D73F8));
        g_set_gpr(6, 0);
        g_call(CALL_800867E8);
        g_charge(6);
        g_set_fpr(1, g_fpr(31));
        g_set_gpr(5, g_read32(fr + 8));
        g_set_gpr(6, g_read32(WORD_805D73F8));
        g_set_gpr(3, p);
        g_set_gpr(4, q);
        g_call(CALL_8008053C);
        g_charge(1);
    } else {
        g_charge(6);
        g_set_gpr(3, 0xFFFF0000u);
        uint32_t c = g_read32(p + 0xC);
        g_set_gpr(4, c);
        c &= 0xFFFEFFFFu;
        g_write32(p + 0xC, c);
        g_write32(p + 0xC, c);
    }
    g_charge(10);
    load_fpr(31, fr + 0x78);
    load_reg(31, fr + 0x74);
    load_reg(30, fr + 0x70);
    load_reg(29, fr + 0x6C);
    load_reg(28, fr + 0x68);
    g_set_gpr(1, sp);
}

// 80086DBC (p, n, records): clears flag 0x80000 of p's word +0xC (stored twice), then
// goes through n records of 0x68 bytes from `records` (n compared signed): of those for
// which Half2EIsNot99 says yes, finds the first for which 80085640 (p, record) is
// nonzero and the first for which 80088AE4 (p, record) is nonzero. When both were found
// and 80088B20 says yes of the first one with bit 2 of its word +0x28 set (tried in
// that order), sets flag 0x80000 again (stored twice). Frame 0x20: stmw r26-r31 at +8;
// r31 = p, r30 = the count, r29 = the record, r28 = the first found, r27 = the second,
// r26 = n during the calls. r3: 0xFFF80000 (the original's `lis`) when no call is made,
// else what the last callee or the final load leaves (INT); r6 = p's word +0xC as read,
// as the original leaves it for the first callee. Caller: 80083B70 (in 800832FC), the
// only one. Time: 27; per record 2 + 2, then 2 (+ 3, 2, maybe 1) and 2 (+ 3, 2, maybe
// 1), 2 + 2; after: 2, 2 (+ 1), 3 (+ 2, 2), 3 (+ 2, 2), 5; 16.
void FlagFromRecords_80086DBC(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1), rec = G_ARG(2);
    g_charge(27);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_regs_from(26, fr + 8);
    g_set_gpr(31, p);
    g_set_gpr(3, 0xFFF80000u);
    g_set_gpr(26, n);
    uint32_t found1 = 0, found2 = 0;
    g_set_gpr(28, 0);
    g_set_gpr(29, rec);
    g_set_gpr(27, 0);
    g_set_gpr(30, 0);
    uint32_t w6 = g_read32(p + 0xC);
    g_set_gpr(6, w6);
    uint32_t c = w6 & 0xFFF7FFFFu;
    g_write32(p + 0xC, c);
    g_write32(p + 0xC, c);
    int32_t i = 0;
    for (;;) {
        g_charge(2);
        if (!(i < (int32_t)n)) break;
        g_charge(2);
        g_set_gpr(3, rec);
        g_call_from(IS_NOT_99_80085664, 0x80086E04);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            if (found1 == 0) {
                g_charge(3);
                g_set_gpr(3, p);
                g_set_gpr(4, rec);
                g_call_from(IS_80085640, 0x80086E20);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) != 0) {
                    g_charge(1);
                    found1 = rec;
                    g_set_gpr(28, found1);
                }
            }
            g_charge(2);
            if (found2 == 0) {
                g_charge(3);
                g_set_gpr(3, p);
                g_set_gpr(4, rec);
                g_call_from(TEST_80088AE4, 0x80086E40);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) != 0) {
                    g_charge(1);
                    found2 = rec;
                    g_set_gpr(27, found2);
                }
            }
        }
        g_charge(2);
        rec += 0x68;
        g_set_gpr(29, rec);
        i++;
        g_set_gpr(30, (uint32_t)i);
    }
    g_charge(2);
    if (found2 != 0) {
        g_charge(2);
        if (found1 == 0) {
            g_charge(1);
        } else {
            int set = 0;
            g_charge(3);
            if (g_read32(found1 + 0x28) & 2) {
                g_charge(2);
                g_set_gpr(3, found1);
                g_call_from(TEST_80088B20, 0x80086E84);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) != 0) set = 1;
            }
            if (!set) {
                g_charge(3);
                if (g_read32(found2 + 0x28) & 2) {
                    g_charge(2);
                    g_set_gpr(3, found2);
                    g_call_from(TEST_80088B20, 0x80086EA0);
                    g_charge(2);
                    if ((g_gpr(3) & 0xFF) != 0) set = 1;
                }
            }
            if (set) {
                g_charge(5);
                uint32_t w = g_read32(p + 0xC);
                g_set_gpr(3, w);
                w |= 0x80000u;
                g_write32(p + 0xC, w);
                g_write32(p + 0xC, w);
            }
        }
    }
    g_charge(16);
    load_regs_from(26, fr + 8);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// The pool of blocks behind the lock at 80431358

// 8008B5B4 (size) -> address or 0: 0 for size 0; otherwise, under the lock, rounds size
// up to a multiple of 4, allocates (size / 4 + 1) words rounded up to 0x20 bytes with
// 800105E4, reports error 3 (800308B8) when the result is not a multiple of 4 and error
// 0x20 when it is 0 (then returns 0), else writes the word count at the block and
// returns the block + 4. Words of 4 bytes with a count in front: by the arithmetic.
// Frame 0x10: r31 at +0xC (= the word count from the allocation on), r30 at +8 (= the
// size, then the block). Caller: 8008BC0C (in 8008BBE0), the only one. Time: 7; then 2
// (size 0) or 3, 2 (+ 2), 6, 3 (+ 2), 2 (+ 9), 2, then 9, 3, 2 or 4, 1; 7.
void PoolAlloc_8008B5B4(void) {
    uint32_t size = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    save_reg(30, fr + 8);
    g_set_gpr(30, size);
    if (size == 0) {
        g_charge(2);
        g_set_gpr(3, 0);
    } else {
        g_charge(3);
        g_set_gpr(3, POOL_LOCK_80431358);
        g_call(LOCK_80010B38);
        g_charge(2);
        if (size & 3) {
            g_charge(2);
            size = (size & ~3u) + 4;
            g_set_gpr(30, size);
        }
        g_charge(6);
        uint32_t words = (size >> 2) + 1;
        g_set_gpr(31, words);
        g_set_gpr(3, ((words << 2) + 0x1F) & ~0x1Fu);
        g_call(ALLOC_800105E4);
        g_charge(3);
        uint32_t block = g_gpr(3);
        g_set_gpr(30, block);
        uint32_t aligned = block;
        if (block & 3) {
            g_charge(2);
            aligned = (block & ~3u) + 4;
            g_set_gpr(3, aligned);
        }
        g_charge(2);
        if (block != aligned) {
            g_charge(9);
            report(0x1D, 0x805D7400, 3, 0x8008B648);
        }
        g_charge(2);
        if (block == 0) {
            g_charge(9);
            report(0x1D, 0x805D7400, 0x20, 0x8008B674);
            g_charge(3);
            g_set_gpr(3, POOL_LOCK_80431358);
            g_call_from(UNLOCK_80010BC0, 0x8008B680);
            g_charge(2);
            g_set_gpr(3, 0);
        } else {
            g_charge(4);
            g_write32(block, words);
            g_set_gpr(3, POOL_LOCK_80431358);
            g_call_from(UNLOCK_80010BC0, 0x8008B698);
            g_charge(1);
            g_set_gpr(3, block + 4);
        }
    }
    g_charge(7);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 8008BA68 (address, kind): gives the block at address - 4 (its word count in front)
// back to the free list of pool `kind` (entry kind of the table at the word 805D8A54,
// 8 bytes each; its word +4 is the pool, whose word +8 is the list head; a word -1
// there is reported as error 0x2C first). Under the lock: walks the list, sorted by
// address, of blocks (count, next) to the first block at or above the address; when
// the address is already in the list, or a block links to itself, it stops there
// without giving the lock back (as the original does). Otherwise it links the block in,
// merging it with the next block when they touch and with the previous one when that
// touches it (sizes in words), and gives the lock back. Frame 0x10: r31 = address at
// +0xC, r30 = the pool at +8. r3 is what the last call leaves (INT); r4-r6 are set
// before the unlock as the original leaves them. Caller: 8008BC44 (in 8008BC20), the
// only one. Time: 14 (+ 9), 3, 4; per step 2, 2, 4, 2, 1 (or 4, 2, 1 at a stop);
// then 2 and 5, 7 or 1, 2 (at the head) or 5, 7 or 2, 5, 6 or 1; 3; 7.
void PoolFree_8008BA68(void) {
    uint32_t addr = G_ARG(0), kind = G_ARG(1);
    g_charge(14);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, addr);
    save_reg(30, fr + 8);
    uint32_t table = g_read32(0x805D8A54);
    g_set_gpr(5, table);
    uint32_t pool = g_read32(table + ((kind << 3) & 0x7F8u) + 4);
    g_set_gpr(30, pool);
    uint32_t head = g_read32(pool + 8);
    g_set_gpr(3, head);
    if (head + 0x10000u == 0xFFFF) {
        g_charge(9);
        report(0x1D, 0x805D7400, 0x2C, 0x8008BAC0);
    }
    g_charge(3);
    g_set_gpr(3, POOL_LOCK_80431358);
    g_call(LOCK_80010B38);
    g_charge(4);
    uint32_t r5 = g_read32(pool + 8), r4 = addr - 4, r6 = r5;
    for (;;) {
        g_charge(2);
        if (r5 == 0) break;
        g_charge(2);
        if (!(r5 < addr)) break;
        g_charge(4);
        uint32_t next = g_read32(r5 + 4);
        r6 = r5;
        if (r5 == next) goto stop;
        g_charge(2);
        if (r5 == r4) {
            g_charge(1);
            goto stop;
        }
        g_charge(1);
        r5 = next;
    }
    g_charge(2);
    if (r6 == r5) {
        g_charge(5);
        if (r4 + (g_read32(r4) << 2) == r5) {
            g_charge(7);
            uint32_t a = g_read32(addr - 4);
            uint32_t b = g_read32(r5);
            g_write32(addr - 4, a + b);
            g_write32(addr, g_read32(r5 + 4));
        } else {
            g_charge(1);
            g_write32(addr, r5);
        }
        g_charge(2);
        g_write32(pool + 8, r4);
    } else {
        g_charge(5);
        if (r4 + (g_read32(r4) << 2) == r5) {
            g_charge(7);
            uint32_t a = g_read32(addr - 4);
            uint32_t b = g_read32(r5);
            g_write32(addr - 4, a + b);
            g_write32(addr, g_read32(r5 + 4));
        } else {
            g_charge(2);
            g_write32(addr, g_read32(r6 + 4));
        }
        g_charge(5);
        uint32_t c = g_read32(r6);
        if (r6 + (c << 2) == r4) {
            g_charge(6);
            g_write32(r6, c + g_read32(addr - 4));
            g_write32(r6 + 4, g_read32(addr));
        } else {
            g_charge(1);
            g_write32(r6 + 4, r4);
        }
    }
    g_charge(3);
    g_set_gpr(4, r4);
    g_set_gpr(5, r5);
    g_set_gpr(6, r6);
    g_set_gpr(3, POOL_LOCK_80431358);
    g_call(UNLOCK_80010BC0);
stop:
    g_charge(7);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 8008BE04 (n): sets the pools up: allocates twice (n * 8, rounded up to 0x20 bytes;
// n taken as a byte) with 800105E4, the first block's address to the word 805D8A54 and
// the second's to 805D8A50, n to the byte 805D8A4D and 1 to the byte 805D8A4C, clears
// the 255 words from 80431860 (31 passes of 8 words, then 7 single words), and sets the
// lock at 80431358 up with 80010AE4. Frame 0x10: r31 = the size at +0xC, r30 = n at +8.
// r3 as 80010AE4 leaves it (INT); r4-r6 as the original leaves them for it. Caller:
// 8000F93C (in 8000F904), the only one, once at start-up. Time: 11, 3, 10, 3 + 31 * 11,
// 4, 3 + 7 * 3, 3; 7.
void PoolSetUp_8008BE04(void) {
    uint32_t n = G_ARG(0);
    g_charge(11);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    save_reg(30, fr + 8);
    g_set_gpr(30, n);
    uint32_t size = (((n << 3) & 0x7F8u) + 0x1F) & ~0x1Fu;
    g_set_gpr(31, size);
    g_set_gpr(3, size);
    g_call_from(ALLOC_800105E4, 0x8008BE2C);
    g_charge(3);
    g_write32(0x805D8A54, g_gpr(3));
    g_set_gpr(3, size);
    g_call_from(ALLOC_800105E4, 0x8008BE38);
    g_charge(10);
    g_write32(0x805D8A50, g_gpr(3));
    g_write8(0x805D8A4D, (uint8_t)n);
    g_write8(0x805D8A4C, 1);
    uint32_t i = 0, r5 = 0x805D8A4C;
    g_charge(3);
    while ((i & 0xFF) < 0xF7) {
        g_charge(11);
        r5 = 0x80431860 + ((i << 2) & 0x3FCu);
        i += 8;
        for (uint32_t k = 0; k < 8; k++) g_write32(r5 + 4 * k, 0);
    }
    g_charge(4);
    g_charge(3);
    while ((i & 0xFF) < 0xFF) {
        g_charge(3);
        uint32_t off = (i << 2) & 0x3FCu;
        i++;
        g_write32(0x80431860 + off, 0);
    }
    g_charge(3);
    g_set_gpr(4, 0);
    g_set_gpr(5, r5);
    g_set_gpr(6, i);
    g_set_gpr(3, POOL_LOCK_80431358);
    g_call(INIT_LOCK_80010AE4);
    g_charge(7);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 8008BFD4 (p, size): a checksum: the sum of size / 4 words at p read little-endian
// (byte-swapped), plus the sum of the size % 4 bytes after them, stored at the word
// 805D8A58. Calls nothing, so it builds no frame and leaves r23-r31 alone (the original
// saves and restores them). r3 as the original leaves it: the last byte added when
// size % 4 is not 0, else p + 4 * (size / 4) (INT). Caller: 8008C418 (in 8008C208), the
// only one. Time: 17; when there are words: 3, then (more than 8) 6 + 51 per 8 words,
// and 5 + 8 per word left; 4; when there are bytes: 3, 6 + 4 per byte; 14.
// NOT LISTED in natives.def: its own loop runs up to 7,340,000 instructions in one call
// (30 calls over a million in the recorded runs), and a native function takes no
// interrupt in its own code: listed, it would hold every interrupt back for most of a
// frame, where the original takes them at its loop checks. Read against the original and
// passing its test; it comes back when a native loop can let the machine move.
void Checksum_8008BFD4(void) {
    uint32_t p = G_ARG(0), size = G_ARG(1);
    uint32_t n = size >> 2, done = 0, sum = 0;
    g_charge(17);
    if (n != 0) {
        g_charge(3);
        if (n > 8) {
            g_charge(6);
            uint32_t passes = (n - 8 + 7) >> 3;
            for (uint32_t k = 0; k < passes; k++) {
                g_charge(51);
                done += 8;
                for (uint32_t j = 0; j < 8; j++)
                    sum += __builtin_bswap32(g_read32(p + 4 * j));
                p += 0x20;
            }
        }
        g_charge(5);
        if (done < n) {
            for (uint32_t k = done; k < n; k++) {
                g_charge(8);
                sum += __builtin_bswap32(g_read32(p));
                p += 4;
            }
        }
    }
    uint32_t r3 = p;
    uint32_t rest = size & 3;
    g_charge(4);
    if (rest != 0) {
        g_charge(3);
        g_charge(6);
        for (uint32_t k = 0; k < rest; k++) {
            g_charge(4);
            r3 = g_read8(p + k);
            sum += r3;
        }
    }
    g_charge(14);
    g_write32(0x805D8A58, sum);
    G_RETURN(r3);
}

// 8008C904 (p): p is kept in this function's frame (at frame + 8, whose address goes to
// the last call). For each i below the signed half at +4 of the record at p's word 0
// (i taken as a signed half), 8008C8B8 (that record's word +0xC + 4 * i, with r4 = i);
// then 8006D160 (x, 1) for x = the record + 8, the word at the record + 0xC's address
// (record + 0xC), the record itself and frame + 8 (the variable holding p), the frame
// word read again each time. By the shape it frees a record's arrays and the record and
// clears the caller's pointer (8006D160 (&pointer, 1)), a guess. Frame 0x20: r31 = 4 * i
// at +0x1C, r30 = i at +0x18. r3 as the last 8006D160 leaves it (INT). Callers: 5
// (8008D18C, 8008D598, 8008DF84, 8008E114, 8008E344). Time: 9; per entry 6, 3, 2; 6;
// 3, 5, 3, 3; 7.
void FreeRecordArrays_8008C904(void) {
    enum { FREE_ENTRY_8008C8B8 = 0x8008C8B8, FREE_8006D160 = 0x8006D160 };
    uint32_t p = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, 0);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, 0);
    g_write32(fr + 8, p);
    uint32_t off = 0, i = 0;
    for (;;) {
        g_charge(6);
        uint32_t rec = g_read32(g_read32(fr + 8));
        int32_t si = (int16_t)i;
        g_set_gpr(4, (uint32_t)si);
        if (!(si < (int16_t)g_read16(rec + 4))) {
            g_set_gpr(3, rec);
            break;
        }
        g_charge(3);
        g_set_gpr(3, g_read32(rec + 0xC) + off);
        g_call_from(FREE_ENTRY_8008C8B8, 0x8008C930);
        g_charge(2);
        off += 4;
        g_set_gpr(31, off);
        i++;
        g_set_gpr(30, i);
    }
    g_charge(3);
    g_set_gpr(3, g_gpr(3) + 8);
    g_set_gpr(4, 1);
    g_call_from(FREE_8006D160, 0x8008C95C);
    g_charge(5);
    g_set_gpr(4, 1);
    g_set_gpr(3, g_read32(g_read32(fr + 8)) + 0xC);
    g_call_from(FREE_8006D160, 0x8008C970);
    g_charge(3);
    g_set_gpr(3, g_read32(fr + 8));
    g_set_gpr(4, 1);
    g_call_from(FREE_8006D160, 0x8008C97C);
    g_charge(3);
    g_set_gpr(3, fr + 8);
    g_set_gpr(4, 1);
    g_call_from(FREE_8006D160, 0x8008C988);
    g_charge(7);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    g_set_gpr(1, sp);
}

// 8008CE64 (p, h) -> 0 or -1: looks h's low half up with 80033968 (the word +0xC4 of
// the record at p's word +4's word 0, h & 0xFFFF); -1 when that gives -1 (as a signed
// half) or the entry of that index in the table of 0xA8-byte entries at 80434854 has a
// zero first byte. Then finds among the 50 entries of that table the first in use
// (byte 0 nonzero) whose word +4 is p and whose signed half +0x24 is h (as a signed
// half); -1 when none. Else 8008E37C (the entry's word +4, its word +0xA4, the word +4
// of the element (signed half +0xA) * 0x14 of the array at +0xC of the record at +0x10
// of the word 0 of the word +4 of the entry's word +4), clears the entry's first byte,
// 8005F20C (p), 80033860 (the same word +0xC4 as before, h & 0xFFFF) and 80032D50, and
// returns 0. Frame 0x20: r31 = h & 0xFFFF at +0x1C, r30 = the entry at +0x18 (0 while
// none), r29 = p at +0x14, r28 = h at +0x10. Callers: 8 (80054C68, 800550A8, 80055198,
// 800553AC, 80057858, 80132E88, 80132EC4, 80133078). Time: 16, 3; 8 (2 when -1); 2; 3;
// per entry 3, 4 (+ 3 (+ 3)), 3 at a miss; 2 (+ 2); 13, 4, 5, 1, 1; 9.
void ReleaseEntry_8008CE64(void) {
    enum {
        LOOKUP_80033968 = 0x80033968, CALL_8008E37C = 0x8008E37C, CALL_8005F20C = 0x8005F20C,
        CALL_80033860 = 0x80033860, CALL_80032D50 = 0x80032D50, TABLE_80434854 = 0x80434854,
    };
    uint32_t p = G_ARG(0), h = G_ARG(1);
    g_charge(16);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    uint32_t key = h & 0xFFFF;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, key);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, 0);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, p);
    save_reg(28, fr + 0x10);
    g_set_gpr(28, h);
    g_set_gpr(4, key);
    g_set_gpr(3, g_read32(g_read32(g_read32(p + 4)) + 0xC4));
    g_call(LOOKUP_80033968);
    g_charge(3);
    int32_t index = (int16_t)g_gpr(3);
    uint32_t result = 0xFFFFFFFFu;
    int ok = 0;
    if (index != -1) {
        g_charge(8);
        g_set_gpr(4, TABLE_80434854);
        if (g_read8(TABLE_80434854 + (uint32_t)(index * 0xA8)) != 0) ok = 1;
    }
    if (!ok) {
        g_charge(2);
    } else {
        g_charge(3);
        int32_t want = (int16_t)h;
        g_set_gpr(3, (uint32_t)want);
        uint32_t e = TABLE_80434854, found = 0, k = 0;
        for (;;) {
            g_charge(3);
            if (!((int16_t)k < 0x32)) break;
            g_charge(4);
            found = e;
            if (g_read8(e) != 0) {
                g_charge(3);
                if (g_read32(e + 4) == p) {
                    g_charge(3);
                    if ((int32_t)(int16_t)g_read16(e + 0x24) == want) break;
                }
            }
            g_charge(3);
            found = 0;
            e += 0xA8;
            k++;
        }
        g_set_gpr(30, found);
        g_charge(2);
        if (found == 0) {
            g_charge(2);
        } else {
            g_charge(13);
            uint32_t r3 = g_read32(found + 4);
            int32_t idx = (int16_t)g_read16(found + 0xA);
            uint32_t r5 = g_read32(r3 + 4);
            uint32_t r4 = g_read32(found + 0xA4);
            r5 = g_read32(r5);
            r5 = g_read32(r5 + 0x10);
            r5 = g_read32(r5 + 0xC);
            r5 += (uint32_t)(idx * 0x14);
            r5 = g_read32(r5 + 4);
            g_set_gpr(3, r3);
            g_set_gpr(4, r4);
            g_set_gpr(5, r5);
            g_call(CALL_8008E37C);
            g_charge(4);
            g_set_gpr(3, p);
            g_write8(found, 0);
            g_call(CALL_8005F20C);
            g_charge(5);
            g_set_gpr(3, g_read32(g_read32(g_read32(p + 4)) + 0xC4));
            g_set_gpr(4, key);
            g_call(CALL_80033860);
            g_charge(1);
            g_call(CALL_80032D50);
            g_charge(1);
            result = 0;
        }
    }
    G_RETURN(result);
    g_charge(9);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    load_reg(28, fr + 0x10);
    g_set_gpr(1, sp);
}

// 8008DC58 (p): for each i below GetHalfSigned04 (p's word +0xA0's word 0) (i taken as a
// signed half; the count is fetched again before every pass): with dst = the word 4 * i
// of the array at +0xC of p's word +0xA4's word 0, and src the same of p's word +0xA0's
// word 0, copies (signed half +0x24 of dst) * 0xC bytes from src's word 0 to dst's word
// 0 (800031EC), copies src's words +0x2C (as lfs/stfs), +0x30, +0x34, +0x38 to dst; then
// for each k below the byte at p + 0x26 (k taken as a signed half), with the single
// weight at p + 0x78 + 4k and the list of a record reached from p (the word 4 * i of the
// array at +0xC of the word 0 of the word +4 of the element (signed half +0xA at p + 2k)
// * 0x14 of the array at +0xC of the record at +0x10 of the word 0 of the word +4 of
// p's word +4), adds weight * (three singles of each list entry) to the three singles
// of dst's array (index = the entry's signed half * 0xC), fused (fmadds), entry by
// entry. A blend of vertex positions by weights, by the shape (a guess). Frame 0x30:
// stmw r25-r31 at +0x14; r26 = p, r27 = p's word +0xA4, r28 = dst, r29 = p's word
// +0xA0, r30 = i, r31 = 4 * i, r25 = src during the calls. Each float register is set
// where the original sets it, so callees see what the original leaves: f0, f1, f2 end
// as the last lfs or fmadds left them (singles). r4-r8 and r10 are set before each
// count call as the original leaves them; r9 is not (the original has the last index
// times 0xC in it, this the entry's address; the callee reads only r3). r3 as GetHalfSigned04 leaves it (INT). Caller: 8008E470
// (in 8008E43C), the only one. Time: 20; per i 2, 3, 13, 12; per k 4, 18, per entry
// 3 + 37, then 3, 3; 4; 2; then 2, 3; 16.
void BlendRecords_8008DC58(void) {
    enum { COPY_800031EC = 0x800031EC, COUNT_8013BC5C = 0x8013BC5C };
    uint32_t p = G_ARG(0);
    g_charge(20);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_regs_from(25, fr + 0x14);
    g_set_gpr(26, p);
    g_set_gpr(30, 0);
    g_set_gpr(31, 0);
    uint32_t r27 = g_read32(p + 0xA4), r29 = g_read32(p + 0xA0);
    g_set_gpr(27, r27);
    g_set_gpr(29, r29);
    uint32_t i = 0, off = 0;
    for (;;) {
        g_charge(2);
        g_set_gpr(3, g_read32(r29));
        g_call_from(COUNT_8013BC5C, 0x8008DDCC);
        g_charge(3);
        if (!((int32_t)(int16_t)i < (int32_t)g_gpr(3))) break;
        g_charge(13);
        uint32_t a3 = g_read32(g_read32(r27) + 0xC);
        uint32_t a4 = g_read32(g_read32(r29) + 0xC);
        uint32_t dst = g_read32(a3 + off);
        g_set_gpr(28, dst);
        uint32_t src = g_read32(a4 + off);
        g_set_gpr(25, src);
        int32_t count = (int16_t)g_read16(dst + 0x24);
        g_set_gpr(3, g_read32(dst));
        g_set_gpr(5, (uint32_t)(count * 0xC));
        g_set_gpr(4, g_read32(src));
        g_call_from(COPY_800031EC, 0x8008DCA8);
        g_charge(12);
        uint32_t w2c = g_read32(src + 0x2C);
        g_set_fpr_single(0, single_from_bits(w2c));
        uint32_t r4 = p, r5 = p, k = 0;
        g_write32(dst + 0x2C, w2c);
        g_write32(dst + 0x30, g_read32(src + 0x30));
        g_write32(dst + 0x34, g_read32(src + 0x34));
        g_write32(dst + 0x38, g_read32(src + 0x38));
        uint32_t r3 = 0, r7 = 0, r8 = 0, r9 = 0, r10 = 0;
        int any_entry = 0;
        for (;;) {
            g_charge(4);
            r3 = (uint32_t)(int32_t)(int16_t)k;
            if (!((int32_t)r3 < (int32_t)g_read8(p + 0x26))) break;
            g_charge(18);
            r8 = g_read32(p + 4);
            r7 = 0;
            int32_t e = (int16_t)g_read16(r4 + 0xA);
            r3 = 0;
            r9 = g_read32(r8 + 4);
            r8 = (uint32_t)(e * 0x14);
            uint32_t wbits = g_read32(r5 + 0x78);
            g_set_fpr_single(2, single_from_bits(wbits));
            float weight = (float)single_from_bits(wbits);
            r9 = g_read32(r9);
            r9 = g_read32(r9 + 0x10);
            r8 = g_read32(g_read32(r9 + 0xC) + r8 + 4);
            r8 = g_read32(r8);
            r8 = g_read32(off + g_read32(r8 + 0xC));
            for (;;) {
                g_charge(3);
                if (!(r7 < g_read32(r8 + 4))) break;
                g_charge(37);
                any_entry = 1;
                r7++;
                for (uint32_t j = 0; j < 3; j++) {
                    uint32_t list = g_read32(r8 + 8);
                    uint32_t base = g_read32(dst);
                    uint32_t ent = list + r3;
                    if (j == 2) r3 += 0x10;
                    int32_t idx = (int16_t)g_read16(ent);
                    uint32_t fbits = g_read32(ent + 4 + 4 * j);
                    g_set_fpr_single(1, single_from_bits(fbits));
                    uint32_t at = base + (uint32_t)(idx * 0xC) + 4 * j;
                    uint32_t obits = g_read32(at);
                    float r = g_fmadds(weight, (float)single_from_bits(fbits),
                                       (float)single_from_bits(obits));
                    g_set_fpr_single(0, (double)r);
                    g_write32(at, float_bits(r));
                    r9 = ent;
                    r10 = base;
                }
            }
            g_charge(3);
            r4 += 2;
            r5 += 4;
            k++;
        }
        g_set_gpr(4, r4);
        g_set_gpr(5, r5);
        g_set_gpr(6, k);
        if (k != 0) {
            g_set_gpr(7, r7);
            g_set_gpr(8, r8);
            g_set_gpr(9, r9);
            if (any_entry) g_set_gpr(10, r10);
        }
        g_charge(2);
        off += 4;
        g_set_gpr(31, off);
        i++;
        g_set_gpr(30, i);
    }
    g_charge(16);
    load_regs_from(25, fr + 0x14);
    g_set_gpr(1, sp);
}

// 8008E0A0 (): goes through the 50 entries of 0xA8 bytes at 80434854. For one in use
// (first byte nonzero): 8004DB58 (GetWord4 (its word +4) when GetWord0 (its word +4) is
// 2, else 0), and when that gives a zero byte, 8008DDF0 (the entry). For one not in use:
// FreeRecordArrays_8008C904 (its word +0xA4) when that is nonzero, then 80003100 (the
// entry, 0, 0xA8), which by its arguments clears it. Frame 0x10: r31 = the entry at
// +0xC, r30 = its number at +8. r3 as the last callee leaves it (INT). Caller: 8003C940
// (in 8003C624), the only one. Time: 9; per entry 3, 3 and then 2, 2, 2 (+ 2 or 2),
// 1, 2 (+ 2, 1) or 3 (+ 1), 4; 2; 3; 7.
void SweepEntries_8008E0A0(void) {
    enum {
        GET_WORD0_8006C4D4 = 0x8006C4D4, GET_WORD4_8006C4CC = 0x8006C4CC,
        CALL_8004DB58 = 0x8004DB58, CALL_8008DDF0 = 0x8008DDF0,
        FREE_ARRAYS_8008C904 = 0x8008C904, FILL_80003100 = 0x80003100,
        TABLE_80434854 = 0x80434854,
    };
    g_charge(9);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_set_gpr(3, 0x80430000u);
    save_reg(31, fr + 0xC);
    uint32_t e = TABLE_80434854;
    g_set_gpr(31, e);
    save_reg(30, fr + 8);
    uint32_t i = 0;
    g_set_gpr(30, i);
    for (;;) {
        g_charge(3);
        if (!((int16_t)i < 0x32)) break;
        g_charge(3);
        if (g_read8(e) != 0) {
            g_charge(2);
            g_set_gpr(3, g_read32(e + 4));
            g_call_from(GET_WORD0_8006C4D4, 0x8008E0D4);
            g_charge(2);
            if (g_gpr(3) == 2) {
                g_charge(2);
                g_set_gpr(3, g_read32(e + 4));
                g_call_from(GET_WORD4_8006C4CC, 0x8008E0EC);
            } else {
                g_charge(2);
                g_set_gpr(3, 0);
            }
            g_charge(1);
            g_call_from(CALL_8004DB58, 0x8008E0F0);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) {
                g_charge(2);
                g_set_gpr(3, e);
                g_call_from(CALL_8008DDF0, 0x8008E100);
                g_charge(1);
            }
        } else {
            g_charge(3);
            uint32_t arrays = g_read32(e + 0xA4);
            g_set_gpr(3, arrays);
            if (arrays != 0) {
                g_charge(1);
                g_call_from(FREE_ARRAYS_8008C904, 0x8008E114);
            }
            g_charge(4);
            g_set_gpr(3, e);
            g_set_gpr(4, 0);
            g_set_gpr(5, 0xA8);
            g_call_from(FILL_80003100, 0x8008E124);
        }
        g_charge(2);
        e += 0xA8;
        g_set_gpr(31, e);
        i++;
        g_set_gpr(30, i);
    }
    g_charge(7);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 8008EC64 (flags) -> flags & 0x3FF with bits added: 4 when bit 0x40 or 0x80 is set, 8
// when bit 0x100 or 0x200 is set. Before that, when 0x40 and 0x80 are both set or 0x100
// and 0x200 are, 80030788 (0) and an error report (800308B8, module 8, the byte at
// 805D7420, code 5); after, when 0x80 or 0x200 is set together with any of 0x32, an
// error report with code 9. Two exclusive pairs of options checked, by the shape (a
// guess). Frame 0x10: r31 = flags & 0x40 at +0xC, r30 = the result at +8. Callers:
// 8008EDB4 (in 8008ED8C), 8008EE6C (in 8008EE40), 8008F498 (in 8008F478), all of them.
// Time: 8; 2 (when 0x40); 2, 2 (when not both); 2 + 9 at the first report; 2, 2, 1;
// 3, 2, 1; 3, 2, 2, 9 at the second; 8.
void CheckFlags_8008EC64(void) {
    enum { CALL_80030788 = 0x80030788, BYTE_805D7420 = 0x805D7420 };
    uint32_t a = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    uint32_t b40 = a & 0x40;
    g_set_gpr(31, b40);
    save_reg(30, fr + 8);
    uint32_t f = a & 0x3FF;
    g_set_gpr(30, f);
    int first = 0;
    if (b40 != 0) {
        g_charge(2);
        if (f & 0x80) first = 1;
    }
    if (!first) {
        g_charge(2);
        if (f & 0x100) {
            g_charge(2);
            if (f & 0x200) first = 1;
        }
    }
    if (first) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(CALL_80030788);
        g_charge(9);
        report(8, BYTE_805D7420, 5, 0x8008ECC4);
    }
    g_charge(2);
    int set4 = 1;
    if (b40 == 0) {
        g_charge(2);
        if ((f & 0x80) == 0) set4 = 0;
    }
    if (set4) {
        g_charge(1);
        f |= 4;
        g_set_gpr(30, f);
    }
    g_charge(3);
    int set8 = 1;
    if ((f & 0x100) == 0) {
        g_charge(2);
        if (((f & 0xFFFF) & 0x200) == 0) set8 = 0;
    }
    if (set8) {
        g_charge(1);
        f |= 8;
        g_set_gpr(30, f);
    }
    g_charge(3);
    int second = 1;
    if ((f & 0x80) == 0) {
        g_charge(2);
        if (((f & 0xFFFF) & 0x200) == 0) second = 0;
    }
    if (second) {
        g_charge(2);
        if (((f & 0xFFFF) & 0x32) != 0) {
            g_charge(9);
            report(8, BYTE_805D7420, 9, 0x8008ED30);
        }
    }
    g_charge(8);
    G_RETURN(f);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 8008F758 (_, owner): when the byte at 805D92C0 is nonzero, only 80139920 (). Else
// walks the list from GetWord4 (owner)'s word +0xC (a list of (item, next)): at the
// first item for which 80152D94 gives 6 (as a half), 80152C54 (item, frame + 8) fills
// a temporary in this function's frame, five getters of the item (80152DE8, 80152DE0,
// 80152DF8, 80152DD8, 80152DF0) give floats, and 801396D0 (frame + 8, f1 = the last,
// f2-f5 = the fourth, third, second and first) is called, then 80139920 (); when there
// is none, 80139934 (). By the shape it sets up a light or a camera from the first item
// of kind 6 (a guess). f28-f31 are saved and restored by the compiler's helpers
// 8001E4E0 / 8001E52C (r11 = the caller's sp), as the original calls them, and hold the
// getters' results (fmr: the first half) during the later calls. Frame 0x40: f28-f31
// at +0x20..+0x38, r31 = the list node at +0x1C, r30 = the item at +0x18, the
// temporary from +8. r3 as the last callee leaves it (INT). Callers: 8008F878 (in
// 8008F844), 8008FD14 (in 8008FCA4), 800915A8 (in 80090658), all of them. Time: 5, 5;
// then 1, 1 or 2, 2, per node 2, 3, 3 (+ 1 at a miss), at the hit 3, 2, 3, 3, 3, 3, 6,
// 1, 1; or 2, 1 at the end of the list; 2; 7.
void SetUpFromList_8008F758(void) {
    enum {
        SAVE_F28_8001E4E0 = 0x8001E4E0, LOAD_F28_8001E52C = 0x8001E52C,
        GET_WORD4_8006C4CC = 0x8006C4CC, DONE_80139920 = 0x80139920,
        NONE_80139934 = 0x80139934, APPLY_801396D0 = 0x801396D0,
        KIND_80152D94 = 0x80152D94, FILL_80152C54 = 0x80152C54,
        GET_80152DE8 = 0x80152DE8, GET_80152DE0 = 0x80152DE0, GET_80152DF8 = 0x80152DF8,
        GET_80152DD8 = 0x80152DD8, GET_80152DF0 = 0x80152DF0,
    };
    uint32_t owner = G_ARG(1);
    g_charge(5);
    uint32_t sp = enter_frame(0x40), fr = sp - 0x40;
    g_set_gpr(11, sp);
    g_call(SAVE_F28_8001E4E0);
    g_charge(5);
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    if ((int8_t)g_read8(0x805D92C0) != 0) {
        g_charge(1);
        g_call_from(DONE_80139920, 0x8008F780);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, owner);
        g_call(GET_WORD4_8006C4CC);
        g_charge(2);
        uint32_t node = g_read32(g_gpr(3) + 0xC);
        g_set_gpr(31, node);
        int hit = 0;
        for (;;) {
            g_charge(2);
            if (node == 0) break;
            g_charge(3);
            uint32_t item = g_read32(node);
            g_set_gpr(30, item);
            g_set_gpr(3, item);
            g_call(KIND_80152D94);
            g_charge(3);
            if ((g_gpr(3) & 0xFFFF) == 6) {
                hit = 1;
                g_charge(3);
                g_set_gpr(3, item);
                g_set_gpr(4, fr + 8);
                g_call(FILL_80152C54);
                g_charge(2);
                g_set_gpr(3, item);
                g_call(GET_80152DE8);
                g_charge(3);
                g_set_fpr(28, g_fpr(1));
                g_set_gpr(3, item);
                g_call(GET_80152DE0);
                g_charge(3);
                g_set_fpr(29, g_fpr(1));
                g_set_gpr(3, item);
                g_call(GET_80152DF8);
                g_charge(3);
                g_set_fpr(30, g_fpr(1));
                g_set_gpr(3, item);
                g_call(GET_80152DD8);
                g_charge(3);
                g_set_fpr(31, g_fpr(1));
                g_set_gpr(3, item);
                g_call(GET_80152DF0);
                g_charge(6);
                g_set_fpr(2, g_fpr(31));
                g_set_gpr(3, fr + 8);
                g_set_fpr(3, g_fpr(30));
                g_set_fpr(4, g_fpr(29));
                g_set_fpr(5, g_fpr(28));
                g_call(APPLY_801396D0);
                g_charge(1);
                g_call_from(DONE_80139920, 0x8008F80C);
                g_charge(1);
                break;
            }
            g_charge(1);
            node = g_read32(node + 4);
            g_set_gpr(31, node);
        }
        if (!hit) {
            g_charge(1);
            g_call(NONE_80139934);
        }
    }
    g_charge(2);
    g_set_gpr(11, sp);
    g_call(LOAD_F28_8001E52C);
    g_charge(7);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    g_set_gpr(1, sp);
}

// 80091DA4 (_, a, out): with first = the word at out and its record r = GetWord4
// (first): when 80091B40 (a, r) is 0 or r's byte +0x7C is nonzero, goes through
// 8009269C (first) elements of first from 80092678 (first) on (80092670 gives the
// element, 80092668 the next), and stores at out the first element whose record
// (GetWord4) has a zero byte +0x7C and passes 80091B40 (a, record); when none does,
// stores 80091BFC (8008B24C (first), a) there. Otherwise goes through the elements
// likewise but stops (storing nothing) at the first whose record's signed byte +0x7F
// is not above r's, and stores the first that passes as before; none: nothing stored.
// By the shape it picks the next eligible member of a group (a guess). Frame 0x20:
// stmw r26-r31 at +8; r31 = out, r30 = a, r26 = first (the count in the second walk),
// r28 = r (the count in the first walk), r27 = the element's handle, r29 = the element
// during the calls. r3: the record's signed byte +0x7F where the walk stops on it, else
// what the last callee leaves (INT). Caller: 8004E2AC (in 8004E16C), the only one.
// Time: 19, 5, 2 (+ 3); second walk 2, 4, 2, per element 2, 2, 2, 7, 3 (+ 2, 2, 2 at a
// pass), 3, 1, the end 1; first walk 2, 3, 2, per element 2, 2, 2, 4 (+ 2, 2, 2 at a
// pass), 3, 1, at the end 2, 2, 2, 1; 16.
void PickNext_80091DA4(void) {
    enum {
        GET_WORD4_8006C4CC = 0x8006C4CC, ACCEPT_80091B40 = 0x80091B40,
        COUNT_8009269C = 0x8009269C, FIRST_80092678 = 0x80092678,
        ELEMENT_80092670 = 0x80092670, NEXT_80092668 = 0x80092668,
        CALL_8008B24C = 0x8008B24C, CALL_80091BFC = 0x80091BFC,
    };
    uint32_t a = G_ARG(1), out = G_ARG(2);
    g_charge(19);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_regs_from(26, fr + 8);
    g_set_gpr(31, out);
    g_set_gpr(30, a);
    uint32_t first = g_read32(out);
    g_set_gpr(26, first);
    g_set_gpr(3, first);
    g_call_from(GET_WORD4_8006C4CC, 0x80091DC4);
    g_charge(5);
    uint32_t r = g_gpr(3);
    g_set_gpr(3, a);
    g_set_gpr(28, r);
    g_set_gpr(4, r);
    g_call_from(ACCEPT_80091B40, 0x80091DD8);
    g_charge(2);
    int simple = 1;
    if (g_gpr(3) != 0) {
        g_charge(3);
        if (g_read8(r + 0x7C) == 0) simple = 0;
    }
    if (!simple) {
        g_charge(2);
        g_set_gpr(3, first);
        g_call_from(COUNT_8009269C, 0x80091DF4);
        g_charge(4);
        int32_t count = (int32_t)g_gpr(3);
        g_set_gpr(3, first);
        g_set_gpr(26, (uint32_t)count);
        g_call_from(FIRST_80092678, 0x80091E04);
        g_charge(2);
        uint32_t h = g_gpr(3);
        g_set_gpr(27, h);
        for (;;) {
            g_charge(2);
            if (!(count > 0)) {
                g_charge(1);
                break;
            }
            g_charge(2);
            g_set_gpr(3, h);
            g_call_from(ELEMENT_80092670, 0x80091E14);
            g_charge(2);
            uint32_t el = g_gpr(3);
            g_set_gpr(29, el);
            g_call_from(GET_WORD4_8006C4CC, 0x80091E1C);
            g_charge(7);
            uint32_t rec = g_gpr(3);
            int32_t mine = (int8_t)g_read8(r + 0x7F);
            g_set_gpr(4, rec);
            int32_t theirs = (int8_t)g_read8(rec + 0x7F);
            g_set_gpr(3, (uint32_t)theirs);
            if (theirs <= mine) goto done;
            g_charge(3);
            if (g_read8(rec + 0x7C) == 0) {
                g_charge(2);
                g_set_gpr(3, a);
                g_call_from(ACCEPT_80091B40, 0x80091E4C);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(2);
                    g_write32(out, el);
                    goto done;
                }
            }
            g_charge(3);
            g_set_gpr(3, h);
            count--;
            g_set_gpr(26, (uint32_t)count);
            g_call_from(NEXT_80092668, 0x80091E68);
            g_charge(1);
            h = g_gpr(3);
            g_set_gpr(27, h);
        }
    } else {
        g_charge(2);
        g_set_gpr(3, first);
        g_call_from(COUNT_8009269C, 0x80091E80);
        g_charge(3);
        int32_t count = (int32_t)g_gpr(3);
        g_set_gpr(28, (uint32_t)count);
        g_set_gpr(3, first);
        g_call_from(FIRST_80092678, 0x80091E8C);
        g_charge(2);
        uint32_t h = g_gpr(3);
        g_set_gpr(27, h);
        for (;;) {
            g_charge(2);
            if (!(count > 0)) break;
            g_charge(2);
            g_set_gpr(3, h);
            g_call_from(ELEMENT_80092670, 0x80091E9C);
            g_charge(2);
            uint32_t el = g_gpr(3);
            g_set_gpr(29, el);
            g_call_from(GET_WORD4_8006C4CC, 0x80091EA4);
            g_charge(4);
            uint32_t rec = g_gpr(3);
            g_set_gpr(4, rec);
            if (g_read8(rec + 0x7C) == 0) {
                g_charge(2);
                g_set_gpr(3, a);
                g_call_from(ACCEPT_80091B40, 0x80091EBC);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(2);
                    g_write32(out, el);
                    goto done;
                }
            }
            g_charge(3);
            g_set_gpr(3, h);
            count--;
            g_set_gpr(28, (uint32_t)count);
            g_call_from(NEXT_80092668, 0x80091ED8);
            g_charge(1);
            h = g_gpr(3);
            g_set_gpr(27, h);
        }
        g_charge(2);
        g_set_gpr(3, first);
        g_call(CALL_8008B24C);
        g_charge(2);
        g_set_gpr(4, a);
        g_call(CALL_80091BFC);
        g_charge(1);
        g_write32(out, g_gpr(3));
    }
done:
    g_charge(16);
    load_regs_from(26, fr + 8);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Trees of nodes (first child at +8, next sibling at +0x14)

// 80093A14 (ctx, node, mask): unless 80094F94 (node) says no (a nonzero byte): 800969BC
// (node) and 80096A30 (node); 801528D8 (0) when 80094F88 (node) says yes; 80152888 (ctx,
// 8004CC1C (node)) when that is nonzero; mask &= GetField2C (node); when the mask has
// 0x00800000 with 0x02000000, or 0x01000000 without 0x02000000, and 80094F7C (node) is
// 0: 80096E1C (ctx, node, mask). Then itself (ctx, child, mask) for each child whose
// GetWord0 is not 2; 801528B0 (ctx, 1) when the 8004CC1C value was nonzero; 801528D8
// (1) when 80094F88 (node) says yes; 80095118 (); 8009528C (). By the shape a walk of
// a scene's nodes that draws each with its own settings pushed and popped (a guess).
// Frame 0x20: stmw r27-r31 at +0xC; r27 = ctx, r28 = node, r29 = mask, r30 = the
// 8004CC1C value, r31 = the child during the calls. r3 as the last callee leaves it
// (INT). Callers: 80093AF4 (itself), 80093DF4 (in 80093CA0), 80094660 (in 80093EE4).
// Time: 19, 2; 2, 2, 2, 2 (+ 2), 2, 2 (+ 3), 2, 3, 2 / 2 + 2 or 2 + 2 + 2, 2, 2 (+ 4);
// 2; per child 2, 2, 2 (+ 4), 1; 2; 2 (+ 3), 2, 2 (+ 2), 1, 1; 16.
void WalkNodes_80093A14(void) {
    enum {
        SKIP_80094F94 = 0x80094F94, CALL_800969BC = 0x800969BC, CALL_80096A30 = 0x80096A30,
        TEST_80094F88 = 0x80094F88, SET_801528D8 = 0x801528D8, GET_8004CC1C = 0x8004CC1C,
        PUSH_80152888 = 0x80152888, GET_FIELD2C_80090048 = 0x80090048,
        TEST_80094F7C = 0x80094F7C, DRAW_80096E1C = 0x80096E1C,
        GET_WORD0_8006C4D4 = 0x8006C4D4, SELF_80093A14 = 0x80093A14,
        POP_801528B0 = 0x801528B0, CALL_80095118 = 0x80095118, CALL_8009528C = 0x8009528C,
    };
    uint32_t ctx = G_ARG(0), node = G_ARG(1), mask = G_ARG(2);
    g_charge(19);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_regs_from(27, fr + 0xC);
    g_set_gpr(28, node);
    g_set_gpr(27, ctx);
    g_set_gpr(29, mask);
    g_set_gpr(3, node);
    g_call(SKIP_80094F94);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(2);
        g_set_gpr(3, node);
        g_call(CALL_800969BC);
        g_charge(2);
        g_set_gpr(3, node);
        g_call(CALL_80096A30);
        g_charge(2);
        g_set_gpr(3, node);
        g_call_from(TEST_80094F88, 0x80093A54);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            g_set_gpr(3, 0);
            g_call_from(SET_801528D8, 0x80093A64);
        }
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_8004CC1C);
        g_charge(2);
        uint32_t pushed = g_gpr(3);
        g_set_gpr(30, pushed);
        if (pushed != 0) {
            g_charge(3);
            g_set_gpr(3, ctx);
            g_set_gpr(4, pushed);
            g_call(PUSH_80152888);
        }
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_FIELD2C_80090048);
        g_charge(3);
        mask &= g_gpr(3);
        g_set_gpr(29, mask);
        int draw = 0;
        if (mask & 0x00800000u) {
            g_charge(2);
            if (mask & 0x02000000u) draw = 1;
        }
        if (!draw) {
            g_charge(2);
            if (mask & 0x01000000u) {
                g_charge(2);
                if ((mask & 0x02000000u) == 0) draw = 1;
            }
        }
        if (draw) {
            g_charge(2);
            g_set_gpr(3, node);
            g_call(TEST_80094F7C);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) {
                g_charge(4);
                g_set_gpr(3, ctx);
                g_set_gpr(4, node);
                g_set_gpr(5, mask);
                g_call(DRAW_80096E1C);
            }
        }
        g_charge(2);
        uint32_t child = g_read32(node + 8);
        g_set_gpr(31, child);
        for (;;) {
            g_charge(2);
            if (child == 0) break;
            g_charge(2);
            g_set_gpr(3, child);
            g_call_from(GET_WORD0_8006C4D4, 0x80093ADC);
            g_charge(2);
            if (g_gpr(3) != 2) {
                g_charge(4);
                g_set_gpr(3, ctx);
                g_set_gpr(4, child);
                g_set_gpr(5, mask);
                g_call_from(SELF_80093A14, 0x80093AF4);
            }
            g_charge(1);
            child = g_read32(child + 0x14);
            g_set_gpr(31, child);
        }
        g_charge(2);
        if (pushed != 0) {
            g_charge(3);
            g_set_gpr(3, ctx);
            g_set_gpr(4, 1);
            g_call(POP_801528B0);
        }
        g_charge(2);
        g_set_gpr(3, node);
        g_call_from(TEST_80094F88, 0x80093B1C);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            g_set_gpr(3, 1);
            g_call_from(SET_801528D8, 0x80093B2C);
        }
        g_charge(1);
        g_call(CALL_80095118);
        g_charge(1);
        g_call(CALL_8009528C);
    }
    g_charge(16);
    load_regs_from(27, fr + 0xC);
    g_set_gpr(1, sp);
}

// 80093B4C (ctx, node, mask): the same walk as 80093A14 without the pushes: unless
// 80094F94 (node) says no: 800969BC (node), 80096A30 (node), mask &= GetField2C (node);
// when the mask has 0x00800000 with 0x02000000, or 0x01000000 without 0x02000000, and
// 80094F7C (node) is 0 and GetWord0 (node) is 8: 8008E858 (GetWord4 (node)), then
// 80140404 (). Then itself (ctx, child, mask) for each child whose GetWord0 is not 2;
// 80095118 (); 8009528C (). Frame 0x20: r31 = the node, then the child, at +0x1C, r30 =
// mask at +0x18, r29 = ctx at +0x14. r3 as the last callee leaves it (INT). Callers:
// 80093C10 (itself), 80094400 (in 80093EE4). Time: 11, 2; 2, 2, 2, 3, 2 / 2 + 2 or
// 2 + 2 + 2, 2, 2, 2, 2, 2, 1, 1; 2; per child 2, 2, 2 (+ 4), 1; 2; 1, 1; 8.
void WalkNodes_80093B4C(void) {
    enum {
        SKIP_80094F94 = 0x80094F94, CALL_800969BC = 0x800969BC, CALL_80096A30 = 0x80096A30,
        GET_FIELD2C_80090048 = 0x80090048, TEST_80094F7C = 0x80094F7C,
        GET_WORD0_8006C4D4 = 0x8006C4D4, GET_WORD4_8006C4CC = 0x8006C4CC,
        CALL_8008E858 = 0x8008E858, CALL_80140404 = 0x80140404,
        SELF_80093B4C = 0x80093B4C, CALL_80095118 = 0x80095118, CALL_8009528C = 0x8009528C,
    };
    uint32_t ctx = G_ARG(0), node = G_ARG(1), mask = G_ARG(2);
    g_charge(11);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, node);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, mask);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, ctx);
    g_set_gpr(3, node);
    g_call(SKIP_80094F94);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(2);
        g_set_gpr(3, node);
        g_call(CALL_800969BC);
        g_charge(2);
        g_set_gpr(3, node);
        g_call(CALL_80096A30);
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_FIELD2C_80090048);
        g_charge(3);
        mask &= g_gpr(3);
        g_set_gpr(30, mask);
        int draw = 0;
        if (mask & 0x00800000u) {
            g_charge(2);
            if (mask & 0x02000000u) draw = 1;
        }
        if (!draw) {
            g_charge(2);
            if (mask & 0x01000000u) {
                g_charge(2);
                if ((mask & 0x02000000u) == 0) draw = 1;
            }
        }
        if (draw) {
            g_charge(2);
            g_set_gpr(3, node);
            g_call(TEST_80094F7C);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) {
                g_charge(2);
                g_set_gpr(3, node);
                g_call_from(GET_WORD0_8006C4D4, 0x80093BD0);
                g_charge(2);
                if (g_gpr(3) == 8) {
                    g_charge(2);
                    g_set_gpr(3, node);
                    g_call(GET_WORD4_8006C4CC);
                    g_charge(1);
                    g_call(CALL_8008E858);
                    g_charge(1);
                    g_call(CALL_80140404);
                }
            }
        }
        g_charge(2);
        uint32_t child = g_read32(node + 8);
        g_set_gpr(31, child);
        for (;;) {
            g_charge(2);
            if (child == 0) break;
            g_charge(2);
            g_set_gpr(3, child);
            g_call_from(GET_WORD0_8006C4D4, 0x80093BF8);
            g_charge(2);
            if (g_gpr(3) != 2) {
                g_charge(4);
                g_set_gpr(3, ctx);
                g_set_gpr(4, child);
                g_set_gpr(5, mask);
                g_call_from(SELF_80093B4C, 0x80093C10);
            }
            g_charge(1);
            child = g_read32(child + 0x14);
            g_set_gpr(31, child);
        }
        g_charge(1);
        g_call(CALL_80095118);
        g_charge(1);
        g_call(CALL_8009528C);
    }
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 80094DDC (a, mask) -> 1: saves the byte at 805D92C0 and clears it; 80139934 ();
// keeps 80140528 ()'s value; 80140520 (0) when 80140540 () gives a zero (signed) byte;
// 800951A0 (a); then for each of the (signed half at 805D8AB0) words at 80436B34: sets
// bit 0x40000 in the word +0x30 of the record it points to (the test after it is
// always true), 80054648 (a), 80094AB0 (a, record, mask & GetField2C (record), 0),
// sets the bit again (read anew), 800546A8 (a); then 80140520 (the kept value), puts the
// byte back and calls 80139920 () when it is nonzero (signed). Frame 0x30: stmw
// r25-r31 at +0x14; r25 = the word's address, r26 = the count, r27 = 0x40000, r28 = a,
// r29 = mask, r30 = the saved byte, r31 = the kept value. Caller: 8005455C (in
// 80054498), the only one. Time: 20, 1, 2, 2 (+ 2), 2, 6; per record 4, 5, 2, 2, 5, 5,
// 2, 2; 4; 2, 3 (+ 1); 17.
void DrawAll_80094DDC(void) {
    enum {
        BEGIN_80139934 = 0x80139934, END_80139920 = 0x80139920, GET_80140528 = 0x80140528,
        TEST_80140540 = 0x80140540, SET_80140520 = 0x80140520, CALL_800951A0 = 0x800951A0,
        BEFORE_80054648 = 0x80054648, GET_FIELD2C_80090048 = 0x80090048,
        DRAW_80094AB0 = 0x80094AB0, AFTER_800546A8 = 0x800546A8,
        BYTE_805D92C0 = 0x805D92C0, COUNT_805D8AB0 = 0x805D8AB0, LIST_80436B34 = 0x80436B34,
    };
    uint32_t a = G_ARG(0), mask = G_ARG(1);
    g_charge(20);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_regs_from(25, fr + 0x14);
    g_set_gpr(28, a);
    g_set_gpr(29, mask);
    uint8_t saved = g_read8(BYTE_805D92C0);
    g_set_gpr(30, saved);
    g_write8(BYTE_805D92C0, 0);
    g_call_from(BEGIN_80139934, 0x80094E00);
    g_charge(1);
    g_call(GET_80140528);
    g_charge(2);
    uint32_t kept = g_gpr(3);
    g_set_gpr(31, kept);
    g_call(TEST_80140540);
    g_charge(2);
    if ((int8_t)g_gpr(3) == 0) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call_from(SET_80140520, 0x80094E1C);
    }
    g_charge(2);
    g_set_gpr(3, a);
    g_call(CALL_800951A0);
    g_charge(6);
    g_set_gpr(3, 0x80430000u);
    uint32_t i = 0, at = LIST_80436B34;
    g_set_gpr(26, i);
    g_set_gpr(27, 0x40000);
    g_set_gpr(25, at);
    for (;;) {
        g_charge(4);
        int32_t count = (int16_t)g_read16(COUNT_805D8AB0);
        if (!((int32_t)(int16_t)i < count)) break;
        g_charge(5);
        uint32_t rec = g_read32(at);
        uint32_t w = g_read32(rec + 0x30) | 0x40000;
        g_write32(rec + 0x30, w);
        if (w != 0) {
            g_charge(2);
            g_set_gpr(3, a);
            g_call(BEFORE_80054648);
        }
        g_charge(2);
        g_set_gpr(3, g_read32(at));
        g_call(GET_FIELD2C_80090048);
        g_charge(5);
        g_set_gpr(4, g_read32(at));
        g_set_gpr(5, mask & g_gpr(3));
        g_set_gpr(3, a);
        g_set_gpr(6, 0);
        g_call(DRAW_80094AB0);
        g_charge(5);
        rec = g_read32(at);
        w = g_read32(rec + 0x30) | 0x40000;
        g_write32(rec + 0x30, w);
        if (w != 0) {
            g_charge(2);
            g_set_gpr(3, a);
            g_call(AFTER_800546A8);
        }
        g_charge(2);
        i++;
        g_set_gpr(26, i);
        at += 4;
        g_set_gpr(25, at);
    }
    g_charge(2);
    g_set_gpr(3, kept);
    g_call_from(SET_80140520, 0x80094EB0);
    g_charge(3);
    g_write8(BYTE_805D92C0, saved);
    if ((int8_t)saved != 0) {
        g_charge(1);
        g_call(END_80139920);
    }
    g_charge(17);
    load_regs_from(25, fr + 0x14);
    G_RETURN(1);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// The table of 16 entries of 0x24 bytes at 80475C2C (a signed half kind at +0, a signed
// half state at +2, words from +4); the signed half at 805D8BF2 says it is set up, the
// signed half at 805D8BF0 counts the entries in use. The error reports are 800308B8
// (1, the byte at 805D74C8, 0, code, ...); they return 0x7FFF.

enum { SLOTS_80475C2C = 0x80475C2C, READY_805D8BF2 = 0x805D8BF2, USED_805D8BF0 = 0x805D8BF0,
       BYTE_805D74C8 = 0x805D74C8 };

// 8009DEC8 (n, out) -> 0 or 1 or 8009C120's last value: only when the word at 805D8BE0
// is 1 (else 0). Sets the word at 805D8BE4 to 0 and out's word to -1; formats into a
// buffer at frame + 8 (sprintf 80014FEC with the format at 805D74C0 and 8009739C (the
// string at 805D74C4)); asks 8009C120 (the two words of the n-th of the 0xC-byte entries
// at 801FB628, buffer, 0, frame + 0x2C) for a first name; 0 when it gives 0 or an empty
// name. Copies the name into the table of 0x21-byte names at 8047478C at the index the
// word 805D8BE4 holds, counting it up; then, while fewer than 160, asks 8009C120 (..., 1,
// frame + 0x2C) again: 1 adds the name, 0 stores the count at out and returns 1, more
// than 1 or below 0 asks again (the call's value is kept as the result). A listing of
// files in a folder, by the shape (a guess). The original clears cr1eq before sprintf
// (a varargs call: no float arguments); native code leaves the condition register as
// it is. Frame 0x60: r31 = the entry at +0x5C, r30 = out at +0x58, r29 = the entry + 4
// at +0x54, r28 = n, then the call's value, at +0x50; buffer at +8, name at +0x2C.
// Caller: 80053F38 (in 80053EFC), the only one. Time: 12; 2; 6, 5, 12, 2 (+ 2), 3
// (+ 2), 11, 2; per pass 3, 6, 3, then 11 (1), 1 (above 1), 2, 1 (below 0) or 2, 4 (0);
// the end 3, 1; 9.
void ListNames_8009DEC8(void) {
    enum {
        CALL_8009739C = 0x8009739C, SPRINTF_80014FEC = 0x80014FEC, NEXT_8009C120 = 0x8009C120,
        STRCPY_800186E8 = 0x800186E8, ENTRIES_801FB628 = 0x801FB628,
        NAMES_8047478C = 0x8047478C, COUNT_805D8BE4 = 0x805D8BE4,
    };
    uint32_t n = G_ARG(0), out = G_ARG(1);
    g_charge(12);
    uint32_t sp = enter_frame(0x60), fr = sp - 0x60;
    save_reg(31, fr + 0x5C);
    save_reg(30, fr + 0x58);
    g_set_gpr(30, out);
    save_reg(29, fr + 0x54);
    save_reg(28, fr + 0x50);
    g_set_gpr(28, n);
    uint32_t result;
    if ((int32_t)g_read32(0x805D8BE0) != 1) {
        g_charge(2);
        result = 0;
        goto done;
    }
    g_charge(6);
    g_write32(COUNT_805D8BE4, 0);
    g_set_gpr(3, 0x805D74C4);
    g_write32(out, 0xFFFFFFFFu);
    g_call(CALL_8009739C);
    g_charge(5);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, fr + 8);
    g_set_gpr(4, 0x805D74C0);
    g_set_cr_bit(6, false);  // crclr 6 at 8009DF24: no float arguments
    g_call(SPRINTF_80014FEC);
    g_charge(12);
    uint32_t entry = ENTRIES_801FB628 + n * 0xC;
    g_set_gpr(31, entry);
    g_set_gpr(5, fr + 8);
    g_set_gpr(7, fr + 0x2C);
    g_set_gpr(3, g_read32(entry));
    g_set_gpr(6, 0);
    g_set_gpr(4, g_read32(entry + 4));
    g_call_from(NEXT_8009C120, 0x8009DF50);
    g_charge(2);
    uint32_t v = g_gpr(3);
    g_set_gpr(28, v);
    if (v == 0) {
        g_charge(2);
        result = 0;
        goto done;
    }
    g_charge(3);
    if ((int8_t)g_read8(fr + 0x2C) == 0) {
        g_charge(2);
        result = 0;
        goto done;
    }
    g_charge(11);
    {
        uint32_t k = g_read32(COUNT_805D8BE4);
        g_set_gpr(4, fr + 0x2C);
        g_write32(COUNT_805D8BE4, k + 1);
        g_set_gpr(5, k + 1);
        g_set_gpr(3, NAMES_8047478C + k * 0x21);
        g_call_from(STRCPY_800186E8, 0x8009DF98);
    }
    g_charge(2);
    g_set_gpr(29, entry + 4);
    for (;;) {
        g_charge(3);
        if (!((int32_t)g_read32(COUNT_805D8BE4) < 0xA0)) break;
        g_charge(6);
        g_set_gpr(3, g_read32(entry));
        g_set_gpr(5, fr + 8);
        g_set_gpr(4, g_read32(entry + 4));
        g_set_gpr(7, fr + 0x2C);
        g_set_gpr(6, 1);
        g_call_from(NEXT_8009C120, 0x8009DFB8);
        g_charge(3);
        v = g_gpr(3);
        g_set_gpr(28, v);
        int32_t sv = (int32_t)v;
        if (sv == 1) {
            g_charge(11);
            uint32_t k = g_read32(COUNT_805D8BE4);
            g_set_gpr(4, fr + 0x2C);
            g_write32(COUNT_805D8BE4, k + 1);
            g_set_gpr(5, k + 1);
            g_set_gpr(3, NAMES_8047478C + k * 0x21);
            g_call_from(STRCPY_800186E8, 0x8009E008);
            continue;
        }
        g_charge(1);
        if (sv > 1) continue;
        g_charge(2);
        if (sv >= 0) {
            g_charge(4);
            g_write32(out, g_read32(COUNT_805D8BE4));
            result = 1;
            goto done;
        }
        g_charge(1);
    }
    g_charge(1);
    result = v;
done:
    G_RETURN(result);
    g_charge(9);
    load_reg(31, fr + 0x5C);
    load_reg(30, fr + 0x58);
    load_reg(29, fr + 0x54);
    load_reg(28, fr + 0x50);
    g_set_gpr(1, sp);
}

// 8009E834 (kind) -> the entry's number or 0x7FFF: error 2 when the table is not set up,
// 7 when all 16 entries are in use, 3 when kind (a signed half) is above 2, 4 when the
// word kind of the table at 80475E84 is 0, 7 when no entry has state 0; otherwise the
// first entry with state 0 gets kind and state 1 and the count at 805D8BF0 goes up.
// Frame 0x10, nothing saved. Callers: 8003476C (in 80034758), 8013D220 (in 8013D204),
// all of them. Time: 6; 3; 3; 6; 4, per entry 3, 3, 2, the end 3, 3; 9 + 2 at an
// error; 13; 5.
void OpenSlot_8009E834(void) {
    uint32_t kind = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t result = 0x7FFF;
    if ((int16_t)g_read16(READY_805D8BF2) == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 2, 0x8009E86C);
        g_charge(2);
        goto done;
    }
    g_charge(3);
    if ((int16_t)g_read16(USED_805D8BF0) == 0x10) {
        g_charge(9);
        report(1, BYTE_805D74C8, 7, 0x8009E8A4);
        g_charge(2);
        goto done;
    }
    g_charge(3);
    int32_t k = (int16_t)kind;
    if (k > 2) {
        g_charge(9);
        report(1, BYTE_805D74C8, 3, 0x8009E8DC);
        g_charge(2);
        goto done;
    }
    g_charge(6);
    if (g_read32(0x80475E84 + ((uint32_t)k << 2)) == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 4, 0x8009E920);
        g_charge(2);
        goto done;
    }
    g_charge(4);
    uint32_t i = 0, e = SLOTS_80475C2C;
    for (;;) {
        g_charge(3);
        if (!((int16_t)i < 0x10)) break;
        g_charge(3);
        if ((int16_t)g_read16(e + 2) == 0) break;
        g_charge(2);
        e += 0x24;
        i++;
    }
    g_charge(3);
    int32_t si = (int16_t)i;
    if (si == 0x10) {
        g_charge(9);
        report(1, BYTE_805D74C8, 7, 0x8009E988);
        g_charge(2);
        goto done;
    }
    g_charge(13);
    {
        uint32_t at = SLOTS_80475C2C + (uint32_t)(si * 0x24);
        int32_t used = (int16_t)g_read16(USED_805D8BF0);
        g_write16(at, (uint16_t)kind);
        g_write16(at + 2, 1);
        g_write16(USED_805D8BF0, (uint16_t)(used + 1));
        result = i;
    }
done:
    G_RETURN(result);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8009E9D0 (n) -> 0 or 0x7FFF: error 2 when the table is not set up, 5 when n (a signed
// half) is 16 or more or its entry's state is 0, 6 when its kind is above 2; otherwise
// 8009F1BC (kind, frame + 8) fills two words in this function's frame, which go to the
// entry's words +4 and +8; the words +0x14 and +0x18 are cleared unless the state is 4,
// and the state becomes 2. Starting an entry, by the shape (a guess). Frame 0x20: r31 =
// n * 0x24 at +0x1C, r30 = the state's address at +0x18; the two words at +8. Callers:
// 80034AD4, 80034FC8, 8013CE70, 8013D280, all of them. Time: 8; 3; 9; 3; 9 + 2 at an
// error; 2, 10 (+ 3), 3; 7.
void StartSlot_8009E9D0(void) {
    enum { FILL_8009F1BC = 0x8009F1BC };
    uint32_t n = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    uint32_t result = 0x7FFF;
    if ((int16_t)g_read16(READY_805D8BF2) == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 2, 0x8009EA10);
        g_charge(2);
        goto done;
    }
    g_charge(3);
    int32_t k = (int16_t)n;
    if (k >= 0x10) {
        g_charge(9);
        report(1, BYTE_805D74C8, 5, 0x8009EA48);
        g_charge(2);
        goto done;
    }
    g_charge(9);
    uint32_t off = (uint32_t)(k * 0x24);
    g_set_gpr(31, off);
    uint32_t state_at = SLOTS_80475C2C + off + 2;
    g_set_gpr(30, state_at);
    if ((int16_t)g_read16(state_at) == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 5, 0x8009EA90);
        g_charge(2);
        goto done;
    }
    g_charge(3);
    int32_t kind = (int16_t)g_read16(SLOTS_80475C2C + off);
    if (kind > 2) {
        g_charge(9);
        report(1, BYTE_805D74C8, 6, 0x8009EAC8);
        g_charge(2);
        goto done;
    }
    g_charge(2);
    g_set_gpr(3, (uint32_t)kind);
    g_set_gpr(4, fr + 8);
    g_call(FILL_8009F1BC);
    g_charge(10);
    {
        uint32_t e = SLOTS_80475C2C + off;
        uint32_t w0 = g_read32(fr + 8), w1 = g_read32(fr + 0xC);
        g_write32(e + 4, w0);
        g_write32(e + 8, w1);
        if ((int16_t)g_read16(state_at) != 4) {
            g_charge(3);
            g_write32(e + 0x14, 0);
            g_write32(e + 0x18, 0);
        }
        g_charge(3);
        g_write16(state_at, 2);
        result = 0;
    }
done:
    G_RETURN(result);
    g_charge(7);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    g_set_gpr(1, sp);
}

// 8009EC24 (n, out) -> 0 or 0x7FFF: errors as 8009E9D0 (2; 5; 5; 6). By the entry's
// state: 2: 8009F1BC (kind, with r4 = out as it came) and 8009E7C4 (out, a copy of the
// entry's words +4, +8 at frame + 8); 3: out's two words = the entry's words +0xC, +0x10,
// then 8009E7C4 likewise; 1 or 4: out's two words cleared (+4 first); others nothing.
// Then 8009E78C (out, a copy of the entry's words +0x14, +0x18 at frame + 8), and 0.
// The time an entry has run, by the shape (a guess). Frame 0x20: r31 = n * 0x24 at +0x1C,
// r30 = out at +0x18; the two words at +8. Callers: 80034AE0, 80034CCC, 80034EF4, all of
// them. Time: 9; 3; 9; 3; 9 + 2 at an error; 2, then 1, 2 (above 3: 2 (+ 1)), 1, 1, by
// the state; 1, 10, 1 (2) or 11, 1 (3) or 3; 10, 1; 7.
void SlotTime_8009EC24(void) {
    enum { FILL_8009F1BC = 0x8009F1BC, CALL_8009E7C4 = 0x8009E7C4, CALL_8009E78C = 0x8009E78C };
    uint32_t n = G_ARG(0), out = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, out);
    uint32_t result = 0x7FFF;
    if ((int16_t)g_read16(READY_805D8BF2) == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 2, 0x8009EC68);
        g_charge(2);
        goto done;
    }
    g_charge(3);
    int32_t k = (int16_t)n;
    if (k >= 0x10) {
        g_charge(9);
        report(1, BYTE_805D74C8, 5, 0x8009ECA0);
        g_charge(2);
        goto done;
    }
    g_charge(9);
    uint32_t off = (uint32_t)(k * 0x24);
    g_set_gpr(31, off);
    uint32_t e = SLOTS_80475C2C + off;
    int32_t state = (int16_t)g_read16(e + 2);
    if (state == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 5, 0x8009ECE8);
        g_charge(2);
        goto done;
    }
    g_charge(3);
    int32_t kind = (int16_t)g_read16(e);
    if (kind > 2) {
        g_charge(9);
        report(1, BYTE_805D74C8, 6, 0x8009ED20);
        g_charge(2);
        goto done;
    }
    // 1 = clear, 2 = running, 3 = stopped, 0 = nothing (by the original's compares).
    int what;
    g_charge(2);
    if (state == 3) {
        what = 3;
    } else {
        g_charge(1);
        if (state > 3) {
            g_charge(2);
            if (state >= 5) {
                what = 0;
            } else {
                g_charge(1);
                what = 1;
            }
        } else {
            g_charge(2);
            if (state == 1) {
                what = 1;
            } else {
                g_charge(1);
                if (state >= 1) {
                    what = 2;
                } else {
                    g_charge(1);
                    what = 0;
                }
            }
        }
    }
    if (what == 2) {
        g_charge(1);
        g_set_gpr(3, (uint32_t)kind);
        g_set_gpr(5, (uint32_t)state);
        g_set_gpr(6, e);
        g_call(FILL_8009F1BC);
        g_charge(10);
        g_set_gpr(3, out);
        g_set_gpr(4, fr + 8);
        g_set_gpr(6, e);
        uint32_t w0 = g_read32(e + 4), w1 = g_read32(e + 8);
        g_set_gpr(5, w0);
        g_write32(fr + 8, w0);
        g_write32(fr + 0xC, w1);
        g_call_from(CALL_8009E7C4, 0x8009ED7C);
        g_charge(1);
    } else if (what == 3) {
        g_charge(11);
        g_set_gpr(3, out);
        g_set_gpr(4, fr + 8);
        g_write32(out, g_read32(e + 0xC));
        g_write32(out + 4, g_read32(e + 0x10));
        uint32_t w0 = g_read32(e + 4), w1 = g_read32(e + 8);
        g_set_gpr(5, w0);
        g_set_gpr(6, e);
        g_write32(fr + 8, w0);
        g_write32(fr + 0xC, w1);
        g_call_from(CALL_8009E7C4, 0x8009EDAC);
        g_charge(1);
    } else if (what == 1) {
        g_charge(3);
        g_write32(out + 4, 0);
        g_write32(out, 0);
    }
    g_charge(10);
    {
        g_set_gpr(3, out);
        g_set_gpr(4, fr + 8);
        g_set_gpr(6, e);
        uint32_t w0 = g_read32(e + 0x14), w1 = g_read32(e + 0x18);
        g_set_gpr(5, w0);
        g_write32(fr + 8, w0);
        g_write32(fr + 0xC, w1);
        g_call(CALL_8009E78C);
        g_charge(1);
        result = 0;
    }
done:
    G_RETURN(result);
    g_charge(7);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    g_set_gpr(1, sp);
}

// 8009EE04 (n) -> 0 or 0x7FFF: errors as 8009E9D0 (2; 5; 5; 6); otherwise the entry's
// state becomes 1 and its words +4..+0x18 are cleared. Frame 0x10, nothing saved.
// Callers: 80034ACC, 8013CE64, 8013D274, all of them. Time: 6; 3; 9; 3; 9 + 2 at an
// error; 11; 5.
void ResetSlot_8009EE04(void) {
    uint32_t n = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t result = 0x7FFF;
    if ((int16_t)g_read16(READY_805D8BF2) == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 2, 0x8009EE3C);
        g_charge(2);
        goto done;
    }
    g_charge(3);
    int32_t k = (int16_t)n;
    if (k >= 0x10) {
        g_charge(9);
        report(1, BYTE_805D74C8, 5, 0x8009EE74);
        g_charge(2);
        goto done;
    }
    g_charge(9);
    uint32_t e = SLOTS_80475C2C + (uint32_t)(k * 0x24);
    if ((int16_t)g_read16(e + 2) == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 5, 0x8009EEBC);
        g_charge(2);
        goto done;
    }
    g_charge(3);
    if ((int16_t)g_read16(e) > 2) {
        g_charge(9);
        report(1, BYTE_805D74C8, 6, 0x8009EEF4);
        g_charge(2);
        goto done;
    }
    g_charge(11);
    g_write16(e + 2, 1);
    for (uint32_t o = 4; o <= 0x18; o += 4) g_write32(e + o, 0);
    result = 0;
done:
    G_RETURN(result);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8009EF3C (n, out) -> 0 or 0x7FFF: error 2 when the table is not set up, 5 when the
// entry's state is 0 (tested twice, as the original does; n is not range-checked);
// otherwise out's word = the word kind of the table at 80475E84 for a kind up to 2, or
// of the table at 80475E7C for a larger one (as the original indexes them). Frame 0x10,
// nothing saved. Caller: 8013D234 (in 8013D204), the only one. Time: 6; 10; 2; 9 + 2 at
// an error; 3, 6, 1; 5.
void SlotKindWord_8009EF3C(void) {
    uint32_t n = G_ARG(0), out = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t result = 0x7FFF;
    if ((int16_t)g_read16(READY_805D8BF2) == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 2, 0x8009EF74);
        g_charge(2);
        goto done;
    }
    g_charge(10);
    int32_t k = (int16_t)n;
    uint32_t off = (uint32_t)(k * 0x24);
    int32_t state = (int16_t)g_read16(SLOTS_80475C2C + off + 2);
    if (state == 0) {
        g_charge(9);
        report(1, BYTE_805D74C8, 5, 0x8009EFC0);
        g_charge(2);
        goto done;
    }
    g_charge(2);
    g_charge(3);
    int32_t kind = (int16_t)g_read16(SLOTS_80475C2C + off);
    g_charge(6);
    if (kind > 2)
        g_write32(out, g_read32(0x80475E90 + ((uint32_t)kind << 2) - 0x14));
    else
        g_write32(out, g_read32(0x80475E84 + ((uint32_t)kind << 2)));
    g_charge(1);
    result = 0;
done:
    G_RETURN(result);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8009F564 (): when the byte +0x17 of the record at 80475E9C is set: 8006DCE8
// (0x600000), 80010258 (7, 0, 0, 0, 0), 8006DD60 (), and the byte is cleared. Frame
// 0x10: r31 = 80475E9C at +0xC. r3: 0x80470000 (the original's `lis`) when the byte is
// clear, else what 8006DD60 leaves (INT). Caller: 800ED408 (in 800ED3D0), the only one.
// Time: 9; 2, 6, 1, 2; 6.
void FlushVideo_8009F564(void) {
    enum { CALL_8006DCE8 = 0x8006DCE8, CALL_80010258 = 0x80010258, CALL_8006DD60 = 0x8006DD60,
           RECORD_80475E9C = 0x80475E9C };
    g_charge(9);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_set_gpr(3, 0x80470000u);
    save_reg(31, fr + 0xC);
    g_set_gpr(31, RECORD_80475E9C);
    if (g_read8(RECORD_80475E9C + 0x17) != 0) {
        g_charge(2);
        g_set_gpr(3, 0x600000);
        g_call(CALL_8006DCE8);
        g_charge(6);
        g_set_gpr(3, 7);
        g_set_gpr(4, 0);
        g_set_gpr(5, 0);
        g_set_gpr(6, 0);
        g_set_gpr(7, 0);
        g_call(CALL_80010258);
        g_charge(1);
        g_call(CALL_8006DD60);
        g_charge(2);
        g_write8(RECORD_80475E9C + 0x17, 0);
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}
