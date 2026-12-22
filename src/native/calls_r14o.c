// Round 14 batch o: functions of 801B6538-801C87E8 that call other game functions whose
// chains of calls can make the thread sleep or switch to another (tools/g_call_check.py:
// `switch` or `pointer`). Four groups:
// - 801B6538-801B6820: reset a record of at least 0x48 bytes (words +0xC to +0x30 and
//   +0x44) from a description; each first gives back what the record held at +0x18 to the
//   object 801BBB08 returns (801BBA10) and may take a new block from it (801BBA64). That
//   801BBB08's object is a pool or counter of memory is a guess from 801BBA10/801BBA64
//   counting at +0x10 and +0xC; not checked.
// - 801B7C84-801BAA38: called through pointers only (no direct caller); each bumps the word
//   at P + 0x10 by 4, builds a small record in its own frame (a byte 0, P, a word 0) and
//   hands it to a test (801B0E24, 801B2EB4, ...), reads one or two values through P with
//   801B0030, 801B0A40, 801AF96C or 801B0700 into its frame and passes a result to
//   801B0DC8 and its neighbours. By the shape, handlers of a script interpreter's
//   operations (P its state, +0x10 a read position); a guess.
// - 801BEFCC-801C1A6C: objects whose first word is 80238390, with reference-counted
//   blocks (801BF990, 801C0F24, 801C1060 drop a count at the block's word +0 and hand the
//   block to 8019A07C when it reaches 0 and the word +0xC is 0; the block 805D9730 is never
//   dropped). What the objects are is not known.
// - 801C70A0, 801C753C, 801C87E8: a tree search, a copy of a string with a word, and a
//   static initialiser run once at start-up.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; each block with a call is charged
// before the call, the callee passes its own time; `mtlr` counts 2 and `lmw`/`stmw` 11.
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds its original's stack frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves in its slot, r1 at the frame during the calls, the callee-saved
// registers holding what the original has in them at each call, temporaries in the frame
// written where and when the original writes them; at the end the saved registers are
// loaded back from their slots, as the original does, and r1 is put back. Each call is
// written g_call_from with the address of the original's bl, so that the return address a
// callee saves in the frame is the original's. Argument registers are set as the original
// sets them before each call; ones it does not set are left as the last callee left them.
// Functions whose r3 is what the last callee leaves are declared INT and leave it so.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRLEN_800187A0 = 0x800187A0,        // strlen (by its symbol), not native
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    CALL_80010508 = 0x80010508,          // (p): not native
    WORDS_DIFFER_8018764C = 0x8018764C,  // WordsDiffer_8018764C (&a, &b) (native)
    WORDS_EQUAL_80187678 = 0x80187678,   // WordsEqual (&a, &b) (native)
    READ_WORD_PLUS4_80187598 = 0x80187598,  // ReadWordPlus4_80187598 (native)
    KEY_LESS_80194388 = 0x80194388,      // KeyLessWrapper_80194388 (native)
    CALL_80196798 = 0x80196798,          // (size) -> block: not native
    CALL_80196878 = 0x80196878,          // (size) -> block: not native
    CALL_801968E4 = 0x801968E4,          // (p): not native
    MEMMOVE_8019699C = 0x8019699C,       // MemmoveVia800031EC_8019699C (to, from, n) (native)
    FILL_BYTES_801969FC = 0x801969FC,    // FillBytes_801969FC (p, byte, n) (native)
    NOTHING_80199078 = 0x80199078,       // Nothing_80199078 (native)
    CALL_801992C0 = 0x801992C0,          // (pool, p) -> block: not native
    CALL_8019A07C = 0x8019A07C,          // (pool, block): not native
    CALL_8019ABA8 = 0x8019ABA8,          // () -> pool: not native
    INIT_OBJECT_8019BCCC = 0x8019BCCC,   // InitAndEnterObject_8019BCCC (native)
    CALL_801AC478 = 0x801AC478,          // (p, 0): not native
    CALL_801AC4F8 = 0x801AC4F8,          // (p): not native
    CALL_801AF96C = 0x801AF96C,          // (state, &byte): not native
    CALL_801B0030 = 0x801B0030,          // (state, &word): not native
    CALL_801B0700 = 0x801B0700,          // (state, &single): not native
    CALL_801B0A40 = 0x801B0A40,          // (state, &word): not native
    CALL_801B0D80 = 0x801B0D80,          // (state, string): not native
    CALL_801B0DC8 = 0x801B0DC8,          // (&record, value): not native
    CALL_801B0E24 = 0x801B0E24,          // (&record) -> byte: not native
    CALL_801B1BC8 = 0x801B1BC8,          // (&record, f1): not native
    CALL_801B1FF0 = 0x801B1FF0,          // (&record) -> byte: not native
    CALL_801B2344 = 0x801B2344,          // (p, a, b, c) -> byte: not native
    CALL_801B2680 = 0x801B2680,          // (&record, word): not native
    CALL_801B2AA8 = 0x801B2AA8,          // (&record) -> byte: not native
    CALL_801B2DD0 = 0x801B2DD0,          // (&record, word): not native
    CALL_801B2EB4 = 0x801B2EB4,          // (&record) -> byte: not native
    CALL_801BBA10 = 0x801BBA10,          // (pool, block): not native
    CALL_801BBA64 = 0x801BBA64,          // (pool, size) -> block: not native
    POOL_801BBB08 = 0x801BBB08,          // () -> 803B5E34, built on first use; not native
    GET_WORD_801BEB34 = 0x801BEB34,      // GetWord_801BEB34 (native)
    GET_WORD_PLUS8_801BF114 = 0x801BF114,  // GetWordPlus8_801BF114 (native)
    GET_WORD_801BF120 = 0x801BF120,      // GetWord_801BF120 (native)
    CALL_801BF128 = 0x801BF128,          // (p, word): not native
    GET_WORD_PLUS4_801BF2D0 = 0x801BF2D0,  // GetWordPlus4_801BF2D0 (native)
    COPY_WORD_801BF2DC = 0x801BF2DC,     // CopyWord_801BF2DC (native)
    CALL_801BF2E8 = 0x801BF2E8,          // not native
    CALL_801BF39C = 0x801BF39C,          // not native
    COPY_WORD_801BF40C = 0x801BF40C,     // CopyWord_801BF40C (native)
    COPY_WORD_OF_WORD_801BF418 = 0x801BF418,  // CopyWordOfWord_801BF418 (native)
    GET_FIELD8_801BF428 = 0x801BF428,    // GetField8_801BF428 (native)
    CALL_801BF4D4 = 0x801BF4D4,          // (p, -1): not native
    SET_WORD_801BF980 = 0x801BF980,      // SetWord803B58C8_801BF980 (native)
    RELEASE_801BF990 = 0x801BF990,       // in this batch
    STORE_WORD_AND_BYTE_801C64A8 = 0x801C64A8,  // StoreWordAndByte_801C64A8 (native)
    STORE_WORD_801C6FE8 = 0x801C6FE8,    // StoreWord_801C6FE8 (native)
    GET_WORD_801C7270 = 0x801C7270,      // GetWord_801C7270 (native)
    CALL_801C7278 = 0x801C7278,          // not native
    COPY_WORD_BEHIND_801C7300 = 0x801C7300,  // CopyWordBehind_801C7300 (native)
    CALL_801C7310 = 0x801C7310,          // not native
    PLUS10_801C74B4 = 0x801C74B4,        // Plus10_801C74B4 (native)
    RETURN_SECOND_801C74BC = 0x801C74BC,  // ReturnSecond_801C74BC (native)
    GET_WORD_801C74C4 = 0x801C74C4,      // GetWord_801C74C4 (native)
    READ_WORD_PLUS4_801C74CC = 0x801C74CC,  // ReadWordPlus4_801C74CC (native)
    COPY_WORD_801C7B18 = 0x801C7B18,     // CopyWord_801C7B18 (native)
    CALL_801D984C = 0x801D984C,          // not native
    CALL_801D9AE4 = 0x801D9AE4,          // not native
    CALL_801D9DFC = 0x801D9DFC,          // (handle, 1): not native

    TREE_END = 0x80238FC8,               // the end node of the trees here (as calls_r11k.c)
    VTABLE_80238390 = 0x80238390,        // the first word of the objects of 801BF450/801BF654
    SHARED_BLOCK_805D9730 = 0x805D9730,  // a block whose words +4, +8 mark one never dropped
    EMPTY_BLOCK_803B58C8 = 0x803B58C8,   // the block put in when there is none
};

// ---------------------------------------------------------------------------------
// Helpers (as in calls_r11d.c and small_fields_r8f.c)

// lfs: a single widened to double exactly; a NaN keeps its payload.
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

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the frame's address.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp - size;
}

// addi r1, r1, size.
static void leave_frame(uint32_t frame, uint32_t size) { g_set_gpr(1, frame + size); }

// stw rN to its slot / lwz rN from it.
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

