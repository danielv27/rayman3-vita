// Round 14 batch k: functions of 80167770-8018BAAC that call other game functions,
// most of them functions whose callees can make the thread sleep or give way to another
// (docs/NATIVE.md, "A callee that makes the thread sleep, or switches to another").
// What the data they work on is, is not known unless a comment says so; names of
// callees are by address, or by the symbol tools/disasm.py prints.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block with a
// call is charged before it, the callee passes its own time; `mtlr`/`mtctr` count 2,
// `mulli` 3, `mulhw` 5, `divwu` 40, `fdivs` 17, `lmw`/`stmw` 11. Callers named are every
// direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds its original's stack frame on every path, as its
// prologue does: the back chain at sp - size, the return address g_lr() at sp + 4, each
// register the original saves written to its slot, r1 at the frame during the calls,
// each callee-saved register holding during a call what the original has in it, and
// the other words the original writes into its frame (temporaries whose address goes
// to a callee, the two words of an integer made into a float) at the original's address
// and in its order; at the end the saved registers are loaded back from their slots, as
// the original's epilogue does, and r1 is put back. Argument registers are set as the
// original sets them before each call; the ones it does not set are left as the
// previous callee left them. A callee called from more than one place (two branches,
// a loop, a second call further on) is called with g_call_from and the address of the
// bl the call stands for.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    MEMSET_80003100 = 0x80003100,          // (to, byte, size): fills memory (by its use here)
    ALLOC_800104DC = 0x800104DC,           // (size) -> p: allocates (a guess: 0 or a block)
    FREE_80010508 = 0x80010508,            // (p): frees (a guess from the "h > 0" callers)
    CALL_80010688 = 0x80010688,
    RANDOM_800171D0 = 0x800171D0,
    RANDOM_800171D8 = 0x800171D8,          // () -> an integer (used modulo 10 below)
    CALL_8001A158 = 0x8001A158,
    CVT_FP2UNSIGNED_8001E44C = 0x8001E44C, // __cvt_fp2unsigned (f1) -> r3
    CALL_80053A74 = 0x80053A74,            // () -> a counter (compared with stamps + 0x20)
    CALL_8005E99C = 0x8005E99C,
    CALL_8006D160 = 0x8006D160,            // (&word, 1)
    CALL_800B7C40 = 0x800B7C40,
    CALL_800BB2D0 = 0x800BB2D0,
    GX_SET_PROJECTION_800BBAB4 = 0x800BBAB4,  // (matrix, 1): by its arguments, a guess
    CALL_800BBEB8 = 0x800BBEB8,               // (f1..f6): by its arguments, a viewport
    C_MTXORTHO_800BEF54 = 0x800BEF54,         // C_MTXOrtho (m, t, b, l, r, n, f)
    RECEIVE_MESSAGE_800C2924 = 0x800C2924,    // (queue, &message, 1): waits for a message
    OS_SIGNAL_SEMAPHORE_800C43FC = 0x800C43FC,  // OSSignalSemaphore (semaphore)
    CALL_80139920 = 0x80139920,
    CALL_8013A78C = 0x8013A78C,
    CALL_8014181C = 0x8014181C,
    CALL_80141ACC = 0x80141ACC,
    CALL_801679F8 = 0x801679F8,
    CALL_80168574 = 0x80168574,
    CALL_8016867C = 0x8016867C,
    CALL_80168920 = 0x80168920,
    CALL_80168BEC = 0x80168BEC,
    CALL_80168D88 = 0x80168D88,
    FADE_STEP_80168E60 = 0x80168E60,       // in this batch
    CALL_80168FD8 = 0x80168FD8,
    CALL_801693B4 = 0x801693B4,
    CALL_8016959C = 0x8016959C,
    CALL_8016BD7C = 0x8016BD7C,
    CALL_8016C12C = 0x8016C12C,
    CALL_8016C53C = 0x8016C53C,
    CALL_8016CC24 = 0x8016CC24,
    CALL_80174B7C = 0x80174B7C,
    CALL_80174EC8 = 0x80174EC8,
    CALL_80179220 = 0x80179220,
    CALL_8017A44C = 0x8017A44C,
    CALL_8017A598 = 0x8017A598,
    CALL_8017B504 = 0x8017B504,
    CALL_8017B580 = 0x8017B580,
    CALL_80185804 = 0x80185804,
    CALL_80185BDC = 0x80185BDC,
    CALL_801864D8 = 0x801864D8,
    CALL_8018764C = 0x8018764C,            // (&a, &b) -> byte: two iterators differ (a guess)
    CALL_80187678 = 0x80187678,
    CALL_80187864 = 0x80187864,
    CALL_80187890 = 0x80187890,
    CALL_80187A58 = 0x80187A58,
    CALL_801879BC = 0x801879BC,            // (tree + 0xD, a, b) -> byte: the trees' "less"
    CALL_80189C24 = 0x80189C24,
    CALL_80189E74 = 0x80189E74,
    CALL_80189F34 = 0x80189F34,
    CALL_8018A000 = 0x8018A000,
    CALL_8018A008 = 0x8018A008,
    CALL_8018B400 = 0x8018B400,
    CALL_8018B4C4 = 0x8018B4C4,
    CALL_8018B4E8 = 0x8018B4E8,
    CALL_8018B710 = 0x8018B710,
    CALL_8018B8CC = 0x8018B8CC,
    SELF_8018BAAC = 0x8018BAAC,            // FlushMarked_8018BAAC itself
    CALL_8018BBD4 = 0x8018BBD4,
    CALL_8018C09C = 0x8018C09C,            // (&out, &it, 0): steps an iterator (a guess)
    CALL_8018C360 = 0x8018C360,            // (&it) -> node
    CALL_8018C384 = 0x8018C384,
    CALL_8018C3B4 = 0x8018C3B4,
    CALL_8018CA20 = 0x8018CA20,
    CALL_8018CA40 = 0x8018CA40,            // (&out, list): its end (a guess)
    CALL_8018CA6C = 0x8018CA6C,            // (&out, list): its first (a guess)
    CALL_8018CA98 = 0x8018CA98,
    CALL_8018CAEC = 0x8018CAEC,
    CALL_8018CB88 = 0x8018CB88,
    CALL_8018CBA8 = 0x8018CBA8,
    CALL_8018CBC8 = 0x8018CBC8,
    CALL_8018CBD8 = 0x8018CBD8,            // (12) -> p: allocates (a guess)
    CALL_8018CBF8 = 0x8018CBF8,
    CALL_8018CCC0 = 0x8018CCC0,
    CALL_8018F3D8 = 0x8018F3D8,
    CALL_80190834 = 0x80190834,
    CALL_801906AC = 0x801906AC,
    CALL_80190B20 = 0x80190B20,
    CALL_80191A3C = 0x80191A3C,
    CALL_80191ABC = 0x80191ABC,
    CALL_801DB7E4 = 0x801DB7E4,
    REBALANCE_801DBE24 = 0x801DBE24,       // (tree, x, parent, node): as in calls_r11k.c

    // The first tree (80186F40, 80187130) and its helpers.
    T1_HEADER_80186BD8 = 0x80186BD8,       // (tree) -> &its root word (a guess)
    T1_BEGIN_80186988 = 0x80186988,        // (tree) -> its leftmost node (a guess)
    T1_LEFTMOST_80186AE4 = 0x80186AE4,     // (tree) -> &a word
    T1_RIGHTMOST_80186B08 = 0x80186B08,    // (tree) -> &a word
    T1_COPY_80186BFC = 0x80186BFC,
    T1_DECREMENT_80186CC8 = 0x80186CC8,
    T1_ITERATOR_80186D94 = 0x80186D94,     // (&out, node)
    T1_BEGIN_IT_80186DC4 = 0x80186DC4,
    T1_NEW_NODE_80186EEC = 0x80186EEC,
    T1_INSERT_AT_80187130 = 0x80187130,    // in this batch
    T1_CONSTRUCT_80187290 = 0x80187290,
    T1_KEY_80187314 = 0x80187314,          // (node) -> its key (a guess)
    T1_KEY_OF_801877F4 = 0x801877F4,       // (&tmp, value) -> &key (a guess)
    T1_MAKE_PAIR_8018790C = 0x8018790C,    // (&out, &it, &flag)
    T1_DECREMENT_IT_80187100 = 0x80187100,

    // The second tree (8018A4B4, 8018A6A4), the same code with other helpers.
    T2_BEGIN_80188850 = 0x80188850,
    T2_LEFTMOST_801889AC = 0x801889AC,
    T2_RIGHTMOST_801889D0 = 0x801889D0,
    T2_HEADER_80188AA0 = 0x80188AA0,
    T2_COPY_80188AC4 = 0x80188AC4,
    T2_DECREMENT_80188B90 = 0x80188B90,
    T2_ITERATOR_80188C5C = 0x80188C5C,
    T2_BEGIN_IT_80188C8C = 0x80188C8C,
    T2_NEW_NODE_80188DB4 = 0x80188DB4,
    T2_KEY_8018A36C = 0x8018A36C,
    T2_DECREMENT_IT_8018A674 = 0x8018A674,
    T2_INSERT_AT_8018A6A4 = 0x8018A6A4,    // in this batch
    T2_CONSTRUCT_8018A804 = 0x8018A804,
    T2_KEY_OF_8018AB6C = 0x8018AB6C,
    T2_MAKE_PAIR_8018B0C4 = 0x8018B0C4,

    TREE_END = 0x80238FC8,                 // the end node of both trees
    HI_80240000 = 0x80240000,              // the `lis` half of TREE_END

    // Globals (r13 - n), as tools/disasm.py prints them.
    SCREEN_805D9400 = 0x805D9400,          // pointer: half +4 width, half +6 height (a guess)
    WORLD_805D9328 = 0x805D9328,           // pointer to a large block
    WORD_805D8B28 = 0x805D8B28,
    FADE_DONE_805D9538 = 0x805D9538,       // byte: set when the fade below has ended
    FLAG_805D763C = 0x805D763C,
    WORD_805D94C4 = 0x805D94C4,
    FLAG_805D953C = 0x805D953C,
    FLAG_805D9544 = 0x805D9544,
    FLAGS_805D9560 = 0x805D9560,           // bytes, by index
    PENDING_805D9564 = 0x805D9564,         // bytes, by index
    CURRENT_805D956C = 0x805D956C,
    STATE_TOP_805D9554 = 0x805D9554,       // the word count of the stack at 805D5244
    STATE_STACK_805D5244 = 0x805D5244,     // records of 26 words, from + 0xC
    WORD_805D9550 = 0x805D9550,
    BYTE_805D9528 = 0x805D9528,
    WORD_805D9530 = 0x805D9530,
    SINGLE_805D952C = 0x805D952C,
    SINGLE_805D9534 = 0x805D9534,
    SINGLE_805D7B54 = 0x805D7B54,
    SINGLE_805D7B58 = 0x805D7B58,
    SINGLE_805D7B5C = 0x805D7B5C,
    VEC4_802361B8 = 0x802361B8,            // four singles
    VEC5_802361D8 = 0x802361D8,            // five singles
    STAMPS_805D53E4 = 0x805D53E4,          // 12-byte records: key, stamp, size
    STAMPS_END_805D7BC0 = 0x805D7BC0,      // the end of the used records
    STAMPS_LIMIT_805D7BC4 = 0x805D7BC4,
    TOTAL_805D958C = 0x805D958C,
    PEAK_805D9590 = 0x805D9590,
    BYTE_805D9594 = 0x805D9594,
    SIZE_805D9598 = 0x805D9598,
    LIST_805D95B8 = 0x805D95B8,
    PTR_805D938C = 0x805D938C,
    SINGLE_805D93DC = 0x805D93DC,
    SINGLE_805D93E0 = 0x805D93E0,
    RECORD_80517F6C = 0x80517F6C,
    GUARD_805D962C = 0x805D962C,
    COUNT_805D9628 = 0x805D9628,
    MARKED_803B4528 = 0x803B4528,          // up to 50 words
    ENTRIES_805D1160 = 0x805D1160,         // 60 entries of 0x50 bytes (the fade's)
    TABLE_805D2B04 = 0x805D2B04,           // words, by index
    RECORDS_803E7C0C = 0x803E7C0C,         // 0x70-byte records
    QUEUE_805CA7B8 = 0x805CA7B8,
    SEMAPHORE_805CBE58 = 0x805CBE58,
    RUN_805D9518 = 0x805D9518,
    RUN_805D9504 = 0x805D9504,

    // Constants in .sdata2 (r2 - n).
    ONE_805DBC98 = 0x805DBC98,             // 1.0
    ZERO_805DBC9C = 0x805DBC9C,            // 0.0
    MINUS_ONE_805DBCA0 = 0x805DBCA0,       // -1.0
    K255_805DBCA4 = 0x805DBCA4,            // 255.0
    FIVE_805DBCF8 = 0x805DBCF8,            // 5.0
    K018_805DBCFC = 0x805DBCFC,            // 0.18
    SINGLE_805D7B60 = 0x805D7B60,
};

