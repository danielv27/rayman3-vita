// Round 14 batch c: functions of 8003FD3C-8004D170 that call other game functions,
// several of whose callees can make the thread sleep or switch to another
// (tools/g_call_check.py: `switch`), a few through a pointer (`pointer`).
//
// Many of them (800489F0, 80049A48, 8004A520 and the others with no direct caller, run
// through a table of pointers) start with the same two checks: when the object in r3 is
// null, and again when the word they use in it is null, they call 80030788 (0) and then
// 800308B8 (0x30, the byte at 805D7058, 0, code, -1, 0xFF, 0xFF, 0), code 0xE for the
// first check and 0xF (0xD once) for the second. That this reports an error (and
// whether it returns) is a guess from the shape: the recorded runs never take it.
//
// Two lists of 0x10- and 0x14-byte nodes appear: the list at 803E81E8 (first, last,
// count), whose nodes are {value, next, prev, list}, and the list at 803F2CC0 (first,
// last, count), whose nodes are {next, prev, list, handle, owner}. Appending first
// unlinks the node from any list it is on, as a generic list would; for a node just
// allocated (8006D044 (size, 0)) and zeroed that does nothing. What the lists hold is
// not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2 and `lmw`/`stmw` 11.
// Loops the generated code moves into a helper charge less per pass (the first test
// once, then the pass). Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Stack frames: every function here builds its original's frame on every path: the
// back chain at sp - size, the return address g_lr() at sp + 4, each register the
// original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there,
// temporaries in the frame written where the original writes them; at the end the
// saved registers are loaded back from their slots, as the original does, and r1 is
// put back. Every call names its site (g_call_from). Functions whose r3 is whatever the
// last callee or load leaves are declared INT and leave it so.
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    MEMSET_80003100 = 0x80003100,        // (to, byte, size), not native
    STRCPY_800186E8 = 0x800186E8,        // strcpy (to, from), by its symbol
    CHAIN_8002C2EC = 0x8002C2EC,         // (a, i, &out), not native
    ENTRY_8002C370 = 0x8002C370,         // (table, buffer, 10), not native
    ENTRY_8002C408 = 0x8002C408,         // (a, i, j) -> word, not native
    COUNT_8002C430 = 0x8002C430,         // (a, i) -> count, not native
    ENTRY_8002C4D0 = 0x8002C4D0,         // (table, buffer, 10), not native
    ENTRY_8002C5A8 = 0x8002C5A8,         // (a, i, j) -> word, not native
    COUNT_8002C5D0 = 0x8002C5D0,         // (a, i) -> count, not native
    TABLE_8002D8C8 = 0x8002D8C8,         // (table), not native
    KIND_8002D928 = 0x8002D928,          // (a, i) -> kind, not native
    TABLE_8002D994 = 0x8002D994,         // (&table, 0x1E, 4), not native
    COUNT_8002D9DC = 0x8002D9DC,         // (a) -> count, not native
    STORE_8002DF3C = 0x8002DF3C,         // (out, buffer, count), not native
    CHECK_80030788 = 0x80030788,         // (0), not native; before every report
    REPORT_800308B8 = 0x800308B8,        // (0x30, byte, 0, code, -1, 0xFF, 0xFF, 0)
    CALL_800311F8 = 0x800311F8,          // (p) -> byte, not native
    CALL_800318AC = 0x800318AC,          // (word), not native
    GAM_UPDATE_OBJECT_TREE_80036F44 = 0x80036F44,  // (object, flag), by its symbol
    GET_FIELD04_8003CE24 = 0x8003CE24,   // GetField04 (p) -> the word at p + 4 (native)
    GET_WORD803E8210_8003CE2C = 0x8003CE2C,  // GetWord803E8210 () (native)
    CALL_8003FC84 = 0x8003FC84,          // (p, word), not native
    SLOT_80043CA0 = 0x80043CA0,          // (i) -> record, not native
    SLOT_80043F74 = 0x80043F74,          // (i), not native
    WORD20_BY_KIND_800448FC = 0x800448FC,  // Word20ByKindOfField4_14_800448FC (native)
    POINT_TEST_80044880 = 0x80044880,    // TransformedPointTest_80044880 (native)
    CALL_80044B24 = 0x80044B24,          // (word, r30), not native
    GET_HALF0C_80044FA4 = 0x80044FA4,    // GetHalf0C_80044FA4 (native)
    LIST_NTH_WORDC_80044FAC = 0x80044FAC,  // ListNthWordC_80044FAC (native)
    STATE_OF_WORD14_800464E0 = 0x800464E0,  // StateOfWord14_800464E0 (native)
    WORD30_IS_ZERO_80046518 = 0x80046518,  // Word30ByKindIsZero_80046518 (native)
    WORD_BY_KIND8_80046558 = 0x80046558,   // Field4_14_WordByKind8_80046558 (native)
    RESET_STATE_80048860 = 0x80048860,   // ResetState_80048860 (native)
    APPEND_80048D8C = 0x80048D8C,        // AppendToList803E81E8_80048D8C (this batch)
    WORD_BY_KIND_80049E60 = 0x80049E60,  // WordByKindOfField14_80049E60 (native)
    SET_WORD_BY_KIND_8004A1E8 = 0x8004A1E8,  // SetWordByKind_8004A1E8 (native)
    CALL_8004A498 = 0x8004A498,          // (p), not native
    CALL_8004A4D8 = 0x8004A4D8,          // (p), not native
    CALL_8004A5D4 = 0x8004A5D4,          // () -> word, not native
    CALL_8004A628 = 0x8004A628,          // (p, 0, 0, byte), not native
    CALL_8004A86C = 0x8004A86C,          // (p), not native
    TEST_8004B034 = 0x8004B034,          // (p) -> byte, not native
    APPEND_8004B8A4 = 0x8004B8A4,        // AppendToList803F2CC0_8004B8A4 (this batch)
    CALL_8004D000 = 0x8004D000,          // (p), not native
    CALL_8004D048 = 0x8004D048,          // (p), not native
    CALL_8004D04C = 0x8004D04C,          // (p), not native
    CALL_8004D3BC = 0x8004D3BC,          // (p), not native
    BYTE_8004DB58 = 0x8004DB58,          // (p) -> byte, not native
    CALL_8004ED44 = 0x8004ED44,          // (p) -> word, not native
    HAS_MASK_BITS_8006CCDC = 0x8006CCDC,  // HasMaskBits_8006CCDC (native)
    ALLOC_8006D044 = 0x8006D044,         // (size, 0) -> block, not native
    CALL_8006D750 = 0x8006D750,
    CALL_8006D910 = 0x8006D910,
    CALL_8008E554 = 0x8008E554,          // (p) -> word, not native
    CALL_8008E860 = 0x8008E860,          // (p) -> word, not native
    CALL_8008EB54 = 0x8008EB54,
    CALL_800EE310 = 0x800EE310,
    CALL_8013B344 = 0x8013B344,
    CALL_801342A0 = 0x801342A0,          // (p), not native
    CALL_801343B0 = 0x801343B0,          // (p, byte, state), not native
    CALL_80134410 = 0x80134410,          // (p), not native
    CALL_80134468 = 0x80134468,          // (p, state), not native
    HANDLE_8018E148 = 0x8018E148,        // () -> handle, not native
    RELEASE_8018E16C = 0x8018E16C,       // (handle), not native
    INIT_8018E1A0 = 0x8018E1A0,          // (table of 17 pointers), not native

    REPORT_BYTE_805D7058 = 0x805D7058,
    STATE_803E7C0C = 0x803E7C0C,         // a byte; words of the same block follow
    LIST_803E81E8 = 0x803E81E8,          // first, last, count
    LIST_803F2CC0 = 0x803F2CC0,          // first, last, count
};

// ---------------------------------------------------------------------------------
// Frames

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

// The error report most functions here make (see the top of the file): 2 instructions,
// 80030788 (0) at site_check, 9 more, 800308B8 (0x30, the byte at 805D7058, 0, code,
// -1, 0xFF, 0xFF, 0) at site_report.
static void report(uint32_t code, uint32_t site_check, uint32_t site_report) {
    g_charge(2);
    g_set_gpr(3, 0);
    g_call_from(CHECK_80030788, site_check);
    g_charge(9);
    g_set_gpr(4, g_read8(REPORT_BYTE_805D7058));
    g_set_gpr(3, 0x30);
    g_set_gpr(5, 0);
    g_set_gpr(6, code);
    g_set_gpr(7, 0xFFFFFFFFu);
    g_set_gpr(8, 0xFF);
    g_set_gpr(9, 0xFF);
    g_set_gpr(10, 0);
    g_call_from(REPORT_800308B8, site_report);
}