// ---------------------------------------------------------------------------------
// Records reset from a description (801B6538-801B6820)

// 801B6538 (rec, desc) -> 0 or 1: when rec's word +0x18 is set, gives it back
// (801BBA10 (801BBB08 (), it)) and clears it; clears rec +0x30, +0x10, +0xC. When desc
// +0x30 is -1, returns 1 when desc +0x34 is 0, else 0, and writes nothing more. Otherwise
// rec +0x2C = desc +0x34, rec +0x24 = rec +0x28 + desc +0x30, and when desc +0xC is set
// takes a block of that size (801BBA64 (pool, it)) into rec +0x18: none, then rec +0x44
// = 0 and the result 0; else (or when desc +0xC is 0) rec +0x44 = rec +0x18, rec +0x30 =
// desc +0xC and the result 1. Frame 0x20: r31 at +0x1C (the block, then desc +0xC), r30
// at +0x18 (desc), r29 at +0x14 (rec). Caller: 801BBE60 (in 801BBD88). Time: 11; 1, 2, 2
// for the give-back; 8; then 4 (desc +0x30 -1) or 9, with 1, 2, 4 for the take and 3
// (none) or 5; 8 at the end.
void ResetRecordFromDesc30_801B6538(void) {
    uint32_t rec = G_ARG(0), desc = G_ARG(1);
    uint32_t frame = enter_frame(0x20);
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, desc);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, rec);
    uint32_t block = g_read32(rec + 0x18);
    g_set_gpr(31, block);
    g_charge(11);
    if (block != 0) {
        g_charge(1);
        g_call_from(POOL_801BBB08, 0x801B6564u);
        g_charge(2);
        g_set_gpr(4, block);
        g_call_from(CALL_801BBA10, 0x801B656Cu);
        g_charge(2);
        g_write32(rec + 0x18, 0);
    }
    g_write32(rec + 0x30, 0);
    g_write32(rec + 0x10, 0);
    g_write32(rec + 0xC, 0);
    uint32_t start = g_read32(desc + 0x30);
    uint32_t result;
    if (start == 0xFFFFFFFFu) {
        g_charge(8 + 4);
        result = g_read32(desc + 0x34) == 0 ? 1u : 0u;
    } else {
        g_charge(8 + 9);
        g_write32(rec + 0x2C, g_read32(desc + 0x34));
        uint32_t base = g_read32(rec + 0x28);
        g_write32(rec + 0x24, base + g_read32(desc + 0x30));
        uint32_t size = g_read32(desc + 0xC);
        g_set_gpr(31, size);
        int taken = 1;
        if (size != 0) {
            g_charge(1);
            g_set_gpr(3, base);
            g_call_from(POOL_801BBB08, 0x801B65CCu);
            g_charge(2);
            g_set_gpr(4, size);
            g_call_from(CALL_801BBA64, 0x801B65D4u);
            g_charge(4);
            g_write32(rec + 0x18, g_gpr(3));
            if (g_read32(rec + 0x18) == 0) {
                g_charge(3);
                g_write32(rec + 0x44, 0);
                taken = 0;
            }
        }
        if (taken) {
            g_charge(5);
            g_write32(rec + 0x44, g_read32(rec + 0x18));
            g_write32(rec + 0x30, g_read32(desc + 0xC));
            result = 1;
        } else {
            result = 0;
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    leave_frame(frame, 0x20);
    G_RETURN(result);
}

// 801B6624 (rec, desc) -> 0 or 1: as 801B6538 with desc's words +0x38 (start), +0x3C
// and +8 (size) in place of +0x30, +0x34, +0xC, and rec +0x10/+0xC cleared only on the
// second path; when desc +8 is 0, rec +0x18 = 0 is written. Frame 0x20: r31 at +0x1C (the
// block, then desc +8), r30 at +0x18 (desc), r29 at +0x14 (rec). Caller: 801BC8AC (in
// 801BC0A8). Time: 11; 1, 2, 2 for the give-back; 6; then 4 (desc +0x38 -1) or 10, with
// 1, 2, 4 for the take and 3 (none) or 5, or 1 + 5 when desc +8 is 0; 8 at the end.
void ResetRecordFromDesc38_801B6624(void) {
    uint32_t rec = G_ARG(0), desc = G_ARG(1);
    uint32_t frame = enter_frame(0x20);
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, desc);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, rec);
    uint32_t block = g_read32(rec + 0x18);
    g_set_gpr(31, block);
    g_charge(11);
    if (block != 0) {
        g_charge(1);
        g_call_from(POOL_801BBB08, 0x801B6650u);
        g_charge(2);
        g_set_gpr(4, block);
        g_call_from(CALL_801BBA10, 0x801B6658u);
        g_charge(2);
        g_write32(rec + 0x18, 0);
    }
    g_set_gpr(3, 0);
    g_write32(rec + 0x30, 0);
    uint32_t start = g_read32(desc + 0x38);
    g_set_gpr(4, start);
    uint32_t result;
    if (start == 0xFFFFFFFFu) {
        g_charge(6 + 4);
        result = g_read32(desc + 0x3C) == 0 ? 1u : 0u;
    } else {
        g_charge(6 + 10);
        g_write32(rec + 0x24, g_read32(rec + 0x28) + start);
        g_write32(rec + 0x10, 0);
        g_write32(rec + 0xC, 0);
        g_write32(rec + 0x2C, g_read32(desc + 0x3C));
        uint32_t size = g_read32(desc + 8);
        g_set_gpr(31, size);
        int taken = 1;
        if (size != 0) {
            g_charge(1);
            g_call_from(POOL_801BBB08, 0x801B66B4u);
            g_charge(2);
            g_set_gpr(4, size);
            g_call_from(CALL_801BBA64, 0x801B66BCu);
            g_charge(4);
            g_write32(rec + 0x18, g_gpr(3));
            if (g_read32(rec + 0x18) == 0) {
                g_charge(3);
                g_write32(rec + 0x44, 0);
                taken = 0;
            }
        } else {
            g_charge(1);
            g_write32(rec + 0x18, 0);
        }
        if (taken) {
            g_charge(5);
            g_write32(rec + 0x44, g_read32(rec + 0x18));
            g_write32(rec + 0x30, g_read32(desc + 8));
            result = 1;
        } else {
            result = 0;
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    leave_frame(frame, 0x20);
    G_RETURN(result);
}

// 801B6710 (rec, desc) -> 0 or 1: clears rec +0x30, gives back rec +0x18 as 801B6538
// does; returns 0 when rec +0x28 is 0. Otherwise, d being desc's word +8: rec +0xC and
// +0x10 = 0, rec +0x24 = rec +0x28 + d's word +0, rec +0x2C = d +4, and when d +8 is set a
// block of that size is taken into rec +0x18 and rec +0x44 = it (none: result 0); then
// rec +0x30 = d +8; result 0 when rec +0x10 is -1 (it was just cleared, so never on this
// path), else rec +0x30 = 0 when rec +0x18 is 0, and 1. Frame 0x20: r31 at +0x1C (rec),
// r30 at +0x18 (the block, then d +8), r29 at +0x14 (desc, then d). Caller: 801BBFF0 (in
// 801BBF14). Time: 13; 1, 2, 2 for the give-back; 3; then 2 (rec +0x28 0) or 13, with 1,
// 2, 6 and 2 (none) for the take; 6; 2 (-1) or 3, 2 when rec +0x18 is 0, 1; 8 at the end.
void ResetRecordFromDescWord8_801B6710(void) {
    uint32_t rec = G_ARG(0), desc = G_ARG(1);
    uint32_t frame = enter_frame(0x20);
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, rec);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, desc);
    g_write32(rec + 0x30, 0);
    uint32_t block = g_read32(rec + 0x18);
    g_set_gpr(30, block);
    g_charge(13);
    if (block != 0) {
        g_charge(1);
        g_call_from(POOL_801BBB08, 0x801B6744u);
        g_charge(2);
        g_set_gpr(4, block);
        g_call_from(CALL_801BBA10, 0x801B674Cu);
        g_charge(2);
        g_write32(rec + 0x18, 0);
    }
    uint32_t result;
    if (g_read32(rec + 0x28) == 0) {
        g_charge(3 + 2);
        result = 0;
    } else {
        g_charge(3 + 13);
        uint32_t d = g_read32(desc + 8);
        g_set_gpr(29, d);
        g_write32(rec + 0xC, 0);
        g_write32(rec + 0x10, 0);
        uint32_t base = g_read32(rec + 0x28);
        g_write32(rec + 0x24, base + g_read32(d));
        g_write32(rec + 0x2C, g_read32(d + 4));
        uint32_t size = g_read32(d + 8);
        g_set_gpr(30, size);
        int failed = 0;
        if (size != 0) {
            g_charge(1);
            g_set_gpr(3, base);
            g_call_from(POOL_801BBB08, 0x801B67A0u);
            g_charge(2);
            g_set_gpr(4, size);
            g_call_from(CALL_801BBA64, 0x801B67A8u);
            g_charge(6);
            g_write32(rec + 0x18, g_gpr(3));
            g_write32(rec + 0x44, g_read32(rec + 0x18));
            if (g_read32(rec + 0x18) == 0) {
                g_charge(2);
                failed = 1;
            }
        }
        if (failed) {
            result = 0;
        } else {
            g_charge(6);
            g_write32(rec + 0x30, g_read32(d + 8));
            if (g_read32(rec + 0x10) == 0xFFFFFFFFu) {
                g_charge(2);
                result = 0;
            } else {
                g_charge(3);
                if (g_read32(rec + 0x18) == 0) {
                    g_charge(2);
                    g_write32(rec + 0x30, 0);
                }
                g_charge(1);
                result = 1;
            }
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    leave_frame(frame, 0x20);
    G_RETURN(result);
}

// 801B6820 (rec, src, size, desc, word) -> 0 or 1: gives back rec +0x18 as 801B6538 does,
// clears rec +0x10, +0xC, +0x30, +0x2C, +0x28, +0x24, +0x20, +0x1C, +0x18 (in that order);
// returns 0 when size is 0. Otherwise rec +0x3C = word, rec +4 = desc + 8, rec +0x20 =
// desc's word +0, rec +8 = desc +4, rec +0x1C = size + src +0x20 when src +0x24 is set,
// rec +0x28 = size, and 1. Frame 0x20, r26-r31 by stmw at +8: rec, src, size, desc, word,
// and rec's old +0x18. Callers: 801BBC9C (in 801BBBFC), 801BBE28 (in 801BBD88), 801BBFC4
// (in 801BBF14), 801BC878 (in 801BC0A8). Time: 22; 1, 2, 2 for the give-back; 12; 2 (size
// 0) or 10, 3 when src +0x24 is set, 2; 16 at the end.
void ResetRecordWithBlock_801B6820(void) {
    uint32_t rec = G_ARG(0), src = G_ARG(1), size = G_ARG(2), desc = G_ARG(3), word = G_ARG(4);
    uint32_t frame = enter_frame(0x20);
    save_regs_from(26, frame + 8);
    g_set_gpr(26, rec);
    g_set_gpr(27, src);
    g_set_gpr(28, size);
    g_set_gpr(29, desc);
    g_set_gpr(30, word);
    uint32_t block = g_read32(rec + 0x18);
    g_set_gpr(31, block);
    g_charge(22);
    if (block != 0) {
        g_charge(1);
        g_call_from(POOL_801BBB08, 0x801B6850u);
        g_charge(2);
        g_set_gpr(4, block);
        g_call_from(CALL_801BBA10, 0x801B6858u);
        g_charge(2);
        g_write32(rec + 0x18, 0);
    }
    g_write32(rec + 0x10, 0);
    g_write32(rec + 0xC, 0);
    g_write32(rec + 0x30, 0);
    g_write32(rec + 0x2C, 0);
    g_write32(rec + 0x28, 0);
    g_write32(rec + 0x24, 0);
    g_write32(rec + 0x20, 0);
    g_write32(rec + 0x1C, 0);
    g_write32(rec + 0x18, 0);
    uint32_t result;
    if (size == 0) {
        g_charge(12 + 2);
        result = 0;
    } else {
        g_charge(12 + 10);
        g_write32(rec + 0x3C, word);
        g_write32(rec + 4, desc + 8);
        g_write32(rec + 0x20, g_read32(desc));
        g_write32(rec + 8, g_read32(desc + 4));
        if (g_read32(src + 0x24) != 0) {
            g_charge(3);
            g_write32(rec + 0x1C, size + g_read32(src + 0x20));
        }
        g_charge(2);
        g_write32(rec + 0x28, size);
        result = 1;
    }
    g_charge(16);
    load_regs_from(26, frame + 8);
    leave_frame(frame, 0x20);
    G_RETURN(result);
}

// ---------------------------------------------------------------------------------
// Operations reached through pointers (801B7C84-801BAA38). P is the state; each bumps
// P's word +0x10 by 4 and builds a 0x10-byte record in its frame (byte +0 = 0, word +4 =
// P, word +0xC = 0) whose address goes to the callees. None has a direct caller, so each
// is declared INT and leaves r3 as its last callee does. The frames are 0x30 bytes, the
// return address at sp + 4, r31 at +0x2C and (where saved) r30 at +0x28.

// The record at frame + at: the byte 0, P, the word 0, in the original's order, then
// P +0x10 += 4.
static void build_record(uint32_t frame, uint32_t at, uint32_t p) {
    g_write8(frame + at, 0);
    g_write32(frame + at + 4, p);
    g_write32(frame + at + 0xC, 0);
}
// (r4 keeps the old word, as the original leaves it for the first call.)
static void bump_position(uint32_t p) {
    uint32_t old = g_read32(p + 0x10);
    g_set_gpr(4, old);
    g_write32(p + 0x10, old + 4);
}

// The common prologue of the ones that save r30 and r31: r30 = P.
static uint32_t enter_operation(uint32_t p) {
    uint32_t frame = enter_frame(0x30);
    save_reg(31, frame + 0x2C);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, p);
    return frame;
}
static void leave_operation(uint32_t frame) {
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    leave_frame(frame, 0x30);
}