// The doubles 4330000000000000 and 4330000080000000 (.sdata2 805DBCA8, 805DBCD0), by
// their bits: the usual integer-to-float magic.
static const uint64_t MAGIC_U = 0x4330000000000000ull;
static const uint64_t MAGIC_S = 0x4330000080000000ull;

// ---------------------------------------------------------------------------------
// Helpers

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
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
    return double_from_bits(wide);
}

static double load_single(uint32_t addr) { return single_from_bits(g_read32(addr)); }

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

// fctiwz as the reference does it. As fctiwz_bits in calls_r11l.c.
static uint64_t fctiwz_bits(double value) {
    uint32_t result;
    double t = trunc(value);
    if (isnan(value))
        result = 0x80000000u;
    else if (t >= 2147483648.0)
        result = 0x7FFFFFFFu;
    else if (t < -2147483648.0)
        result = 0x80000000u;
    else
        result = (uint32_t)(int32_t)t;
    return 0xFFF8000000000000ull | result | ((result == 0 && signbit(value)) ? 0x100000000ull : 0);
}

// The double whose high word is hi and low word lo (an lfd of two words just stored).
static double double_of_words(uint32_t hi, uint32_t lo) {
    return double_from_bits(((uint64_t)hi << 32) | lo);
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

// The low byte of r3 after a call that returns a bool.
static int result_byte(void) { return (g_gpr(3) & 0xFF) != 0; }

// ---------------------------------------------------------------------------------
// 801685C4 (): w = the word at (the word at 805D9328) + 0x5A670; when not 0: 80139920
// (r3 = that block + 0x60000), then for each record of the list that starts at the
// word at w + 0x52850 and goes on through the word at +0x9C: the block's word +4 = the
// record's +0xC, 805D8B28 = its +4, and when its word +0 is 1: the block's word +8 = its
// +8, 8014181C (its +0x10) when that differs from the last one passed (starting at 1)
// and is not 0, and 8016867C (its +8); then 80168574. The block pointer is read again
// at each use. r3: as the last callee leaves it, or the block + 0x60000 when w is 0.
// Caller: 8016D248 (in 8016D23C). Frame 0x10: r31 at sp - 4 (w, then the record),
// r30 at sp - 8 (the last value passed). Time: 10, then 7 when w is 0; else 1 + call,
// 4; per check 2; per record 8, then 1 + 1 when its word is not 1, else 6, 2 more when
// +0x10 is not the last, 2 + call when it is also not 0, 2 + call, 1; 1 + call, 7.
// The loop's calls name their bl.
void WalkRecords_801685C4(void) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_charge(10);
    uint32_t block = g_read32(WORLD_805D9328) + 0x60000u;
    g_set_gpr(3, block);
    uint32_t w = g_read32(block - 0x5990);
    g_set_gpr(31, w);
    if (w != 0) {
        g_charge(1);
        g_call(CALL_80139920);
        g_charge(4);
        g_set_gpr(3, w + 0x50000u);
        uint32_t last = 1;
        g_set_gpr(30, last);
        uint32_t rec = g_read32(w + 0x52850);
        g_set_gpr(31, rec);
        for (;;) {
            g_charge(2);
            if (rec == 0) break;
            g_charge(8);
            uint32_t v = g_read32(rec + 0xC);
            uint32_t b = g_read32(WORLD_805D9328);
            g_set_gpr(3, b);
            g_write32(b + 4, v);
            g_write32(WORD_805D8B28, g_read32(rec + 4));
            if ((int32_t)g_read32(rec) == 1) {
                g_charge(6);
                v = g_read32(rec + 8);
                b = g_read32(WORLD_805D9328);
                g_write32(b + 8, v);
                uint32_t x = g_read32(rec + 0x10);
                g_set_gpr(3, x);
                if (last != x) {
                    g_charge(2);
                    if (x != 0) {
                        g_charge(2);
                        last = x;
                        g_set_gpr(30, last);
                        g_call_from(CALL_8014181C, 0x80168648);
                    }
                }
                g_charge(2);
                g_set_gpr(3, g_read32(rec + 8));
                g_call_from(CALL_8016867C, 0x80168650);
            } else {
                g_charge(1);
            }
            g_charge(1);
            rec = g_read32(rec + 0x9C);
            g_set_gpr(31, rec);
        }
        g_charge(1);
        g_call(CALL_80168574);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80168E60 (): one step of a fade over the 60 entries of 0x50 bytes at 805D1160, run
// when the byte at 805D9538 is 0 or the word at 805D763C is not 0 (otherwise nothing): the
// byte is cleared; for each entry, when its counter +0x40 is below its length +0x3C
// (unsigned), the counter goes up by one and the byte +0x4C = 255 * (length - counter)
// / length (fmuls, fdivs, fctiwz; the two words of each conversion at frame + 8..0x14,
// the result's at frame + 0x18), then 800171D8 () and, when its result modulo 10
// (signed) is above 5, the word +0x44 goes up by one; otherwise, with the word at
// 805D763C not 0 and the 60-based count r29 below (the word at 805D94C4) * 60 / 200, or
// with the word at 805D953C not 0, 80168D88 (the entry's index), else r29 goes down by
// one. When r29, which starts at 60, ends at 0, the byte at 805D9538 = 1. r3 is left
// as the original leaves it (declared INT). Float registers: on each entry that steps,
// f2 = 4330000000000000 (lfd, first half), f3 = 255.0 (lfs), f1 = the product (fmuls),
// f0 = the fctiwz result (first half) over the quotient (second half), before
// 800171D8; then as the callees leave them. Caller: 80169628 (in 80169614). Frame 0x30:
// r31 (the entry), r30 (its index), r29 (the count) at sp - 4, - 8, - 0xC. Time: 10;
// 3 more when the byte is not 0, then 8 when the word is 0; else 5; per entry 4,
// then 39 + call, 16, and 4 when above 5; or 3, 16 when 805D763C is not 0, 3 unless
// below, 2 + call, 1, or 1; then 4; at the end 2, and 2 when r29 is 0; 8.
// The loop's calls name their bl.
void FadeStep_80168E60(void) {
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    uint32_t r3 = g_gpr(3);
    save_reg(31, frame + 0x2C);
    save_reg(30, frame + 0x28);
    save_reg(29, frame + 0x24);
    int32_t count = 60;
    g_set_gpr(29, (uint32_t)count);
    g_charge(10);
    int run = 1;
    if (g_read8(FADE_DONE_805D9538) != 0) {
        g_charge(3);
        if ((int32_t)g_read32(FLAG_805D763C) == 0) run = 0;
    }
    if (run) {
        g_charge(5);
        g_write8(FADE_DONE_805D9538, 0);
        uint32_t e = ENTRIES_805D1160;
        int32_t i = 0;
        g_set_gpr(31, e);
        g_set_gpr(30, 0);
        for (;;) {
            g_charge(4);
            r3 = g_read32(e + 0x40);
            uint32_t length = g_read32(e + 0x3C);
            if (r3 < length) {
                g_charge(39);
                r3 = r3 + 1;
                g_write32(e + 0x40, r3);
                double magic = double_from_bits(MAGIC_U);
                g_set_fpr(2, magic);
                uint32_t len = g_read32(e + 0x3C);
                uint32_t cnt = g_read32(e + 0x40);
                g_write32(frame + 8, 0x43300000u);
                uint32_t left = len - cnt;
                double k = load_single(K255_805DBCA4);
                g_set_fpr_single(3, k);
                g_write32(frame + 0xC, left);
                g_write32(frame + 0x14, len);
                double f1 = g_single(double_of_words(0x43300000u, left) - magic);
                g_write32(frame + 0x10, 0x43300000u);
                f1 = g_single(k * f1);
                g_set_fpr_single(1, f1);
                double f0 = g_single(double_of_words(0x43300000u, len) - magic);
                f0 = g_single(f1 / f0);
                g_set_fpr_single(0, f0);
                uint64_t bits = fctiwz_bits(f0);
                g_set_fpr(0, double_from_bits(bits));
                g_write32(frame + 0x18, (uint32_t)(bits >> 32));
                g_write32(frame + 0x1C, (uint32_t)bits);
                g_write8(e + 0x4C, (uint8_t)g_read32(frame + 0x1C));
                g_set_gpr(4, len);
                g_set_gpr(3, left);
                g_call_from(RANDOM_800171D8, 0x80168F10);
                r3 = g_gpr(3);
                g_charge(16);
                int32_t mod = (int32_t)r3 % 10;
                if (mod > 5) {
                    g_charge(4);
                    r3 = g_read32(e + 0x44);
                    g_write32(e + 0x44, r3 + 1);
                }
            } else {
                g_charge(3);
                int call = 0;
                int check953c = 1;
                if ((int32_t)g_read32(FLAG_805D763C) != 0) {
                    g_charge(16);
                    int32_t scaled = (int32_t)(g_read32(WORD_805D94C4) * 60u);
                    int32_t limit = scaled / 200;
                    r3 = (uint32_t)scaled >> 31;  // the division's sign correction (80168F70)
                    if (count < limit) {
                        call = 1;
                        check953c = 0;
                    }
                }
                if (check953c) {
                    g_charge(3);
                    if ((int32_t)g_read32(FLAG_805D953C) != 0) call = 1;
                }
                if (call) {
                    g_charge(2);
                    g_set_gpr(3, (uint32_t)i);
                    g_call_from(CALL_80168D88, 0x80168F90);
                    r3 = g_gpr(3);
                    g_charge(1);
                } else {
                    g_charge(1);
                    count--;
                    g_set_gpr(29, (uint32_t)count);
                }
            }
            g_charge(4);
            i++;
            e += 0x50;
            g_set_gpr(30, (uint32_t)i);
            g_set_gpr(31, e);
            if (i >= 60) break;
        }
        g_charge(2);
        if (count == 0) {
            g_charge(2);
            g_write8(FADE_DONE_805D9538, 1);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 80169614 (): FadeStep_80168E60 (); then, when the byte at 805D9538 is 0, for each of
// the 60 entries of 0x50 bytes at 805D1160: its word +0x24 = its +0x44 rounded up to
// even (signed remainder), +0x28 = its +0x48, 801693B4 (the entry, r4 = its +0x44),
// 800B7C40 (), and when the word at 805D9544 is 0 and the entry's +0x40 is above 2
// (unsigned), 80168FD8 (the entry, its index). r3 as the last callee leaves it.
// Caller: 8017190C (in 80171878). Frame 0x10: r31 (the entry) and r30 (its index) at
// sp - 4, - 8. Time: 6 + call, 3, then 7 when the byte is not 0; else 3; per entry 6,
// 2, 4 + call, 1 + call, 3, 3 when 805D9544 is 0, 3 + call when above 2, 4; 7.
// The loop's calls name their bl.
void FadeEntries_80169614(void) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_charge(6);
    g_call(FADE_STEP_80168E60);
    g_charge(3);
    if (g_read8(FADE_DONE_805D9538) == 0) {
        g_charge(3);
        uint32_t e = ENTRIES_805D1160;
        int32_t i = 0;
        g_set_gpr(30, 0);
        g_set_gpr(31, e);
        do {
            g_charge(6);
            uint32_t v = g_read32(e + 0x44);
            g_set_gpr(4, v);
            g_set_gpr(3, v >> 31);
            int32_t rem = (int32_t)v % 2;
            g_charge(2);
            g_write32(e + 0x24, rem == 0 ? v : v + 1);
            g_charge(4);
            g_write32(e + 0x28, g_read32(e + 0x48));
            g_set_gpr(3, e);
            g_call_from(CALL_801693B4, 0x80169678);
            g_charge(1);
            g_call_from(CALL_800B7C40, 0x8016967C);
            g_charge(3);
            if ((int32_t)g_read32(FLAG_805D9544) == 0) {
                g_charge(3);
                if (g_read32(e + 0x40) > 2) {
                    g_charge(3);
                    g_set_gpr(3, e);
                    g_set_gpr(4, (uint32_t)i);
                    g_call_from(CALL_80168FD8, 0x801696A0);
                }
            }
            g_charge(4);
            i++;
            e += 0x50;
            g_set_gpr(30, (uint32_t)i);
            g_set_gpr(31, e);
        } while (i < 60);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80169960 (i) -> 805D9560: when the byte at 805D9564 + i is not 0, clears it; the
// current record (805D956C) = 805D2460 + i * 0x3C, its words +0x24 and +0x28 = 0 (the
// pointer read again for each); 8016959C (it, width, height: the halves +4 and +6 of
// the record at 805D9400), 801693B4 (it, read again), 800B7C40 (); then the byte at
// 805D9560 + i = 1 when the word at 805D9544 is 0, else 0. When the byte was 0 the byte
// at 805D9560 + i = 0. Caller: 80171908 (in 80171878). Frame 0x10: r31 at sp - 4 (= i).
// Time: 9; 3 then 6 when the byte is 0; else 17 + call, 2 + call, 1 + call, 3, 4, 6.
void ShowEntry_80169960(void) {
    uint32_t i = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, i);
    g_set_gpr(6, PENDING_805D9564);
    g_charge(9);
    uint8_t flag = 0;
    if (g_read8(PENDING_805D9564 + i) != 0) {
        g_charge(17);
        g_write8(PENDING_805D9564 + i, 0);
        uint32_t rec = 0x805D2460u + i * 0x3Cu;
        g_write32(CURRENT_805D956C, rec);
        g_write32(rec + 0x24, 0);
        g_write32(g_read32(CURRENT_805D956C) + 0x28, 0);
        uint32_t screen = g_read32(SCREEN_805D9400);
        g_set_gpr(3, g_read32(CURRENT_805D956C));
        g_set_gpr(4, g_read16(screen + 4));
        g_set_gpr(5, g_read16(screen + 6));
        g_call(CALL_8016959C);
        g_charge(2);
        g_set_gpr(3, g_read32(CURRENT_805D956C));
        g_call(CALL_801693B4);
        g_charge(1);
        g_call(CALL_800B7C40);
        g_charge(3);
        flag = (int32_t)g_read32(FLAG_805D9544) == 0 ? 1 : 0;
        g_charge(4);
    } else {
        g_charge(3);
    }
    g_write8(FLAGS_805D9560 + i, flag);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(FLAGS_805D9560);
}

// 8016D11C (i, half): by the word at 805D2B04 + 4 * i (i a signed half), 1: 8016BD7C
// (803E7C0C + i * 0x70 + 0xF4, 10); 2: 8016C12C (i, r4 = 805D2B04); 3: 8016BD7C (that
// record, 1); 4: 8016C53C (i, 805D2B04); 5: 8016CC24 (i, 805D2B04); 0xFF, below 1 or
// above 5: nothing. r3 as the callee leaves it, or i made signed when nothing is
// called. Caller: 8017198C (in 80171988). Frame 0x10, no saved register. Time: 10,
// then 5 for 0xFF; 2 + 9 + call for 3; 2 + 1 + 2, then 9 + call for 1, 1 + 1 + call
// for 2, 1 + 1 for below 1; 2 + 1 + 2, then 1 + call for 5, 1 for above 5, 1 + 1 + 1 +
// call for 4; after a call 1 (none after 5); 5.
void ByKind_8016D11C(void) {
    uint32_t sp = enter_frame(0x10);
    int32_t i = (int16_t)(uint16_t)G_ARG(0);
    g_set_gpr(3, (uint32_t)i);
    g_set_gpr(4, TABLE_805D2B04);
    g_charge(10);
    int32_t kind = (int32_t)g_read32(TABLE_805D2B04 + 4u * (uint32_t)i);
    uint32_t rec = RECORDS_803E7C0C + (uint32_t)i * 0x70u + 0xF4u;
    if (kind != 0xFF) {
        g_charge(2);
        if (kind == 3) {
            g_charge(9);
            g_set_gpr(5, (uint32_t)i * 0x70u);
            g_set_gpr(4, 1);
            g_set_gpr(3, rec);
            g_call_from(CALL_8016BD7C, 0x8016D1B0);
            g_charge(1);
        } else if (kind < 3) {
            g_charge(1 + 2);
            if (kind == 1) {
                g_charge(9);
                g_set_gpr(5, (uint32_t)i * 0x70u);
                g_set_gpr(4, 10);
                g_set_gpr(3, rec);
                g_call_from(CALL_8016BD7C, 0x8016D188);
                g_charge(1);
            } else if (kind > 1) {
                g_charge(1 + 1);
                g_call(CALL_8016C12C);
                g_charge(1);
            } else {
                g_charge(1 + 1);
            }
        } else {
            g_charge(1 + 2);
            if (kind == 5) {
                g_charge(1);
                g_call(CALL_8016CC24);
            } else if (kind > 5) {
                g_charge(1);
            } else {
                g_charge(1 + 1 + 1);
                g_call(CALL_8016C53C);
                g_charge(1);
            }
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801720F0 (mode): a small stack of saved states, 26 words a record at 805D5244 (from
// + 0xC; the word count at 805D9554). Mode 0: the count = 0. Mode 1 (push, when the
// count is at most 0x4E): the record at the count gets the four singles at 802361B8,
// the word at 805D9550 as a float (unsigned), the single at 805D952C, the byte at
// 805D9528 as a float (signed), the word at 805D9530 as a float (unsigned), the five
// singles at 802361D8, the singles at 805D7B58, 805D7B5C, 805D7B54 and 805D9534 (at
// +0xC..+0x24, +0x2C..+0x4C, +0x60; +0x28 is not written), and the count goes up by
// 26; no call. Other modes (pop, when the count is at least 26): the count goes down
// by 26 and the record there is put back: the four singles, 805D9550 =
// __cvt_fp2unsigned (its +0x1C), 805D952C, 805D9528 = its +0x24 truncated (fctiwz,
// through frame + 0x18), 805D9530 = __cvt_fp2unsigned (its +0x2C), the five singles and
// the other four. What the state is (a camera's or a light's, by the look of it) is a
// guess. r3: 0 for mode 0; the mode when the push is refused; 802361D8 after a push;
// the count when the pop is refused; the second conversion after a pop. Float
// registers: after a push f0..f7 = the singles at 805D9534, 805D7B54, 805D7B5C,
// 805D7B58 and 802361E8, E4, E0, DC (lfs: both halves); after a pop f0..f8 = the
// record's +0x60, +0x4C, +0x48, +0x44, +0x40, +0x3C, +0x38, +0x34, +0x30 (lfs); before
// the first conversion f0..f3 = its +0x18, +0x1C, +0x14, +0x10, before the second
// f0 = the fctiwz result over its +0x24, f1 = its +0x2C, f2 = its +0x20. Caller: 800D40D4
// (in 800D1538). Frame 0x30: r31 at sp - 4 (the record, on a pop); a push writes its
// three conversions' words at frame + 8..0x1C. Time: 6; mode 0: 3; mode 1: 2, 3, then
// 61 unless refused; else 2, 3, then 17 + call, 10 + call, 20 unless refused; 6.
void SaveRestoreState_801720F0(void) {
    uint32_t mode = G_ARG(0);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    uint32_t r3 = mode;
    g_charge(6);
    if (mode == 0) {
        g_charge(3);
        g_write32(STATE_TOP_805D9554, 0);
    } else if (g_charge(2), mode == 1) {
        g_charge(3);
        uint32_t top = g_read32(STATE_TOP_805D9554);
        if (top <= 0x4E) {
            g_charge(61);
            uint32_t v = VEC4_802361B8, v5 = VEC5_802361D8;
            uint32_t r8 = STATE_STACK_805D5244 + top * 4;
            uint32_t w9550 = g_read32(WORD_805D9550);
            uint32_t s0 = g_read32(v), s1 = g_read32(v + 4);
            g_write32(r8 + 0xC, s0);
            int32_t b = (int8_t)g_read8(BYTE_805D9528);
            g_write32(frame + 0xC, w9550);
            uint32_t s2 = g_read32(v + 8);
            g_write32(r8 + 0x10, s1);
            uint32_t w9530 = g_read32(WORD_805D9530);
            g_write32(frame + 8, 0x43300000u);
            g_write32(r8 + 0x14, s2);
            uint32_t s3 = g_read32(v + 0xC);
            double magic = double_from_bits(MAGIC_U);
            float f_w9550 = g_single(double_of_words(0x43300000u, w9550) - magic);
            g_write32(frame + 0x14, (uint32_t)b ^ 0x80000000u);
            g_write32(frame + 0x10, 0x43300000u);
            uint32_t s952c = g_read32(SINGLE_805D952C);
            g_write32(r8 + 0x18, s3);
            g_write32(r8 + 0x1C, float_bits(f_w9550));
            float f_b = g_single(double_of_words(0x43300000u, (uint32_t)b ^ 0x80000000u) -
                                 double_from_bits(MAGIC_S));
            uint32_t t0 = g_read32(v5);
            g_write32(r8 + 0x20, s952c);
            uint32_t t1 = g_read32(v5 + 4);
            g_write32(r8 + 0x24, float_bits(f_b));
            uint32_t t2 = g_read32(v5 + 8);
            g_write32(frame + 0x1C, w9530);
            uint32_t t3 = g_read32(v5 + 0xC);
            g_write32(frame + 0x18, 0x43300000u);
            uint32_t s7b58 = g_read32(SINGLE_805D7B58);
            uint32_t s7b5c = g_read32(SINGLE_805D7B5C);
            float f_w9530 = g_single(double_of_words(0x43300000u, w9530) - magic);
            uint32_t t4 = g_read32(v5 + 0x10);
            g_write32(STATE_TOP_805D9554, top + 0x1A);
            g_write32(r8 + 0x2C, float_bits(f_w9530));
            uint32_t s7b54 = g_read32(SINGLE_805D7B54);
            g_write32(r8 + 0x30, t0);
            uint32_t s9534 = g_read32(SINGLE_805D9534);
            g_write32(r8 + 0x34, t1);
            g_write32(r8 + 0x38, t2);
            g_write32(r8 + 0x3C, t3);
            g_write32(r8 + 0x40, t4);
            g_write32(r8 + 0x44, s7b58);
            g_write32(r8 + 0x48, s7b5c);
            g_write32(r8 + 0x4C, s7b54);
            g_write32(r8 + 0x60, s9534);
            g_set_fpr_single(0, single_from_bits(s9534));
            g_set_fpr_single(1, single_from_bits(s7b54));
            g_set_fpr_single(2, single_from_bits(s7b5c));
            g_set_fpr_single(3, single_from_bits(s7b58));
            g_set_fpr_single(4, single_from_bits(t4));
            g_set_fpr_single(5, single_from_bits(t3));
            g_set_fpr_single(6, single_from_bits(t2));
            g_set_fpr_single(7, single_from_bits(t1));
            r3 = 0x802361D8u;  // lfsu at 801721B0 leaves the address in r3
        }
    } else {
        g_charge(3);
        uint32_t top = g_read32(STATE_TOP_805D9554);
        r3 = top;
        if (top >= 0x1A) {
            g_charge(17);
            uint32_t idx = top - 0x1A;
            g_write32(STATE_TOP_805D9554, idx);
            uint32_t rec = STATE_STACK_805D5244 + idx * 4;
            g_set_gpr(31, rec);
            uint32_t a = g_read32(rec + 0xC), b3 = g_read32(rec + 0x10);
            g_write32(VEC4_802361B8, a);
            uint32_t b2 = g_read32(rec + 0x14), b0 = g_read32(rec + 0x18);
            uint32_t b1 = g_read32(rec + 0x1C);
            g_write32(VEC4_802361B8 + 4, b3);
            g_write32(VEC4_802361B8 + 8, b2);
            g_write32(VEC4_802361B8 + 0xC, b0);
            g_set_fpr_single(3, single_from_bits(b3));
            g_set_fpr_single(2, single_from_bits(b2));
            g_set_fpr_single(0, single_from_bits(b0));
            g_set_fpr_single(1, single_from_bits(b1));
            g_set_gpr(3, VEC4_802361B8);
            g_set_gpr(4, 0x805D0000u);
            g_set_gpr(5, idx * 4);
            g_set_gpr(6, idx);
            g_call(CVT_FP2UNSIGNED_8001E44C);
            g_charge(10);
            uint32_t c0 = g_read32(rec + 0x24), c2 = g_read32(rec + 0x20);
            double x = single_from_bits(c0);
            g_set_fpr_single(0, x);
            g_set_fpr_single(2, single_from_bits(c2));
            uint64_t bits = fctiwz_bits(x);
            g_set_fpr(0, double_from_bits(bits));
            g_write32(WORD_805D9550, g_gpr(3));
            uint32_t c1 = g_read32(rec + 0x2C);
            g_set_fpr_single(1, single_from_bits(c1));
            g_write32(SINGLE_805D952C, c2);
            g_write32(frame + 0x18, (uint32_t)(bits >> 32));
            g_write32(frame + 0x1C, (uint32_t)bits);
            g_write8(BYTE_805D9528, (uint8_t)g_read32(frame + 0x1C));
            g_call(CVT_FP2UNSIGNED_8001E44C);
            g_charge(20);
            r3 = g_gpr(3);
            uint32_t d8 = g_read32(rec + 0x30), d3 = g_read32(rec + 0x44);
            uint32_t d2 = g_read32(rec + 0x48), d1 = g_read32(rec + 0x4C);
            uint32_t d0 = g_read32(rec + 0x60), d7 = g_read32(rec + 0x34);
            g_write32(VEC5_802361D8, d8);
            uint32_t d6 = g_read32(rec + 0x38), d5 = g_read32(rec + 0x3C);
            uint32_t d4 = g_read32(rec + 0x40);
            g_write32(WORD_805D9530, r3);
            g_write32(VEC5_802361D8 + 4, d7);
            g_write32(VEC5_802361D8 + 8, d6);
            g_write32(VEC5_802361D8 + 0xC, d5);
            g_write32(VEC5_802361D8 + 0x10, d4);
            g_write32(SINGLE_805D7B58, d3);
            g_write32(SINGLE_805D7B5C, d2);
            g_write32(SINGLE_805D7B54, d1);
            g_write32(SINGLE_805D9534, d0);
            g_set_fpr_single(0, single_from_bits(d0));
            g_set_fpr_single(1, single_from_bits(d1));
            g_set_fpr_single(2, single_from_bits(d2));
            g_set_fpr_single(3, single_from_bits(d3));
            g_set_fpr_single(4, single_from_bits(d4));
            g_set_fpr_single(5, single_from_bits(d5));
            g_set_fpr_single(6, single_from_bits(d6));
            g_set_fpr_single(7, single_from_bits(d7));
            g_set_fpr_single(8, single_from_bits(d8));
            g_set_gpr(4, VEC5_802361D8);
        }
    }
    g_charge(6);
    load_reg(31, frame + 0x2C);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 80174F7C (all) -> 805D53E4: goes over the 12-byte records from 805D53E4 to the word
// at 805D7BC0 (read again at each step): a record whose key +0 is not 0 is dropped when
// `all` (its low byte) is not 0, or when 80053A74 () is above its stamp +4 plus 0x20
// (unsigned): 80174EC8 (its key), the total at 805D958C goes down by its size +8, and
// the record is cleared (80003100 (record, 0, 12)). Then the end word moves down over
// cleared records at the end (key 0), down to 805D53E4. By its shape a cache that
// drops old entries: a guess. Callers: 80035E54, 8005B03C, 80154AC4, 80169460.
// Frame 0x10: r31 (all) and r30 (the record) at sp - 4, - 8. Time: 10; per check 3;
// per record 3, then 1 when its key is 0; else 2, 1 + call and 4 (then 1 when kept)
// when all is 0; 2 + call, 8 + call, 1; then 3; per step down 3 + 3 + 3; at the end 3,
// or 3 + 3; 7. The loop's calls name their bl.
void DropOldRecords_80174F7C(void) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    uint32_t all = G_ARG(0) & 0xFF;
    g_set_gpr(31, all);
    save_reg(30, frame + 8);
    uint32_t rec = STAMPS_805D53E4;
    g_set_gpr(30, rec);
    g_charge(10);
    for (;;) {
        g_charge(3);
        if (rec >= g_read32(STAMPS_END_805D7BC0)) break;
        g_charge(3);
        if (g_read32(rec) != 0) {
            g_charge(2);
            int drop = 1;
            if (all == 0) {
                g_charge(1);
                g_call_from(CALL_80053A74, 0x80174FB8);
                g_charge(4);
                uint32_t now = g_gpr(3);
                uint32_t stamp = g_read32(rec + 4);
                g_set_gpr(4, stamp);
                if (stamp + 0x20 >= now) drop = 0;
            }
            if (drop) {
                g_charge(2);
                g_set_gpr(3, g_read32(rec));
                g_call_from(CALL_80174EC8, 0x80174FD0);
                g_charge(8);
                uint32_t size = g_read32(rec + 8);
                g_set_gpr(6, size);
                g_set_gpr(3, rec);
                uint32_t total = g_read32(TOTAL_805D958C);
                g_set_gpr(4, 0);
                g_set_gpr(5, 0xC);
                g_write32(TOTAL_805D958C, total - size);
                g_call_from(MEMSET_80003100, 0x80174FF0);
            }
        }
        g_charge(1);
        rec += 0xC;
        g_set_gpr(30, rec);
    }
    g_charge(3);
    for (;;) {
        g_charge(3);
        uint32_t end = g_read32(STAMPS_END_805D7BC0);
        g_set_gpr(4, end);
        if (end <= STAMPS_805D53E4) break;
        g_charge(3);
        if (g_read32(end - 0xC) != 0) break;
        g_charge(3);
        end = g_read32(STAMPS_END_805D7BC0);
        g_set_gpr(4, end);
        g_write32(STAMPS_END_805D7BC0, end - 0xC);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(STAMPS_805D53E4);
}

// 8017504C (a, key): the byte at 805D9594 = 0; when 8005E99C (a, key) is 0 (low byte):
// looks for the record of `key` among the 12-byte records from 805D53E4 to the word at
// 805D7BC0 (as many as (end + 11 - start) / 12, counted down; the first free one, key
// 0, is kept): found, its stamp +4 = 80053A74 () and that is all. Not found: with no
// free record, one more at the end when the end is below 805D6BE4 (the end word goes
// up by 12). With a record, and the total at 805D958C below the word at 805D7BC4:
// when 8013A78C (the word at key) is not 0, the record = key, 80053A74 (), 0; else the
// size word at 805D9598 = 0, 80174B7C (a, key), and when that size is then not 0, the
// record = key, 80053A74 (), size, and the total goes up by the size; the peak at
// 805D9590 = the total when above it. By its shape it loads `key` into a cache and
// stamps it: a guess. r3 as the original leaves it (declared INT). Caller: 80142614
// (in 801425AC). Frame 0x20: r31 (the record), r30 (key), r29 (a), r28 (the cursor)
// at sp - 4 .. - 0x10. Time: 13 + call, 2, then 9 when not 0; 51; per record 3, then
// 1 + call, 2 when found; else 2, 2 when no record yet, 1 when free, 2; after the
// search 2, then 5 and 4 when added at the end; 2; 4; 2 + call, 2, then 4 + call, 2;
// or 5 + call, 3, 4 + call, 5 when the size is not 0; 4, 1 when above; 9. The three
// calls of 80053A74 name their bl.
void TouchRecord_8017504C(void) {
    uint32_t a = G_ARG(0), key = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    uint32_t r31 = 0;
    g_set_gpr(31, 0);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, key);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, a);
    save_reg(28, frame + 0x10);
    g_charge(13);
    g_write8(BYTE_805D9594, 0);
    g_call(CALL_8005E99C);
    uint32_t r3 = g_gpr(3);
    g_charge(2);
    if ((r3 & 0xFF) == 0) {
        g_charge(51);
        uint32_t end = g_read32(STAMPS_END_805D7BC0);
        uint32_t cur = STAMPS_805D53E4;
        uint32_t ctr = (end + 0xB - cur) / 0xC;
        r3 = ctr;
        g_set_gpr(3, r3);
        g_set_gpr(4, cur);
        g_set_gpr(5, end);
        g_set_gpr(28, cur);
        int done = 0;
        if (cur < end) {
            do {
                g_charge(3);
                uint32_t k = g_read32(cur);
                if (k == key) {
                    g_charge(1);
                    g_call_from(CALL_80053A74, 0x801750C0);
                    r3 = g_gpr(3);
                    g_charge(2);
                    g_write32(cur + 4, r3);
                    done = 1;
                    break;
                }
                g_charge(2);
                if (r31 == 0) {
                    g_charge(2);
                    if (k == 0) {
                        g_charge(1);
                        r31 = cur;
                        g_set_gpr(31, r31);
                    }
                }
                g_charge(2);
                cur += 0xC;
                g_set_gpr(28, cur);
            } while (--ctr != 0);
        }
        if (!done) {
            g_charge(2);
            if (r31 == 0) {
                g_charge(5);
                r3 = STAMPS_805D53E4;
                if (end < STAMPS_805D53E4 + 0x1800) {
                    g_charge(4);
                    r3 = g_read32(STAMPS_END_805D7BC0);
                    r31 = end;
                    g_set_gpr(31, r31);
                    g_write32(STAMPS_END_805D7BC0, r3 + 0xC);
                }
                g_set_gpr(3, r3);
            }
            g_charge(2);
            if (r31 != 0) {
                g_charge(4);
                r3 = g_read32(TOTAL_805D958C);
                if (r3 < g_read32(STAMPS_LIMIT_805D7BC4)) {
                    g_charge(2);
                    g_set_gpr(3, g_read32(key));
                    g_call(CALL_8013A78C);
                    g_charge(2);
                    if (g_gpr(3) != 0) {
                        g_charge(4);
                        g_write32(r31, key);
                        g_write32(r31 + 8, 0);
                        g_call_from(CALL_80053A74, 0x80175148);
                        r3 = g_gpr(3);
                        g_charge(2);
                        g_write32(r31 + 4, r3);
                    } else {
                        g_charge(5);
                        g_write32(SIZE_805D9598, 0);
                        g_set_gpr(3, a);
                        g_set_gpr(4, key);
                        g_call(CALL_80174B7C);
                        g_charge(3);
                        if ((int32_t)g_read32(SIZE_805D9598) != 0) {
                            g_charge(4);
                            g_write32(r31, key);
                            g_write32(r31 + 8, g_read32(SIZE_805D9598));
                            g_call_from(CALL_80053A74, 0x80175180);
                            g_charge(5);
                            g_write32(r31 + 4, g_gpr(3));
                            uint32_t t = g_read32(TOTAL_805D958C);
                            g_write32(TOTAL_805D958C, t + g_read32(SIZE_805D9598));
                        }
                        g_charge(4);
                        r3 = g_read32(TOTAL_805D958C);
                        if (r3 > g_read32(PEAK_805D9590)) {
                            g_charge(1);
                            g_write32(PEAK_805D9590, r3);
                        }
                    }
                }
            }
        }
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 8017929C (p, h) -> p: when p is not 0: 8006D160 (&word, 1) for each of the words at
// p + 0, + 4, + 0x108, + 0x10C that is not 0; 80010688 (the word at p + 0x114) when
// not 0; and FREE_80010508 (p) when h (a signed half) is above 0. By its shape a
// destructor that may free its object: a guess. Caller: 8017B4C4 (in 8017B494).
// Frame 0x10: r31 (h) and r30 (p) at sp - 4, - 8. Time: 8, then 8 when p is 0; else
// 3 (+ 2 + call), 3 (+ 3 + call), 3 (+ 3 + call), 3 (+ 3 + call), 3 (+ 1 + call),
// 2 (+ 2 + call), 8. The four calls of 8006D160 name their bl.
void Destroy_8017929C(void) {
    uint32_t p = G_ARG(0), h = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, h);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(8);
    if (p != 0) {
        g_charge(3);
        if (g_read32(p) != 0) {
            g_charge(2);
            g_set_gpr(4, 1);
            g_call_from(CALL_8006D160, 0x801792CC);
        }
        g_charge(3);
        if (g_read32(p + 4) != 0) {
            g_charge(3);
            g_set_gpr(3, p + 4);
            g_set_gpr(4, 1);
            g_call_from(CALL_8006D160, 0x801792E4);
        }
        g_charge(3);
        if (g_read32(p + 0x108) != 0) {
            g_charge(3);
            g_set_gpr(3, p + 0x108);
            g_set_gpr(4, 1);
            g_call_from(CALL_8006D160, 0x801792FC);
        }
        g_charge(3);
        if (g_read32(p + 0x10C) != 0) {
            g_charge(3);
            g_set_gpr(3, p + 0x10C);
            g_set_gpr(4, 1);
            g_call_from(CALL_8006D160, 0x80179314);
        }
        g_charge(3);
        uint32_t q = g_read32(p + 0x114);
        g_set_gpr(3, q);
        if (q != 0) {
            g_charge(1);
            g_call(CALL_80010688);
        }
        g_charge(2);
        if ((int16_t)(uint16_t)h > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(FREE_80010508);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 8018584C (a, b, c): the first time (the guard byte at 805D962C, signed, is 0) the
// count at 805D9628 = 0 and the guard = 1. When 80185804 (a, b, c) is not 0, returns
// it. Otherwise x = 80191A3C (the word at a + 4); 80190834 (x, the words at a, a + 4, b,
// c); when 80185BDC (x) is 0 (low byte): 80190B20 (x), 80191ABC (x), returns 0; else
// 801906AC (x, a + 0xC), the count goes up by one, returns x. Callers: 80185734 (in
// 80185718), 8018F2D4 (in 8018F17C). Frame 0x20: r31 (x), r30 (c), r29 (b), r28 (a) at
// sp - 4 .. - 0x10. Time: 13, 4 the first time, 4 + call, 2, then 1 when not 0; else
// 2 + call, 6 + call, 2 + call, 2, then 2 + call, 2 + call, 2; or 3 + call, 4; 9.
void Create_8018584C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, c);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, b);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, a);
    g_charge(13);
    if ((int8_t)g_read8(GUARD_805D962C) == 0) {
        g_charge(4);
        g_set_gpr(3, 0);
        g_write32(COUNT_805D9628, 0);
        g_write8(GUARD_805D962C, 1);
    }
    g_charge(4);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(5, c);
    g_call(CALL_80185804);
    g_charge(2);
    uint32_t r3 = g_gpr(3);
    if (r3 != 0) {
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(a + 4));
        g_call(CALL_80191A3C);
        g_charge(6);
        uint32_t x = g_gpr(3);
        g_set_gpr(4, g_read32(a));
        g_set_gpr(31, x);
        g_set_gpr(5, g_read32(a + 4));
        g_set_gpr(6, b);
        g_set_gpr(7, c);
        g_call(CALL_80190834);
        g_charge(2);
        g_set_gpr(3, x);
        g_call(CALL_80185BDC);
        g_charge(2);
        if (!result_byte()) {
            g_charge(2);
            g_set_gpr(3, x);
            g_call(CALL_80190B20);
            g_charge(2);
            g_set_gpr(3, x);
            g_call(CALL_80191ABC);
            g_charge(2);
            r3 = 0;
        } else {
            g_charge(3);
            g_set_gpr(3, x);
            g_set_gpr(4, a + 0xC);
            g_call(CALL_801906AC);
            g_charge(4);
            uint32_t n = g_read32(COUNT_805D9628);
            g_set_gpr(4, n);
            g_write32(COUNT_805D9628, n + 1);
            r3 = x;
        }
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 80186564 (a, b) -> 1 or 0: b is kept at frame + 8; n = 801864D8 (a, b); when not 0:
// 80187864 (frame + 0xC, a, frame + 8), 80187890 (frame + 0x10, a, frame + 0xC),
// 8019D71C (), 8019C190 (its result, the word at n + 8), 80187A58 (n, 1), returns 1;
// else 0. Caller: 8018E188 (in 8018E16C). Frame 0x30: r31 (the result), r30 (n), r29
// (a) at sp - 4 .. - 0xC, b at frame + 8, the callees' words at frame + 0xC, + 0x10.
// Time: 10 + call, 2, then 4 + call, 4 + call, 1 + call, 2 + call, 3 + call, 1; 9.
void UseIfFound_80186564(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, 0);
    save_reg(30, frame + 0x28);
    save_reg(29, frame + 0x24);
    g_set_gpr(29, a);
    g_write32(frame + 8, b);
    g_charge(10);
    g_call(CALL_801864D8);
    g_charge(2);
    uint32_t n = g_gpr(3);
    g_set_gpr(30, n);
    uint32_t result = 0;
    if (n != 0) {
        g_charge(4);
        g_set_gpr(4, a);
        g_set_gpr(3, frame + 0xC);
        g_set_gpr(5, frame + 8);
        g_call(CALL_80187864);
        g_charge(4);
        g_set_gpr(4, a);
        g_set_gpr(3, frame + 0x10);
        g_set_gpr(5, frame + 0xC);
        g_call(CALL_80187890);
        g_charge(1);
        g_call(0x8019D71C);
        g_charge(2);
        g_set_gpr(4, g_read32(n + 8));
        g_call(0x8019C190);
        g_charge(3);
        g_set_gpr(3, n);
        g_set_gpr(4, 1);
        g_call(CALL_80187A58);
        g_charge(1);
        result = 1;
        g_set_gpr(31, 1);
    }
    g_charge(9);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 80189F68 (a, b, c): 8018A008 (frame + 8, c, 0), 8018A000 (frame + 8), n = 801DB7E4 (b,
// that result), 80189E74 (b, n + 0x10), 80189C24 (b, n), 80189F34 (a, c). r3 as the last
// callee leaves it. Callers: 80189CF0 (in 80189C54), 8019436C (in 80194338). Frame
// 0x20: r31 (n), r30 (c), r29 (b), r28 (a) at sp - 4 .. - 0x10; the callee's words at
// frame + 8. Time: 14, 2, 4, 4, 3, 3 before the six calls; 9.
void EraseAndCopy_80189F68(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, c);
    g_set_gpr(5, 0);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, b);
    g_set_gpr(4, c);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, a);
    g_set_gpr(3, frame + 8);
    g_charge(14);
    g_call(CALL_8018A008);
    g_charge(2);
    g_set_gpr(3, frame + 8);
    g_call(CALL_8018A000);
    g_charge(4);
    uint32_t r = g_gpr(3);
    g_set_gpr(3, b);
    g_set_gpr(4, r);
    g_call(CALL_801DB7E4);
    g_charge(4);
    uint32_t n = g_gpr(3);
    g_set_gpr(31, n);
    g_set_gpr(3, b);
    g_set_gpr(4, n + 0x10);
    g_call(CALL_80189E74);
    g_charge(3);
    g_set_gpr(3, b);
    g_set_gpr(4, n);
    g_call(CALL_80189C24);
    g_charge(3);
    g_set_gpr(3, a);
    g_set_gpr(4, c);
    g_call(CALL_80189F34);
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 8018B424 (p, h) -> p: when p is not 0: 8018B400 (frame + 8, p); its word copied to
// frame + 0xC; 8018B710 (frame + 0x10, p); its word copied to frame + 0x14; 8018B4E8
// (frame + 0x18, p, frame + 0x14, frame + 0xC); 8018B4C4 (p, the word at p + 4); the
// words at p + 4 and p + 8 = 0; FREE_80010508 (p) when h (a signed half) is above 0. By
// its shape a container's destructor (erase all, then free): a guess. Caller: 80188470
// (in 80188348). Frame 0x30: r31 (h), r30 (p) at sp - 4, - 8; temporaries at frame +
// 8..0x1B. Time: 8, then 8 when p is 0; else 3 + call, 5 + call, 7 + call, 3 + call,
// 5, 2 + call when h is above 0; 8.
void DestroyContainer_8018B424(void) {
    uint32_t p = G_ARG(0), h = G_ARG(1);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, h);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, p);
    g_charge(8);
    if (p != 0) {
        g_charge(3);
        g_set_gpr(4, p);
        g_set_gpr(3, frame + 8);
        g_call(CALL_8018B400);
        g_charge(5);
        uint32_t w = g_read32(frame + 8);
        g_set_gpr(4, p);
        g_set_gpr(3, frame + 0x10);
        g_write32(frame + 0xC, w);
        g_call(CALL_8018B710);
        g_charge(7);
        w = g_read32(frame + 0x10);
        g_set_gpr(4, p);
        g_set_gpr(3, frame + 0x18);
        g_set_gpr(5, frame + 0x14);
        g_write32(frame + 0x14, w);
        g_set_gpr(6, frame + 0xC);
        g_call(CALL_8018B4E8);
        g_charge(3);
        g_set_gpr(4, g_read32(p + 4));
        g_set_gpr(3, p);
        g_call(CALL_8018B4C4);
        g_charge(5);
        g_set_gpr(3, 0);
        g_write32(p + 4, 0);
        g_write32(p + 8, 0);
        if ((int16_t)(uint16_t)h > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(FREE_80010508);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 8018B920 (p, h) -> p: when p is not 0: it = the first of p (8018C3B4 (frame + 0x14),
// 8018CA6C (frame + 0x10, p), 8018C384 (frame + 0x14, frame + 0x10)); while it is not
// the end (8018CA40 (frame + 8, p), 8018764C (frame + 0x14, frame + 8) not 0):
// 8018CBA8 (the word at (8018C360 (frame + 0x14)) + 4) and the step 8018C09C (frame +
// 0xC, frame + 0x14, 0); then 8018CA20 (p), 8018B8CC (p, 0), and 8018CB88 (p) when h
// (a signed half) is above 0. By its shape a list's destructor that destroys its
// elements: a guess. Callers: 8018CD94, 8018CE44, 8018D114. Frame 0x20: r31 (h), r30
// (p) at sp - 4, - 8; the callees' words at frame + 8..0x17. Time: 8, then 8 when p is
// 0; else 2 + call, 3 + call, 3 + call, 1; per element 2 + call, 2 + call, 4 + call;
// per check 3 + call, 3 + call, 2; 2 + call, 3 + call, 2, 2 + call when h is above 0;
// 8. The calls in the loop name their bl.
void DestroyList_8018B920(void) {
    uint32_t p = G_ARG(0), h = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, h);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, p);
    g_charge(8);
    if (p != 0) {
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(CALL_8018C3B4);
        g_charge(3);
        g_set_gpr(4, p);
        g_set_gpr(3, frame + 0x10);
        g_call(CALL_8018CA6C);
        g_charge(3);
        g_set_gpr(3, frame + 0x14);
        g_set_gpr(4, frame + 0x10);
        g_call(CALL_8018C384);
        g_charge(1);
        for (;;) {
            g_charge(3);
            g_set_gpr(4, p);
            g_set_gpr(3, frame + 8);
            g_call_from(CALL_8018CA40, 0x8018B98C);
            g_charge(3);
            g_set_gpr(3, frame + 0x14);
            g_set_gpr(4, frame + 8);
            g_call_from(CALL_8018764C, 0x8018B998);
            g_charge(2);
            if (!result_byte()) break;
            g_charge(2);
            g_set_gpr(3, frame + 0x14);
            g_call_from(CALL_8018C360, 0x8018B968);
            g_charge(2);
            g_set_gpr(3, g_read32(g_gpr(3) + 4));
            g_call_from(CALL_8018CBA8, 0x8018B970);
            g_charge(4);
            g_set_gpr(3, frame + 0xC);
            g_set_gpr(4, frame + 0x14);
            g_set_gpr(5, 0);
            g_call_from(CALL_8018C09C, 0x8018B980);
        }
        g_charge(2);
        g_set_gpr(3, p);
        g_call(CALL_8018CA20);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, 0);
        g_call(CALL_8018B8CC);
        g_charge(2);
        if ((int16_t)(uint16_t)h > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(CALL_8018CB88);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 8018B9E4 (list, a, b, key) -> 1 or 0: key is kept at frame + 8; when 8018CBF8 (list,
// a, b, key) is not 0 (low byte) and the place found for key (8018CAEC (frame + 0x10,
// list, frame + 8)) is not the end (8018CA40 (frame + 0xC, list); 80187678 (frame +
// 0x10, frame + 0xC) not 0): e = 8018CBD8 (12), and when not 0 8018CBC8 (e, a, b, key);
// e is kept at frame + 0x14; when e is not 0, 8018CA98 (frame + 0x20, list, 8018CCC0
// (frame + 0x18, frame + 8, frame + 0x14)) and returns 1; else 0. By its shape adds a
// new 12-byte element (a, b, key) to a keyed list: a guess. Callers: 8018F0BC (in
// 8018F00C), 8018F338 (in 8018F17C). Frame 0x40: r27..r31 at sp - 0x14 (stmw: e, list,
// a, b, the result), key at frame + 8, the callees' words at frame + 0xC..0x23.
// Time: 20 + call, 2, then 3 + call, 4 + call, 3 + call, 2, then 2 + call, 2, 4 + call
// when e is not 0, 3, then 4 + call, 4 + call, 1; 17.
void AddElement_8018B9E4(void) {
    uint32_t list = G_ARG(0), a = G_ARG(1), b = G_ARG(2), key = G_ARG(3);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_regs_from(27, frame + 0x2C);
    g_set_gpr(28, list);
    g_set_gpr(29, a);
    g_set_gpr(30, b);
    g_set_gpr(31, 0);
    g_write32(frame + 8, key);
    g_charge(20);
    g_call(CALL_8018CBF8);
    g_charge(2);
    uint32_t result = 0;
    if (result_byte()) {
        g_charge(3);
        g_set_gpr(4, list);
        g_set_gpr(3, frame + 0xC);
        g_call(CALL_8018CA40);
        g_charge(4);
        g_set_gpr(4, list);
        g_set_gpr(3, frame + 0x10);
        g_set_gpr(5, frame + 8);
        g_call(CALL_8018CAEC);
        g_charge(3);
        g_set_gpr(3, frame + 0x10);
        g_set_gpr(4, frame + 0xC);
        g_call(CALL_80187678);
        g_charge(2);
        if (result_byte()) {
            g_charge(2);
            g_set_gpr(3, 0xC);
            g_call(CALL_8018CBD8);
            g_charge(2);
            uint32_t e = g_gpr(3);
            g_set_gpr(27, e);
            if (e != 0) {
                g_charge(4);
                g_set_gpr(6, g_read32(frame + 8));
                g_set_gpr(4, a);
                g_set_gpr(5, b);
                g_call(CALL_8018CBC8);
            }
            g_charge(3);
            g_write32(frame + 0x14, e);
            if (e != 0) {
                g_charge(4);
                g_set_gpr(3, frame + 0x18);
                g_set_gpr(4, frame + 8);
                g_set_gpr(5, frame + 0x14);
                g_call(CALL_8018CCC0);
                g_charge(4);
                g_set_gpr(5, g_gpr(3));
                g_set_gpr(4, list);
                g_set_gpr(3, frame + 0x20);
                g_call(CALL_8018CA98);
                g_charge(1);
                result = 1;
                g_set_gpr(31, 1);
            }
        }
    }
    g_charge(17);
    load_regs_from(27, frame + 0x2C);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 8018BAAC (list): goes over list (as 8018B920 does) and for each element e (the word
// at (8018C360 (frame + 0x14)) + 4) whose 8018F3D8 (its words +0, +4, +8) is not 0 or
// 1 (signed), keeps its word +8 in the table at 803B4528, up to 50; then 8018BBD4 (list,
// that word) for each one kept, in order; and when 50 were kept, itself again (list).
// By its shape it removes the elements that a test marks, at most 50 at a time: a
// guess. r3 as the last callee leaves it, or 803B0000 when none was kept (declared
// INT). Callers: 8018BBB0 (itself), 8018D054 (in 8018D010). Frame 0x30: r31 (the
// table offset, then the table pointer), r30 (the count), r29 (the element, then the
// index), r28 (list) at sp - 4 .. - 0x10; the callees' words at frame + 8..0x17.
// Time: 10 + call, 5 + call, 3 + call, 1; per element 2 + call, 5 + call, then 2 and
// 6 for 2 and above; 2 + 2 + 6 for -1; 2 + 2 + 1 for 0 and 1; 2 + 2 + 1 + 6 below -1;
// 2, then 4 + call unless 50; per check 3 + call, 3 + call, 2; then 4; per kept one
// 3 + call, 2; per check 2; 2, 2 + call at 50; 9. The calls in loops name their bl.
void FlushMarked_8018BAAC(void) {
    uint32_t list = G_ARG(0);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    save_reg(30, frame + 0x28);
    save_reg(29, frame + 0x24);
    save_reg(28, frame + 0x20);
    g_set_gpr(28, list);
    g_charge(10);
    g_set_gpr(3, frame + 0x14);
    g_call(CALL_8018C3B4);
    g_charge(5);
    g_set_gpr(4, list);
    g_set_gpr(3, frame + 0x10);
    int32_t count = 0;
    uint32_t off = 0;
    g_set_gpr(30, 0);
    g_set_gpr(31, 0);
    g_call(CALL_8018CA6C);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call(CALL_8018C384);
    g_charge(1);
    for (;;) {
        g_charge(3);
        g_set_gpr(4, list);
        g_set_gpr(3, frame + 8);
        g_call_from(CALL_8018CA40, 0x8018BB60);
        g_charge(3);
        g_set_gpr(3, frame + 0x14);
        g_set_gpr(4, frame + 8);
        g_call_from(CALL_8018764C, 0x8018BB6C);
        g_charge(2);
        if (!result_byte()) break;
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call_from(CALL_8018C360, 0x8018BAFC);
        g_charge(5);
        uint32_t e = g_read32(g_gpr(3) + 4);
        g_set_gpr(29, e);
        g_set_gpr(3, g_read32(e));
        g_set_gpr(4, g_read32(e + 4));
        g_set_gpr(5, g_read32(e + 8));
        g_call_from(CALL_8018F3D8, 0x8018BB10);
        int32_t t = (int32_t)g_gpr(3);
        g_charge(2);
        int keep;
        if (t >= 2) {
            keep = 1;
        } else {
            g_charge(2);
            if (t == -1) {
                keep = 1;
            } else {
                g_charge(1);
                keep = t < -1;
            }
        }
        if (keep) {
            g_charge(6);
            g_set_gpr(3, MARKED_803B4528);
            uint32_t w = g_read32(e + 8);
            count++;
            g_set_gpr(30, (uint32_t)count);
            g_write32(MARKED_803B4528 + off, w);
            off += 4;
            g_set_gpr(31, off);
        }
        g_charge(2);
        if (count == 50) break;
        g_charge(4);
        g_set_gpr(3, frame + 0xC);
        g_set_gpr(4, frame + 0x14);
        g_set_gpr(5, 0);
        g_call_from(CALL_8018C09C, 0x8018BB54);
    }
    g_charge(4);
    uint32_t r3 = 0x803B0000u;
    g_set_gpr(3, r3);
    uint32_t idx = 0, at = MARKED_803B4528;
    g_set_gpr(29, 0);
    g_set_gpr(31, at);
    for (;;) {
        g_charge(2);
        if (idx >= (uint32_t)count) break;
        g_charge(3);
        g_set_gpr(4, g_read32(at));
        g_set_gpr(3, list);
        g_call_from(CALL_8018BBD4, 0x8018BB90);
        r3 = g_gpr(3);
        g_charge(2);
        at += 4;
        idx++;
        g_set_gpr(31, at);
        g_set_gpr(29, idx);
    }
    g_charge(2);
    if (count == 50) {
        g_charge(2);
        g_set_gpr(3, list);
        g_call(SELF_8018BAAC);
        r3 = g_gpr(3);
    }
    g_charge(9);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    load_reg(28, frame + 0x20);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 80186F40 (out, tree, value): inserts value into the tree when no node has its key,
// writing the pair (iterator, inserted byte) to out through T1_MAKE_PAIR_8018790C. By its
// shape the unique insert of a red-black map (a guess; the same code as 8018A4B4
// with other helpers): y = the root (the word at T1_HEADER_80186BD8 (tree)), x = T1_BEGIN_80186988 (tree);
// while y is not the end node 80238FC8: x = y, less = CALL_801879BC (tree + 0xD,
// T1_KEY_OF_801877F4 (frame + 0xC, value), T1_KEY_80187314 (y)) and y = its left (+0) when
// less, else its right (+8). Then, when the byte at tree + 4 is not 0: T1_INSERT_AT_80187130
// (frame + 0x20, tree, y, x, value), T1_MAKE_PAIR_8018790C (out, frame + 0x20, the byte at
// 0x805D7C08). Else it = T1_ITERATOR_80186D94 (frame + 0x1C, x) copied by T1_COPY_80186BFC
// (frame + 0x24, it); when the last less was set: when it is the first (T1_BEGIN_IT_80186DC4
// (frame + 0x18, tree), CALL_80187678 (frame + 0x24, frame + 0x18) not 0), insert
// as above with frame + 0x14 and 0x805D7C09; else T1_DECREMENT_IT_80187100 (frame + 0x24). Then, unless
// inserted: CALL_801879BC (tree + 0xD, T1_KEY_80187314 (T1_DECREMENT_80186CC8 (frame + 0x24)), T1_KEY_OF_801877F4
// (frame + 8, value)) decides: insert with frame + 0x10 and 0x805D7C0A, or
// T1_MAKE_PAIR_8018790C (out, frame + 0x24, 0x805D7C0B). r3 as T1_MAKE_PAIR_8018790C leaves it. Caller: 801877C0 (in 801877A8).
// Frame 0x50: r25..r31 at sp - 0x1C (stmw; r25 the last less, r26 the end node and
// then a key, r27 out, r28 tree, r29 value, r30 x, r31 y); the callees' words at frame +
// 8..0x27. Time: 19 + call, 3 + call, 5; per check 2; per node 3 + call, 4 + call,
// 4 + call, 3, then 2 or 1; then 3; unique-free: 6 + call, 4 + call, 1; else 3 + call,
// 3 + call, 2, (3 + call, 3 + call, 2, then 6 + call, 4 + call, 1, or 2 + call), 3 +
// call, 3 + call, 1 + call, 4 + call, 2, then 6 + call, 4 + call, 1 or 4 + call; 16.
// The helpers called from more than one place name their bl.
void TreeInsertUnique_80186F40(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), value = G_ARG(2);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_regs_from(25, frame + 0x34);
    g_set_gpr(28, tree);
    g_set_gpr(27, out);
    g_set_gpr(29, value);
    g_set_gpr(3, tree);
    g_charge(19);
    g_call(T1_HEADER_80186BD8);
    g_charge(3);
    uint32_t y = g_read32(g_gpr(3));
    g_set_gpr(31, y);
    g_set_gpr(3, tree);
    g_call(T1_BEGIN_80186988);
    g_charge(5);
    g_set_gpr(4, HI_80240000);
    uint32_t x = g_gpr(3);
    g_set_gpr(30, x);
    uint32_t less = 1;
    g_set_gpr(25, less);
    g_set_gpr(26, TREE_END);
    for (;;) {
        g_charge(2);
        if (y == TREE_END) break;
        g_charge(3);
        x = y;
        g_set_gpr(30, x);
        g_set_gpr(3, y);
        g_call_from(T1_KEY_80187314, 0x80186F8C);
        g_charge(4);
        less = g_gpr(3);
        g_set_gpr(25, less);
        g_set_gpr(4, value);
        g_set_gpr(3, frame + 0xC);
        g_call_from(T1_KEY_OF_801877F4, 0x80186F9C);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, less);
        g_set_gpr(3, tree + 0xD);
        g_call_from(CALL_801879BC, 0x80186FAC);
        g_charge(3);
        less = g_gpr(3);
        g_set_gpr(25, less);
        if ((less & 0xFF) != 0) {
            g_charge(2);
            y = g_read32(y);
        } else {
            g_charge(1);
            y = g_read32(y + 8);
        }
        g_set_gpr(31, y);
    }
    g_charge(3);
    if (g_read8(tree + 4) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, y);
        g_set_gpr(6, x);
        g_set_gpr(7, value);
        g_set_gpr(3, frame + 0x20);
        g_call_from(T1_INSERT_AT_80187130, 0x80186FF0);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x20);
        g_set_gpr(5, 0x805D7C08);
        g_call_from(T1_MAKE_PAIR_8018790C, 0x80187000);
        g_charge(1);
    } else {
        g_charge(3);
        g_set_gpr(4, x);
        g_set_gpr(3, frame + 0x1C);
        g_call(T1_ITERATOR_80186D94);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, frame + 0x24);
        g_call(T1_COPY_80186BFC);
        g_charge(2);
        int done = 0;
        if ((less & 0xFF) != 0) {
            g_charge(3);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0x18);
            g_call(T1_BEGIN_IT_80186DC4);
            g_charge(3);
            g_set_gpr(3, frame + 0x24);
            g_set_gpr(4, frame + 0x18);
            g_call(CALL_80187678);
            g_charge(2);
            if (result_byte()) {
                g_charge(6);
                g_set_gpr(4, tree);
                g_set_gpr(5, y);
                g_set_gpr(6, x);
                g_set_gpr(7, value);
                g_set_gpr(3, frame + 0x14);
                g_call_from(T1_INSERT_AT_80187130, 0x8018705C);
                g_charge(4);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 0x14);
                g_set_gpr(5, 0x805D7C09);
                g_call_from(T1_MAKE_PAIR_8018790C, 0x8018706C);
                g_charge(1);
                done = 1;
            } else {
                g_charge(2);
                g_set_gpr(3, frame + 0x24);
                g_call(T1_DECREMENT_IT_80187100);
            }
        }
        if (!done) {
            g_charge(3);
            g_set_gpr(4, value);
            g_set_gpr(3, frame + 8);
            g_call_from(T1_KEY_OF_801877F4, 0x80187084);
            g_charge(3);
            uint32_t key = g_gpr(3);
            g_set_gpr(26, key);
            g_set_gpr(3, frame + 0x24);
            g_call(T1_DECREMENT_80186CC8);
            g_charge(1);
            g_call_from(T1_KEY_80187314, 0x80187094);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, key);
            g_set_gpr(3, tree + 0xD);
            g_call_from(CALL_801879BC, 0x801870A4);
            g_charge(2);
            if (result_byte()) {
                g_charge(6);
                g_set_gpr(4, tree);
                g_set_gpr(5, y);
                g_set_gpr(6, x);
                g_set_gpr(7, value);
                g_set_gpr(3, frame + 0x10);
                g_call_from(T1_INSERT_AT_80187130, 0x801870C4);
                g_charge(4);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 0x10);
                g_set_gpr(5, 0x805D7C0A);
                g_call_from(T1_MAKE_PAIR_8018790C, 0x801870D4);
                g_charge(1);
            } else {
                g_charge(4);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 0x24);
                g_set_gpr(5, 0x805D7C0B);
                g_call_from(T1_MAKE_PAIR_8018790C, 0x801870E8);
            }
        }
    }
    g_charge(16);
    load_regs_from(25, frame + 0x34);
    g_set_gpr(1, sp);
}

// 80187130 (out, tree, x, y, value): links a new node for value under y, on the left
// when y is the end node or x is not, or the value's key is less than y's (CALL_801879BC
// (tree + 0xD, T1_KEY_OF_801877F4 (frame + 8, value), T1_KEY_80187314 (y))), else on the right, and
// keeps the tree's leftmost and rightmost words (T1_LEFTMOST_80186AE4, T1_RIGHTMOST_80186B08) up to date:
// node = T1_NEW_NODE_80186EEC (tree, y, 0), its words +0 and +8 = the end node 80238FC8,
// T1_CONSTRUCT_80187290 (tree, node + 0x10, value), the count at tree + 8 goes up by one; then
// REBALANCE_801DBE24 (tree, x, y, node) and T1_ITERATOR_80186D94 (out, node). By its shape the insert
// step of a red-black map (a guess; the same code as 8018A6A4 with other helpers).
// r3 as T1_ITERATOR_80186D94 leaves it. Callers: the three calls in 80186F40. Frame 0x30: r25..r31
// at sp - 0x1C (stmw; r25 value, r26 node, r27 a key, r28 out, r29 tree, r30 x, r31
// y); the callee's words at frame + 8. Time: 23 + call, 9 + call, 5 + call, 2, then
// 4 and 2 + call, 4 + call, 4 + call, 2 unless y is the end node or x is not; left:
// 3 + call, 2, then 2 + call, 3 + call, 2 when y was the first, else 2 + call, 3, then
// 2 + call, 2; right: 3 + call, 3, then 2 + call, 1; 5 + call, 3 + call, 16. The
// helpers called from more than one place name their bl.
void TreeInsertAt_80187130(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), x = G_ARG(2), y = G_ARG(3), value = G_ARG(4);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(25, frame + 0x14);
    g_set_gpr(30, x);
    g_set_gpr(29, tree);
    g_set_gpr(31, y);
    g_set_gpr(28, out);
    g_set_gpr(25, value);
    g_set_gpr(3, tree);
    g_set_gpr(4, y);
    g_set_gpr(5, 0);
    g_charge(23);
    g_call(T1_NEW_NODE_80186EEC);
    g_charge(9);
    uint32_t node = g_gpr(3);
    g_set_gpr(26, node);
    g_set_gpr(3, tree);
    g_write32(node, TREE_END);
    g_set_gpr(5, value);
    g_set_gpr(4, node + 0x10);
    g_write32(node + 8, TREE_END);
    g_call(T1_CONSTRUCT_80187290);
    g_charge(5);
    uint32_t n = g_read32(tree + 8);
    g_set_gpr(3, tree);
    g_write32(tree + 8, n + 1);
    g_set_gpr(4, n);
    g_call_from(T1_BEGIN_80186988, 0x80187198);
    g_charge(2);
    int left = 1;
    if (y != g_gpr(3)) {
        g_charge(4);
        g_set_gpr(3, HI_80240000);
        if (x == TREE_END) {
            g_charge(2);
            g_set_gpr(3, y);
            g_call(T1_KEY_80187314);
            g_charge(4);
            uint32_t k = g_gpr(3);
            g_set_gpr(27, k);
            g_set_gpr(4, value);
            g_set_gpr(3, frame + 8);
            g_call(T1_KEY_OF_801877F4);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, k);
            g_set_gpr(3, tree + 0xD);
            g_call(CALL_801879BC);
            g_charge(2);
            left = result_byte();
        }
    }
    if (left) {
        g_charge(3);
        g_write32(y, node);
        g_set_gpr(3, tree);
        g_call_from(T1_BEGIN_80186988, 0x801871EC);
        g_charge(2);
        if (y == g_gpr(3)) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call(T1_HEADER_80186BD8);
            g_charge(3);
            g_write32(g_gpr(3), node);
            g_set_gpr(3, tree);
            g_call_from(T1_LEFTMOST_80186AE4, 0x80187208);
            g_charge(2);
            g_write32(g_gpr(3), node);
        } else {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(T1_RIGHTMOST_80186B08, 0x80187218);
            g_charge(3);
            if (y == g_read32(g_gpr(3))) {
                g_charge(2);
                g_set_gpr(3, tree);
                g_call_from(T1_RIGHTMOST_80186B08, 0x8018722C);
                g_charge(2);
                g_write32(g_gpr(3), node);
            }
        }
    } else {
        g_charge(3);
        g_write32(y + 8, node);
        g_set_gpr(3, tree);
        g_call_from(T1_LEFTMOST_80186AE4, 0x80187240);
        g_charge(3);
        if (y == g_read32(g_gpr(3))) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(T1_LEFTMOST_80186AE4, 0x80187254);
            g_charge(1);
            g_write32(g_gpr(3), node);
        }
    }
    g_charge(5);
    g_set_gpr(3, tree);
    g_set_gpr(4, x);
    g_set_gpr(5, y);
    g_set_gpr(6, node);
    g_call(REBALANCE_801DBE24);
    g_charge(3);
    g_set_gpr(3, out);
    g_set_gpr(4, node);
    g_call(T1_ITERATOR_80186D94);
    g_charge(16);
    load_regs_from(25, frame + 0x14);
    g_set_gpr(1, sp);
}

