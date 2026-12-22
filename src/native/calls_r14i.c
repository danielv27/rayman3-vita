// Round 14 batch i: functions of 80130628-8013CE88 that call other game functions.
//
// Most belong to what looks like the game's script interpreter (as described in
// handlers_r10f.c): handlers of the shape (context, node, out) -> next node, where the
// signed word at node - 0xC selects a variant, 80136234 (context, node, out) evaluates
// the next argument into out and returns the node after it, and a result is left at
// out + 0 with a type word at out + 0xC (6 with integers, 0x14 with flag bytes). The
// state words at 805D9298-805D92A4 (a depth byte at 805D9299, a node at 805D929C, the
// current record at 805D92A4, a slot index byte at 805D92A2, flag bytes at 805D9298 and
// 805D92A1) belong to the code that walks those scripts. Others keep doubly linked lists
// of 0xC-byte heads and 0x20/0x1C-byte entries under the pair 80137BA8/80137BCC (by
// their place around every list change, a lock and an unlock: a guess), allocate with
// 8006D044 (size, 1) and free with 8006D160 (&p, 1) (by the arguments, a guess), or set
// up a table of 0x74-byte slots at 8050D040. All of that is read from how the code uses
// the words; what the records are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3, `mullw` and
// `mulhw(u)` 5, `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Stack frames: every function that calls builds its original's frame around its calls,
// on every path: the back chain at sp - size, the return address g_lr() at sp + 4, each
// register the original saves written to its slot (stmw ones too), r1 at the frame
// during the calls, each callee-saved register holding during a call what the original
// has in it there, temporaries in the frame written where and when the original writes
// them; at the end the saved registers are loaded back from their slots, as the
// original does, and r1 is put back. Each callee gets the argument registers the
// original sets; the others are left as the previous callee left them. A callee called
// from more than one place, or from inside a loop, is called with g_call_from and the
// address of the bl it stands for. Functions whose callers may read r3 are declared INT
// and leave it exactly as the original does.
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    MEMSET_80003100 = 0x80003100,       // (to, byte, size), not native (by its arguments)
    MEMCPY_800031EC = 0x800031EC,       // (to, from, size), not native (by its arguments)
    TO_CASE_80014008 = 0x80014008,      // (char) -> char; not native (a case change: guess)
    FIND_IN_STRING_800182F0 = 0x800182F0,  // (string, part) -> address or 0; not native
    STRCPY_800186E8 = 0x800186E8,       // strcpy (named so by tools/disasm.py)
    STRLEN_800187A0 = 0x800187A0,       // strlen (named so by tools/disasm.py)
    ADDRESS_803DCC50_800306D4 = 0x800306D4,  // () -> 803DCC50 (native)
    SET_WORD_805D84E4_800306E0 = 0x800306E0, // (v) (native)
    COUNT_UP_805D84E0_800306E8 = 0x800306E8, // () -> a byte (native)
    CALL_800308B8 = 0x800308B8,         // 10 arguments; not native, not read here
    REPORT_80030A20 = 0x80030A20,       // (text, text, n); not native, not read here
    GET_FIELD0C_OR_ZERO_8004ED44 = 0x8004ED44,  // GetField0COrZero (native)
    RETURN_ONE_8005E9F0 = 0x8005E9F0,   // ReturnOne_8005E9F0 (native)
    GET_WORD4_8006C4CC = 0x8006C4CC,    // GetWord4_8006C4CC (p) -> the word at p + 4 (native)
    ALLOC_8006D044 = 0x8006D044,        // (size, 1) -> p or 0; not native
    FREE_8006D160 = 0x8006D160,         // (&p, 1); not native
    SET_AXES_80079EB0 = 0x80079EB0,     // (m, &x, &y, &z); not native
    GET_FIELD24_8007D8E8 = 0x8007D8E8,  // GetField24_8007D8E8 (native)
    RANGE_SLOT_SET_8008BDB8 = 0x8008BDB8,  // RangeSlot_Set_8008BDB8 (native)
    CALL_8008BEE8 = 0x8008BEE8,         // (byte, 4, 100000); not native
    STAMP28_SET_80096C6C = 0x80096C6C,  // Stamp28_Set (native)
    CALL_WITH_TEMP_80096A54 = 0x80096A54,  // CallWithTemp_80096A54 (native)
    TIMER_SET_UP_ONCE_8009F0B8 = 0x8009F0B8,  // TimerSetUpOnce_8009F0B8 (native)
    HANDLER_TABLE_B_BYTE4_80106B20 = 0x80106B20,  // HandlerTableB_Byte4 (native)
    TABLE_8022A248_BYTE4_80106B74 = 0x80106B74,   // Table8022A248_Byte4 (native)
    TABLE_WORD_80106BD0 = 0x80106BD0,   // TableWord_80106BD0 (native)
    PENDING_TAKE_8011C920 = 0x8011C920, // Pending805D9258_Take (flag, value, out) (native)
    TAKE_RECORD554_80131CF0 = 0x80131CF0,  // TakeRecord554_80131CF0 (native)
    CALL_80131F48 = 0x80131F48,         // not native, not read here
    CALL_80132104 = 0x80132104,         // not native, not read here
    TABLE_SEARCH_BYTE65_80133A1C = 0x80133A1C,  // TableSearchByte65 (native)
    RECORD68_FIND_80133A74 = 0x80133A74,        // Record68_Find_80133A74 (native)
    FIRST_RECORD68_80133AD8 = 0x80133AD8,       // FirstRecord68WithByte64Zero (native)
    FILL_CURRENT_SLOT_80133BB4 = 0x80133BB4,    // FillCurrentSlot_80133BB4 (native)
    CLEAR_CURRENT_SLOT_80133C20 = 0x80133C20,   // ClearCurrentSlot_80133C20 (native)
    CLEAR_SLOTS_ABOVE_80133C88 = 0x80133C88,    // ClearSlotsAbove_80133C88 (native)
    SELECT_ENTRY_80133E68 = 0x80133E68,         // Record68_SelectEntry_80133E68 (native)
    ALLOC_ZEROED_801344B0 = 0x801344B0,         // BumpAllocZeroed_801344B0 (native)
    ALLOC_RECORD_C_801344F4 = 0x801344F4,       // BumpAllocRecordC_801344F4 (native)
    ALLOC_RECORD18_801346A8 = 0x801346A8,       // BumpAllocRecord18_801346A8 (native)
    SIZE_OF_KIND_80134958 = 0x80134958, // (kind, byte) -> a size; not native
    NEXT_NOT_DEEPER_80135F98 = 0x80135F98,      // NextNotDeeperEntry_80135F98 (native)
    CALL_80135FEC = 0x80135FEC,         // (context, word) -> byte; not native
    CALL_80136030 = 0x80136030,         // (context, node, word, out); not native
    EVAL_ARG_80136234 = 0x80136234,     // (context, node, out) -> next node; not native
    MERGE_FLAGS_80136284 = 0x80136284,  // Flags805D9291_Merge_80136284 (native)
    STEP_80136318 = 0x80136318,         // (in this batch)
    REPORT_8013756C = 0x8013756C,       // (code, 0); not native (an error report: guess)
    NEW_HEAD_8013769C = 0x8013769C,     // (in this batch)
    CALL_801376F0 = 0x801376F0,         // (head); not native
    NEW_ENTRY_80137AD4 = 0x80137AD4,    // (in this batch)
    LOCK_80137BA8 = 0x80137BA8,         // (); not native
    UNLOCK_80137BCC = 0x80137BCC,       // (); not native
    NEW_ITEM_801392E8 = 0x801392E8,     // (in this batch)
    CALL_8013B3A8 = 0x8013B3A8,         // not native, not read here
    CALL_8013B3FC = 0x8013B3FC,         // not native, not read here
    FIND_8013B73C = 0x8013B73C,         // (path) -> word; not native
    CALL_8013B7D4 = 0x8013B7D4,         // not native, not read here
    MAKE_PATH_8013B94C = 0x8013B94C,    // (in this batch)
    SET_UP_SLOT_8013C570 = 0x8013C570,  // (in this batch)
    SLOT_GET_SLOT60_8013C84C = 0x8013C84C,  // Table8050D040_GetSlot60 (native)
    SLOT_GET_8013C874 = 0x8013C874,     // Table8050D040_Get (native)
    CALL_8013D204 = 0x8013D204,         // (); not native

    BYTE_805D7840 = 0x805D7840,         // a byte, 0xFF until set (r13 - 0x7740)
    TEXT_805D77FC = 0x805D77FC,         // r13 - 0x7784, passed to 80030A20
    TEXT_8022CAC4 = 0x8022CAC4,         // passed to 80030A20
    BYTE_805D85F0 = 0x805D85F0,
    SCRIPT_FLAG_805D9298 = 0x805D9298,
    SCRIPT_DEPTH_805D9299 = 0x805D9299,
    SCRIPT_NODE_805D929C = 0x805D929C,
    SCRIPT_FLAG_805D92A1 = 0x805D92A1,
    SCRIPT_SLOT_805D92A2 = 0x805D92A2,
    SCRIPT_RECORD_805D92A4 = 0x805D92A4,
    BUSY_805D9344 = 0x805D9344,
    BUSY_805D9348 = 0x805D9348,
    ZERO_805DB67C = 0x805DB67C,         // the single 0.0 (r2 - 0x6364)
    ONE_805DB69C = 0x805DB69C,          // the single 1.0 (r2 - 0x6344)
    ZERO_805DB7D8 = 0x805DB7D8,         // the single 0.0 (r2 - 0x6208)
    SLOTS_8050D040 = 0x8050D040,        // 0x40 bytes cleared at start-up
};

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

// stw rN to its slot / lwz rN back, as the prologue and epilogue do.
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

// srawi r, x, 4 then addze: x / 16 rounded toward zero, as a halfword (extsh).
static int32_t div16_half(int32_t x) {
    int32_t q = x >> 4;
    if (x < 0 && (x & 0xF) != 0) q += 1;
    return (int32_t)(int16_t)q;
}

// The remainder the original computes next to div16_half: ((x << 28) - s) rotated left
// by 4, plus s, s being the sign bit of x; as a halfword (extsh).
static int32_t rem16_half(int32_t x) {
    uint32_t s = (uint32_t)x >> 31;
    uint32_t v = ((uint32_t)x << 28) - s;
    v = (v << 4) | (v >> 28);
    v += s;
    return (int32_t)(int16_t)(uint16_t)v;
}

// ---------------------------------------------------------------------------------
// Script handlers