// 801B7C84 (P): record at frame + 0xC, a word 0 at frame + 8 (written after the record);
// t = 801B0E24 (&record); 801B0030 (P, frame + 8) reads a word; when t's low byte is set,
// 801B0DC8 (&record, word != 0). r31 = t during the last two calls. Time: 16, 4, 2, 6
// (the last call), 7.
void OperationTestWordNonzero_801B7C84(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_operation(p);
    build_record(frame, 0xC, p);
    g_write32(frame + 8, 0);
    bump_position(p);
    g_charge(16);
    g_set_gpr(3, frame + 0xC);
    g_call_from(CALL_801B0E24, 0x801B7CC0u);
    uint32_t t = g_gpr(3);
    g_set_gpr(31, t);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call_from(CALL_801B0030, 0x801B7CD0u);
    g_charge(2);
    if ((t & 0xFF) != 0) {
        g_charge(6);
        uint32_t w = g_read32(frame + 8);
        g_set_gpr(3, frame + 0xC);
        g_set_gpr(4, w != 0 ? 1u : 0u);
        g_call_from(CALL_801B0DC8, 0x801B7CF0u);
    }
    g_charge(7);
    leave_operation(frame);
}

// The two-word comparison of 801B82B8 and 801B91AC: (b >> 1 arithmetic of a ^ b) minus
// ((a ^ b) & b), its sign bit; which of the frame's two words is a and which b is the
// difference between the two functions. It is 1 when a < b as signed words (a guess at
// the intent; computed as the original does).
static uint32_t signed_less_bit(uint32_t x, uint32_t y) {
    // x ^ y (srawi by 1) minus (x ^ y) & y, the sign bit.
    uint32_t e = x ^ y;
    uint32_t half = (uint32_t)((int32_t)e >> 1);
    return (half - (e & y)) >> 31;
}

// 801B82B8 (P): record at frame + 0x10; t = 801B0E24 (&record); 801B0A40 (P, frame + 0xC),
// 801B0A40 (P, frame + 8) read two words a, b; when t's low byte is set, 801B0DC8
// (&record, the sign bit of (a ^ b) >> 1 minus ((a ^ b) & b), r5 = b): b > a signed, by
// the arithmetic (not checked against intent). Time: 15, 4, 3, 2, 9, 7.
void OperationCompareWords_801B82B8(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_operation(p);
    build_record(frame, 0x10, p);
    bump_position(p);
    g_charge(15);
    g_set_gpr(3, frame + 0x10);
    g_call_from(CALL_801B0E24, 0x801B82F0u);
    uint32_t t = g_gpr(3);
    g_set_gpr(31, t);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 0xC);
    g_call_from(CALL_801B0A40, 0x801B8300u);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call_from(CALL_801B0A40, 0x801B830Cu);
    g_charge(2);
    if ((t & 0xFF) != 0) {
        g_charge(9);
        uint32_t a = g_read32(frame + 0xC);
        uint32_t b = g_read32(frame + 8);
        g_set_gpr(3, frame + 0x10);
        g_set_gpr(5, b);
        g_set_gpr(4, signed_less_bit(a, b));
        g_call_from(CALL_801B0DC8, 0x801B8338u);
    }
    g_charge(7);
    leave_operation(frame);
}