// ---------------------------------------------------------------------------------
// 8003FD3C (p) -> what the callee leaves in r3. q = the word at p + 4. When q's first
// word is -1: 800308B8 (0x30, the byte at 805D7058, 0, 0x38, -1, 0xFF, 0xFF, 0), a
// report as above (a guess). Otherwise w = the word at q + 8: below 0x10000 (signed),
// 8003FC84 (p, w); else 800318AC (w). Frame 0x10, no saved register. Callers: 80031C74,
// 8003B2A4, 80052750, 8011D224, 8011D2EC. Time: 7; then 4 + 2, the call, 1 (w at least
// 0x10000), 4 + 1, the call, 1 (below), or 9, the call (-1); 5 after.
void DispatchByWord8_8003FD3C(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    uint32_t q = g_read32(p + 4);
    g_set_gpr(4, q);
    if ((int32_t)g_read32(q) != -1) {
        g_charge(4);
        uint32_t w = g_read32(q + 8);
        g_set_gpr(4, w);
        if ((int32_t)w < 0x10000) {
            g_charge(1);
            g_call_from(CALL_8003FC84, 0x8003FD74);
            g_charge(1);
        } else {
            g_charge(2);
            g_set_gpr(3, w);
            g_call_from(CALL_800318AC, 0x8003FD6C);
            g_charge(1);
        }
    } else {
        g_charge(9);
        g_set_gpr(4, g_read8(REPORT_BYTE_805D7058));
        g_set_gpr(3, 0x30);
        g_set_gpr(5, 0);
        g_set_gpr(6, 0x38);
        g_set_gpr(7, 0xFFFFFFFFu);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call_from(REPORT_800308B8, 0x8003FD9C);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800441D0 () -> what the last callee leaves in r3. When the byte at 803E7C0C is 6:
// strcpy (805D70F0, 805D70F0) and nothing else. Otherwise, unless the half at 805D8640
// is 2, for each node of the list whose first node is the word at 803E81E8 (next at
// node + 4): the object at node + 0, whose record (object -> +4 -> +0x10, then its word
// +0xC when bit 0 of its byte +0x74 is set, else its word +4) decides: when the
// record's byte +0x79 is 0 and its word +0x74 is -1 nothing is done; otherwise
// GAM_UpdateObjectTree (object, 1 when that word is not -1, else 0). Then for i = 3
// down to 0: 80043CA0 (i) -> s, and 80043F74 (i) when s's byte +0xC is not 0. Frame
// 0x10, r31 saved at +0xC (the node, then i). Caller: 8003735C (in 80037078). Time: 8;
// 3, strcpy, 1 (state 6); else 3, and 2 + 2 when the list is walked, per node 2 + 6,
// 2 or 1, 3, (3 when the byte +0x79 is 0), 3 and 2 + call (+ 1 for flag 1) when it
// calls, 1 + 2; then 1, per i 2 + call, 3, (2 + call), 2; 6 after.
void UpdateObjectTrees_800441D0(void) {
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(3, STATE_803E7C0C);
    if (g_read8(STATE_803E7C0C) == 6) {
        g_charge(3);
        g_set_gpr(3, 0x805D70F0);
        g_set_gpr(4, 0x805D70F0);
        g_call_from(STRCPY_800186E8, 0x800441F8);
        g_charge(1);
    } else {
        g_charge(3);
        if (g_read16(0x805D8640) != 2) {
            g_charge(2);
            uint32_t node = g_read32(STATE_803E7C0C + 0x5DC);
            g_set_gpr(31, node);
            g_charge(2);
            while (node != 0) {
                g_charge(2 + 6);
                uint32_t object = g_read32(node);
                g_set_gpr(3, object);
                uint32_t r = g_read32(g_read32(object + 4) + 0x10);
                if (g_read8(r + 0x74) & 1) {
                    g_charge(2);
                    r = g_read32(r + 0xC);
                } else {
                    g_charge(1);
                    r = g_read32(r + 4);
                }
                g_set_gpr(4, r);
                g_charge(3);
                int skip = 0;
                if (g_read8(r + 0x79) == 0) {
                    g_charge(3);
                    skip = (int32_t)g_read32(r + 0x74) == -1;
                }
                if (!skip) {
                    g_charge(3);
                    if ((int32_t)g_read32(r + 0x74) != -1) {
                        g_charge(2);
                        g_set_gpr(4, 1);
                        g_call_from(GAM_UPDATE_OBJECT_TREE_80036F44, 0x80044268);
                        g_charge(1);
                    } else {
                        g_charge(2);
                        g_set_gpr(4, 0);
                        g_call_from(GAM_UPDATE_OBJECT_TREE_80036F44, 0x80044274);
                    }
                }
                g_charge(1);
                node = g_read32(node + 4);
                g_set_gpr(31, node);
                g_charge(2);
            }
        }
        g_charge(1);
        int32_t i = 3;
        g_set_gpr(31, (uint32_t)i);
        for (;;) {
            g_charge(2);
            g_set_gpr(3, (uint32_t)i);
            g_call_from(SLOT_80043CA0, 0x8004428C);
            g_charge(3);
            if (g_read8(g_gpr(3) + 0xC) != 0) {
                g_charge(2);
                g_set_gpr(3, (uint32_t)i);
                g_call_from(SLOT_80043F74, 0x800442A0);
            }
            g_charge(2);
            i--;
            g_set_gpr(31, (uint32_t)i);
            if (i < 0)
                break;
        }
    }
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80044720 (a, mask) -> the first word found that 8006CCDC (word, mask) accepts, else 0.
// For i from 0 while i (16 bits, signed) < 8002D9DC (a) (16 bits): by k = 8002D928 (a, i)
// (16 bits): k 1: 8002C2EC (a, i, &tmp) and the word tmp; k 7: for j below 8002C430
// (a, i), the words 8002C408 (a, i, j); k 8: for j below 8002C5D0 (a, i), the words
// 8002C5A8 (a, i, j); other k nothing. The temporary is the frame's word +8 (written by
// 8002C2EC, or by this function for k 7 and 8) and the result is read back from it.
// What the entries are is not known. Frame 0x30, r26-r31 saved at +0x18 (stmw): r26 a,
// r27 mask, r31 the count, r28 i, r29 j, r30 the inner count. Callers: 80045460,
// 80045550, 80045680, 80045B4C, 80045C10, 80045CF4, 80112E08, 80112F90. Time: 17, the
// call, 3, per test of i 3; per i 3 + call, 3, then 1 + 2 (k 9 and up) or 1 + 2 + 1 +
// case (k 8), 1 + 2 + 1 (k 2-6), 1 + 2 + 1 + 1 (k below 1), 1 + 2 + case (k 1), case
// (k 7); after each i 1; 1 at the end; 16 after. Cases: k 1: 4 + call, 3 + call, 2
// (+ 2 when found); k 7 and 8: 3 + call, 3, per j 3 (test) + 4 + call + 3 + call + 2
// (+ 2 found, else 1), the last test 3, and for k 7 1 more.
void FindEntryWithMask_80044720(void) {
    uint32_t a = G_ARG(0), mask = G_ARG(1);
    g_charge(17);
    uint32_t sp = enter_frame(0x30);
    uint32_t frame = sp - 0x30, tmp = frame + 8;
    save_regs_from(26, frame + 0x18);
    g_set_gpr(26, a);
    g_set_gpr(27, mask);
    g_call_from(COUNT_8002D9DC, 0x80044738);
    int32_t count = (int16_t)g_gpr(3);
    g_set_gpr(31, (uint32_t)count);
    g_charge(3);
    uint32_t i = 0, found = 0, result = 0;
    g_set_gpr(28, i);
    for (;;) {
        g_charge(3);
        if (!((int16_t)i < count))
            break;
        g_charge(3);
        g_set_gpr(3, a);
        g_set_gpr(4, i);
        g_call_from(KIND_8002D928, 0x80044750);
        int32_t k = (int16_t)g_gpr(3);
        g_charge(3);
        if (k == 7 || k == 8) {
            if (k == 8)
                g_charge(1 + 2 + 1);
            g_charge(3);
            g_set_gpr(3, a);
            g_set_gpr(4, i);
            if (k == 7)
                g_call_from(COUNT_8002C430, 0x800447B4);
            else
                g_call_from(COUNT_8002C5D0, 0x8004480C);
            int32_t inner = (int16_t)g_gpr(3);
            g_set_gpr(30, (uint32_t)inner);
            g_charge(3);
            uint32_t j = 0;
            g_set_gpr(29, j);
            for (;;) {
                g_charge(3);
                if (!((int16_t)j < inner))
                    break;
                g_charge(4);
                g_set_gpr(3, a);
                g_set_gpr(4, i);
                g_set_gpr(5, j);
                if (k == 7)
                    g_call_from(ENTRY_8002C408, 0x800447D0);
                else
                    g_call_from(ENTRY_8002C5A8, 0x80044828);
                g_write32(tmp, g_gpr(3));
                g_charge(3);
                g_set_gpr(4, mask);
                if (k == 7)
                    g_call_from(HAS_MASK_BITS_8006CCDC, 0x800447DC);
                else
                    g_call_from(HAS_MASK_BITS_8006CCDC, 0x80044834);
                g_charge(2);
                if (g_gpr(3) & 0xFF) {
                    g_charge(2);
                    found = 1;
                    break;
                }
                g_charge(1);
                j++;
                g_set_gpr(29, j);
            }
            if (found)
                break;
            if (k == 7)
                g_charge(1);
        } else if (k > 7) {
            g_charge(1 + 2);  // k 9 and up
        } else if (k == 1) {
            g_charge(1 + 2 + 4);
            g_set_gpr(3, a);
            g_set_gpr(4, i);
            g_set_gpr(5, tmp);
            g_call_from(CHAIN_8002C2EC, 0x8004478C);
            g_charge(3);
            g_set_gpr(3, g_read32(tmp));
            g_set_gpr(4, mask);
            g_call_from(HAS_MASK_BITS_8006CCDC, 0x80044798);
            g_charge(2);
            if (g_gpr(3) & 0xFF) {
                g_charge(2);
                found = 1;
                break;
            }
        } else {
            g_charge(1 + 2 + 1);  // k 2-6
            if (k < 1)
                g_charge(1);
        }
        g_charge(1);
        i++;
        g_set_gpr(28, i);
    }
    if (found) {
        result = g_read32(tmp);
    } else {
        g_charge(1);
        result = 0;
    }
    G_RETURN(result);
    load_regs_from(26, frame + 0x18);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 80044934 (p) -> r3 as the original leaves it. s = the word at (the word at p + 4) +
// 0x14; when s is not 0, and the object (p -> +4 -> +0 -> +4) has no record at +0x5C or
// that record's byte +0x5F is not 1: n = the length of the object's chain through +0x54,
// less one; then for kinds 0, 2, 3, 1: 80049E60 (kind, p) -> e, and 8004A1E8 (kind, s,
// v), v being 0 when e is null, else the word +0xC of the node reached from e's first
// word by n steps through +0 (n taken as 16 bits, signed). Frame 0x20, r29-r31 saved at
// +0x14 (n, s, and r30 p). Callers: 80055E10, 80056294, 80058480. Time: 11 (s 0: 8
// after); 5 (+ 3 with a record); 2 + 2 + 2 per link; per kind 3 + call, 2, then 4 +
// call (e null) or 4 + 3 + 2 per step + 4 + call + 1; 8 after.
void SetWordsByKindFromIndex_80044934(void) {
    static const uint32_t kinds[4] = {0, 2, 3, 1};
    static const uint32_t get_sites[4] = {0x800449A0, 0x800449FC, 0x80044A58, 0x80044AB4};
    static const uint32_t set_sites[4] = {0x800449DC, 0x80044A38, 0x80044A94, 0x80044AF0};
    static const uint32_t null_sites[4] = {0x800449F0, 0x80044A4C, 0x80044AA8, 0x80044B04};
    uint32_t p = G_ARG(0);
    g_charge(11);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, p);
    save_reg(29, frame + 0x14);
    uint32_t q = g_read32(p + 4);
    g_set_gpr(3, q);
    uint32_t s = g_read32(q + 0x14);
    g_set_gpr(31, s);
    if (s != 0) {
        g_charge(5);
        uint32_t object = g_read32(g_read32(q) + 4);
        g_set_gpr(3, object);
        uint32_t record = g_read32(object + 0x5C);
        g_set_gpr(4, record);
        int stop = 0;
        if (record != 0) {
            g_charge(3);
            stop = g_read8(record + 0x5F) == 1;
        }
        if (!stop) {
            g_charge(2 + 2);
            uint32_t n = 0xFFFFFFFFu;
            for (uint32_t o = object; o != 0; o = g_read32(o + 0x54)) {
                g_charge(2);
                n++;
            }
            g_set_gpr(29, n);
            for (int k = 0; k < 4; k++) {
                g_charge(3);
                g_set_gpr(4, p);
                g_set_gpr(3, kinds[k]);
                g_call_from(WORD_BY_KIND_80049E60, get_sites[k]);
                uint32_t e = g_gpr(3);
                g_charge(2);
                if (e != 0) {
                    g_charge(4 + 3);
                    uint32_t v = g_read32(e);
                    int32_t steps = (int16_t)n;
                    for (int32_t i = 0; (int16_t)i < steps; i++) {
                        g_charge(2);
                        v = g_read32(v);
                    }
                    g_charge(4);
                    g_set_gpr(5, g_read32(v + 0xC));
                    g_set_gpr(4, s);
                    g_set_gpr(3, kinds[k]);
                    g_call_from(SET_WORD_BY_KIND_8004A1E8, set_sites[k]);
                    g_charge(1);
                } else {
                    g_charge(4);
                    g_set_gpr(4, s);
                    g_set_gpr(3, kinds[k]);
                    g_set_gpr(5, 0);
                    g_call_from(SET_WORD_BY_KIND_8004A1E8, null_sites[k]);
                }
            }
        }
    }
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 80045DA4 (a, b) -> 1 when a point test succeeds, else 0. First over a list: e =
// 800448FC (0, a); node = e's first word (0 when e is null); key = 80044FA4 (node) (16
// bits; 0xFFFF when node is null). For i from 0 while i (16 bits, signed) < 80046558
// (0, a): s = 800464E0 (0, a, i) (a byte); when s is 1, or s is 0 and key equals i,
// 80044FAC (0, i & 0xFFFF, a) -> x and, when x is not null, 80044880 (x, the word at a +
// 0x24, b): a byte not 0 ends with 1. Then, while there is a node and key < i + 1, the
// next node (+0) and its key. Then over the chain from (a -> +4 -> +0) -> +0x9C, through
// +8: e = its word +4 when there was a previous e and that word is not 0, else its word
// +0; when e's first word has bit 3 or 4 set, 8008E860 (e's word +4) -> y, 8008E554 (y)
// when y is not null -> z, and 80044880 (z, e's word +0x24, b) when z is not null: a
// byte not 0 ends with 1. Else 0. What the entries are is not known. Frame 0x30,
// r25-r31 saved at +0x14 (stmw): r25 a, r30 b, r27 the node and then the chain, r26 the
// key, r28 i, r29 i as 16 bits, r31 e. Caller: 80103E00 (in 80103CF4). Time: as the
// blocks (tools/blocks.py 80045DA4), each charged before the call that ends it.
void AnyPointTest_80045DA4(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(21);
    uint32_t sp = enter_frame(0x30);
    uint32_t frame = sp - 0x30;
    save_regs_from(25, frame + 0x14);
    g_set_gpr(25, a);
    g_set_gpr(30, b);
    uint32_t e = 0;
    g_set_gpr(31, e);
    g_set_gpr(4, a);
    uint32_t i = 0;
    g_set_gpr(28, i);
    g_set_gpr(3, 0);
    g_call_from(WORD20_BY_KIND_800448FC, 0x80045DCC);
    uint32_t node = g_gpr(3);
    g_charge(2);
    if (node != 0) {
        g_charge(2);
        node = g_read32(node);
    } else {
        g_charge(1);
        node = 0;
    }
    g_set_gpr(3, node);
    g_charge(3);
    g_set_gpr(27, node);
    uint32_t key;
    if (node == 0) {
        g_charge(2);
        key = 0xFFFF;
    } else {
        g_charge(1);
        g_call_from(GET_HALF0C_80044FA4, 0x80045DF8);
        g_charge(1);
        key = g_gpr(3) & 0xFFFF;
    }
    g_charge(2);
    g_set_gpr(26, key);
    int found = 0;
    for (;;) {
        g_charge(3);
        g_set_gpr(4, a);
        g_set_gpr(3, 0);
        g_call_from(WORD_BY_KIND8_80046558, 0x80045EB4);
        g_charge(3);
        int32_t i16 = (int16_t)i;
        g_set_gpr(29, (uint32_t)i16);
        if (!(i16 < (int32_t)g_gpr(3)))
            break;
        g_charge(4);
        g_set_gpr(4, a);
        g_set_gpr(5, i);
        g_set_gpr(3, 0);
        g_call_from(STATE_OF_WORD14_800464E0, 0x80045E14);
        uint32_t s = g_gpr(3) & 0xFF;
        g_charge(3);
        int test = 0;
        if (s == 1) {
            test = 1;
        } else {
            g_charge(2);
            if (s == 0) {
                g_charge(3);
                test = (int32_t)(key & 0xFFFF) == i16;
            }
        }
        if (test) {
            g_charge(4);
            g_set_gpr(5, a);
            g_set_gpr(4, i & 0xFFFF);
            g_set_gpr(3, 0);
            g_call_from(LIST_NTH_WORDC_80044FAC, 0x80045E44);
            g_charge(2);
            if (g_gpr(3) != 0) {
                g_charge(3);
                g_set_gpr(4, g_read32(a + 0x24));
                g_set_gpr(5, b);
                g_call_from(POINT_TEST_80044880, 0x80045E58);
                g_charge(2);
                if (g_gpr(3) & 0xFF) {
                    g_charge(2);
                    found = 1;
                    break;
                }
            }
        }
        g_charge(3);
        i++;
        g_set_gpr(28, i);
        if (node == 0)
            continue;
        g_charge(4);
        g_set_gpr(3, key & 0xFFFF);
        if ((int32_t)(key & 0xFFFF) >= (int32_t)(int16_t)i)
            continue;
        g_charge(3);
        node = g_read32(node);
        g_set_gpr(27, node);
        if (node == 0) {
            g_charge(2);
            key = 0xFFFF;
        } else {
            g_charge(2);
            g_set_gpr(3, node);
            g_call_from(GET_HALF0C_80044FA4, 0x80045EA0);
            g_charge(1);
            key = g_gpr(3) & 0xFFFF;
        }
        g_charge(1);
        g_set_gpr(26, key);
    }
    if (!found) {
        g_charge(4);
        uint32_t chain = g_read32(g_read32(g_read32(a + 4)) + 0x9C);
        g_set_gpr(27, chain);
        for (;;) {
            g_charge(2);
            if (chain == 0)
                break;
            g_charge(2);
            uint32_t next_e;
            if (e != 0) {
                g_charge(3);
                uint32_t w = g_read32(chain + 4);
                if (w != 0) {
                    g_charge(2);
                    next_e = w;
                } else {
                    g_charge(1);
                    next_e = g_read32(chain);
                }
            } else {
                g_charge(1);
                next_e = g_read32(chain);
            }
            e = next_e;
            g_set_gpr(31, e);
            g_charge(3);
            if (g_read32(e) & 0x18) {
                g_charge(2);
                g_set_gpr(3, g_read32(e + 4));
                g_call_from(CALL_8008E860, 0x80045F04);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(1);
                    g_call_from(CALL_8008E554, 0x80045F10);
                    g_charge(2);
                    if (g_gpr(3) != 0) {
                        g_charge(3);
                        g_set_gpr(4, g_read32(e + 0x24));
                        g_set_gpr(5, b);
                        g_call_from(POINT_TEST_80044880, 0x80045F24);
                        g_charge(2);
                        if (g_gpr(3) & 0xFF) {
                            g_charge(2);
                            found = 1;
                            break;
                        }
                    }
                }
            }
            g_charge(1);
            chain = g_read32(chain + 8);
            g_set_gpr(27, chain);
        }
        if (!found)
            g_charge(1);
    }
    G_RETURN(found ? 1 : 0);
    load_regs_from(25, frame + 0x14);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 8004629C (a, b, out) -> out. Collects up to ten words in a buffer in the frame (+8)
// and passes them to 8002DF3C (out, buffer, count). e = 800448FC (a, b). When 80046518
// (a, b) gives a byte not 0: for each node of the list from e's first word (through +0),
// 80044FAC (a, 80044FA4 (node), b) -> x, kept when not null and fewer than ten are kept.
// Otherwise as 80045DA4's first walk: for i below 80046558 (a, b) (16 bits), s =
// 800464E0 (a, b, i); when s is 1, or s is 0 and the current node's key 80044FA4 (16
// bits, 0xFFFF for none) equals i, 80044FAC (a, i & 0xFFFF, b) -> x, kept as above; then
// the next node while key < i + 1. What the entries are is not known. Frame 0x50,
// r24-r31 saved at +0x30 (stmw): r28 a, r29 b, r30 out, r31 the count, r27 e (then the
// buffer's address, or i as 16 bits), r25 the node, r26 i, r24 the key. Callers:
// 80046264, 80046288. Time: as the blocks (tools/blocks.py 8004629C).
void CollectEntries_8004629C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(19);
    uint32_t sp = enter_frame(0x50);
    uint32_t frame = sp - 0x50, buffer = frame + 8;
    save_regs_from(24, frame + 0x30);
    g_set_gpr(28, a);
    g_set_gpr(29, b);
    g_set_gpr(30, out);
    uint32_t count = 0;
    g_set_gpr(31, count);
    g_call_from(WORD20_BY_KIND_800448FC, 0x800462BC);
    uint32_t e = g_gpr(3);
    g_set_gpr(27, e);
    g_charge(4);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_call_from(WORD30_IS_ZERO_80046518, 0x800462CC);
    g_charge(2);
    if (g_gpr(3) & 0xFF) {
        g_charge(2);
        if (e != 0) {
            g_charge(3);
            uint32_t node = g_read32(e);
            g_set_gpr(25, node);
            g_set_gpr(27, buffer);
            for (;;) {
                g_charge(2);
                if (node == 0)
                    break;
                g_charge(2);
                g_set_gpr(3, node);
                g_call_from(GET_HALF0C_80044FA4, 0x800462F0);
                g_charge(4);
                g_set_gpr(4, g_gpr(3));
                g_set_gpr(3, a);
                g_set_gpr(5, b);
                g_call_from(LIST_NTH_WORDC_80044FAC, 0x80046300);
                uint32_t x = g_gpr(3);
                g_charge(2);
                if (x != 0) {
                    g_charge(3);
                    int32_t n = (int16_t)count;
                    if (n < 10) {
                        g_charge(3);
                        count++;
                        g_set_gpr(31, count);
                        g_write32(buffer + 4 * (uint32_t)n, x);
                    }
                }
                g_charge(1);
                node = g_read32(node);
                g_set_gpr(25, node);
            }
            g_charge(1);
        }
    } else {
        g_charge(3);
        uint32_t i = 0;
        g_set_gpr(26, i);
        uint32_t node;
        if (e == 0) {
            g_charge(1);
            node = i;
        } else {
            g_charge(2);
            node = g_read32(e);
        }
        g_set_gpr(25, node);
        g_charge(2);
        uint32_t key;
        if (node == 0) {
            g_charge(2);
            key = 0xFFFF;
        } else {
            g_charge(2);
            g_set_gpr(3, node);
            g_call_from(GET_HALF0C_80044FA4, 0x80046360);
            g_charge(1);
            key = g_gpr(3) & 0xFFFF;
        }
        g_charge(2);
        g_set_gpr(24, key);
        for (;;) {
            g_charge(3);
            g_set_gpr(3, a);
            g_set_gpr(4, b);
            g_call_from(WORD_BY_KIND8_80046558, 0x8004641C);
            g_charge(3);
            int32_t i16 = (int16_t)i;
            g_set_gpr(27, (uint32_t)i16);
            if (!(i16 < (int32_t)g_gpr(3)))
                break;
            g_charge(4);
            g_set_gpr(3, a);
            g_set_gpr(4, b);
            g_set_gpr(5, i);
            g_call_from(STATE_OF_WORD14_800464E0, 0x8004637C);
            uint32_t s = g_gpr(3) & 0xFF;
            g_charge(3);
            int test = 0;
            if (s == 1) {
                test = 1;
            } else {
                g_charge(2);
                if (s == 0) {
                    g_charge(3);
                    test = (int32_t)(key & 0xFFFF) == i16;
                }
            }
            if (test) {
                g_charge(4);
                g_set_gpr(3, a);
                g_set_gpr(5, b);
                g_set_gpr(4, i & 0xFFFF);
                g_call_from(LIST_NTH_WORDC_80044FAC, 0x800463AC);
                uint32_t x = g_gpr(3);
                g_charge(2);
                if (x != 0) {
                    g_charge(3);
                    int32_t n = (int16_t)count;
                    if (n < 10) {
                        g_charge(4);
                        g_set_gpr(4, buffer);
                        g_write32(buffer + 4 * (uint32_t)n, x);
                        count++;
                        g_set_gpr(31, count);
                    }
                }
            }
            g_charge(3);
            i++;
            g_set_gpr(26, i);
            if (node == 0)
                continue;
            g_charge(4);
            g_set_gpr(3, key & 0xFFFF);
            if ((int32_t)(key & 0xFFFF) >= (int32_t)(int16_t)i)
                continue;
            g_charge(3);
            node = g_read32(node);
            g_set_gpr(25, node);
            if (node == 0) {
                g_charge(2);
                key = 0xFFFF;
            } else {
                g_charge(2);
                g_set_gpr(3, node);
                g_call_from(GET_HALF0C_80044FA4, 0x80046408);
                g_charge(1);
                key = g_gpr(3) & 0xFFFF;
            }
            g_charge(1);
            g_set_gpr(24, key);
        }
    }
    g_charge(4);
    g_set_gpr(3, out);
    g_set_gpr(5, count);
    g_set_gpr(4, buffer);
    g_call_from(STORE_8002DF3C, 0x80046438);
    G_RETURN(out);
    load_regs_from(24, frame + 0x30);
    g_set_gpr(1, sp);
    g_charge(17);
}

// 80046454 () -> what the last callee leaves in r3. For the tables whose pointers are at
// 805D8578 and then 805D8574: 8002D994 (&pointer, 0x1E, 4), then with the pointer read
// again each time, 8002C370 (it, buffer, 10), 8002C4D0 (it, buffer, 10), 8002D8C8 (it);
// the buffer is the frame's +8 (filled by the callees, it seems). What the tables are is
// not known. Frame 0x10, no saved register. Caller: 8003C014 (in 8003BDE4). Time: 7, 4,
// 4, 2, 4, 4, 4, 2 before the calls, 5 after.
void InitTwoTables_80046454(void) {
    static const uint32_t tables[2] = {0x805D8578, 0x805D8574};
    static const uint32_t sites[2][4] = {
        {0x8004646C, 0x8004647C, 0x8004648C, 0x80046494},
        {0x800464A4, 0x800464B4, 0x800464C4, 0x800464CC},
    };
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    uint32_t buffer = sp - 0x10 + 8;
    for (int t = 0; t < 2; t++) {
        if (t)
            g_charge(4);
        g_set_gpr(3, tables[t]);
        g_set_gpr(4, 0x1E);
        g_set_gpr(5, 4);
        g_call_from(TABLE_8002D994, sites[t][0]);
        g_charge(4);
        g_set_gpr(3, g_read32(tables[t]));
        g_set_gpr(4, buffer);
        g_set_gpr(5, 10);
        g_call_from(ENTRY_8002C370, sites[t][1]);
        g_charge(4);
        g_set_gpr(3, g_read32(tables[t]));
        g_set_gpr(4, buffer);
        g_set_gpr(5, 10);
        g_call_from(ENTRY_8002C4D0, sites[t][2]);
        g_charge(2);
        g_set_gpr(3, g_read32(tables[t]));
        g_call_from(TABLE_8002D8C8, sites[t][3]);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800465CC () -> what the last callee leaves in r3: 8006D910 (), 8013B344 (),
// 8008EB54 (), 800EE310 (), 8006D750 (), with no arguments. What they do is not known
// (by its caller, 8003C95C in 8003C624, part of a reset; a guess). Frame 0x10, no saved
// register. Time: 4, 1, 1, 1, 1 before the calls, 5 after.
void CallFiveResets_800465CC(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call_from(CALL_8006D910, 0x800465D8);
    g_charge(1);
    g_call_from(CALL_8013B344, 0x800465DC);
    g_charge(1);
    g_call_from(CALL_8008EB54, 0x800465E0);
    g_charge(1);
    g_call_from(CALL_800EE310, 0x800465E4);
    g_charge(1);
    g_call_from(CALL_8006D750, 0x800465E8);
    g_set_gpr(1, sp);
    g_charge(5);
}


// 80048080 (a, state) -> r3 as the original leaves it. Reports when a is null (0xE) or
// its word +0xC (an object h) is null (0xF). Then h's word +4 = 0xCDCDCDCD and its byte
// +8 = 0; by state (signed): 2-4: 80134468 (h's word +0, state); 0: h's byte +9 = 0,
// then as 1; 1: when bit 3 of the byte +0x29 of a's word +4 is clear, 801343B0 (h's
// word +0, 8004DB58 (a) as a byte, state), else 80134410 (h's word +0); then 801342A0
// (h's word +0); other states nothing. What the states are is not known. Frame 0x20,
// r29 (a), r30 (state), r31 (h's word +0, on the path that sets it) saved at +0x14,
// +0x18, +0x1C. No direct caller. Time: as the blocks (tools/blocks.py 80048080).
void SetStateC_80048080(void) {
    uint32_t a = G_ARG(0), state = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, state);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, a);
    if (a == 0)
        report(0xE, 0x800480A8, 0x800480CC);
    g_charge(3);
    if (g_read32(a + 0xC) == 0)
        report(0xF, 0x800480E0, 0x80048104);
    g_charge(9);
    g_write32(g_read32(a + 0xC) + 4, 0xCDCDCDCDu);
    g_set_gpr(3, g_read32(a + 0xC));
    g_write8(g_gpr(3) + 8, 0);
    int32_t s = (int32_t)state;
    int then_one = 0;
    if (s == 1) {
        then_one = 1;
    } else if (s > 1) {
        g_charge(1 + 2);
        if (s < 5) {
            g_charge(1 + 4);
            g_set_gpr(3, g_read32(g_read32(a + 0xC)));
            g_set_gpr(4, state);
            g_call_from(CALL_80134468, 0x80048154);
            g_charge(1);
        } else if (s > 5) {
            g_charge(1);
        }
    } else {
        g_charge(1 + 2);
        if (s == 0) {
            g_charge(2);
            g_set_gpr(3, g_read32(a + 0xC));
            g_write8(g_gpr(3) + 9, 0);
            then_one = 1;
        } else {
            g_charge(1);
        }
    }
    if (then_one) {
        g_charge(4);
        g_set_gpr(3, g_read32(a + 4));
        if (g_read8(g_gpr(3) + 0x29) & 8) {
            g_charge(3);
            g_set_gpr(3, g_read32(g_read32(a + 0xC)));
            g_set_gpr(4, 0xCDCE0000u);  // left by the lis at 80048108
            g_call_from(CALL_80134410, 0x800481A0);
        } else {
            g_charge(4);
            uint32_t h = g_read32(a + 0xC);
            g_set_gpr(4, h);
            g_set_gpr(3, a);
            g_set_gpr(31, g_read32(h));
            g_call_from(BYTE_8004DB58, 0x80048180);
            g_charge(4);
            g_set_gpr(4, g_gpr(3) & 0xFF);
            g_set_gpr(3, g_gpr(31));
            g_set_gpr(5, state);
            g_call_from(CALL_801343B0, 0x80048190);
            g_charge(1);
        }
        g_charge(3);
        g_set_gpr(3, g_read32(g_read32(a + 0xC)));
        g_call_from(CALL_801342A0, 0x800481AC);
    }
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 800489F0 (a, state) -> r3 as the original leaves it. Reports when a is null (0xE) or
// its word +0x10 (h) is null (0xF). By state (signed): 2-5: 8003CE2C () and 8003CE24
// (its result) -> v, stored at (h's word +0) + 0x68, then 80048860 (h); 1: 8004ED44 (a's
// word +4) -> x (a report 0x10 when null), 80048D8C (x), then as 2-5; other states
// nothing. Frame 0x20, r29 (a), r30 (state, then x), r31 (h) saved at +0x14, +0x18,
// +0x1C. No direct caller. Time: as the blocks (tools/blocks.py 800489F0).
void SetState10_800489F0(void) {
    uint32_t a = G_ARG(0), state = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, state);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, a);
    if (a == 0)
        report(0xE, 0x80048A18, 0x80048A3C);
    g_charge(4);
    uint32_t h = g_read32(a + 0x10);
    g_set_gpr(31, h);
    if (h == 0)
        report(0xF, 0x80048A54, 0x80048A78);
    g_charge(2);
    int32_t s = (int32_t)state;
    if (s == 1) {
        g_charge(2);
        g_set_gpr(3, g_read32(a + 4));
        g_call_from(CALL_8004ED44, 0x80048AB4);
        uint32_t x = g_gpr(3);
        g_set_gpr(30, x);
        g_charge(2);
        if (x == 0)
            report(0x10, 0x80048AC4, 0x80048AE8);
        g_charge(2);
        g_set_gpr(3, x);
        g_call_from(APPEND_80048D8C, 0x80048AF0);
        g_charge(1);
        g_call_from(GET_WORD803E8210_8003CE2C, 0x80048AF4);
        g_charge(1);
        g_call_from(GET_FIELD04_8003CE24, 0x80048AF8);
        g_charge(4);
        g_set_gpr(4, g_read32(h));
        g_write32(g_gpr(4) + 0x68, g_gpr(3));
        g_set_gpr(3, h);
        g_call_from(RESET_STATE_80048860, 0x80048B08);
    } else if (s > 1) {
        g_charge(1 + 2);
        if (s < 6) {
            g_charge(1);
            g_call_from(GET_WORD803E8210_8003CE2C, 0x80048A94);
            g_charge(1);
            g_call_from(GET_FIELD04_8003CE24, 0x80048A98);
            g_charge(4);
            g_set_gpr(4, g_read32(h));
            g_write32(g_gpr(4) + 0x68, g_gpr(3));
            g_set_gpr(3, h);
            g_call_from(RESET_STATE_80048860, 0x80048AA8);
            g_charge(1);
        }
    } else {
        g_charge(1 + 1);
    }
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 80048D8C (value) -> the list's count before. Appends a node {value, next, prev, list}
// to the list at 803E81E8 (first, last, count): 8006D044 (0x10, 0) allocates it; its
// words are cleared, it is unlinked from any list (which a cleared node is on none of),
// cleared again; then prev = the list's last, list = 803E81E8, it becomes the first (when
// there is none) or the last's next, then the last, and the count goes up by one. Frame
// 0x10, r31 (value) saved at +0xC. Caller: 80048AF0 (in 800489F0). Time: 8, the call, 8
// and the unlinking's blocks, 14, 2, 12.
void AppendToList803E81E8_80048D8C(void) {
    uint32_t value = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_set_gpr(4, 0);
    save_reg(31, frame + 0xC);
    g_set_gpr(31, value);
    g_set_gpr(3, 0x10);
    g_call_from(ALLOC_8006D044, 0x80048DA8);
    uint32_t node = g_gpr(3);
    g_charge(8);
    g_write32(node, value);
    g_write32(node + 4, 0);
    g_write32(node + 8, 0);
    g_write32(node + 0xC, 0);
    uint32_t n = g_read32(node + 4);
    if (n != 0) {
        g_charge(2);
        g_write32(n + 8, g_read32(node + 8));
    }
    g_charge(3);
    n = g_read32(node + 8);
    if (n != 0) {
        g_charge(2);
        g_write32(n + 4, g_read32(node + 4));
    }
    g_charge(3);
    uint32_t list = g_read32(node + 0xC);
    if (list != 0) {
        g_charge(7);
        g_write32(list + 8, g_read32(list + 8) - 1);
        list = g_read32(node + 0xC);
        if (g_read32(list) == node) {
            g_charge(2);
            g_write32(list, g_read32(node + 4));
        }
        g_charge(4);
        list = g_read32(node + 0xC);
        if (g_read32(list + 4) == node) {
            g_charge(2);
            g_write32(list + 4, g_read32(node + 8));
        }
    }
    g_charge(14);
    g_write32(node + 4, 0);
    g_write32(node + 8, 0);
    g_write32(node + 0xC, 0);
    g_write32(node + 4, 0);
    g_write32(node + 8, g_read32(LIST_803E81E8 + 4));
    g_write32(node + 0xC, LIST_803E81E8);
    g_charge(2);
    if (g_read32(LIST_803E81E8) == 0)
        g_write32(LIST_803E81E8, node);
    else
        g_write32(g_read32(LIST_803E81E8 + 4) + 4, node);
    g_write32(LIST_803E81E8 + 4, node);
    uint32_t count = g_read32(LIST_803E81E8 + 8);
    g_write32(LIST_803E81E8 + 8, count + 1);
    G_RETURN(count);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(12);
}

// The shape of 800499B0, 8004A8E4, 8004CD94 and 8004D170: (a) -> r3 as the callee
// leaves it. Reports when a is null (0xE) or the word w at a + `at` is null (0xF), then
// calls `callee` (w). Frame 0x10, r31 saved at +0xC (a, or w for 8004D170). Time: 6,
// the reports, 3, 2 + the call, 6.

// 800499B0 (a): 8004A4D8 (the word at a + 0x14). No direct caller.
void CallOnWord14_800499B0(void) {
    uint32_t a = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, a);
    if (a == 0)
        report(0xE, 0x800499CC, 0x800499F0);
    g_charge(3);
    if (g_read32(a + 0x14) == 0)
        report(0xF, 0x80049A04, 0x80049A28);
    g_charge(2);
    g_set_gpr(3, g_read32(a + 0x14));
    g_call_from(CALL_8004A4D8, 0x80049A30);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8004A8E4 (a): 8004A86C (the word at a + 8). No direct caller.
void CallOnWord8_8004A8E4(void) {
    uint32_t a = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, a);
    if (a == 0)
        report(0xE, 0x8004A900, 0x8004A924);
    g_charge(3);
    if (g_read32(a + 8) == 0)
        report(0xF, 0x8004A938, 0x8004A95C);
    g_charge(2);
    g_set_gpr(3, g_read32(a + 8));
    g_call_from(CALL_8004A86C, 0x8004A964);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8004CD94 (a): 8004D04C (the word at a + 0x28). No direct caller.
void CallOnWord28_8004CD94(void) {
    uint32_t a = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, a);
    if (a == 0)
        report(0xE, 0x8004CDB0, 0x8004CDD4);
    g_charge(3);
    if (g_read32(a + 0x28) == 0)
        report(0xF, 0x8004CDE8, 0x8004CE0C);
    g_charge(2);
    g_set_gpr(3, g_read32(a + 0x28));
    g_call_from(CALL_8004D04C, 0x8004CE14);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8004D170 (a): 8004D3BC (the word at a + 0x18), which r31 holds from the second check
// on. No direct caller.
void CallOnWord18_8004D170(void) {
    uint32_t a = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, a);
    if (a == 0)
        report(0xE, 0x8004D18C, 0x8004D1B0);
    g_charge(3);
    uint32_t w = g_read32(a + 0x18);
    g_set_gpr(31, w);
    if (w == 0)
        report(0xF, 0x8004D1C4, 0x8004D1E8);
    g_charge(2);
    g_set_gpr(3, w);
    g_call_from(CALL_8004D3BC, 0x8004D1F0);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80049A48 (a, state) -> r3 as the original leaves it. Reports when a is null (0xE) or
// its word +0x14 (h) is null (0xF). By state (signed): 0, 1, 3: 8004A498 (h), then as
// 2, 4; 2, 4: h's byte +0x6D = 0 and its words +0x30, +0x34, +0x38, +0x3C = 0 (h read
// again from a before each store); other states nothing. Frame 0x10, r31 (state) and
// r30 (a) saved at +0xC and +8. No direct caller. Time: as the blocks (tools/blocks.py
// 80049A48).
void SetState14_80049A48(void) {
    uint32_t a = G_ARG(0), state = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, state);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    if (a == 0)
        report(0xE, 0x80049A6C, 0x80049A90);
    g_charge(3);
    if (g_read32(a + 0x14) == 0)
        report(0xF, 0x80049AA4, 0x80049AC8);
    g_charge(2);
    int32_t s = (int32_t)state;
    int call = 0, clear = 0;
    if (s == 3) {
        call = 1;
    } else if (s > 3) {
        g_charge(1 + 2);
        if (s == 4) {
            g_charge(1 + 1);
            clear = 1;
        } else if (s > 5) {
            g_charge(1);
        }
    } else {
        g_charge(1 + 2);
        if (s == 2) {
            clear = 1;
        } else {
            g_charge(2);
            if (s >= 0)
                call = 1;
            else
                g_charge(1);
        }
    }
    if (call) {
        g_charge(2);
        g_set_gpr(3, g_read32(a + 0x14));
        g_call_from(CALL_8004A498, 0x80049B00);
        g_charge(12);
    } else if (clear) {
        g_charge(11);
    }
    if (call || clear) {
        g_set_gpr(3, g_read32(a + 0x14));
        g_write8(g_gpr(3) + 0x6D, 0);
        g_set_gpr(3, g_read32(a + 0x14));
        g_write32(g_gpr(3) + 0x30, 0);
        g_set_gpr(3, g_read32(a + 0x14));
        g_write32(g_gpr(3) + 0x34, 0);
        g_set_gpr(3, g_read32(a + 0x14));
        g_write32(g_gpr(3) + 0x38, 0);
        g_set_gpr(3, g_read32(a + 0x14));
        g_write32(g_gpr(3) + 0x3C, 0);
    }
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 8004A0F0 (p) -> r3 as the original leaves it. s = p's word +0x14; when not null, for
// its words +0x10, +0x14, +0x18, +0x1C in turn, 80044B24 (word, t) for each one not
// null, t being ((p's word +0) -> +0x14) -> +0x18; when any of the four results is not
// 0, 800308B8 (0x30, the byte at 805D7058, 0, 0x40, -1, 0xFF, 0xFF, 0) and 80030788 (0),
// a report (a guess). Frame 0x20, r26-r31 saved at +8 (stmw): r31 s, r30 t, r29, r28,
// r27, r26 the four results. Caller: 80046C00 (in 80046ABC). Time: 17 (s null: 16
// after); 10, per word (2 + call + 1), 3 before the next; the tests 2 each; the report 9
// + call, 2 + call; 16 after.
void CheckFourEntries_8004A0F0(void) {
    static const uint32_t sites[4] = {0x8004A138, 0x8004A150, 0x8004A168, 0x8004A180};
    uint32_t p = G_ARG(0);
    g_charge(17);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_regs_from(26, frame + 8);
    uint32_t s = g_read32(p + 0x14);
    g_set_gpr(31, s);
    if (s != 0) {
        g_charge(10);
        uint32_t first = g_read32(p);
        g_set_gpr(29, 0);
        g_set_gpr(28, 0);
        g_set_gpr(27, 0);
        g_set_gpr(26, 0);
        uint32_t results[4] = {0, 0, 0, 0};
        for (int k = 0; k < 4; k++) {
            if (k)
                g_charge(3);
            uint32_t word = g_read32(s + 0x10 + 4 * (uint32_t)k);
            g_set_gpr(3, word);
            if (k == 0) {
                uint32_t q = g_read32(first + 0x14);
                g_set_gpr(4, q);
                g_set_gpr(30, g_read32(q + 0x18));
            }
            if (word != 0) {
                g_charge(2);
                g_set_gpr(4, g_gpr(30));
                g_call_from(CALL_80044B24, sites[k]);
                g_charge(1);
                results[k] = g_gpr(3);
                g_set_gpr(29 - k, results[k]);
            }
        }
        // r28 (+0x14) is tested first, then r29 (+0x10), r27, r26.
        int any = 0;
        g_charge(2);
        if (results[1] != 0) {
            any = 1;
        } else {
            g_charge(2);
            if (results[0] != 0) {
                any = 1;
            } else {
                g_charge(2);
                if (results[2] != 0) {
                    any = 1;
                } else {
                    g_charge(2);
                    any = results[3] != 0;
                }
            }
        }
        if (any) {
            g_charge(9);
            g_set_gpr(4, g_read8(REPORT_BYTE_805D7058));
            g_set_gpr(3, 0x30);
            g_set_gpr(5, 0);
            g_set_gpr(6, 0x40);
            g_set_gpr(7, 0xFFFFFFFFu);
            g_set_gpr(8, 0xFF);
            g_set_gpr(9, 0xFF);
            g_set_gpr(10, 0);
            g_call_from(REPORT_800308B8, 0x8004A1C8);
            g_charge(2);
            g_set_gpr(3, 0);
            g_call_from(CHECK_80030788, 0x8004A1D0);
        }
    }
    load_regs_from(26, frame + 8);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 8004A520 (a) -> r3 as the last callee leaves it. Reports when a is null (0xE) or its
// word +8 is NOT null (0xD); then a's word +8 = 8004A5D4 () (called with r3 as left),
// and 8004A628 (that word, 0, 0, 800311F8 (a) as a byte). Frame 0x10, r31 (a) saved at
// +0xC. No direct caller. Time: 6, the reports, 3, 1 + call, 3 + call, 5 + call, 6.
void InitWord8_8004A520(void) {
    uint32_t a = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, a);
    if (a == 0)
        report(0xE, 0x8004A53C, 0x8004A560);
    g_charge(3);
    if (g_read32(a + 8) != 0)
        report(0xD, 0x8004A574, 0x8004A598);
    g_charge(1);
    g_call_from(CALL_8004A5D4, 0x8004A59C);
    g_write32(a + 8, g_gpr(3));
    g_charge(3);
    g_set_gpr(3, a);
    g_call_from(CALL_800311F8, 0x8004A5A8);
    g_charge(5);
    g_set_gpr(6, g_gpr(3) & 0xFF);
    g_set_gpr(3, g_read32(a + 8));
    g_set_gpr(4, 0);
    g_set_gpr(5, 0);
    g_call_from(CALL_8004A628, 0x8004A5BC);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}


// 8004AE8C (a, state) -> r3 as the original leaves it. Reports when a is null (0xE) or
// its word +0x24 (h) is null (0xF); for state 1 or 2, when 8004B034 (h) gives a byte not
// 0, 8004B8A4 (a). Frame 0x10, r31 (state) and r30 (a) saved at +0xC and +8. Caller:
// 8005EA58 (in 8005E9F8). Time: 8, the reports, 3, 2, then (3 and up) nothing, 2 (0), 2
// + 1 + 1 (below 0), or 2 + 1 + 2 + call + 2 (+ 2 + call) (1, 2); 7 after.
void SetState24_8004AE8C(void) {
    uint32_t a = G_ARG(0), state = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, state);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    if (a == 0)
        report(0xE, 0x8004AEB0, 0x8004AED4);
    g_charge(3);
    if (g_read32(a + 0x24) == 0)
        report(0xF, 0x8004AEE8, 0x8004AF0C);
    g_charge(2);
    int32_t s = (int32_t)state;
    if (s < 3) {
        g_charge(2);
        if (s != 0) {
            g_charge(1);
            if (s > 0) {
                g_charge(2);
                g_set_gpr(3, g_read32(a + 0x24));
                g_call_from(TEST_8004B034, 0x8004AF30);
                g_charge(2);
                if (g_gpr(3) & 0xFF) {
                    g_charge(2);
                    g_set_gpr(3, a);
                    g_call_from(APPEND_8004B8A4, 0x8004AF40);
                }
            } else {
                g_charge(1);
            }
        }
    }
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 8004B8A4 (a) -> a's word +0x24. Appends a node {next, prev, list, handle, owner} to the
// list at 803F2CC0 (first, last, count): 8006D044 (0x14, 0) allocates it; next, prev,
// list = 0; handle = 8018E148 (); owner = a; unlinked from any list (none), cleared
// again; prev = the list's last, list = 803F2CC0; it becomes the first (when there is
// none) or the last's next, then the last; the count goes up by one; and the byte +4 of
// a's word +0x24 = 1. Frame 0x10, r31 (the node) and r30 (a) saved at +0xC and +8.
// Callers: 8004AF40 (in 8004AE8C), 8004B06C (in 8004B03C). Time: 9, call, 6, call, 5,
// the unlinking's blocks, 13, 2, 16.
void AppendToList803F2CC0_8004B8A4(void) {
    uint32_t a = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_set_gpr(4, 0);
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    g_set_gpr(3, 0x14);
    g_call_from(ALLOC_8006D044, 0x8004B8C4);
    uint32_t node = g_gpr(3);
    g_set_gpr(31, node);
    g_charge(6);
    g_write32(node, 0);
    g_write32(node + 4, 0);
    g_write32(node + 8, 0);
    g_call_from(HANDLE_8018E148, 0x8004B8DC);
    g_charge(5);
    g_write32(node + 0xC, g_gpr(3));
    g_write32(node + 0x10, a);
    uint32_t n = g_read32(node);
    if (n != 0) {
        g_charge(2);
        g_write32(n + 4, g_read32(node + 4));
    }
    g_charge(1 + 2);
    n = g_read32(node + 4);
    if (n != 0) {
        g_charge(2);
        g_write32(n, g_read32(node));
    }
    g_charge(3);
    uint32_t list = g_read32(node + 8);
    if (list != 0) {
        g_charge(7);
        g_write32(list + 8, g_read32(list + 8) - 1);
        list = g_read32(node + 8);
        if (g_read32(list) == node) {
            g_charge(2);
            g_write32(list, g_read32(node));
        }
        g_charge(4);
        list = g_read32(node + 8);
        if (g_read32(list + 4) == node) {
            g_charge(2);
            g_write32(list + 4, g_read32(node + 4));
        }
    }
    g_charge(13);
    g_write32(node, 0);
    g_write32(node + 4, 0);
    g_write32(node + 8, 0);
    g_write32(node, 0);
    g_write32(node + 4, g_read32(LIST_803F2CC0 + 4));
    g_write32(node + 8, LIST_803F2CC0);
    g_charge(2);
    if (g_read32(LIST_803F2CC0) == 0)
        g_write32(LIST_803F2CC0, node);
    else
        g_write32(g_read32(LIST_803F2CC0 + 4), node);
    g_write32(LIST_803F2CC0 + 4, node);
    g_write32(LIST_803F2CC0 + 8, g_read32(LIST_803F2CC0 + 8) + 1);
    uint32_t h = g_read32(a + 0x24);
    g_write8(h + 4, 1);
    G_RETURN(h);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 8004BAD0 () -> 803F2CC0. Empties the list at 803F2CC0: for each node (the next read
// before), 8018E16C (its handle, +0xC), then the node is unlinked from its list (as in
// 8004B8A4) and its next, prev and list cleared; at the end the list's first, last and
// count are 0. The nodes are not freed here. Frame 0x10, r31 (the node) and r30 (the
// next) saved at +0xC and +8. Callers: 8003BA68, 8003C94C, 8005EE18. Time: as the blocks
// (tools/blocks.py 8004BAD0); 12 after.
void ClearList803F2CC0_8004BAD0(void) {
    g_charge(11);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    uint32_t node = g_read32(LIST_803F2CC0);
    g_set_gpr(3, node);
    g_set_gpr(31, node);
    uint32_t next;
    g_charge(2);
    next = node != 0 ? g_read32(node) : 0;
    g_set_gpr(30, next);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(2);
        g_set_gpr(3, g_read32(node + 0xC));
        g_call_from(RELEASE_8018E16C, 0x8004BB10);
        g_charge(3);
        uint32_t n = g_read32(node);
        if (n != 0) {
            g_charge(2);
            g_write32(n + 4, g_read32(node + 4));
        }
        g_charge(3);
        n = g_read32(node + 4);
        if (n != 0) {
            g_charge(2);
            g_write32(n, g_read32(node));
        }
        g_charge(3);
        uint32_t list = g_read32(node + 8);
        if (list != 0) {
            g_charge(7);
            g_write32(list + 8, g_read32(list + 8) - 1);
            list = g_read32(node + 8);
            if (g_read32(list) == node) {
                g_charge(2);
                g_write32(list, g_read32(node));
            }
            g_charge(4);
            list = g_read32(node + 8);
            if (g_read32(list + 4) == node) {
                g_charge(2);
                g_write32(list + 4, g_read32(node + 4));
            }
        }
        g_charge(7);
        g_write32(node, 0);
        g_write32(node + 4, 0);
        g_write32(node + 8, 0);
        node = next;
        g_set_gpr(31, node);
        if (next != 0) {
            g_charge(2);
            next = g_read32(next);
        } else {
            g_charge(1);
            next = 0;
        }
        g_set_gpr(30, next);
    }
    g_write32(LIST_803F2CC0, 0);
    g_write32(LIST_803F2CC0 + 4, 0);
    g_write32(LIST_803F2CC0 + 8, 0);
    G_RETURN(LIST_803F2CC0);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(12);
}

// 8004BBE0 () -> 803F2CC0. Fills a table of 17 function addresses (all in 8004B0D8-
// 8004B89C) in the frame (+8, 0x44 bytes, cleared first with 80003100 (table, 0,
// 0x44)), passes it to 8018E1A0 (table), and clears the list at 803F2CC0 (first, last,
// count). That 8018E1A0 registers the handlers that the list's handles use is a guess.
// Frame 0x70, r25-r31 saved at +0x54 (stmw); during the second call they hold what the
// original's address computations leave (r25 0x80050000, r26-r31 six of the entries),
// and r4-r12 hold entries as the original leaves them. Caller: 8003BFE0 (in 8003BDE4).
// Time: 18, the call, 53, the call, 21.
void InitHandlerTable_8004BBE0(void) {
    g_charge(18);
    uint32_t sp = enter_frame(0x70);
    uint32_t frame = sp - 0x70, table = frame + 8;
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x44);
    g_set_gpr(3, table);
    save_regs_from(25, frame + 0x54);
    g_call_from(MEMSET_80003100, 0x8004BBFC);
    g_charge(53);
    static const uint32_t entries[17] = {
        0x8004B168, 0x8004B1BC, 0x8004B210, 0x8004B3B8, 0x8004B40C, 0x8004B460,
        0x8004B5AC, 0x8004B600, 0x8004B654, 0x8004B7A0, 0x8004B7F4, 0x8004B848,
        0x8004B89C, 0x8004B0D8, 0x8004B264, 0x8004B4B4, 0x8004B6A8,
    };
    for (int i = 0; i < 17; i++)
        g_write32(table + 4 * (uint32_t)i, entries[i]);
    g_set_gpr(7, entries[1]);
    g_set_gpr(6, entries[2]);
    g_set_gpr(5, entries[3]);
    g_set_gpr(4, entries[4]);
    g_set_gpr(0, entries[5]);
    g_set_gpr(25, 0x80050000);
    g_set_gpr(26, entries[6]);
    g_set_gpr(27, entries[7]);
    g_set_gpr(28, entries[8]);
    g_set_gpr(29, entries[9]);
    g_set_gpr(30, entries[10]);
    g_set_gpr(31, entries[11]);
    g_set_gpr(12, entries[12]);
    g_set_gpr(11, entries[13]);
    g_set_gpr(10, entries[14]);
    g_set_gpr(9, entries[15]);
    g_set_gpr(8, entries[16]);
    g_set_gpr(3, table);
    g_call_from(INIT_8018E1A0, 0x8004BCD0);
    g_write32(LIST_803F2CC0, 0);
    g_write32(LIST_803F2CC0 + 4, 0);
    g_write32(LIST_803F2CC0 + 8, 0);
    G_RETURN(LIST_803F2CC0);
    load_regs_from(25, frame + 0x54);
    g_set_gpr(1, sp);
    g_charge(21);
}

// 8004CE2C (a, state) -> r3 as the original leaves it. Reports when a is null (0xE) or
// its word +0x28 (h) is null (0xF); for state 1 only: 8004D000 (h), 8004D048 (h), and
// h's word +0xC = 0 (h read again from a each time). Frame 0x10, r31 (state) and r30 (a)
// saved at +0xC and +8. No direct caller. Time: 8, the reports, 3, 2, then 1 (above 1),
// 1 + 1 (below), or 2 + call, 2 + call, 3 (1); 7 after.
void SetState28_8004CE2C(void) {
    uint32_t a = G_ARG(0), state = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, state);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    if (a == 0)
        report(0xE, 0x8004CE50, 0x8004CE74);
    g_charge(3);
    if (g_read32(a + 0x28) == 0)
        report(0xF, 0x8004CE88, 0x8004CEAC);
    g_charge(2);
    int32_t s = (int32_t)state;
    if (s == 1) {
        g_charge(2);
        g_set_gpr(3, g_read32(a + 0x28));
        g_call_from(CALL_8004D000, 0x8004CEC8);
        g_charge(2);
        g_set_gpr(3, g_read32(a + 0x28));
        g_call_from(CALL_8004D048, 0x8004CED0);
        g_charge(3);
        g_set_gpr(3, g_read32(a + 0x28));
        g_write32(g_gpr(3) + 0xC, 0);
    } else {
        g_charge(1);
        if (s < 1)
            g_charge(1);
    }
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(7);
}