// 80130628 (context, node) -> next node: evaluates the next argument into a word at
// frame + 0x2C with 80136234; when that word p is not 0, 8007D8E8 (p) (its word at
// +0x24) is given to 80079EB0 with three vectors built in this frame, (1, 0, 0) at
// frame + 0x20, (0, 1, 0) at + 0x14 and (0, 0, 1) at + 8 (so, by the look of it, a
// rotation reset to identity: a guess), then 80096C6C (p) and 80096A54 (p). r3 is the
// next node on every path. Frame 0x50: r31 at + 0x4C (= p after the first call), r30 at
// + 0x48 (= the next node). f0 = 0.0 and f1 = 1.0 (singles, loaded with lfs) are left
// set before 80079EB0 and as its callees leave them after; on the path with p = 0 the
// float registers are not touched. No direct caller (reached through a pointer).
// Time: 7, the call, 5, then 8 when p is 0; else 2, call, 15, call, 2, call, 2, call, 8.
void ScriptResetAxes_80130628(void) {
    g_charge(7);
    uint32_t fr = enter_frame(0x50);
    g_set_gpr(5, fr + 0x2C);
    save_reg(31, fr + 0x4C);
    save_reg(30, fr + 0x48);
    g_call(EVAL_ARG_80136234);
    g_charge(5);
    uint32_t p = g_read32(fr + 0x2C);
    uint32_t next = g_gpr(3);
    g_set_gpr(30, next);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(2);
        g_set_gpr(3, p);
        g_call(GET_FIELD24_8007D8E8);
        g_charge(15);
        uint32_t zero = g_read32(ZERO_805DB67C);
        uint32_t one = g_read32(ONE_805DB69C);
        g_set_fpr_single(0, single_from_bits(zero));
        g_set_fpr_single(1, single_from_bits(one));
        g_set_gpr(4, fr + 0x20);
        g_set_gpr(5, fr + 0x14);
        g_write32(fr + 0x24, zero);
        g_set_gpr(6, fr + 8);
        g_write32(fr + 0x20, one);
        g_write32(fr + 0x28, zero);
        g_write32(fr + 0x14, zero);
        g_write32(fr + 0x18, one);
        g_write32(fr + 0x1C, zero);
        g_write32(fr + 0x08, zero);
        g_write32(fr + 0x0C, zero);
        g_write32(fr + 0x10, one);
        g_call(SET_AXES_80079EB0);
        g_charge(2);
        g_set_gpr(3, p);
        g_call(STAMP28_SET_80096C6C);
        g_charge(2);
        g_set_gpr(3, p);
        g_call(CALL_WITH_TEMP_80096A54);
    }
    g_charge(8);
    load_reg(31, fr + 0x4C);
    load_reg(30, fr + 0x48);
    leave_frame(fr, 0x50);
    G_RETURN(next);
}

// Copies three singles (lfs/stfs: bit copies) from the frame temporary at fr + 0xC to
// the object at the word at fr + 8, at + off, + off + 4, + off + 8, re-reading the
// object's address before each store as the original does; f0 is left with the last.
static void copy_vec_to_object(uint32_t fr, uint32_t off) {
    uint32_t x = g_read32(fr + 0xC);
    g_write32(g_read32(fr + 8) + off, x);
    uint32_t y = g_read32(fr + 0x10);
    g_write32(g_read32(fr + 8) + off + 4, y);
    uint32_t z = g_read32(fr + 0x14);
    g_write32(g_read32(fr + 8) + off + 8, z);
    g_set_fpr_single(0, single_from_bits(z));
}

// 80131A6C (context, node) -> next node: k = the signed word at node - 0xC; 80106B74 (k),
// 8011C920 (that, context, frame + 8) leaves an object's address at frame + 8, and
// 8006C4CC (object) is called (its result unused). For k = 0x234 the next argument is
// evaluated into frame + 0xC and its word stored at object + 0x54; for k = 0x235 three
// arguments of three singles each are evaluated into frame + 0xC and copied to object
// + 0x58, + 0x64 and + 0x70 (f0 is left with the last single); any other k reports
// 8013756C (0x27, 0) and returns the node unchanged. Frame 0x30: r31 at + 0x2C (= k),
// r30 at + 0x28 (= node, then the first next node), r29 at + 0x24 (= context). No
// direct caller. Time: 11, call, 3, call, 2, call, 2, then for 0x235: 4, call, 14,
// call, 13, call, 11, 9; for 0x234: 1, 2, 4, call, 5, 9; above 0x235: 1, 3, call, 9;
// below 0x234: 1, 2, 1, 3, call, 9.
void ScriptSetVectors_80131A6C(void) {
    uint32_t context = G_ARG(0), node = G_ARG(1);
    g_charge(11);
    uint32_t fr = enter_frame(0x30);
    save_reg(31, fr + 0x2C);
    save_reg(30, fr + 0x28);
    g_set_gpr(30, node);
    save_reg(29, fr + 0x24);
    g_set_gpr(29, context);
    int32_t k = (int32_t)g_read32(node - 0xC);
    g_set_gpr(31, (uint32_t)k);
    g_set_gpr(3, (uint32_t)k);
    g_call(TABLE_8022A248_BYTE4_80106B74);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, fr + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(fr + 8));
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    uint32_t result = node;
    if (k == 0x235) {
        g_charge(4);
        g_set_gpr(3, context);
        g_set_gpr(4, node);
        g_set_gpr(5, fr + 0xC);
        g_call_from(EVAL_ARG_80136234, 0x80131AF4);
        g_charge(14);
        uint32_t first = g_gpr(3);
        g_set_gpr(30, first);
        copy_vec_to_object(fr, 0x58);
        g_set_gpr(3, context);
        g_set_gpr(4, first);
        g_set_gpr(5, fr + 0xC);
        g_set_gpr(6, g_read32(fr + 8));
        g_call_from(EVAL_ARG_80136234, 0x80131B2C);
        g_charge(13);
        uint32_t second = g_gpr(3);
        copy_vec_to_object(fr, 0x64);
        g_set_gpr(4, second);
        g_set_gpr(3, context);
        g_set_gpr(5, fr + 0xC);
        g_set_gpr(6, g_read32(fr + 8));
        g_call_from(EVAL_ARG_80136234, 0x80131B60);
        g_charge(11);
        result = g_gpr(3);
        g_set_gpr(30, result);
        copy_vec_to_object(fr, 0x70);
        g_set_gpr(3, g_read32(fr + 8));
        g_set_gpr(4, g_read32(fr + 8));
    } else {
        g_charge(1);
        int report = 1;
        if (k < 0x235) {
            g_charge(2);
            if (k >= 0x234) {
                report = 0;
                g_charge(4);
                g_set_gpr(3, context);
                g_set_gpr(4, node);
                g_set_gpr(5, fr + 0xC);
                g_call_from(EVAL_ARG_80136234, 0x80131AD0);
                g_charge(5);
                result = g_gpr(3);
                g_set_gpr(30, result);
                uint32_t v = g_read32(fr + 0xC);
                uint32_t object = g_read32(fr + 8);
                g_set_gpr(4, object);
                g_write32(object + 0x54, v);
            } else {
                g_charge(1);
            }
        }
        if (report) {
            g_charge(3);
            g_set_gpr(3, 0x27);
            g_set_gpr(4, 0);
            g_call(REPORT_8013756C);
        }
    }
    g_charge(9);
    load_reg(31, fr + 0x2C);
    load_reg(30, fr + 0x28);
    load_reg(29, fr + 0x24);
    leave_frame(fr, 0x30);
    G_RETURN(result);
}

// 801321A8 (context, node, out) -> next node: 80106B20 (the word at node - 0xC),
// 8011C920 (that, context, frame + 8), the next argument evaluated into frame + 0xC,
// then 80131CF0 (the word at frame + 0xC, the word at frame + 8); a result of 0 or more
// goes to out + 0 with the type 6 at out + 0xC, a negative one is reported with
// 80030A20 (8022CAC4, 805D77FC, 0x10) and out is left alone. Frame 0x30: r31 at + 0x2C
// (= out), r30 at + 0x28 (= node, then the next node), r29 at + 0x24 (= context). No
// direct caller. Time: 11, call, 3, call, 4, call, 5, call, 2, then 4, 9 or 5, call, 9.
void ScriptTakeRecord_801321A8(void) {
    uint32_t context = G_ARG(0), node = G_ARG(1), out = G_ARG(2);
    g_charge(11);
    uint32_t fr = enter_frame(0x30);
    save_reg(31, fr + 0x2C);
    g_set_gpr(31, out);
    save_reg(30, fr + 0x28);
    g_set_gpr(30, node);
    save_reg(29, fr + 0x24);
    g_set_gpr(29, context);
    g_set_gpr(3, g_read32(node - 0xC));
    g_call(HANDLER_TABLE_B_BYTE4_80106B20);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, fr + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(4);
    g_set_gpr(3, context);
    g_set_gpr(4, node);
    g_set_gpr(5, fr + 0xC);
    g_call(EVAL_ARG_80136234);
    g_charge(5);
    uint32_t next = g_gpr(3);
    g_set_gpr(3, g_read32(fr + 0xC));
    g_set_gpr(4, g_read32(fr + 8));
    g_set_gpr(30, next);
    g_call(TAKE_RECORD554_80131CF0);
    g_charge(2);
    int32_t r = (int32_t)g_gpr(3);
    if (r >= 0) {
        g_charge(4);
        g_write32(out, (uint32_t)r);
        g_write32(out + 0xC, 6);
    } else {
        g_charge(5);
        g_set_gpr(3, TEXT_8022CAC4);
        g_set_gpr(4, TEXT_805D77FC);
        g_set_gpr(5, 0x10);
        g_call(REPORT_80030A20);
    }
    g_charge(9);
    load_reg(31, fr + 0x2C);
    load_reg(30, fr + 0x28);
    load_reg(29, fr + 0x24);
    leave_frame(fr, 0x30);
    G_RETURN(next);
}

// 80132250 (context, node, out) -> next node: two arguments evaluated into the word at
// frame + 8 (a and then b), then out + 0 = 80132104 (a) + 80131F48 (a,
// 8004ED44 (the word at b + 4)) with the type 6 at out + 0xC. Frame 0x30, r27-r31 saved
// by stmw at + 0x1C: r27 = out, r28 = context and later 8004ED44's result, r29 = a,
// r30 = the second next node, r31 = 80132104's result. No direct caller. Time: 18, call,
// 5, call, 4, call, 4, call, 4, call, 21.
void ScriptSumOfTwo_80132250(void) {
    uint32_t context = G_ARG(0), out = G_ARG(2);
    g_charge(18);
    uint32_t fr = enter_frame(0x30);
    save_regs_from(27, fr + 0x1C);
    g_set_gpr(27, out);
    g_set_gpr(28, context);
    g_set_gpr(5, fr + 8);
    g_call_from(EVAL_ARG_80136234, 0x8013226C);
    g_charge(5);
    uint32_t a = g_read32(fr + 8);
    g_set_gpr(29, a);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, context);
    g_set_gpr(5, fr + 8);
    g_call_from(EVAL_ARG_80136234, 0x80132280);
    g_charge(4);
    uint32_t b = g_read32(fr + 8);
    uint32_t next = g_gpr(3);
    g_set_gpr(4, b);
    g_set_gpr(30, next);
    g_set_gpr(3, g_read32(b + 4));
    g_call(GET_FIELD0C_OR_ZERO_8004ED44);
    g_charge(4);
    uint32_t c = g_gpr(3);
    g_set_gpr(3, a);
    g_set_gpr(28, c);
    g_call(CALL_80132104);
    g_charge(4);
    uint32_t first = g_gpr(3);
    g_set_gpr(31, first);
    g_set_gpr(3, a);
    g_set_gpr(4, c);
    g_call(CALL_80131F48);
    g_charge(21);
    g_write32(out, first + g_gpr(3));
    g_write32(out + 0xC, 6);
    load_regs_from(27, fr + 0x1C);
    leave_frame(fr, 0x30);
    G_RETURN(next);
}

// ---------------------------------------------------------------------------------
// Script records