// 801B91AC (P): as 801B82B8, with the two words the other way round in the comparison
// (r5 = the word at frame + 0xC). Time: 15, 4, 3, 2, 9, 7.
void OperationCompareWordsReversed_801B91AC(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_operation(p);
    build_record(frame, 0x10, p);
    bump_position(p);
    g_charge(15);
    g_set_gpr(3, frame + 0x10);
    g_call_from(CALL_801B0E24, 0x801B91E4u);
    uint32_t t = g_gpr(3);
    g_set_gpr(31, t);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 0xC);
    g_call_from(CALL_801B0A40, 0x801B91F4u);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call_from(CALL_801B0A40, 0x801B9200u);
    g_charge(2);
    if ((t & 0xFF) != 0) {
        g_charge(9);
        uint32_t a = g_read32(frame + 0xC);
        uint32_t b = g_read32(frame + 8);
        g_set_gpr(3, frame + 0x10);
        g_set_gpr(5, a);
        g_set_gpr(4, signed_less_bit(b, a));
        g_call_from(CALL_801B0DC8, 0x801B922Cu);
    }
    g_charge(7);
    leave_operation(frame);
}

// 801B9818 (P): as 801B7C84 with (word == 0) passed to 801B0DC8; when t's low byte is 0,
// 801B0D80 (P, 801F690C) instead (a string's address, by its use; not read). Time: 16,
// 4, 2, then 6 and 1 or 4; 7.
void OperationTestWordZero_801B9818(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_operation(p);
    build_record(frame, 0xC, p);
    g_write32(frame + 8, 0);
    bump_position(p);
    g_charge(16);
    g_set_gpr(3, frame + 0xC);
    g_call_from(CALL_801B0E24, 0x801B9854u);
    uint32_t t = g_gpr(3);
    g_set_gpr(31, t);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call_from(CALL_801B0030, 0x801B9864u);
    g_charge(2);
    if ((t & 0xFF) != 0) {
        g_charge(6);
        uint32_t w = g_read32(frame + 8);
        g_set_gpr(3, frame + 0xC);
        g_set_gpr(4, w == 0 ? 1u : 0u);
        g_call_from(CALL_801B0DC8, 0x801B9884u);
        g_charge(1);
    } else {
        g_charge(4);
        g_set_gpr(4, 0x801F690Cu);
        g_set_gpr(3, p);
        g_call_from(CALL_801B0D80, 0x801B9898u);
    }
    g_charge(7);
    leave_operation(frame);
}

// 801B9B04 (P): record at frame + 0xC; t = 801B0E24 (&record); 801AF96C (P, frame + 9),
// 801AF96C (P, frame + 8) read two bytes; when t's low byte is set, 801B0DC8 (&record,
// the two bytes equal). Time: 15, 4, 3, 2, 7, 7.
void OperationBytesEqual_801B9B04(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_operation(p);
    build_record(frame, 0xC, p);
    bump_position(p);
    g_charge(15);
    g_set_gpr(3, frame + 0xC);
    g_call_from(CALL_801B0E24, 0x801B9B3Cu);
    uint32_t t = g_gpr(3);
    g_set_gpr(31, t);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 9);
    g_call_from(CALL_801AF96C, 0x801B9B4Cu);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call_from(CALL_801AF96C, 0x801B9B58u);
    g_charge(2);
    if ((t & 0xFF) != 0) {
        g_charge(7);
        uint32_t a = g_read8(frame + 9);
        g_set_gpr(3, frame + 0xC);
        uint32_t b = g_read8(frame + 8);
        g_set_gpr(4, b - a == 0 ? 1u : 0u);
        g_call_from(CALL_801B0DC8, 0x801B9B7Cu);
    }
    g_charge(7);
    leave_operation(frame);
}

// 801BA400 (P): saves r31 only (= P). A word 0 at frame + 8, record at frame + 0xC;
// t = 801B2EB4 (&record); when t's low byte is set, 801B0030 (P, frame + 8) and 801B2DD0
// (&record, that word); otherwise 801B0D80 (P, 801F6958) and then 801B0030 (P, frame + 8).
// Time: 15, 2, then 3, 3, 1 or 4, 3; 6.
void OperationReadWordInto_801BA400(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_frame(0x30);
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, p);
    g_write32(frame + 8, 0);
    build_record(frame, 0xC, p);
    bump_position(p);
    g_charge(15);
    g_set_gpr(3, frame + 0xC);
    g_call_from(CALL_801B2EB4, 0x801BA438u);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, frame + 8);
        g_call_from(CALL_801B0030, 0x801BA44Cu);
        g_charge(3);
        g_set_gpr(4, g_read32(frame + 8));
        g_set_gpr(3, frame + 0xC);
        g_call_from(CALL_801B2DD0, 0x801BA458u);
        g_charge(1);
    } else {
        g_charge(4);
        g_set_gpr(4, 0x801F6958u);
        g_set_gpr(3, p);
        g_call_from(CALL_801B0D80, 0x801BA46Cu);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, frame + 8);
        g_call_from(CALL_801B0030, 0x801BA478u);
    }
    g_charge(6);
    load_reg(31, frame + 0x2C);
    leave_frame(frame, 0x30);
}

// 801BA490 (P): saves r31 only (= P). Record at frame + 8; t = 801B2EB4 (&record); when
// t's low byte is set, 801B2DD0 (&record, 0), otherwise 801B0D80 (P, 801F6974). Time: 14,
// 2, then 3 and 1 or 4; 6.
void OperationStoreZero_801BA490(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_frame(0x30);
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, p);
    build_record(frame, 8, p);
    bump_position(p);
    g_charge(14);
    g_set_gpr(3, frame + 8);
    g_call_from(CALL_801B2EB4, 0x801BA4C4u);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(3, frame + 8);
        g_set_gpr(4, 0);
        g_call_from(CALL_801B2DD0, 0x801BA4D8u);
        g_charge(1);
    } else {
        g_charge(4);
        g_set_gpr(4, 0x801F6974u);
        g_set_gpr(3, p);
        g_call_from(CALL_801B0D80, 0x801BA4ECu);
    }
    g_charge(6);
    load_reg(31, frame + 0x2C);
    leave_frame(frame, 0x30);
}