// 8018A4B4 (out, tree, value): inserts value into the tree when no node has its key,
// writing the pair (iterator, inserted byte) to out through T2_MAKE_PAIR_8018B0C4. By its
// shape the unique insert of a red-black map (a guess; the same code as 80186F40
// with other helpers): y = the root (the word at T2_HEADER_80188AA0 (tree)), x = T2_BEGIN_80188850 (tree);
// while y is not the end node 80238FC8: x = y, less = CALL_801879BC (tree + 0xD,
// T2_KEY_OF_8018AB6C (frame + 0xC, value), T2_KEY_8018A36C (y)) and y = its left (+0) when
// less, else its right (+8). Then, when the byte at tree + 4 is not 0: T2_INSERT_AT_8018A6A4
// (frame + 0x20, tree, y, x, value), T2_MAKE_PAIR_8018B0C4 (out, frame + 0x20, the byte at
// 0x805D7C18). Else it = T2_ITERATOR_80188C5C (frame + 0x1C, x) copied by T2_COPY_80188AC4
// (frame + 0x24, it); when the last less was set: when it is the first (T2_BEGIN_IT_80188C8C
// (frame + 0x18, tree), CALL_80187678 (frame + 0x24, frame + 0x18) not 0), insert
// as above with frame + 0x14 and 0x805D7C19; else T2_DECREMENT_IT_8018A674 (frame + 0x24). Then, unless
// inserted: CALL_801879BC (tree + 0xD, T2_KEY_8018A36C (T2_DECREMENT_80188B90 (frame + 0x24)), T2_KEY_OF_8018AB6C
// (frame + 8, value)) decides: insert with frame + 0x10 and 0x805D7C1A, or
// T2_MAKE_PAIR_8018B0C4 (out, frame + 0x24, 0x805D7C1B). r3 as T2_MAKE_PAIR_8018B0C4 leaves it. Caller: 8018AB8C (in 8018AB74).
// Frame 0x50: r25..r31 at sp - 0x1C (stmw; r25 the last less, r26 the end node and
// then a key, r27 out, r28 tree, r29 value, r30 x, r31 y); the callees' words at frame +
// 8..0x27. Time: 19 + call, 3 + call, 5; per check 2; per node 3 + call, 4 + call,
// 4 + call, 3, then 2 or 1; then 3; unique-free: 6 + call, 4 + call, 1; else 3 + call,
// 3 + call, 2, (3 + call, 3 + call, 2, then 6 + call, 4 + call, 1, or 2 + call), 3 +
// call, 3 + call, 1 + call, 4 + call, 2, then 6 + call, 4 + call, 1 or 4 + call; 16.
// The helpers called from more than one place name their bl.
void TreeInsertUnique_8018A4B4(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), value = G_ARG(2);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_regs_from(25, frame + 0x34);
    g_set_gpr(28, tree);
    g_set_gpr(27, out);
    g_set_gpr(29, value);
    g_set_gpr(3, tree);
    g_charge(19);
    g_call(T2_HEADER_80188AA0);
    g_charge(3);
    uint32_t y = g_read32(g_gpr(3));
    g_set_gpr(31, y);
    g_set_gpr(3, tree);
    g_call(T2_BEGIN_80188850);
    g_charge(5);
    g_set_gpr(4, HI_80240000);
    uint32_t x = g_gpr(3);
    g_set_gpr(30, x);
    uint32_t less = 1;
    g_set_gpr(25, less);
    g_set_gpr(26, TREE_END);
    for (;;) {
        g_charge(2);
        if (y == TREE_END) break;
        g_charge(3);
        x = y;
        g_set_gpr(30, x);
        g_set_gpr(3, y);
        g_call_from(T2_KEY_8018A36C, 0x8018A500);
        g_charge(4);
        less = g_gpr(3);
        g_set_gpr(25, less);
        g_set_gpr(4, value);
        g_set_gpr(3, frame + 0xC);
        g_call_from(T2_KEY_OF_8018AB6C, 0x8018A510);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, less);
        g_set_gpr(3, tree + 0xD);
        g_call_from(CALL_801879BC, 0x8018A520);
        g_charge(3);
        less = g_gpr(3);
        g_set_gpr(25, less);
        if ((less & 0xFF) != 0) {
            g_charge(2);
            y = g_read32(y);
        } else {
            g_charge(1);
            y = g_read32(y + 8);
        }
        g_set_gpr(31, y);
    }
    g_charge(3);
    if (g_read8(tree + 4) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, y);
        g_set_gpr(6, x);
        g_set_gpr(7, value);
        g_set_gpr(3, frame + 0x20);
        g_call_from(T2_INSERT_AT_8018A6A4, 0x8018A564);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x20);
        g_set_gpr(5, 0x805D7C18);
        g_call_from(T2_MAKE_PAIR_8018B0C4, 0x8018A574);
        g_charge(1);
    } else {
        g_charge(3);
        g_set_gpr(4, x);
        g_set_gpr(3, frame + 0x1C);
        g_call(T2_ITERATOR_80188C5C);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, frame + 0x24);
        g_call(T2_COPY_80188AC4);
        g_charge(2);
        int done = 0;
        if ((less & 0xFF) != 0) {
            g_charge(3);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0x18);
            g_call(T2_BEGIN_IT_80188C8C);
            g_charge(3);
            g_set_gpr(3, frame + 0x24);
            g_set_gpr(4, frame + 0x18);
            g_call(CALL_80187678);
            g_charge(2);
            if (result_byte()) {
                g_charge(6);
                g_set_gpr(4, tree);
                g_set_gpr(5, y);
                g_set_gpr(6, x);
                g_set_gpr(7, value);
                g_set_gpr(3, frame + 0x14);
                g_call_from(T2_INSERT_AT_8018A6A4, 0x8018A5D0);
                g_charge(4);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 0x14);
                g_set_gpr(5, 0x805D7C19);
                g_call_from(T2_MAKE_PAIR_8018B0C4, 0x8018A5E0);
                g_charge(1);
                done = 1;
            } else {
                g_charge(2);
                g_set_gpr(3, frame + 0x24);
                g_call(T2_DECREMENT_IT_8018A674);
            }
        }
        if (!done) {
            g_charge(3);
            g_set_gpr(4, value);
            g_set_gpr(3, frame + 8);
            g_call_from(T2_KEY_OF_8018AB6C, 0x8018A5F8);
            g_charge(3);
            uint32_t key = g_gpr(3);
            g_set_gpr(26, key);
            g_set_gpr(3, frame + 0x24);
            g_call(T2_DECREMENT_80188B90);
            g_charge(1);
            g_call_from(T2_KEY_8018A36C, 0x8018A608);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, key);
            g_set_gpr(3, tree + 0xD);
            g_call_from(CALL_801879BC, 0x8018A618);
            g_charge(2);
            if (result_byte()) {
                g_charge(6);
                g_set_gpr(4, tree);
                g_set_gpr(5, y);
                g_set_gpr(6, x);
                g_set_gpr(7, value);
                g_set_gpr(3, frame + 0x10);
                g_call_from(T2_INSERT_AT_8018A6A4, 0x8018A638);
                g_charge(4);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 0x10);
                g_set_gpr(5, 0x805D7C1A);
                g_call_from(T2_MAKE_PAIR_8018B0C4, 0x8018A648);
                g_charge(1);
            } else {
                g_charge(4);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 0x24);
                g_set_gpr(5, 0x805D7C1B);
                g_call_from(T2_MAKE_PAIR_8018B0C4, 0x8018A65C);
            }
        }
    }
    g_charge(16);
    load_regs_from(25, frame + 0x34);
    g_set_gpr(1, sp);
}