// 80133FD0 (record, limit): copies the entries of a record's table from one block to
// another. With h = the word at record + 0xC (nothing when record or h is 0), source =
// the word at h + 4 (or, when that is 0, the word at the word at the word at record + 8),
// target = the word at h + 8; for each i below the byte at (the word at record + 8) +
// 0xC, entry e = (the word at (the word at the word at the word at h) + 4) + 16 * i (the
// 16 masked to 0xFF0): kind 9 (the word at e + 4) copies the word at source + o + 4 to
// target + o + 4, writes 0 at target + o and copies the byte at source + o + 1 to
// target + o + 1 (o = the word at e); another kind whose limit word at e + 0xC is at
// least `limit` (signed) copies 80134958 (kind, n) bytes from source + o to target + o
// with 800031EC, n being 0 unless 80106BD0 (kind) is 0x2A, when it is a byte of the
// record's table. r3 is left as the original leaves it (0 when record or h is 0, else
// the word at record + 8 last read). Frame 0x30, r24-r31 saved by stmw at + 0x10: r24 =
// kind, r25 = record, r26 = limit, r27 = o, r28 = i, r29 = target, r30 = source, r31 =
// 16 * i. Caller: 80134494 (in 80134468), which returns r3 as it is. Time: 17, then 16
// for record 0; 3, then 16 for h 0; 4, 4 or 1, 2, then 6 per test of the loop and per
// entry 9 and: 10 + 1 (kind 9); 3 + 1 (below the limit); 3, call, 2, then 12, call, 1
// or 3, call, then 4, call, 1; at the end 16.
void CopyRecordEntries_80133FD0(void) {
    uint32_t record = G_ARG(0);
    int32_t limit = (int32_t)G_ARG(1);
    g_charge(17);
    uint32_t fr = enter_frame(0x30);
    save_regs_from(24, fr + 0x10);
    g_set_gpr(25, record);
    g_set_gpr(26, (uint32_t)limit);
    uint32_t r3 = record;
    if (record != 0) {
        g_charge(3);
        uint32_t h = g_read32(record + 0xC);
        r3 = h;
        if (h != 0) {
            g_charge(4);
            uint32_t w4 = g_read32(h + 4);
            uint32_t target = g_read32(h + 8);
            g_set_gpr(29, target);
            uint32_t source;
            if (w4 == 0) {
                g_charge(4);
                source = g_read32(g_read32(g_read32(record) + 8));
            } else {
                g_charge(1);
                source = w4;
            }
            g_set_gpr(30, source);
            g_charge(2);
            uint32_t i = 0;
            g_set_gpr(28, i);
            for (;;) {
                g_charge(6);
                uint32_t table = g_read32(g_read32(record) + 8);
                r3 = table;
                if ((i & 0xFF) >= g_read8(table + 0xC)) break;
                g_charge(9);
                uint32_t h2 = g_read32(record + 0xC);
                uint32_t r31 = (i << 4) & 0xFF0;
                g_set_gpr(31, r31);
                uint32_t entries = g_read32(g_read32(g_read32(h2)) + 4);
                uint32_t e = entries + r31;
                int32_t kind = (int32_t)g_read32(e + 4);
                g_set_gpr(24, (uint32_t)kind);
                if (kind == 9) {
                    g_charge(10);
                    uint32_t o = g_read32(e);
                    uint32_t from = source + o, to = target + o;
                    uint32_t v = g_read32(from + 4);
                    g_write32(to + 4, v);
                    g_write8(to, 0);
                    g_write8(to + 1, g_read8(from + 1));
                } else {
                    g_charge(3);
                    if (limit <= (int32_t)g_read32(e + 0xC)) {
                        g_charge(3);
                        uint32_t o = g_read32(e);
                        g_set_gpr(27, o);
                        g_set_gpr(3, (uint32_t)kind);
                        g_call_from(TABLE_WORD_80106BD0, 0x80134084);
                        g_charge(2);
                        if ((int32_t)g_gpr(3) == 0x2A) {
                            g_charge(12);
                            uint32_t a = g_read32(record + 0xC);
                            uint32_t b = g_read32(record);
                            a = g_read32(a);
                            b = g_read32(b + 8);
                            a = g_read32(a);
                            b = g_read32(b);
                            a = g_read32(a + 4);
                            a = g_read32(a + r31);
                            g_set_gpr(4, g_read8(b + a + 4));
                            g_set_gpr(5, b);
                            g_set_gpr(3, (uint32_t)kind);
                            g_call_from(SIZE_OF_KIND_80134958, 0x801340BC);
                            g_charge(1);
                        } else {
                            g_charge(3);
                            g_set_gpr(3, (uint32_t)kind);
                            g_set_gpr(4, 0);
                            g_call_from(SIZE_OF_KIND_80134958, 0x801340CC);
                        }
                        g_charge(4);
                        g_set_gpr(5, g_gpr(3));
                        g_set_gpr(3, target + o);
                        g_set_gpr(4, source + o);
                        g_call_from(MEMCPY_800031EC, 0x801340DC);
                    }
                }
                g_charge(1);
                i += 1;
                g_set_gpr(28, i);
            }
        }
    }
    g_charge(16);
    load_regs_from(24, fr + 0x10);
    leave_frame(fr, 0x30);
    G_RETURN(r3);
}

// For 80134748: the word at q + 0x14 copied to (the word at out + off) + 0x14, when the
// word at src + off (q) is not 0. Time: 3, then 3 more when copied. `first` is the
// block's charge on the path that does the copy from the A path (4), otherwise 3.
static uint32_t copy_word14(uint32_t src, uint32_t out, uint32_t off, unsigned charge) {
    uint32_t q = g_read32(src + off);
    if (q != 0) {
        g_charge(charge);
        uint32_t v = g_read32(q + 0x14);
        g_write32(g_read32(out + off) + 0x14, v);
    }
    return q;
}

// For 80134748: when the word at out + off (p) is not 0, the word at p + 0x14 to p + 8,
// then the word at p + 8 to p + 0xC. Time: 3, then 4 when p is not 0.
static void reset_cursor(uint32_t out, uint32_t off) {
    g_charge(3);
    uint32_t p = g_read32(out + off);
    if (p != 0) {
        g_charge(4);
        g_write32(p + 8, g_read32(p + 0x14));
        g_write32(p + 0xC, g_read32(p + 8));
    }
}

// 80134748 (from, to): builds a copy of the script record `from` in `to`, with storage
// taken from the bump allocator whose cursor is the frame temporary at frame + 8
// (= to + 0x18 at the start): to + 0 = the word at from + 0 (d); to + 4 =
// 801346A8 (&cursor, d, the byte at (the word at d) + 0xC) when the word at d is not
// 0, else 0, with the word at + 0x14 of from + 4's record copied into it; to + 8 alike
// from d + 4 and from + 8; to + 0xC = 801344F4 (&cursor, d + 8's address, its word at
// + 8) when d's word at + 8 and that record's word at + 8 are not 0 (else 0), its first
// word's first word set from from + 0xC's, and when from + 0xC's word at + 4 is not 0
// a zeroed block of 801344B0 (&cursor, size) at its + 4 filled with 800031EC; then the
// two records at to + 4 and to + 8 get their word at + 0x14 copied to + 8 and + 0xC,
// and to + 0xC's word at + 8 receives a copy of the data block with 800031EC. What the
// parts are is not known. r3 as the original leaves it (0 or `from` on the early
// returns, 0 when to + 0xC is 0, else 800031EC's result). Frame 0x20: r31 at + 0x1C
// (= to), r30 at + 0x18 (= from), r29 at + 0x14 (= d); the cursor at + 8. Caller:
// 80048278 (in 8004825C), which returns r3 as it is. Time: by block, as written.
void CopyScriptRecord_80134748(void) {
    uint32_t from = G_ARG(0), to = G_ARG(1);
    g_charge(9);
    uint32_t fr = enter_frame(0x20);
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, to);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, from);
    save_reg(29, fr + 0x14);
    uint32_t r3 = from;
    if (from != 0) {
        g_charge(2);
        if (to != 0) {
            g_charge(7);
            g_write32(fr + 8, to + 0x18);
            uint32_t d = g_read32(from);
            g_set_gpr(29, d);
            g_write32(to, d);
            uint32_t first = g_read32(d);
            if (first != 0) {
                g_charge(4);
                g_set_gpr(5, g_read8(first + 0xC));
                g_set_gpr(4, d);
                g_set_gpr(3, fr + 8);
                g_call_from(ALLOC_RECORD18_801346A8, 0x8013479C);
                g_charge(4);
                g_write32(to + 4, g_gpr(3));
                copy_word14(from, to, 4, 4);
            } else {
                g_charge(2);
                g_write32(to + 4, 0);
            }
            g_charge(3);
            copy_word14(from, to, 4, 3);
            g_charge(4);
            g_set_gpr(4, d + 4);
            uint32_t second = g_read32(d + 4);
            if (second != 0) {
                g_charge(3);
                g_set_gpr(5, g_read8(second + 0xC));
                g_set_gpr(3, fr + 8);
                g_call_from(ALLOC_RECORD18_801346A8, 0x801347F8);
                g_charge(4);
                g_write32(to + 8, g_gpr(3));
                copy_word14(from, to, 8, 4);
            } else {
                g_charge(2);
                g_write32(to + 8, 0);
            }
            g_charge(7);
            g_write32(to + 0xC, 0);
            uint32_t t = g_read32(to);
            g_set_gpr(4, t + 8);
            uint32_t rec = g_read32(t + 8);
            if (rec != 0) {
                g_charge(3);
                uint32_t n = g_read32(rec + 8);
                if (n != 0) {
                    g_charge(2);
                    g_set_gpr(5, n);
                    g_set_gpr(3, fr + 8);
                    g_call(ALLOC_RECORD_C_801344F4);
                    g_charge(11);
                    g_write32(to + 0xC, g_gpr(3));
                    uint32_t a = g_read32(from + 0xC);
                    uint32_t b = g_read32(to + 0xC);
                    a = g_read32(a);
                    b = g_read32(b);
                    g_write32(b, g_read32(a));
                    uint32_t fc = g_read32(from + 0xC);
                    if (g_read32(fc + 4) != 0) {
                        g_charge(5);
                        uint32_t size = g_read32(g_read32(g_read32(to) + 8) + 8);
                        g_set_gpr(4, size);
                        g_set_gpr(3, fr + 8);
                        g_call(ALLOC_ZEROED_801344B0);
                        g_charge(10);
                        uint32_t block = g_gpr(3);
                        g_write32(g_read32(to + 0xC) + 4, block);
                        uint32_t t0 = g_read32(to);
                        uint32_t tc = g_read32(to + 0xC);
                        uint32_t fc2 = g_read32(from + 0xC);
                        uint32_t r5 = g_read32(t0 + 8);
                        g_set_gpr(6, tc);
                        g_set_gpr(3, g_read32(tc + 4));
                        g_set_gpr(4, g_read32(fc2 + 4));
                        g_set_gpr(5, g_read32(r5 + 8));
                        g_call_from(MEMCPY_800031EC, 0x801348B8);
                    }
                }
            }
            reset_cursor(to, 4);
            reset_cursor(to, 8);
            g_charge(3);
            uint32_t c = g_read32(to + 0xC);
            r3 = c;
            if (c != 0) {
                g_charge(3);
                uint32_t w4 = g_read32(c + 4);
                if (w4 == 0) {
                    g_charge(6);
                    uint32_t t0 = g_read32(to);
                    g_set_gpr(3, g_read32(c + 8));
                    uint32_t r5 = g_read32(t0 + 8);
                    g_set_gpr(4, g_read32(r5));
                    g_set_gpr(5, g_read32(r5 + 8));
                    g_call_from(MEMCPY_800031EC, 0x80134920);
                    g_charge(1);
                } else {
                    g_charge(5);
                    uint32_t t0 = g_read32(to);
                    g_set_gpr(4, w4);
                    g_set_gpr(3, g_read32(c + 8));
                    uint32_t r5 = g_read32(t0 + 8);
                    g_set_gpr(5, g_read32(r5 + 8));
                    g_call_from(MEMCPY_800031EC, 0x80134938);
                }
                r3 = g_gpr(3);
            }
        }
    }
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    leave_frame(fr, 0x20);
    G_RETURN(r3);
}