// 801BA574 (P): record at frame + 0xC; t = 801B2AA8 (&record); 801B0A40 (P, frame + 8)
// reads a word; when t's low byte is set, 801B2680 (&record, that word). Time: 15, 4, 2,
// 3, 7.
void OperationStoreWord_801BA574(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_operation(p);
    build_record(frame, 0xC, p);
    bump_position(p);
    g_charge(15);
    g_set_gpr(3, frame + 0xC);
    g_call_from(CALL_801B2AA8, 0x801BA5ACu);
    uint32_t t = g_gpr(3);
    g_set_gpr(31, t);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call_from(CALL_801B0A40, 0x801BA5BCu);
    g_charge(2);
    if ((t & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(4, g_read32(frame + 8));
        g_set_gpr(3, frame + 0xC);
        g_call_from(CALL_801B2680, 0x801BA5D0u);
    }
    g_charge(7);
    leave_operation(frame);
}

// 801BA850 (P): record at frame + 0xC; t = 801B1FF0 (&record); 801B0700 (P, frame + 8)
// reads a single; when t's low byte is set, 801B1BC8 (&record, f1 = that single, by
// lfs). Float registers: f1 is set to the loaded single (both halves) on that path only,
// before the call, and is then what 801B1BC8 leaves; no other float register is touched.
// Time: 15, 4, 2, 3, 7.
void OperationStoreSingle_801BA850(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_operation(p);
    build_record(frame, 0xC, p);
    bump_position(p);
    g_charge(15);
    g_set_gpr(3, frame + 0xC);
    g_call_from(CALL_801B1FF0, 0x801BA888u);
    uint32_t t = g_gpr(3);
    g_set_gpr(31, t);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call_from(CALL_801B0700, 0x801BA898u);
    g_charge(2);
    if ((t & 0xFF) != 0) {
        g_charge(3);
        g_set_fpr_single(1, single_from_bits(g_read32(frame + 8)));
        g_set_gpr(3, frame + 0xC);
        g_call_from(CALL_801B1BC8, 0x801BA8ACu);
    }
    g_charge(7);
    leave_operation(frame);
}

// 801BAA38 (P): record at frame + 0xC; t = 801B0E24 (&record); 801AF96C (P, frame + 8)
// reads a byte; when t's low byte is set, 801B0DC8 (&record, that byte). Time: 15, 4, 2,
// 3, 7.
void OperationStoreByte_801BAA38(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_operation(p);
    build_record(frame, 0xC, p);
    bump_position(p);
    g_charge(15);
    g_set_gpr(3, frame + 0xC);
    g_call_from(CALL_801B0E24, 0x801BAA70u);
    uint32_t t = g_gpr(3);
    g_set_gpr(31, t);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call_from(CALL_801AF96C, 0x801BAA80u);
    g_charge(2);
    if ((t & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(4, g_read8(frame + 8));
        g_set_gpr(3, frame + 0xC);
        g_call_from(CALL_801B0DC8, 0x801BAA94u);
    }
    g_charge(7);
    leave_operation(frame);
}

// 801BAF5C (out, desc, base, arg) -> byte: out's word +0 = a block of desc +0x1C bytes
// from 80196878, filled with 0 by 801969FC (none: the result 0 and no fill), or 0 when
// desc +0x1C is 0; out +4 = desc +0x40 + desc +0x14 * 16 + base when desc +0x18 is set,
// else 0; then, unless the block was not had, the result of 801B2344 (out + 8, desc,
// base, arg), else 0; the result is 1 when 801B2344 is not called and the block was had.
// Frame 0x20, r27-r31 by stmw at +0xC: out, desc, base, arg, the result so far (1, or 0).
// Caller: 801BCC64 (in 801BCB68). Time: 22; then 1, 4 and 3 + 1 (fill) or 2 (none), or 2
// (desc +0x1C 0); 3 and 7 or 2; 2, and 5 + 1 when 801B2344 is called; 17 at the end.
void BuildBlockAndRecord_801BAF5C(void) {
    uint32_t out = G_ARG(0), desc = G_ARG(1), base = G_ARG(2), arg = G_ARG(3);
    uint32_t frame = enter_frame(0x20);
    save_regs_from(27, frame + 0xC);
    g_set_gpr(27, out);
    g_set_gpr(28, desc);
    g_set_gpr(29, base);
    g_set_gpr(30, arg);
    uint32_t result = 1;
    g_set_gpr(31, result);
    uint32_t size = g_read32(desc + 0x1C);
    g_set_gpr(3, size);
    g_charge(22);
    if (size != 0) {
        g_charge(1);
        g_call_from(CALL_80196878, 0x801BAF8Cu);
        g_charge(4);
        g_write32(out, g_gpr(3));
        uint32_t block = g_read32(out);
        g_set_gpr(3, block);
        if (block != 0) {
            g_charge(3);
            g_set_gpr(5, g_read32(desc + 0x1C));
            g_set_gpr(4, 0);
            g_call_from(FILL_BYTES_801969FC, 0x801BAFA8u);
            g_charge(1);
        } else {
            g_charge(2);
            result = 0;
            g_set_gpr(31, result);
        }
    } else {
        g_charge(2);
        g_write32(out, 0);
    }
    g_charge(3);
    if (g_read32(desc + 0x18) != 0) {
        g_charge(7);
        uint32_t index = g_read32(desc + 0x14);
        uint32_t table = g_read32(desc + 0x40);
        g_set_gpr(3, table);
        g_write32(out + 4, table + ((index << 4) + base));
    } else {
        g_charge(2);
        g_write32(out + 4, 0);
    }
    g_charge(2);
    if ((result & 0xFF) != 0) {
        g_charge(5);
        g_set_gpr(4, desc);
        g_set_gpr(5, base);
        g_set_gpr(6, arg);
        g_set_gpr(3, out + 8);
        g_call_from(CALL_801B2344, 0x801BB008u);
        g_charge(1);
        result = g_gpr(3);
        g_set_gpr(31, result);
    }
    g_charge(17);
    load_regs_from(27, frame + 0xC);
    leave_frame(frame, 0x20);
    G_RETURN(result);
}

// ---------------------------------------------------------------------------------
// Objects of 80238390 and their reference-counted blocks (801BEFCC-801C1A6C)

// 801BEFCC (P): a walk over a tree or list kept at P (P's word +0 is its head node h,
// h's word +0 its first). Frame 0x30: r31 at +0x2C, r30 at +0x28 (P); words at frame +
// 0x18 = h and + 0x1C = h's word +0 are written first, as iterators; frame + 8 to + 0x20
// are temporaries whose addresses go to the callees. When 801BF428 (P, h) (P's word +8)
// is 0, or the iterator at + 0x1C differs from the one 801BF418 makes at + 8, or the one
// at + 0x18 differs from the one 801BF40C makes at + 0xC: the loop, which steps with
// 801BF39C (frame + 0x14, frame + 0x1C, 0) and 801BF2E8 (frame + 0x10, P, frame + 0x14)
// while frame + 0x1C and + 0x18 differ (8018764C), then 801BF2DC (frame + 0x20, frame +
// 0x1C). Otherwise (both equal, an empty tree by the look of it): 801BF128 (P, the word at
// 801BF2D0 (P)), the word at 80187598 (P) = 80238FC8, P +8 = 0, the words at 801BF120 (P)
// and 801BF114 (P) = 801BEB34 (P) each, and 801BF418 (frame + 0x20, P). That this clears
// a red-black tree (as the ones of calls_r11k.c) is a guess. r3 is left as the last callee
// leaves it (INT). Caller: 801BE924 (in 801BE120). Time: 12, 2; 3, 3, 2; 3, 3, 2, 1; per
// pass 4, 4; per test 3, 2; 3, 1 after the loop; or 2, 4, 4, 5, 3, 3, 3, 4; 7 at the end.
void ClearTree_801BEFCC(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_frame(0x30);
    save_reg(31, frame + 0x2C);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, p);
    g_write32(frame + 0x18, g_read32(p));
    uint32_t head = g_read32(p);
    g_set_gpr(4, head);
    g_write32(frame + 0x1C, g_read32(head));
    g_charge(12);
    g_call_from(GET_FIELD8_801BF428, 0x801BEFF8u);
    g_charge(2);
    int walk = 1;
    if (g_gpr(3) != 0) {
        g_charge(3);
        g_set_gpr(4, p);
        g_set_gpr(3, frame + 8);
        g_call_from(COPY_WORD_OF_WORD_801BF418, 0x801BF00Cu);
        g_charge(3);
        g_set_gpr(3, frame + 0x1C);
        g_set_gpr(4, frame + 8);
        g_call_from(WORDS_DIFFER_8018764C, 0x801BF018u);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            g_charge(3);
            g_set_gpr(4, p);
            g_set_gpr(3, frame + 0xC);
            g_call_from(COPY_WORD_801BF40C, 0x801BF02Cu);
            g_charge(3);
            g_set_gpr(3, frame + 0x18);
            g_set_gpr(4, frame + 0xC);
            g_call_from(WORDS_DIFFER_8018764C, 0x801BF038u);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) {
                walk = 0;
            } else {
                g_charge(1);
            }
        }
    }
    if (walk) {
        for (;;) {
            g_charge(3);
            g_set_gpr(3, frame + 0x1C);
            g_set_gpr(4, frame + 0x18);
            g_call_from(WORDS_DIFFER_8018764C, 0x801BF070u);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0)
                break;
            g_charge(4);
            g_set_gpr(3, frame + 0x14);
            g_set_gpr(4, frame + 0x1C);
            g_set_gpr(5, 0);
            g_call_from(CALL_801BF39C, 0x801BF054u);
            g_charge(4);
            g_set_gpr(4, p);
            g_set_gpr(3, frame + 0x10);
            g_set_gpr(5, frame + 0x14);
            g_call_from(CALL_801BF2E8, 0x801BF064u);
        }
        g_charge(3);
        g_set_gpr(3, frame + 0x20);
        g_set_gpr(4, frame + 0x1C);
        g_call_from(COPY_WORD_801BF2DC, 0x801BF084u);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, p);
        g_call_from(GET_WORD_PLUS4_801BF2D0, 0x801BF090u);
        g_charge(4);
        uint32_t at = g_gpr(3);
        g_set_gpr(3, p);
        g_set_gpr(4, g_read32(at));
        g_call_from(CALL_801BF128, 0x801BF0A0u);
        g_charge(4);
        g_set_gpr(4, 0x80240000u);
        g_set_gpr(3, p);
        g_set_gpr(31, TREE_END);
        g_call_from(READ_WORD_PLUS4_80187598, 0x801BF0B0u);
        g_charge(5);
        g_write32(g_gpr(3), TREE_END);
        g_set_gpr(3, p);
        g_write32(p + 8, 0);
        g_call_from(GET_WORD_801BEB34, 0x801BF0C4u);
        g_charge(3);
        uint32_t w = g_gpr(3);
        g_set_gpr(31, w);
        g_set_gpr(3, p);
        g_call_from(GET_WORD_801BF120, 0x801BF0D0u);
        g_charge(3);
        g_write32(g_gpr(3), w);
        g_set_gpr(3, p);
        g_call_from(GET_WORD_801BEB34, 0x801BF0DCu);
        g_charge(3);
        w = g_gpr(3);
        g_set_gpr(31, w);
        g_set_gpr(3, p);
        g_call_from(GET_WORD_PLUS8_801BF114, 0x801BF0E8u);
        g_charge(4);
        g_write32(g_gpr(3), w);
        g_set_gpr(4, p);
        g_set_gpr(3, frame + 0x20);
        g_call_from(COPY_WORD_OF_WORD_801BF418, 0x801BF0F8u);
    }
    g_charge(7);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    leave_frame(frame, 0x30);
}