// 8018A6A4 (out, tree, x, y, value): links a new node for value under y, on the left
// when y is the end node or x is not, or the value's key is less than y's (CALL_801879BC
// (tree + 0xD, T2_KEY_OF_8018AB6C (frame + 8, value), T2_KEY_8018A36C (y))), else on the right, and
// keeps the tree's leftmost and rightmost words (T2_LEFTMOST_801889AC, T2_RIGHTMOST_801889D0) up to date:
// node = T2_NEW_NODE_80188DB4 (tree, y, 0), its words +0 and +8 = the end node 80238FC8,
// T2_CONSTRUCT_8018A804 (tree, node + 0x10, value), the count at tree + 8 goes up by one; then
// REBALANCE_801DBE24 (tree, x, y, node) and T2_ITERATOR_80188C5C (out, node). By its shape the insert
// step of a red-black map (a guess; the same code as 80187130 with other helpers).
// r3 as T2_ITERATOR_80188C5C leaves it. Callers: the three calls in 8018A4B4. Frame 0x30: r25..r31
// at sp - 0x1C (stmw; r25 value, r26 node, r27 a key, r28 out, r29 tree, r30 x, r31
// y); the callee's words at frame + 8. Time: 23 + call, 9 + call, 5 + call, 2, then
// 4 and 2 + call, 4 + call, 4 + call, 2 unless y is the end node or x is not; left:
// 3 + call, 2, then 2 + call, 3 + call, 2 when y was the first, else 2 + call, 3, then
// 2 + call, 2; right: 3 + call, 3, then 2 + call, 1; 5 + call, 3 + call, 16. The
// helpers called from more than one place name their bl.
void TreeInsertAt_8018A6A4(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), x = G_ARG(2), y = G_ARG(3), value = G_ARG(4);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(25, frame + 0x14);
    g_set_gpr(30, x);
    g_set_gpr(29, tree);
    g_set_gpr(31, y);
    g_set_gpr(28, out);
    g_set_gpr(25, value);
    g_set_gpr(3, tree);
    g_set_gpr(4, y);
    g_set_gpr(5, 0);
    g_charge(23);
    g_call(T2_NEW_NODE_80188DB4);
    g_charge(9);
    uint32_t node = g_gpr(3);
    g_set_gpr(26, node);
    g_set_gpr(3, tree);
    g_write32(node, TREE_END);
    g_set_gpr(5, value);
    g_set_gpr(4, node + 0x10);
    g_write32(node + 8, TREE_END);
    g_call(T2_CONSTRUCT_8018A804);
    g_charge(5);
    uint32_t n = g_read32(tree + 8);
    g_set_gpr(3, tree);
    g_write32(tree + 8, n + 1);
    g_set_gpr(4, n);
    g_call_from(T2_BEGIN_80188850, 0x8018A70C);
    g_charge(2);
    int left = 1;
    if (y != g_gpr(3)) {
        g_charge(4);
        g_set_gpr(3, HI_80240000);
        if (x == TREE_END) {
            g_charge(2);
            g_set_gpr(3, y);
            g_call(T2_KEY_8018A36C);
            g_charge(4);
            uint32_t k = g_gpr(3);
            g_set_gpr(27, k);
            g_set_gpr(4, value);
            g_set_gpr(3, frame + 8);
            g_call(T2_KEY_OF_8018AB6C);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, k);
            g_set_gpr(3, tree + 0xD);
            g_call(CALL_801879BC);
            g_charge(2);
            left = result_byte();
        }
    }
    if (left) {
        g_charge(3);
        g_write32(y, node);
        g_set_gpr(3, tree);
        g_call_from(T2_BEGIN_80188850, 0x8018A760);
        g_charge(2);
        if (y == g_gpr(3)) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call(T2_HEADER_80188AA0);
            g_charge(3);
            g_write32(g_gpr(3), node);
            g_set_gpr(3, tree);
            g_call_from(T2_LEFTMOST_801889AC, 0x8018A77C);
            g_charge(2);
            g_write32(g_gpr(3), node);
        } else {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(T2_RIGHTMOST_801889D0, 0x8018A78C);
            g_charge(3);
            if (y == g_read32(g_gpr(3))) {
                g_charge(2);
                g_set_gpr(3, tree);
                g_call_from(T2_RIGHTMOST_801889D0, 0x8018A7A0);
                g_charge(2);
                g_write32(g_gpr(3), node);
            }
        }
    } else {
        g_charge(3);
        g_write32(y + 8, node);
        g_set_gpr(3, tree);
        g_call_from(T2_LEFTMOST_801889AC, 0x8018A7B4);
        g_charge(3);
        if (y == g_read32(g_gpr(3))) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(T2_LEFTMOST_801889AC, 0x8018A7C8);
            g_charge(1);
            g_write32(g_gpr(3), node);
        }
    }
    g_charge(5);
    g_set_gpr(3, tree);
    g_set_gpr(4, x);
    g_set_gpr(5, y);
    g_set_gpr(6, node);
    g_call(REBALANCE_801DBE24);
    g_charge(3);
    g_set_gpr(3, out);
    g_set_gpr(4, node);
    g_call(T2_ITERATOR_80188C5C);
    g_charge(16);
    load_regs_from(25, frame + 0x14);
    g_set_gpr(1, sp);
}