// For 8013567C: the word at the word at slot + 0x100 copied to the word at slot + 0x104,
// reads in the original's order (0x100's address, 0x104's address, the value).
static void copy_slot_word(uint32_t slot) {
    uint32_t src = g_read32(slot + 0x100);
    uint32_t dst = g_read32(slot + 0x104);
    g_write32(dst, g_read32(src));
}

// 8013567C (context, node, out, slot) -> node or node + 0xC: one step of the script
// walker one level deeper: the depth byte at 805D9299 goes up by one for the step and
// down again after it, and the node word at 805D929C is set to `node` for it and put
// back on most paths. 80133A1C (the current record at 805D92A4, the slot byte at
// 805D92A2) gives an index; below the count byte at (record + 0x10's word) + 4,
// 80133E68 (record, index) picks an entry, and unless that is `node` (or when the
// index is out of range) the word at slot + 0x100's address is copied to slot +
// 0x104's. 80136318 (context, the word at slot + 0x104's address, out) runs the step;
// its flag word at out: bit 0x10 makes out = 0 / 0x14 after the copy and returns node
// + 0xC; bit 8 the copy and node + 0xC; otherwise a second 80133A1C / 80133E68 lookup
// stores the entry at slot + 0x104's address and clears and fills the current slot
// (80133C20, 80133BB4) unless the entry's word at + 4 is 0x29, and node is returned.
// The node word is not put back when the second index is out of range (as in the
// original). Frame 0x20, r27-r31 saved by stmw at + 0xC: r27 = context, r28 = node,
// r29 = out, r30 = slot, r31 = the old node word. Callers: 80131A20 (in 80131934),
// 80135820 (in 80135810). Time: by block, as written.
void ScriptStepDeeper_8013567C(void) {
    uint32_t context = G_ARG(0), node = G_ARG(1), out = G_ARG(2), slot = G_ARG(3);
    g_charge(26);
    uint32_t fr = enter_frame(0x20);
    save_regs_from(27, fr + 0xC);
    g_set_gpr(28, node);
    g_set_gpr(27, context);
    g_set_gpr(29, out);
    g_set_gpr(30, slot);
    uint8_t depth = g_read8(SCRIPT_DEPTH_805D9299);
    uint32_t saved_node = g_read32(SCRIPT_NODE_805D929C);
    g_set_gpr(31, saved_node);
    g_set_gpr(7, depth);
    uint32_t record = g_read32(SCRIPT_RECORD_805D92A4);
    g_write32(SCRIPT_NODE_805D929C, node);
    uint8_t slot_byte = g_read8(SCRIPT_SLOT_805D92A2);
    g_write8(SCRIPT_DEPTH_805D9299, (uint8_t)(depth + 1));
    g_set_gpr(3, record);
    g_set_gpr(4, slot_byte);
    g_call_from(TABLE_SEARCH_BYTE65_80133A1C, 0x801356B8);
    g_charge(7);
    uint32_t index = g_gpr(3);
    uint32_t rec = g_read32(SCRIPT_RECORD_805D92A4);
    g_set_gpr(6, rec);
    g_set_gpr(4, index);
    g_set_gpr(5, index & 0xFF);
    uint32_t count = g_read8(g_read32(rec + 0x10) + 4);
    if ((index & 0xFF) < count) {
        g_charge(2);
        g_set_gpr(3, rec);
        g_call_from(SELECT_ENTRY_80133E68, 0x801356F0);
        g_charge(3);
        if (g_gpr(3) != g_read32(SCRIPT_NODE_805D929C)) {
            g_charge(4);
            copy_slot_word(slot);
        }
    } else {
        g_charge(5);
        copy_slot_word(slot);
    }
    g_charge(5);
    g_set_gpr(4, g_read32(g_read32(slot + 0x104)));
    g_set_gpr(3, context);
    g_set_gpr(5, out);
    g_call(STEP_80136318);
    g_charge(8);
    uint32_t flags = g_read32(out);
    uint8_t d2 = g_read8(SCRIPT_DEPTH_805D9299);
    g_write8(SCRIPT_DEPTH_805D9299, (uint8_t)(d2 - 1));
    uint32_t result;
    if ((flags & 0x10) == 0x10) {
        g_charge(11);
        uint32_t src = g_read32(slot + 0x100);
        uint32_t dst = g_read32(slot + 0x104);
        g_write32(dst, g_read32(src));
        g_write32(out, 0);
        g_write32(out + 0xC, 0x14);
        g_write32(SCRIPT_NODE_805D929C, saved_node);
        result = node + 0xC;
    } else {
        g_charge(3);
        if ((flags & 8) == 8) {
            g_charge(7);
            copy_slot_word(slot);
            g_write32(SCRIPT_NODE_805D929C, saved_node);
            result = node + 0xC;
        } else {
            g_charge(3);
            g_set_gpr(3, g_read32(SCRIPT_RECORD_805D92A4));
            g_set_gpr(4, g_read8(SCRIPT_SLOT_805D92A2));
            g_call_from(TABLE_SEARCH_BYTE65_80133A1C, 0x801357A0);
            g_charge(7);
            uint32_t index2 = g_gpr(3);
            uint32_t rec2 = g_read32(SCRIPT_RECORD_805D92A4);
            g_set_gpr(6, rec2);
            g_set_gpr(4, index2);
            g_set_gpr(5, index2 & 0xFF);
            uint32_t count2 = g_read8(g_read32(rec2 + 0x10) + 4);
            if ((index2 & 0xFF) < count2) {
                g_charge(2);
                g_set_gpr(3, rec2);
                g_call_from(SELECT_ENTRY_80133E68, 0x801357C4);
                g_charge(3);
                uint32_t entry = g_gpr(3);
                if ((int32_t)g_read32(entry + 4) != 0x29) {
                    g_charge(4);
                    uint32_t at = g_read32(slot + 0x104);
                    g_set_gpr(4, at);
                    g_write32(at, entry);
                    g_set_gpr(3, g_read32(SCRIPT_RECORD_805D92A4));
                    g_call(CLEAR_CURRENT_SLOT_80133C20);
                    g_charge(4);
                    g_set_gpr(3, g_read32(SCRIPT_RECORD_805D92A4));
                    g_set_gpr(4, g_read8(SCRIPT_SLOT_805D92A2));
                    g_set_gpr(5, g_read32(SCRIPT_NODE_805D929C));
                    g_call(FILL_CURRENT_SLOT_80133BB4);
                }
                g_charge(1);
                g_write32(SCRIPT_NODE_805D929C, saved_node);
            }
            g_charge(1);
            result = node;
        }
    }
    g_charge(16);
    load_regs_from(27, fr + 0xC);
    leave_frame(fr, 0x20);
    G_RETURN(result);
}

// 801360C4 (context, entry, out) -> next entry: looks up the current record's entry with
// 80133A74 (record at 805D92A4, slot byte at 805D92A2, the node word at 805D929C when
// the depth byte at 805D9299 is not 0, else `entry`) and stores the result byte at
// (record + 0x10's word) + 6. Below the count byte at + 4: the halfword at entry + 8
// is a skip count of 0xC-byte entries (when 0, 80135F98 (entry + 0xC) finds the end and
// the count is stored back, the difference divided by 12 with the original's multiply
// by 0x2AAAAAAB), out = 80135FEC (context, the word at entry) as a byte with the type
// 0x14, the flag byte at 805D92A1 = 1, and the entry after the skipped ones is
// returned. Otherwise the slots above are cleared (80133C88), 80133AD8 picks a record
// whose index byte is stored likewise, and below the count the current slot is filled
// (80133BB4 (record, slot byte, entry)), 805D92A1 = 1 and 80136030 (context, entry +
// 0xC, the word at entry, out) gives the result; above it 8013756C (0x18, 0) reports
// and out = 0 / 0x14, result 0. Frame 0x20, r27-r31 saved by stmw at + 0xC: r27 =
// entry (on the counting path), r28 = the word at entry, r29 = context, r30 = entry and
// then the next entry, r31 = out. No direct caller. Time: by block, as written.
void ScriptEnterEntry_801360C4(void) {
    uint32_t context = G_ARG(0), entry = G_ARG(1), out = G_ARG(2);
    g_charge(20);
    uint32_t fr = enter_frame(0x20);
    save_regs_from(27, fr + 0xC);
    g_set_gpr(29, context);
    g_set_gpr(30, entry);
    g_set_gpr(31, out);
    uint32_t key;
    if (g_read8(SCRIPT_DEPTH_805D9299) != 0) {
        g_charge(2);
        key = g_read32(SCRIPT_NODE_805D929C);
    } else {
        g_charge(1);
        key = entry;
    }
    g_charge(3);
    g_set_gpr(5, key);
    g_set_gpr(3, g_read32(SCRIPT_RECORD_805D92A4));
    g_set_gpr(4, g_read8(SCRIPT_SLOT_805D92A2));
    g_call(RECORD68_FIND_80133A74);
    g_charge(9);
    uint32_t found = g_gpr(3);
    g_write8(g_read32(g_read32(SCRIPT_RECORD_805D92A4) + 0x10) + 6, (uint8_t)found);
    uint32_t rec = g_read32(SCRIPT_RECORD_805D92A4);
    uint32_t sub = g_read32(rec + 0x10);
    g_set_gpr(3, rec);
    g_set_gpr(4, sub);
    g_set_gpr(5, found & 0xFF);
    uint32_t result;
    if ((found & 0xFF) < g_read8(sub + 4)) {
        g_charge(4);
        uint32_t skip = g_read16(entry + 8);
        uint32_t word = g_read32(entry);
        g_set_gpr(28, word);
        uint32_t next;
        if (skip != 0) {
            g_charge(5);
            next = entry + skip * 12;
        } else {
            g_charge(3);
            g_set_gpr(27, entry);
            g_set_gpr(3, entry + 0xC);
            g_call(NEXT_NOT_DEEPER_80135F98);
            g_charge(13);
            next = g_gpr(3);
            int32_t diff = (int32_t)(next - entry);
            int32_t hi = (int32_t)(((int64_t)0x2AAAAAAB * (int64_t)diff) >> 32);
            hi >>= 1;
            hi += (int32_t)((uint32_t)hi >> 31);
            g_write16(entry + 8, (uint16_t)hi);
        }
        g_set_gpr(30, next);
        g_charge(3);
        g_set_gpr(3, context);
        g_set_gpr(4, word);
        g_call(CALL_80135FEC);
        g_charge(8);
        g_write32(out, g_gpr(3) & 0xFF);
        g_write32(out + 0xC, 0x14);
        g_write8(SCRIPT_FLAG_805D92A1, 1);
        result = next;
    } else {
        g_charge(2);
        g_set_gpr(4, g_read8(SCRIPT_SLOT_805D92A2));
        g_call(CLEAR_SLOTS_ABOVE_80133C88);
        g_charge(2);
        g_set_gpr(3, g_read32(SCRIPT_RECORD_805D92A4));
        g_call(FIRST_RECORD68_80133AD8);
        g_charge(9);
        uint32_t picked = g_gpr(3);
        g_write8(g_read32(g_read32(SCRIPT_RECORD_805D92A4) + 0x10) + 6, (uint8_t)picked);
        uint32_t rec2 = g_read32(SCRIPT_RECORD_805D92A4);
        uint32_t sub2 = g_read32(rec2 + 0x10);
        g_set_gpr(3, rec2);
        g_set_gpr(4, sub2);
        g_set_gpr(5, picked & 0xFF);
        if ((picked & 0xFF) < g_read8(sub2 + 4)) {
            g_charge(3);
            g_set_gpr(4, g_read8(SCRIPT_SLOT_805D92A2));
            g_set_gpr(5, entry);
            g_call(FILL_CURRENT_SLOT_80133BB4);
            g_charge(7);
            uint32_t word = g_read32(entry);
            g_write8(SCRIPT_FLAG_805D92A1, 1);
            g_set_gpr(5, word);
            g_set_gpr(3, context);
            g_set_gpr(6, out);
            g_set_gpr(4, entry + 0xC);
            g_call(CALL_80136030);
            g_charge(1);
            result = g_gpr(3);
        } else {
            g_charge(3);
            g_set_gpr(3, 0x18);
            g_set_gpr(4, 0);
            g_call(REPORT_8013756C);
            g_charge(5);
            g_write32(out, 0);
            g_write32(out + 0xC, 0x14);
            result = 0;
        }
    }
    g_charge(16);
    load_regs_from(27, fr + 0xC);
    leave_frame(fr, 0x20);
    G_RETURN(result);
}