// 801BF450 (P, flags) -> P: when P is set, P's word +0 = 80238390, 801BF990 (P + 0x40,
// -1), 801BF4D4 (P + 0x28, -1) (skipped only when P + 0x28 is zero, which no object is),
// 801AC478 (P, 0), and 801968E4 (P) when flags as a signed halfword is above 0: a
// destructor with "delete" on its flag, by the shape (a guess). Frame 0x10: r31 at +0xC
// (flags), r30 at +8 (P). Caller: 801C0D98 (in 801C0CF4). Time: 8; then 6, 2, 3 (the
// second call), 3, 2, 2 (the last call); 8 at the end.
void DestroyObject80238390_801BF450(void) {
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    uint32_t frame = enter_frame(0x10);
    save_reg(31, frame + 0xC);
    g_set_gpr(31, flags);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(8);
    if (p != 0) {
        g_charge(6);
        g_set_gpr(3, p + 0x40);
        g_set_gpr(4, 0xFFFFFFFFu);
        g_write32(p, VTABLE_80238390);
        g_call_from(RELEASE_801BF990, 0x801BF484u);
        g_charge(2);
        if (p + 0x28 != 0) {
            g_charge(3);
            g_set_gpr(3, p + 0x28);
            g_set_gpr(4, 0xFFFFFFFFu);
            g_call_from(CALL_801BF4D4, 0x801BF498u);
        }
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, 0);
        g_call_from(CALL_801AC478, 0x801BF4A4u);
        g_charge(2);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call_from(CALL_801968E4, 0x801BF4B4u);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    leave_frame(frame, 0x10);
    G_RETURN(p);
}

// 801BF654 (P) -> P: 801AC4F8 (P); P's word +0 = 80238390, +0x18 = 0.0, +0x1C = 1.0
// (singles from 805DC140 and 805DC144, f1 and f0); 80199078 (P + 0x20); bytes +0x2C = 0,
// +0x34 = the byte at 805D98D8 (also stored at frame + 8), +0x35 = the byte at frame +
// 0xC (a byte of the frame the original never writes: what an earlier callee left there,
// copied as it is); a 0x1C-byte block from 80196798 with words +4 = 80238FC8, +0xC = 0,
// P +0x28 = it, P +0x30 = 0, the block's +0 and +8 = itself; +0x38 = 0.5 (805DC148, f0),
// byte +0x3C = 0; 801BF980 (P + 0x40); byte +0x3C = 0x1C. A constructor: a header node
// of an empty tree at +0x28, by the look of it (as calls_r11k.c), not checked. Float
// registers: f1 = the single 0.0 from 805DC140 and f0 = 1.0 from 805DC144 (both halves)
// before 80199078, f0 = 0.5 from 805DC148 before 801BF980; after that what the callees
// leave. Frame 0x20, r31 at +0x1C (P). Callers: 801C0E38 (in 801C0E24), 801C0E8C (in
// 801C0E6C). Time: 6, 9, 9, 16, 9.
void ConstructObject80238390_801BF654(void) {
    uint32_t p = G_ARG(0);
    uint32_t frame = enter_frame(0x20);
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    g_charge(6);
    g_call_from(CALL_801AC4F8, 0x801BF668u);
    g_charge(9);
    g_set_gpr(3, 0x80240000u);
    uint32_t zero_bits = g_read32(0x805DC140u);
    g_set_fpr_single(1, single_from_bits(zero_bits));
    uint32_t one_bits = g_read32(0x805DC144u);
    g_set_fpr_single(0, single_from_bits(one_bits));
    g_write32(p, VTABLE_80238390);
    g_set_gpr(3, p + 0x20);
    g_write32(p + 0x18, zero_bits);
    g_write32(p + 0x1C, one_bits);
    g_call_from(NOTHING_80199078, 0x801BF68Cu);
    g_charge(9);
    uint8_t flag = g_read8(0x805D98D8u);
    g_set_gpr(5, flag);
    g_set_gpr(4, 0);
    uint8_t left = g_read8(frame + 0xC);
    g_set_gpr(3, 0x1C);
    g_write8(p + 0x2C, 0);
    g_write8(p + 0x34, flag);
    g_write8(frame + 8, flag);
    g_write8(p + 0x35, left);
    g_call_from(CALL_80196798, 0x801BF6B0u);
    g_charge(16);
    uint32_t node = g_gpr(3);
    g_set_gpr(4, TREE_END);
    uint32_t half_bits = g_read32(0x805DC148u);
    g_set_fpr_single(0, single_from_bits(half_bits));
    g_write32(node + 4, TREE_END);
    g_write32(node + 0xC, 0);
    g_write32(p + 0x28, node);
    g_set_gpr(3, p + 0x40);
    g_write32(p + 0x30, 0);
    uint32_t header = g_read32(p + 0x28);
    g_write32(header, header);
    header = g_read32(p + 0x28);
    g_set_gpr(4, header);
    g_write32(header + 8, header);
    g_write32(p + 0x38, half_bits);
    g_write8(p + 0x3C, 0);
    g_call_from(SET_WORD_801BF980, 0x801BF6F0u);
    g_charge(9);
    g_write8(p + 0x3C, 0x1C);
    load_reg(31, frame + 0x1C);
    leave_frame(frame, 0x20);
    G_RETURN(p);
}

// The test shared by the three below: is the block b the shared one (its words +4 and +8
// equal those of 805D9730)? r4 = the answer, r3 = the last word read, as the original
// leaves them. Time: `first` up to the first compare (which reads 805D9730 and b +4), 5
// for the second, 1 when both match. Returns 1 when shared.
static int is_shared_block(uint32_t b, unsigned first) {
    g_set_gpr(4, 0);
    uint32_t mark = g_read32(SHARED_BLOCK_805D9730);
    g_set_gpr(3, mark);
    if (mark != g_read32(b + 4)) {
        g_charge(first);
        return 0;
    }
    g_charge(first + 5);
    g_set_gpr(3, SHARED_BLOCK_805D9730);
    uint32_t w8 = g_read32(b + 8);
    mark = g_read32(SHARED_BLOCK_805D9730 + 4);
    g_set_gpr(3, mark);
    if (mark != w8)
        return 0;
    g_charge(1);
    g_set_gpr(4, 1);
    return 1;
}

// The drop of a block b that is not the shared one: its count (word +0) less 1, written
// and read back; at 0, with b's word +0xC 0, 8019A07C (8019ABA8 (), b). Time: 2, then 6;
// 3; 1 and 2 for the calls. `sites` are the original's two bl addresses.
static void drop_block(uint32_t b, int shared, uint32_t site_pool, uint32_t site_free) {
    g_charge(2);
    if (shared)
        return;
    g_charge(6);
    uint32_t count = g_read32(b);
    g_set_gpr(3, count);
    g_write32(b, count - 1);
    if ((int32_t)g_read32(b) != 0)
        return;
    g_charge(3);
    if (g_read32(b + 0xC) != 0)
        return;
    g_charge(1);
    g_call_from(CALL_8019ABA8, site_pool);
    g_charge(2);
    g_set_gpr(4, b);
    g_call_from(CALL_8019A07C, site_free);
}

// 801BF990 (h, flags) -> h: when h is set, drops the block at h's word +0 (see drop_block;
// the shared block 805D9730's twin is not dropped), then 80010508 (h) when flags as a
// signed halfword is above 0: a destructor with "delete" on its flag, by the shape (a
// guess). Frame 0x20: r31 at +0x1C (the block), r30 at +0x18 (flags), r29 at +0x14 (h).
// Caller: 801BF484 (in 801BF450). Time: 9; 6 and 5, 1 for the test; 2, 6, 3, 1, 2 for the
// drop; 2, 2; 9 at the end.
void ReleaseHandle_801BF990(void) {
    uint32_t h = G_ARG(0), flags = G_ARG(1);
    uint32_t frame = enter_frame(0x20);
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, flags);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, h);
    g_charge(9);
    if (h != 0) {
        uint32_t b = g_read32(h);
        g_set_gpr(31, b);
        int shared = is_shared_block(b, 6);
        drop_block(b, shared, 0x801BFA10u, 0x801BFA18u);
        g_charge(2);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, h);
            g_call_from(CALL_80010508, 0x801BFA28u);
        }
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    leave_frame(frame, 0x20);
    G_RETURN(h);
}

// 801C0F24 (h, src) -> h: drops the block at h's word +0 (as 801BF990), then h's word +0
// = 803B58C8 when src is 0, else 801992C0 (8019ABA8 (), src + 4). An assignment of a
// handle from a pointer, by the shape (a guess). Frame 0x20: r31 at +0x1C (the block),
// r30 at +0x18 (src), r29 at +0x14 (h). Caller: 801C0D8C (in 801C0CF4). Time: 14 (with
// the first compare), 5, 1 for the test; 2, 6, 3, 1, 2 for the drop; 2, then 4 or 1, 2,
// 1; 9 at the end.
void AssignHandle_801C0F24(void) {
    uint32_t h = G_ARG(0), src = G_ARG(1);
    uint32_t frame = enter_frame(0x20);
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, src);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, h);
    uint32_t b = g_read32(h);
    g_set_gpr(31, b);
    int shared = is_shared_block(b, 14);
    drop_block(b, shared, 0x801C0FA0u, 0x801C0FA8u);
    g_charge(2);
    if (src == 0) {
        g_charge(4);
        g_set_gpr(3, 0x803B0000u);
        g_write32(h, EMPTY_BLOCK_803B58C8);
    } else {
        g_charge(1);
        g_call_from(CALL_8019ABA8, 0x801C0FC4u);
        g_charge(2);
        g_set_gpr(4, src + 4);
        g_call_from(CALL_801992C0, 0x801C0FCCu);
        g_charge(1);
        g_write32(h, g_gpr(3));
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    leave_frame(frame, 0x20);
    G_RETURN(h);
}