// 80136318 (context, node, out) -> next node: runs script nodes until one ends the step:
// for each, the byte at node + 0xA (b) is kept, 80136234 (context, node, out) evaluates
// it and gives the next node, and 80136284 (out, next, b) merges the flags (f). With f's
// bit 0x10 or 8: out = f's low byte, type 0x14. Otherwise bit 4 clears the current slot
// (80133C20), bit 1 clears the slots above (80133C88) and ends with out = f; a next node
// whose word at + 4 is 8 ends with out = 0x10; bit 2 ends with out = f; else, when the
// flag byte at 805D9298 is set, the current record's word at + 4 = next, and the loop
// goes on with the next node. Every end writes out + 0 and the type 0x14 at out + 0xC
// and returns the next node. Frame 0x20, r27-r31 saved by stmw at + 0xC: r27 =
// context, r28 = node, r29 = out, r30 = b and then f, r31 = f's low byte. Callers:
// 80116E6C (in 80116E60), 80117270 (in 80117264), 80135720 (in 8013567C), 801364B4 (in
// 80136424), 801365C8 (in 8013652C). Time: 17, then per node 5, call, 6, call, 5 and
// by block as written; 16 at the end.
void ScriptRunStep_80136318(void) {
    uint32_t context = G_ARG(0), node = G_ARG(1), out = G_ARG(2);
    g_charge(17);
    uint32_t fr = enter_frame(0x20);
    save_regs_from(27, fr + 0xC);
    g_set_gpr(27, context);
    g_set_gpr(28, node);
    g_set_gpr(29, out);
    uint32_t value;
    for (;;) {
        g_charge(5);
        uint32_t b = g_read8(node + 0xA);
        g_set_gpr(30, b);
        g_set_gpr(3, context);
        g_set_gpr(4, node);
        g_set_gpr(5, out);
        g_call_from(EVAL_ARG_80136234, 0x80136344);
        g_charge(6);
        node = g_gpr(3);
        g_set_gpr(28, node);
        g_set_gpr(3, out);
        g_set_gpr(5, b);
        g_set_gpr(4, node);
        g_call_from(MERGE_FLAGS_80136284, 0x8013635C);
        g_charge(5);
        uint32_t f = g_gpr(3);
        uint32_t low = f & 0xFF;
        g_set_gpr(30, f);
        g_set_gpr(31, low);
        if ((f & 0x10) == 0x10 || (g_charge(3), (low & 8) == 8)) {
            g_charge(5);
            g_write32(out, low);
            g_write32(out + 0xC, 0x14);
            goto done;
        }
        g_charge(3);
        if ((low & 4) == 4) {
            g_charge(2);
            g_set_gpr(3, g_read32(SCRIPT_RECORD_805D92A4));
            g_call_from(CLEAR_CURRENT_SLOT_80133C20, 0x801363A4);
        }
        g_charge(3);
        if ((low & 1) == 1) {
            g_charge(3);
            g_set_gpr(3, g_read32(SCRIPT_RECORD_805D92A4));
            g_set_gpr(4, g_read8(SCRIPT_SLOT_805D92A2));
            g_call_from(CLEAR_SLOTS_ABOVE_80133C88, 0x801363BC);
            g_charge(1);
            value = f;
            break;
        }
        g_charge(3);
        if ((int32_t)g_read32(node + 4) == 8) {
            g_charge(2);
            value = 0x10;
            g_set_gpr(30, value);
            break;
        }
        g_charge(3);
        if ((low & 2) == 2) {
            value = f;
            break;
        }
        g_charge(3);
        if (g_read8(SCRIPT_FLAG_805D9298) != 0) {
            g_charge(3);
            g_write32(g_read32(SCRIPT_RECORD_805D92A4) + 4, node);
        }
    }
    g_charge(5);
    g_write32(out, value & 0xFF);
    g_write32(out + 0xC, 0x14);
done:
    g_charge(16);
    load_regs_from(27, fr + 0xC);
    leave_frame(fr, 0x20);
    G_RETURN(node);
}

// 80136424 (context, record) -> 0 or 1: runs a record's script: the record goes to
// 805D92A4 and the flag byte 805D9298 to 0; for each slot i from 0 to the byte at
// (record + 8's word) + 0x108 less one, the slot byte 805D92A2 = i + 1, 80133A1C
// (record, i + 1) gives an index; below the count byte at (record + 0x10's word) + 4
// 80133E68 (record, index) gives the start node, else the word at (record + 8's word
// + 0x100's word) + 4 i; 80136318 (context, node, frame + 8) runs it, and the flags at
// frame + 8 decide: bit 1 returns 1, bit 8 clears 805D92A1 and starts over from slot 0,
// no bit 0x10 returns 0, else the next slot. 0 after the last slot. Frame 0x30, r26-r31
// saved by stmw at + 0x18: r26 = context, r27 = record, r28 = the count byte, r29 = the
// last slot (signed byte), r30 = i, r31 = 4 i; the out word at + 8 (written by
// 80136318). Caller: 801366A4 (in 8013666C). Time: 19, then per start 9, per slot test
// 3, per slot 5, call, 4, then 2, call, 2 or 3, then 3, call, 5, and 2 (bit 1), 3 + 3
// (bit 8), 3 + 3 + 2 (no 0x10) or 3 + 3 + 2 (next); 1 after the last; 16 at the end.
void ScriptRunRecord_80136424(void) {
    uint32_t context = G_ARG(0), record = G_ARG(1);
    g_charge(19);
    uint32_t fr = enter_frame(0x30);
    save_regs_from(26, fr + 0x18);
    g_set_gpr(27, record);
    g_set_gpr(26, context);
    g_write32(SCRIPT_RECORD_805D92A4, record);
    g_write8(SCRIPT_FLAG_805D9298, 0);
    uint32_t result;
restart:
    g_charge(9);
    {
        uint32_t data = g_read32(record + 8);
        uint32_t i = 0;
        g_set_gpr(30, i);
        uint32_t sub = g_read32(record + 0x10);
        uint32_t off = 0;
        g_set_gpr(31, off);
        uint32_t slots = g_read8(data + 0x108);
        uint32_t count = g_read8(sub + 4);
        g_set_gpr(28, count);
        int32_t last = (int32_t)(int8_t)(uint8_t)(slots - 1);
        g_set_gpr(29, (uint32_t)last);
        for (;;) {
            g_charge(3);
            if ((int32_t)(int8_t)(uint8_t)i > last) break;
            g_charge(5);
            uint32_t n = i + 1;
            g_write8(SCRIPT_SLOT_805D92A2, (uint8_t)n);
            g_set_gpr(3, record);
            g_set_gpr(4, n & 0xFF);
            g_call_from(TABLE_SEARCH_BYTE65_80133A1C, 0x8013647C);
            g_charge(4);
            uint32_t index = g_gpr(3);
            uint32_t start;
            g_set_gpr(4, index);
            if ((index & 0xFF) < count) {
                g_charge(2);
                g_set_gpr(3, record);
                g_call_from(SELECT_ENTRY_80133E68, 0x80136494);
                g_charge(2);
                start = g_gpr(3);
            } else {
                g_charge(3);
                uint32_t table = g_read32(g_read32(record + 8) + 0x100);
                g_set_gpr(3, table);
                start = g_read32(table + off);
            }
            g_charge(3);
            g_set_gpr(4, start);
            g_set_gpr(3, context);
            g_set_gpr(5, fr + 8);
            g_call_from(STEP_80136318, 0x801364B4);
            g_charge(5);
            uint32_t flags = g_read32(fr + 8);
            if ((flags & 1) == 1) {
                g_charge(2);
                result = 1;
                goto done;
            }
            g_charge(3);
            if ((flags & 8) == 8) {
                g_charge(3);
                g_write8(SCRIPT_FLAG_805D92A1, 0);
                goto restart;
            }
            g_charge(3);
            if ((flags & 0x10) != 0x10) {
                g_charge(2);
                result = 0;
                goto done;
            }
            g_charge(2);
            off += 4;
            i += 1;
            g_set_gpr(31, off);
            g_set_gpr(30, i);
        }
        g_charge(1);
        result = 0;
    }
done:
    g_charge(16);
    load_regs_from(26, fr + 0x18);
    leave_frame(fr, 0x30);
    G_RETURN(result);
}

// ---------------------------------------------------------------------------------
// Lists under the lock 80137BA8 / 80137BCC

// 8013769C and 80137BEC () -> head: under the lock, a 0xC-byte block from 8006D044
// (0xC, 1) with its three words set to 0 (when the allocation did not fail); returns it
// (0 when it failed). Frame 0x10, r31 at + 0xC (= the block after the allocation).
// Time: 5, call, 3, call, 2, 4 (when allocated), 1, call, 7.
static void new_head(void) {
    g_charge(5);
    uint32_t fr = enter_frame(0x10);
    save_reg(31, fr + 0xC);
    g_call(LOCK_80137BA8);
    g_charge(3);
    g_set_gpr(3, 0xC);
    g_set_gpr(4, 1);
    g_call(ALLOC_8006D044);
    g_charge(2);
    uint32_t p = g_gpr(3);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(4);
        g_write32(p, 0);
        g_write32(p + 4, 0);
        g_write32(p + 8, 0);
    }
    g_charge(1);
    g_call(UNLOCK_80137BCC);
    g_charge(7);
    load_reg(31, fr + 0xC);
    leave_frame(fr, 0x10);
    G_RETURN(p);
}

// 8013769C: new_head. Caller: 80139348 (in 801392E8).
void NewListHead_8013769C(void) { new_head(); }

// 80137BEC: new_head, the same code at another address. Callers: 801386F4 (in
// 801383E4), 80138B08 (in 80138A30), 8013915C (in 80138D40).
void NewListHead_80137BEC(void) { new_head(); }

// For 80137818 and 80137D60: unlinks entry e (prev at + 0, next at + 4, list at + 8)
// from its list (whose word + 0 is the first entry, + 4 the last and + 8 a count: by
// their use here), clears its three words and appends it to `list`, whose count goes up
// by one. Returns the list's old count (the original's r3 in 80137818). Time: by block;
// `last_block` is the charge of the block that ends the function (10 in 80137818, which
// includes the epilogue; 6 in 80137D60).
static uint32_t move_entry(uint32_t list, uint32_t e, unsigned last_block) {
    g_charge(3);
    uint32_t prev = g_read32(e);
    if (prev != 0) {
        g_charge(2);
        g_write32(prev + 4, g_read32(e + 4));
    }
    g_charge(3);
    uint32_t next = g_read32(e + 4);
    if (next != 0) {
        g_charge(2);
        g_write32(next, g_read32(e));
    }
    g_charge(3);
    uint32_t old = g_read32(e + 8);
    if (old != 0) {
        g_charge(7);
        g_write32(old + 8, g_read32(old + 8) - 1);
        uint32_t o = g_read32(e + 8);
        if (g_read32(o) == e) {
            g_charge(2);
            g_write32(o, g_read32(e));
        }
        g_charge(4);
        o = g_read32(e + 8);
        if (g_read32(o + 4) == e) {
            g_charge(2);
            g_write32(o + 4, g_read32(e + 4));
        }
    }
    g_charge(11);
    g_write32(e, 0);
    g_write32(e + 4, 0);
    g_write32(e + 8, 0);
    g_write32(e, 0);
    g_write32(e + 4, g_read32(list + 4));
    g_write32(e + 8, list);
    if (g_read32(list) == 0) {
        g_charge(2);
        g_write32(list, e);
    } else {
        g_charge(2);
        g_write32(g_read32(list + 4), e);
    }
    g_charge(last_block);
    g_write32(list + 4, e);
    uint32_t count = g_read32(list + 8);
    g_write32(list + 8, count + 1);
    return count;
}

// 80137818 (list, key, a, b) -> 0, 1 or the list's old count: looks for the entry of
// `list` whose word at + 0xC is key (unsigned compare); found, its words + 0x14 and
// + 0x10 = b and + 0x1C and + 0x18 = a, and 1 is returned. Otherwise 80137AD4 (key,
// a, b) makes a new entry (0 returned when that fails), which is unlinked from any
// list it is in (it is new: by the code, a list it is in is still handled), and appended
// to `list`; r3 is then the list's count before. 0 for list 0. Frame 0x10, r31 at
// + 0xC (= list). Caller: 80139408 (in 801393DC), which returns r3 as it is. Time: 7,
// then for list 0 nothing more (the epilogue is entered past the generated code's
// charge); 2, then per entry 2 + 3 (+ 1 to go on) and 6 when found, 2 at the end of
// the search; when found 0 more; else 4, call, 2, then move_entry with 10 at the end.
void SetOrAddEntry_80137818(void) {
    uint32_t list = G_ARG(0), key = G_ARG(1), a = G_ARG(2), b = G_ARG(3);
    g_charge(7);
    uint32_t fr = enter_frame(0x10);
    save_reg(31, fr + 0xC);
    g_set_gpr(31, list);
    uint32_t r3 = 0;
    if (list != 0) {
        g_charge(2);
        uint32_t e = g_read32(list);
        for (;;) {
            g_charge(2);
            if (e == 0) break;
            g_charge(3);
            if (g_read32(e + 0xC) == key) {
                g_charge(6);
                g_write32(e + 0x14, b);
                r3 = 1;
                g_write32(e + 0x10, b);
                g_write32(e + 0x1C, a);
                g_write32(e + 0x18, a);
                break;
            }
            g_charge(1);
            e = g_read32(e);
        }
        g_charge(2);
        if (r3 == 0) {
            g_charge(4);
            g_set_gpr(3, key);
            g_set_gpr(4, a);
            g_set_gpr(5, b);
            g_set_gpr(7, 0);  // the search's cursor, 0 at the end of the list
            g_call(NEW_ENTRY_80137AD4);
            g_charge(2);
            uint32_t n = g_gpr(3);
            r3 = n;
            if (n != 0) {
                r3 = move_entry(list, n, 10);
            }
        }
    }
    load_reg(31, fr + 0xC);
    leave_frame(fr, 0x10);
    G_RETURN(r3);
}

// 80137AD4 (key, a, b) -> entry: under the lock, a 0x20-byte entry from 8006D044 (0x20,
// 1): words + 0, + 4, + 8 = 0, + 0xC = key, + 0x14 and + 0x10 = b, + 0x1C and + 0x18 =
// a (when the allocation did not fail); returns it or 0. Frame 0x20: r31 at + 0x1C (=
// the entry), r30 at + 0x18 (= b), r29 at + 0x14 (= a), r28 at + 0x10 (= key). Caller:
// 80137880 (in 80137818). Time: 11, call, 3, call, 2, 9 (when allocated), 1, call, 10.
void NewEntry_80137AD4(void) {
    uint32_t key = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(11);
    uint32_t fr = enter_frame(0x20);
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, b);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, a);
    save_reg(28, fr + 0x10);
    g_set_gpr(28, key);
    g_call(LOCK_80137BA8);
    g_charge(3);
    g_set_gpr(3, 0x20);
    g_set_gpr(4, 1);
    g_call(ALLOC_8006D044);
    g_charge(2);
    uint32_t p = g_gpr(3);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(9);
        g_write32(p, 0);
        g_write32(p + 4, 0);
        g_write32(p + 8, 0);
        g_write32(p + 0xC, key);
        g_write32(p + 0x14, b);
        g_write32(p + 0x10, b);
        g_write32(p + 0x1C, a);
        g_write32(p + 0x18, a);
    }
    g_charge(1);
    g_call(UNLOCK_80137BCC);
    g_charge(10);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    load_reg(28, fr + 0x10);
    leave_frame(fr, 0x20);
    G_RETURN(p);
}

// 80137B60 (p): under the lock, frees p with 8006D160 (&p, 1), p being kept in this
// function's frame at + 8 (its address goes to the callee), and clears that word;
// nothing for p = 0. r3 is what 80137BCC leaves. Frame 0x10, no saved register.
// Caller: 801377C8 (in 801376F0). Time: 5, call, 3, then 3, call, 2 when p is not 0,
// 1, call, 5.
void FreeLocked_80137B60(void) {
    g_charge(5);
    uint32_t fr = enter_frame(0x10);
    g_write32(fr + 8, g_gpr(3));
    g_call(LOCK_80137BA8);
    g_charge(3);
    if (g_read32(fr + 8) != 0) {
        g_charge(3);
        g_set_gpr(3, fr + 8);
        g_set_gpr(4, 1);
        g_call(FREE_8006D160);
        g_charge(2);
        g_write32(fr + 8, 0);
    }
    g_charge(1);
    g_call(UNLOCK_80137BCC);
    g_charge(5);
    leave_frame(fr, 0x10);
}

// 80137D60 (list, key, a) -> 0 or -1: 801392E8 (key, a) makes an item, which is
// unlinked from any list it is in and appended to `list` (as in 80137818; the item is
// not tested for 0, as in the original); -1 when list or key is 0. Frame 0x10, r31 at
// + 0xC (= list). Callers: 8013871C (in 801383E4), 80138B48 and 80138B6C (in
// 80138A30), 80139178 and 8013919C (in 80138D40). Time: 6, then 1 + 6 for list 0; 2,
// then 1 + 6 for key 0; 3, call, move_entry with 6 at the end, 6.
void AddNewItem_80137D60(void) {
    uint32_t list = G_ARG(0), key = G_ARG(1), a = G_ARG(2);
    g_charge(6);
    uint32_t fr = enter_frame(0x10);
    save_reg(31, fr + 0xC);
    g_set_gpr(31, list);
    uint32_t r3;
    if (list != 0 && (g_charge(2), key != 0)) {
        g_charge(3);
        g_set_gpr(3, key);
        g_set_gpr(4, a);
        g_call(NEW_ITEM_801392E8);
        move_entry(list, g_gpr(3), 6);
        r3 = 0;
    } else {
        g_charge(1);
        r3 = 0xFFFFFFFFu;
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    leave_frame(fr, 0x10);
    G_RETURN(r3);
}

// 801392E8 (key, a) -> item: under the lock, for key not 0, a 0x1C-byte item from
// 8006D044 (0x1C, 1): words + 0, + 4, + 8 = 0, + 0xC = key, + 0x10 and + 0x14 = a, and
// + 0x18 = a new list head (8013769C); returns it, or 0 (key 0 or no memory). Frame
// 0x20: r31 at + 0x1C (= 0, then the item), r30 at + 0x18 (= a), r29 at + 0x14 (= key).
// Caller: 80137D88 (in 80137D60). Time: 10, call, 2, then 3, call, 2, 8, call, 1 (when
// allocated), 1, call, 9.
void NewItem_801392E8(void) {
    uint32_t key = G_ARG(0), a = G_ARG(1);
    g_charge(10);
    uint32_t fr = enter_frame(0x20);
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, 0);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, a);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, key);
    g_call(LOCK_80137BA8);
    g_charge(2);
    uint32_t p = 0;
    if (key != 0) {
        g_charge(3);
        g_set_gpr(3, 0x1C);
        g_set_gpr(4, 1);
        g_call(ALLOC_8006D044);
        g_charge(2);
        p = g_gpr(3);
        g_set_gpr(31, p);
        if (p != 0) {
            g_charge(8);
            g_write32(p, 0);
            g_write32(p + 4, 0);
            g_write32(p + 8, 0);
            g_write32(p + 0xC, key);
            g_write32(p + 0x10, a);
            g_write32(p + 0x14, a);
            g_call(NEW_HEAD_8013769C);
            g_charge(1);
            g_write32(p + 0x18, g_gpr(3));
        }
    }
    g_charge(1);
    g_call(UNLOCK_80137BCC);
    g_charge(9);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    leave_frame(fr, 0x20);
    G_RETURN(p);
}

// 80139374 (item): when the byte at 805D85F0 is set or 8005E9F0 () returns a non-zero
// low byte, under the lock: for item not 0, 801376F0 (the word at item + 0x18, its list
// head) and 8006D160 (&item, 1), item being kept at frame + 8, then cleared. r3 is
// what the last callee leaves. Frame 0x10, no saved register. Caller: 80137D10 (in
// 80137C40). Time: 7, then 1, call, 2 (byte 0; the end when the low byte is 0), 1, call,
// 3, then 2, call, 3, call, 2 (item), 1, call, 5.
void FreeItem_80139374(void) {
    g_charge(7);
    uint32_t fr = enter_frame(0x10);
    uint8_t b = g_read8(BYTE_805D85F0);
    g_write32(fr + 8, g_gpr(3));
    int go = 1;
    if (b == 0) {
        g_charge(1);
        g_call(RETURN_ONE_8005E9F0);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) go = 0;
    }
    if (go) {
        g_charge(1);
        g_call(LOCK_80137BA8);
        g_charge(3);
        uint32_t item = g_read32(fr + 8);
        if (item != 0) {
            g_charge(2);
            g_set_gpr(3, g_read32(item + 0x18));
            g_call(CALL_801376F0);
            g_charge(3);
            g_set_gpr(3, fr + 8);
            g_set_gpr(4, 1);
            g_call(FREE_8006D160);
            g_charge(2);
            g_write32(fr + 8, 0);
        }
        g_charge(1);
        g_call(UNLOCK_80137BCC);
    }
    g_charge(5);
    leave_frame(fr, 0x10);
}