// 801C1060 (h, src): when the block at h's word +0 has words +4, +8 other than src's
// words +0, +4, drops it (as 801BF990) and h's word +0 = 801992C0 (8019ABA8 (), src);
// otherwise nothing is written. r3 is left as the original leaves it: the block's word +8
// when they match, else 801992C0's result (INT). Frame 0x20: r31 at +0x1C (the block),
// r30 at +0x18 (src), r29 at +0x14 (h). Caller: 801C0B68 (in 801C0B48). Time: 14, then 4
// (first words equal) and 1 when the second differ, or 1; 2; then 5, 5, 1 for the test;
// 2, 6, 3, 1, 2 for the drop; 1, 2, 1; 8 at the end.
void AssignHandleIfOther_801C1060(void) {
    uint32_t h = G_ARG(0), src = G_ARG(1);
    uint32_t frame = enter_frame(0x20);
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, src);
    g_set_gpr(4, 0);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, h);
    uint32_t b = g_read32(h);
    g_set_gpr(31, b);
    uint32_t s0 = g_read32(src);
    uint32_t b4 = g_read32(b + 4);
    g_set_gpr(3, b4);
    g_charge(14);
    int differ;
    if (b4 != s0) {
        g_charge(1);
        differ = 1;
    } else {
        g_charge(4);
        uint32_t b8 = g_read32(b + 8);
        g_set_gpr(3, b8);
        if (b8 == g_read32(src + 4)) {
            differ = 0;
        } else {
            g_charge(1);
            differ = 1;
        }
    }
    g_set_gpr(4, (uint32_t)differ);
    g_charge(2);
    if (differ) {
        int shared = is_shared_block(b, 5);
        drop_block(b, shared, 0x801C110Cu, 0x801C1114u);
        g_charge(1);
        g_call_from(CALL_8019ABA8, 0x801C1118u);
        g_charge(2);
        g_set_gpr(4, src);
        g_call_from(CALL_801992C0, 0x801C1120u);
        g_charge(1);
        g_write32(h, g_gpr(3));
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    leave_frame(frame, 0x20);
}

// 801C1A6C (): when the word at 805D98E8 is set: 801D9AE4 (), 801D984C (), 801D9DFC (that
// word, 1), and the word cleared. What the word holds is not known (a handle, by its
// use). Frame 0x10, no saved register, on both paths. r3 is left as the original leaves
// it: unchanged when the word is 0, else 801D9DFC's result (INT). Caller: 80195540 (in
// 80195504). Time: 6; 1, 1, 3, 2 when set; 5 at the end.
void CloseHandle805D98E8_801C1A6C(void) {
    enum { HANDLE = 0x805D98E8 };
    uint32_t frame = enter_frame(0x10);
    g_charge(6);
    if (g_read32(HANDLE) != 0) {
        g_charge(1);
        g_call_from(CALL_801D9AE4, 0x801C1A84u);
        g_charge(1);
        g_call_from(CALL_801D984C, 0x801C1A88u);
        g_charge(3);
        g_set_gpr(3, g_read32(HANDLE));
        g_set_gpr(4, 1);
        g_call_from(CALL_801D9DFC, 0x801C1A94u);
        g_charge(2);
        g_write32(HANDLE, 0);
    }
    g_charge(5);
    leave_frame(frame, 0x10);
}

// ---------------------------------------------------------------------------------
// 801C70A0, 801C753C, 801C87E8

// 801C70A0 (out, tree, key) -> byte: walks the tree whose root is the word at
// 801C74CC (tree) (tree's word +4, read +0), from node n: k = 801C74B4 (n) (n + 0x10),
// and 80194388 (tree + 0xD, 801C74BC (frame + 8, key), k) decides left (n's word +0) or
// right (+8), remembering the last node in r31 and the last answer in r25, down to the
// end node 80238FC8. Then, by the byte at tree +4 and the comparisons of 80187678 and
// 80194388, one of four results is written into the record at frame + 0x28 by 801C64A8
// (frame + 0x28, a record that 801C7310 builds at frame + 0x14, + 0x20 or + 0x24, or the
// one at frame + 0x10, and the address of one of the bytes 805D81CC-805D81CF); out's word
// +0 and byte +4 are then that record's word and byte, and r3 the byte. A lower-bound
// search with an insertion hint in a map, by the shape (a guess; what the bytes at
// 805D81CC-F are is not known). Frame 0x50, r25-r31 by stmw at +0x34: during the walk
// r25 the answer, r26 80238FC8, r27 out, r28 tree, r29 key, r30 the node, r31 the last
// node; after it r26 the result of 801C74BC (frame + 0xC, key) on the fourth path.
// Callers: 801C59E8, 801C5CB4 (in 801C56A4), 801C8260 (in 801C7EFC). Time: 19, 3, 5; per
// node 3, 4, 4, 3 and 2 or 1; per test 2; 3; then 6, 4, 1 (byte +4 set); or 3, 3, 2, and
// 3, 3, 2, 6, 4, 1 or 3, 3, 2, 2 and on; 3, 3, 1, 4, 2, then 6, 4, 1 or 4; 20 at the end.
void FindInsertPosition_801C70A0(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    uint32_t frame = enter_frame(0x50);
    save_regs_from(25, frame + 0x34);
    g_set_gpr(28, tree);
    g_set_gpr(27, out);
    g_set_gpr(29, key);
    g_set_gpr(3, tree);
    g_charge(19);
    g_call_from(READ_WORD_PLUS4_801C74CC, 0x801C70C0u);
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(30, node);
    g_set_gpr(3, tree);
    g_call_from(GET_WORD_801C74C4, 0x801C70CCu);
    g_charge(5);
    g_set_gpr(4, 0x80240000u);
    uint32_t last = g_gpr(3);
    g_set_gpr(31, last);
    uint32_t answer = 1;
    g_set_gpr(25, answer);
    g_set_gpr(26, TREE_END);
    for (;;) {
        g_charge(2);
        if (node == TREE_END)
            break;
        g_charge(3);
        last = node;
        g_set_gpr(31, last);
        g_set_gpr(3, node);
        g_call_from(PLUS10_801C74B4, 0x801C70ECu);
        g_charge(4);
        uint32_t k = g_gpr(3);
        g_set_gpr(25, k);
        g_set_gpr(4, key);
        g_set_gpr(3, frame + 8);
        g_call_from(RETURN_SECOND_801C74BC, 0x801C70FCu);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, k);
        g_set_gpr(3, tree + 0xD);
        g_call_from(KEY_LESS_80194388, 0x801C710Cu);
        g_charge(3);
        answer = g_gpr(3);
        g_set_gpr(25, answer);
        if ((answer & 0xFF) != 0) {
            g_charge(2);
            node = g_read32(node);
        } else {
            g_charge(1);
            node = g_read32(node + 8);
        }
        g_set_gpr(30, node);
    }
    g_charge(3);
    if (g_read8(tree + 4) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, node);
        g_set_gpr(6, last);
        g_set_gpr(7, key);
        g_set_gpr(3, frame + 0x14);
        g_call_from(CALL_801C7310, 0x801C7150u);
        g_charge(4);
        g_set_gpr(3, frame + 0x28);
        g_set_gpr(4, frame + 0x14);
        g_set_gpr(5, 0x805D81CCu);
        g_call_from(STORE_WORD_AND_BYTE_801C64A8, 0x801C7160u);
        g_charge(1);
    } else {
        g_charge(3);
        g_set_gpr(4, last);
        g_set_gpr(3, frame + 0x18);
        g_call_from(STORE_WORD_801C6FE8, 0x801C7170u);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, frame + 0x10);
        g_call_from(COPY_WORD_801C7B18, 0x801C717Cu);
        g_charge(2);
        int done = 0;
        if ((answer & 0xFF) != 0) {
            g_charge(3);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0x1C);
            g_call_from(COPY_WORD_BEHIND_801C7300, 0x801C7190u);
            g_charge(3);
            g_set_gpr(3, frame + 0x10);
            g_set_gpr(4, frame + 0x1C);
            g_call_from(WORDS_EQUAL_80187678, 0x801C719Cu);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(6);
                g_set_gpr(4, tree);
                g_set_gpr(5, node);
                g_set_gpr(6, last);
                g_set_gpr(7, key);
                g_set_gpr(3, frame + 0x20);
                g_call_from(CALL_801C7310, 0x801C71BCu);
                g_charge(4);
                g_set_gpr(3, frame + 0x28);
                g_set_gpr(4, frame + 0x20);
                g_set_gpr(5, 0x805D81CDu);
                g_call_from(STORE_WORD_AND_BYTE_801C64A8, 0x801C71CCu);
                g_charge(1);
                done = 1;
            } else {
                g_charge(2);
                g_set_gpr(3, frame + 0x10);
                g_call_from(CALL_801C7278, 0x801C71D8u);
            }
        }
        if (!done) {
            g_charge(3);
            g_set_gpr(4, key);
            g_set_gpr(3, frame + 0xC);
            g_call_from(RETURN_SECOND_801C74BC, 0x801C71E4u);
            g_charge(3);
            uint32_t k = g_gpr(3);
            g_set_gpr(26, k);
            g_set_gpr(3, frame + 0x10);
            g_call_from(GET_WORD_801C7270, 0x801C71F0u);
            g_charge(1);
            g_call_from(PLUS10_801C74B4, 0x801C71F4u);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, k);
            g_set_gpr(3, tree + 0xD);
            g_call_from(KEY_LESS_80194388, 0x801C7204u);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(6);
                g_set_gpr(4, tree);
                g_set_gpr(5, node);
                g_set_gpr(6, last);
                g_set_gpr(7, key);
                g_set_gpr(3, frame + 0x24);
                g_call_from(CALL_801C7310, 0x801C7224u);
                g_charge(4);
                g_set_gpr(3, frame + 0x28);
                g_set_gpr(4, frame + 0x24);
                g_set_gpr(5, 0x805D81CEu);
                g_call_from(STORE_WORD_AND_BYTE_801C64A8, 0x801C7234u);
                g_charge(1);
            } else {
                g_charge(4);
                g_set_gpr(3, frame + 0x28);
                g_set_gpr(4, frame + 0x10);
                g_set_gpr(5, 0x805D81CFu);
                g_call_from(STORE_WORD_AND_BYTE_801C64A8, 0x801C7248u);
            }
        }
    }
    g_charge(20);
    uint8_t byte = g_read8(frame + 0x2C);
    g_write32(out, g_read32(frame + 0x28));
    g_write8(out + 4, byte);
    load_regs_from(25, frame + 0x34);
    leave_frame(frame, 0x50);
    G_RETURN(byte);
}