// ---------------------------------------------------------------------------------
// Files

// 8013B454 (out, _, path, a, b) -> 0 or 1: builds a path in a 0x100-odd byte buffer in
// this function's frame (frame + 8) with 8013B94C (buffer, path), then out + 0 =
// 8013B73C (buffer); when that is not 0, returns 0. Otherwise 8013B3A8 (out),
// 8013B3FC (out, buffer, a, b), and, when that is not 0, 8013B7D4 (the word at out);
// returns 1. What the calls do is not known (by the shape, an open of a file by name:
// a guess). Frame 0x120: r31 at + 0x11C (= b), r30 at + 0x118 (= a), r29 at + 0x114 (=
// out). Callers: 8005FFE0 (in 8005FFA4), 80060070 (in 80060034). Time: 12, call, 2,
// call, 4, then 2 (r3 = 0); or 2, call, 5, call, 2, then 2 or 2, call, 1; 8.
void OpenByPath_8013B454(void) {
    uint32_t out = G_ARG(0), path = G_ARG(2), a = G_ARG(3), b = G_ARG(4);
    g_charge(12);
    uint32_t fr = enter_frame(0x120);
    g_set_gpr(4, path);
    save_reg(31, fr + 0x11C);
    g_set_gpr(31, b);
    save_reg(30, fr + 0x118);
    g_set_gpr(30, a);
    save_reg(29, fr + 0x114);
    g_set_gpr(29, out);
    g_set_gpr(3, fr + 8);
    g_call(MAKE_PATH_8013B94C);
    g_charge(2);
    g_set_gpr(3, fr + 8);
    g_call(FIND_8013B73C);
    g_charge(4);
    g_write32(out, g_gpr(3));
    uint32_t result;
    if (g_read32(out) != 0) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(2);
        g_set_gpr(3, out);
        g_call(CALL_8013B3A8);
        g_charge(5);
        g_set_gpr(3, out);
        g_set_gpr(5, a);
        g_set_gpr(6, b);
        g_set_gpr(4, fr + 8);
        g_call(CALL_8013B3FC);
        g_charge(2);
        if ((int32_t)g_gpr(3) == 0) {
            g_charge(2);
        } else {
            g_charge(2);
            g_set_gpr(3, g_read32(out));
            g_call(CALL_8013B7D4);
            g_charge(1);
        }
        result = 1;
    }
    g_charge(8);
    load_reg(31, fr + 0x11C);
    load_reg(30, fr + 0x118);
    load_reg(29, fr + 0x114);
    leave_frame(fr, 0x120);
    G_RETURN(result);
}

// 8013B94C (to, path): with prefix = 800306D4 () (the string at 803DCC50), copies path to
// `to` from just after the first place prefix occurs in it (800182F0 (path, prefix);
// the offset strlen (prefix) + 1 past it as a halfword, or the whole path when prefix is
// not found), then goes over the copy: '/' becomes '\', every other byte (the last 0
// too) becomes 80014008 (the byte, sign-extended). r3 is left as the original leaves
// it (0x2F after a last '/', else 80014008's result; the only caller does not read
// it). Frame 0x20: r31 at + 0x1C (= the place found, then 0x5C), r30 at + 0x18 (=
// prefix), r29 at + 0x14 (= path), r28 at + 0x10 (= to, then the byte being changed).
// Caller: 8013B480 (in 8013B454). Time: 10, call, 5, call, 3, then 2, call, 4 (found),
// 4, call, 1, per byte 4 and 2 ('/') or 1, call, 1, then 3; 9.
void MakePath_8013B94C(void) {
    uint32_t to = G_ARG(0), path = G_ARG(1);
    g_charge(10);
    uint32_t fr = enter_frame(0x20);
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, path);
    save_reg(28, fr + 0x10);
    g_set_gpr(28, to);
    g_call(ADDRESS_803DCC50_800306D4);
    g_charge(5);
    uint32_t prefix = g_gpr(3);
    g_set_gpr(3, path);
    g_set_gpr(30, prefix);
    g_set_gpr(4, prefix);
    g_call(FIND_IN_STRING_800182F0);
    g_charge(3);
    uint32_t at = g_gpr(3);
    g_set_gpr(31, at);
    int32_t offset = 0;
    if (at != 0) {
        g_charge(2);
        g_set_gpr(3, prefix);
        g_call(STRLEN_800187A0);
        g_charge(4);
        uint32_t sum = (at - path) + (g_gpr(3) + 1);
        g_set_gpr(4, at - path);
        offset = (int32_t)(int16_t)(uint16_t)sum;
    }
    g_charge(4);
    g_set_gpr(3, to);
    g_set_gpr(4, path + (uint32_t)offset);
    g_call(STRCPY_800186E8);
    g_charge(1);
    g_set_gpr(31, 0x5C);
    uint32_t p = to;
    for (;;) {
        g_charge(4);
        int32_t c = (int32_t)(int8_t)g_read8(p);
        if (c == 0x2F) {
            g_charge(2);
            g_set_gpr(3, (uint32_t)c);
            g_write8(p, 0x5C);
        } else {
            g_charge(1);
            g_set_gpr(3, (uint32_t)c);
            g_call_from(TO_CASE_80014008, 0x8013B9D8);
            g_charge(1);
            g_write8(p, (uint8_t)g_gpr(3));
        }
        g_charge(3);
        p += 1;
        g_set_gpr(28, p);
        if ((int8_t)g_read8(p) == 0) break;
    }
    g_charge(9);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    load_reg(28, fr + 0x10);
    leave_frame(fr, 0x20);
}

// ---------------------------------------------------------------------------------
// Others

// 8013BA34 (n) -> table or 0: a 0x18-byte table from 8006D044 (0x18, 1) with + 0x14 and
// + 0x10 = 0, two arrays of n words from 8006D044 (4 n, 1) at + 8 and + 0xC (0 returned
// when any allocation fails, the table not freed), the halfword n at + 4, every word of
// the first array set to the single 0.0 and of the second to 0 (eight at a time, then
// one at a time, as the original), and the halfword at + 6 = 0. f0 is left as the
// single 0.0 when n > 0 (lfs), untouched otherwise. Frame 0x20: r31 at + 0x1C (= the
// table), r30 at + 0x18 (= n), r29 at + 0x14 (= 4 n, then 0 in the loop). Callers:
// 8008CCEC (in 8008C9A4), 8008D2BC (in 8008CFA4), 8008D6C8 (in 8008D464). Time: 10, call,
// 2, (2 + 8), 7, call, 4, (2 + 8), 3, call, 4, (2 + 8), 4, then for n > 8 3, 3 and per
// eight 3 + 42, 3 at the end; for n > 0 5, per word 3 + 6, 3 at the end; 3, 8.
void NewTable_8013BA34(void) {
    int32_t n = (int32_t)G_ARG(0);
    g_charge(10);
    uint32_t fr = enter_frame(0x20);
    g_set_gpr(4, 1);
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, (uint32_t)n);
    g_set_gpr(3, 0x18);
    save_reg(29, fr + 0x14);
    g_call_from(ALLOC_8006D044, 0x8013BA58);
    g_charge(2);
    uint32_t t = g_gpr(3);
    g_set_gpr(31, t);
    uint32_t result = 0;
    if (t == 0) {
        g_charge(2);
        goto done;
    }
    g_charge(7);
    uint32_t bytes = (uint32_t)n << 2;
    g_set_gpr(29, bytes);
    g_write32(t + 0x14, 0);
    g_set_gpr(3, bytes);
    g_set_gpr(4, 1);
    g_write32(t + 0x10, 0);
    g_call_from(ALLOC_8006D044, 0x8013BA84);
    g_charge(4);
    g_write32(t + 8, g_gpr(3));
    if (g_read32(t + 8) == 0) {
        g_charge(2);
        goto done;
    }
    g_charge(3);
    g_set_gpr(3, bytes);
    g_set_gpr(4, 1);
    g_call_from(ALLOC_8006D044, 0x8013BAA8);
    g_charge(4);
    g_write32(t + 0xC, g_gpr(3));
    if (g_read32(t + 0xC) == 0) {
        g_charge(2);
        goto done;
    }
    g_charge(4);
    g_write16(t + 4, (uint16_t)n);
    uint32_t i = 0;
    if (n > 0) {
        g_charge(3);
        uint32_t zero = 0;
        if (n > 8) {
            g_charge(3);
            zero = g_read32(ZERO_805DB7D8);
            uint32_t off = 0;
            for (;;) {
                g_charge(3);
                if ((int32_t)(int16_t)(uint16_t)i >= n - 8) break;
                g_charge(42);
                g_set_gpr(29, 0);
                for (uint32_t k = 0; k < 8; k++) {
                    g_write32(g_read32(t + 8) + off + 4 * k, zero);
                    g_write32(g_read32(t + 0xC) + off + 4 * k, 0);
                }
                i += 8;
                off += 0x20;
            }
        }
        g_charge(5);
        zero = g_read32(ZERO_805DB7D8);
        uint32_t off = (uint32_t)(int32_t)(int16_t)(uint16_t)i << 2;
        for (;;) {
            g_charge(3);
            if ((int32_t)(int16_t)(uint16_t)i >= n) break;
            g_charge(6);
            i += 1;
            g_write32(g_read32(t + 8) + off, zero);
            g_write32(g_read32(t + 0xC) + off, 0);
            off += 4;
        }
        g_set_fpr_single(0, single_from_bits(zero));
    }
    g_charge(3);
    g_write16(t + 6, 0);
    result = t;
done:
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    leave_frame(fr, 0x20);
    G_RETURN(result);
}

// 8013C4B4 () -> 0 or 1: start-up of the 0x74-byte slot table at 8050D040: 800306E0
// (8013C484); the byte at 805D7840, when still 0xFF, = 800306E8 (); 8008BEE8 (that byte,
// 4, 100000), 8008BDB8 (the byte, 0xFF, 0), the first 0x40 bytes at 8050D040 cleared
// (80003100); then 8009F0B8 () as a halfword: 0x7FFF calls 800308B8 (0x34, the byte, 0,
// 0x36, -1, 0xFF, 0xFF, _, _, 8022CED8) and returns 0, anything else calls 8013D204 ()
// and returns 1. What the calls set up is not known. Frame 0x10, no saved register.
// Caller: 8013C914 (in 8013C8C0). Time: 6, call, 3, (1, call, 1), 5, call, 4, call, 5,
// call, 1, call, 3, then 10, call, 2 or 1, call, 1; 5.
void SetUpSlots_8013C4B4(void) {
    g_charge(6);
    uint32_t fr = enter_frame(0x10);
    g_set_gpr(3, 0x8013C484);
    g_call(SET_WORD_805D84E4_800306E0);
    g_charge(3);
    if (g_read8(BYTE_805D7840) == 0xFF) {
        g_charge(1);
        g_call(COUNT_UP_805D84E0_800306E8);
        g_charge(1);
        g_write8(BYTE_805D7840, (uint8_t)g_gpr(3));
    }
    g_charge(5);
    g_set_gpr(3, g_read8(BYTE_805D7840));
    g_set_gpr(5, 0x186A0);
    g_set_gpr(4, 4);
    g_call(CALL_8008BEE8);
    g_charge(4);
    g_set_gpr(3, g_read8(BYTE_805D7840));
    g_set_gpr(4, 0xFF);
    g_set_gpr(5, 0);
    g_call(RANGE_SLOT_SET_8008BDB8);
    g_charge(5);
    g_set_gpr(3, SLOTS_8050D040);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x40);
    g_call(MEMSET_80003100);
    g_charge(1);
    g_call(TIMER_SET_UP_ONCE_8009F0B8);
    g_charge(3);
    uint32_t result;
    if ((int16_t)(uint16_t)g_gpr(3) == 0x7FFF) {
        g_charge(10);
        g_set_gpr(4, g_read8(BYTE_805D7840));
        g_set_gpr(10, 0x8022CED8);
        g_set_gpr(5, 0);
        g_set_gpr(3, 0x34);
        g_set_gpr(6, 0x36);
        g_set_gpr(7, 0xFFFFFFFFu);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_call(CALL_800308B8);
        g_charge(2);
        result = 0;
    } else {
        g_charge(1);
        g_call(CALL_8013D204);
        g_charge(1);
        result = 1;
    }
    g_charge(5);
    leave_frame(fr, 0x10);
    G_RETURN(result);
}

// 8013C570 (size, slot): calls nothing. From the size words (w at + 4 of `size`... the
// height at + 4 and the width at + 0) and the slot's per-hundred scales at + 0x30 and
// + 0x34: slot + 0xC = (height - 1) * s30 / 100 + 1, slot + 8 = (width - 1) * s34 / 100
// + 1 (unsigned divisions by 100 as multiplies by 0x51EB851F), + 0x20, + 0x28 = 0,
// + 0x24 = + 8 less one, + 0x2C = + 0xC less one; then that window moved by the offsets
// at + 0x58 (to + 0x28/+ 0x2C) and + 0x5C (to + 0x20/+ 0x24), kept inside the size or
// dropped to 0 / 0 when it falls outside; then + 0x38 .. + 0x44 = the rectangles of
// the per-thousand values at + 0x48 .. + 0x54 (divisions by 1000 as multiplies by
// 0x10624DD3) moved by the offsets, clamped to 0 and to the size, and + 0x70, + 0x10,
// + 0x18 = 0, + 0x1C = + 0xC, + 0x14 = + 8. What the words mean (a viewport or
// scissor window: a guess) is not known. r3 is not changed. Callers: 8013CB90 (in
// 8013CAA4), 8013CF20 (in 8013CE88). Time: 54, then by block as written; 55 for the
// second part, 15 at the end.
void SetUpSlotWindow_8013C570(void) {
    uint32_t size = G_ARG(0), slot = G_ARG(1);
    g_charge(54);
    uint32_t h = g_read32(size + 4);
    uint32_t s30 = g_read32(slot + 0x30);
    uint32_t w = g_read32(size);
    uint32_t p7 = s30 * (h - 1);
    uint32_t s34 = g_read32(slot + 0x34);
    uint32_t p0 = s34 * (w - 1);
    uint32_t rows = (uint32_t)(((uint64_t)0x51EB851Fu * p7) >> 32);
    uint32_t cols = (uint32_t)(((uint64_t)0x51EB851Fu * p0) >> 32);
    rows = (rows >> 5) + 1;
    g_write32(slot + 0xC, rows);
    cols = (cols >> 5) + 1;
    g_write32(slot + 8, cols);
    g_write32(slot + 0x20, 0);
    g_write32(slot + 0x28, 0);
    g_write32(slot + 0x24, cols - 1);
    g_write32(slot + 0x2C, rows - 1);
    uint32_t dy = g_read32(slot + 0x58);
    uint32_t w2c = g_read32(slot + 0x2C);
    uint32_t w28 = g_read32(slot + 0x28);
    int32_t bottom = (int32_t)(w2c + dy);
    uint32_t w20 = g_read32(slot + 0x20);
    uint32_t dx = g_read32(slot + 0x5C);
    int32_t top = (int32_t)(w28 + dy);
    uint32_t w24 = g_read32(slot + 0x24);
    int32_t left = (int32_t)(w20 + dx);
    int32_t right = (int32_t)(w24 + dx);
    int outside_y = bottom < 0;
    if (!outside_y) {
        g_charge(4);
        outside_y = top > (int32_t)(g_read32(size + 4) - 1);
    }
    if (outside_y) {
        g_charge(4);
        g_write32(slot + 0x2C, 0);
        g_write32(slot + 0x28, 0);
    } else {
        g_charge(2);
        int outside_x = right < 0;
        if (!outside_x) {
            g_charge(4);
            outside_x = left > (int32_t)(g_read32(size) - 1);
        }
        if (outside_x) {
            g_charge(4);
            g_write32(slot + 0x24, 0);
            g_write32(slot + 0x20, 0);
        } else {
            g_charge(2);
            if (top < 0) {
                g_charge(3);
                g_write32(slot + 0x28, 0);
                g_write32(slot + 0x2C, (uint32_t)bottom);
            } else {
                g_charge(2);
                int32_t max_y = (int32_t)(g_read32(size + 4) - 1);
                if (bottom > max_y) {
                    g_charge(5);
                    g_write32(slot + 0x28, (uint32_t)top);
                    g_write32(slot + 0x2C, g_read32(size + 4) - 1);
                } else {
                    g_charge(2);
                    g_write32(slot + 0x28, (uint32_t)top);
                    g_write32(slot + 0x2C, (uint32_t)bottom);
                }
            }
            g_charge(2);
            if (left < 0) {
                g_charge(4);
                g_write32(slot + 0x20, 0);
                g_write32(slot + 0x24, (uint32_t)right);
            } else {
                g_charge(4);
                if (right > (int32_t)(g_read32(size) - 1)) {
                    g_charge(5);
                    g_write32(slot + 0x20, (uint32_t)left);
                    g_write32(slot + 0x24, g_read32(size) - 1);
                } else {
                    g_charge(2);
                    g_write32(slot + 0x20, (uint32_t)left);
                    g_write32(slot + 0x24, (uint32_t)right);
                }
            }
        }
    }
    g_charge(55);
    uint32_t v50 = g_read32(slot + 0x50);
    uint32_t v48 = g_read32(slot + 0x48);
    uint32_t a = rows * v50;
    uint32_t v4c = g_read32(slot + 0x4C);
    uint32_t v54 = g_read32(slot + 0x54);
    uint32_t b = cols * v48;
    uint32_t c = rows * v54;
    uint32_t d = cols * v4c;
    const uint64_t k = 0x10624DD3u;
    int32_t y0 = (int32_t)(((uint32_t)((k * a) >> 32) >> 6) + (uint32_t)top);
    int32_t x0 = (int32_t)(((uint32_t)((k * b) >> 32) >> 6) + (uint32_t)left);
    int32_t x1 = (int32_t)(((uint32_t)((k * d) >> 32) >> 6) + (uint32_t)left);
    int32_t y1 = (int32_t)(((uint32_t)((k * c) >> 32) >> 6) + (uint32_t)top);
    if (y0 < 0) {
        g_charge(1);
        y0 = 0;
    }
    g_charge(2);
    if (x0 < 0) {
        g_charge(1);
        x0 = 0;
    }
    g_charge(3);
    int32_t hh = (int32_t)g_read32(size + 4);
    if (y1 > hh) {
        g_charge(1);
        y1 = hh;
    }
    g_charge(3);
    int32_t ww = (int32_t)g_read32(size);
    if (x1 > ww) {
        g_charge(1);
        x1 = ww;
    }
    g_charge(15);
    g_write32(slot + 0x38, (uint32_t)x0);
    g_write32(slot + 0x3C, (uint32_t)x1);
    g_write32(slot + 0x40, (uint32_t)y0);
    g_write32(slot + 0x44, (uint32_t)y1);
    g_write32(slot + 0x70, 0);
    g_write32(slot + 0x10, 0);
    g_write32(slot + 0x18, 0);
    g_write32(slot + 0x1C, g_read32(slot + 0xC));
    g_write32(slot + 0x14, g_read32(slot + 8));
}

// 8013CE88 (_, id, from) -> 1: 805D9348 = 1 while it runs; with id a halfword, the slot
// 8013C84C (id / 16, id % 16) is cleared (80003100, 0x74 bytes), `from` copied into it
// (800031EC, 0x70), its window set up by 8013C570 (8013C874 (id / 16), slot), + 0x60 = 0
// and + 0x64 = -1, and the slot copied back to `from`. The original first reads the
// word at 805D9344 once and, when it is not 0, loops on that register for ever (the
// load is not repeated: the game would stand still there); the native version ends the
// run there (g_dead_end). In the recorded runs the word is 0 (the game goes on). Frame
// 0x20: r31 at + 0x1C (= id, then the slot), r30 at + 0x18 (= id / 16, then the
// record), r29 at + 0x14 (= from). Callers: 8003E70C, 8003E72C, 8003E784, 8003E7A4 (in
// 8003E614), 8003EEDC, 8003EF10 (in 8003ECEC). Time: 10, 2 per pass of the loop (one
// pass when the word is 0), 6, call, 10, call, 4, call, 4, call, 3, call, 8, call, 11.
void StoreSlot_8013CE88(void) {
    int32_t id = (int32_t)(int16_t)(uint16_t)G_ARG(1);
    uint32_t from = G_ARG(2);
    g_charge(10);
    uint32_t fr = enter_frame(0x20);
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, from);
    uint32_t busy = g_read32(BUSY_805D9344);
    g_write32(BUSY_805D9348, 1);
    g_charge(2);
    if ((int32_t)busy != 0) g_dead_end(0x8013CEB0);
    g_charge(6);
    g_set_gpr(31, (uint32_t)id);
    int32_t group = div16_half(id);
    g_set_gpr(30, (uint32_t)group);
    g_set_gpr(3, (uint32_t)group);
    g_call(SLOT_GET_8013C874);
    g_charge(10);
    uint32_t record = g_gpr(3);
    g_set_gpr(5, record);
    g_set_gpr(3, (uint32_t)group);
    g_set_gpr(30, record);
    g_set_gpr(4, (uint32_t)rem16_half(id));
    g_call(SLOT_GET_SLOT60_8013C84C);
    g_charge(4);
    uint32_t slot = g_gpr(3);
    g_set_gpr(4, 0);
    g_set_gpr(31, slot);
    g_set_gpr(5, 0x74);
    g_call(MEMSET_80003100);
    g_charge(4);
    g_set_gpr(3, slot);
    g_set_gpr(4, from);
    g_set_gpr(5, 0x70);
    g_call_from(MEMCPY_800031EC, 0x8013CF14);
    g_charge(3);
    g_set_gpr(3, record);
    g_set_gpr(4, slot);
    g_call(SET_UP_SLOT_8013C570);
    g_charge(8);
    g_write32(slot + 0x60, 0);
    g_set_gpr(3, from);
    g_set_gpr(4, slot);
    g_set_gpr(5, 0x70);
    g_write32(slot + 0x64, 0xFFFFFFFFu);
    g_call_from(MEMCPY_800031EC, 0x8013CF40);
    g_charge(11);
    g_write32(BUSY_805D9348, 0);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    leave_frame(fr, 0x20);
    G_RETURN(1);
}