// 801C753C (out, &string, &word) -> out: n = strlen of the string (its low 16 bits), 0
// for a null pointer; out's word +0 = the word at 805D83A8 when n is 0, else a block of
// n + 1 bytes from 80196798 into which 8019699C copies the string with its terminator;
// out +4 = the word at &word. A string object's copy, by the shape (a guess; 805D83A8 by
// its use an empty string's address). Frame 0x20: r31 at +0x1C (n), r30 at +0x18 (&string,
// then the string), r29 at +0x14 (&word), r28 at +0x10 (out). Callers: 801C59D4, 801C5CA0
// (in 801C56A4), 801C824C (in 801C7EFC). Time: 13; 1, 2 or 1; 3; then 3, or 2, 5; 12 at
// the end.
void CopyStringAndWord_801C753C(void) {
    uint32_t out = G_ARG(0), ref = G_ARG(1), wordp = G_ARG(2);
    uint32_t frame = enter_frame(0x20);
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, ref);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, wordp);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, out);
    uint32_t s = g_read32(ref);
    g_set_gpr(3, s);
    g_charge(13);
    uint32_t n;
    if (s != 0) {
        g_charge(1);
        g_call_from(STRLEN_800187A0, 0x801C7570u);
        g_charge(2);
        n = g_gpr(3) & 0xFFFF;
    } else {
        g_charge(1);
        n = 0;
    }
    g_charge(3);
    g_set_gpr(31, n);
    uint32_t str = g_read32(ref);
    g_set_gpr(30, str);
    if (n == 0) {
        g_charge(3);
        g_write32(out, g_read32(0x805D83A8u));
    } else {
        g_charge(2);
        g_set_gpr(3, n + 1);
        g_call_from(CALL_80196798, 0x801C759Cu);
        g_charge(5);
        g_write32(out, g_gpr(3));
        g_set_gpr(4, str);
        g_set_gpr(5, n + 1);
        g_set_gpr(3, g_read32(out));
        g_call_from(MEMMOVE_8019699C, 0x801C75B0u);
    }
    g_charge(12);
    uint32_t w = g_read32(wordp);
    g_write32(out + 4, w);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    leave_frame(frame, 0x20);
    G_RETURN(out);
}

// The tree header of 801C87E8: a 0x18-byte node from 80196798 (r3 = 0x18 already set),
// with words +4 = 80238FC8, +0xC = 0; the object's word +at = it, +at + 8 = 0, the node's
// +0 and +8 = itself; then registered with 8001DF18 (object + at, fn, record). r31 holds
// the static object 803B5F60. Time: 16 before the call.
static void build_tree_header(uint32_t obj, uint32_t at, uint32_t fn, uint32_t record,
                              uint32_t site) {
    g_charge(16);
    uint32_t node = g_gpr(3);
    g_set_gpr(5, TREE_END);
    g_set_gpr(4, 0x801D0000u);
    g_write32(node + 4, TREE_END);
    g_set_gpr(4, fn);
    g_set_gpr(5, record);
    g_write32(node + 0xC, 0);
    g_write32(obj + at, node);
    g_set_gpr(3, obj + at);
    g_write32(obj + at + 8, 0);
    uint32_t header = g_read32(obj + at);
    g_write32(header, header);
    header = g_read32(obj + at);
    g_set_gpr(6, header);
    g_write32(header + 8, header);
    g_call_from(REGISTER_OBJECT_8001DF18, site);
}

// Before each 0x18-byte block of 801C87E8: the object's byte +at = 0, +at + 8 = the byte
// at `flag`, +at + 9 = the byte at frame + `left` (a byte of the frame the original never
// writes, copied as it is); the flag's byte also at frame + `store`; then 80196798 (0x18).
// Time: 9 before the call.
static void take_tree_block(uint32_t obj, uint32_t frame, uint32_t at, uint32_t flag,
                            uint32_t left, uint32_t store, uint32_t site) {
    g_charge(9);
    uint8_t f = g_read8(flag);
    g_set_gpr(5, f);
    g_set_gpr(4, 0);
    uint8_t l = g_read8(frame + left);
    g_set_gpr(3, 0x18);
    g_write8(obj + at, 0);
    g_write8(obj + at + 8, f);
    g_write8(frame + store, f);
    g_write8(obj + at + 9, l);
    g_call_from(CALL_80196798, site);
}

// 801C87E8 (): the start-up initialiser of the static object at 803B5F60: 8019BCCC
// (803B5F6C, 801F7130, 0x30, 3, 803B5894, 801C877C, 0), registered with 8001DF18
// (803B5F6C, 8019BC90, 803B5F60); then two empty trees (as 801BF654's) at +0x48 and
// +0x64, with the bytes +0x4C/+0x54/+0x55 and +0x68/+0x70/+0x71 set from 805D98F0 and
// 805D98F4 and the frame, each registered with 8001DF18 (803B5FA8, 801C8DE8, 803B5F9C)
// and (803B5FC4, 801C8918, 803B5FB8). What the object is is not known. r3 is left as the
// last 8001DF18 leaves it (INT). Frame 0x20, r31 at +0x1C (803B5F60). No direct caller:
// run once at start-up, through a pointer. Time: 17, 4, 9, 16, 9, 16, 6.
void BuildStatic803B5F60_801C87E8(void) {
    enum { OBJ = 0x803B5F60 };
    uint32_t frame = enter_frame(0x20);
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, OBJ);
    g_charge(17);
    g_set_gpr(4, 0x801F7130u);
    g_set_gpr(5, 0x30);
    g_set_gpr(6, 3);
    g_set_gpr(7, 0x803B5894u);
    g_set_gpr(8, 0x801C877Cu);
    g_set_gpr(9, 0);
    g_set_gpr(3, OBJ + 0xC);
    g_call_from(INIT_OBJECT_8019BCCC, 0x801C8828u);
    g_charge(4);
    g_set_gpr(4, 0x8019BC90u);
    g_set_gpr(5, OBJ);
    g_call_from(REGISTER_OBJECT_8001DF18, 0x801C8838u);
    take_tree_block(OBJ, frame, 0x4C, 0x805D98F0u, 0x14, 0x10, 0x801C885Cu);
    build_tree_header(OBJ, 0x48, 0x801C8DE8u, OBJ + 0x3C, 0x801C889Cu);
    take_tree_block(OBJ, frame, 0x68, 0x805D98F4u, 0xC, 8, 0x801C88C0u);
    build_tree_header(OBJ, 0x64, 0x801C8918u, OBJ + 0x58, 0x801C8900u);
    g_charge(6);
    load_reg(31, frame + 0x1C);
    leave_frame(frame, 0x20);
}
