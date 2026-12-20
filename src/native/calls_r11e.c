// Round 11 batch e: functions of 8009689C-800F2A40 that call other game functions. What
// the records and globals are is not known unless a comment says so; names say what the
// code does.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block with a
// call is charged before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3,
// `mullw` 5. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Stack frames (since round 11): each function builds the original's frame around its
// calls: the back chain at sp - FRAME, the return address (g_lr()) at sp + 4, each saved
// register in its slot (r31 at sp - 4, r30 at sp - 8, ...), r1 at the frame during the
// calls, and the callee-saved registers the original sets holding during each call what
// the original has in them; r1 and those registers are put back before returning. Words
// the original writes into its frame besides (a conversion's two words, a string
// buffer) are written at its addresses, in its order. Each function's comment gives its
// frame.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FILL_80003100 = 0x80003100,              // (to, byte, size): fills memory (by its
                                             // arguments; not native)
    COPY_800031EC = 0x800031EC,              // (to, from, size): copies memory (not native)
    CALLEE_80013FE4 = 0x80013FE4,            // (byte) -> byte: a character mapped (not native)
    STRSTR_800182F0 = 0x800182F0,            // (s, t) -> where t is in s, or 0 (by its use)
    STRCPY_800186E8 = 0x800186E8,            // (to, from) (named so by tools/disasm.py)
    CALLEE_8001DB78 = 0x8001DB78,            // () -> f1 (not native)
    STRICMP_800270F0 = 0x800270F0,           // StrICmp_800270F0 (a, b) -> 0 when equal
    COUNT_UP_800306E8 = 0x800306E8,          // CountUp805D84E0ClearFirst_800306E8
    CALLEE_80075964 = 0x80075964,            // (out, x): writes a record at out (not native)
    CALLEE_80075F08 = 0x80075F08,            // (a, b, c) (not native)
    LIST_MOVE_TO_END_80088934 = 0x80088934,  // List_MoveNodeToEnd_80088934 (list, node)
    GET_FIELD1C_8008B24C = 0x8008B24C,       // GetField1C_8008B24C (p) -> the word at p + 0x1C
    PTR_STACK_POP_80095118 = 0x80095118,     // PtrStack_Pop
    TREE_WALK_8009689C = 0x8009689C,         // this file
    PUSH_OR_COPY_800969BC = 0x800969BC,      // PushOrCopyThenPush_800969BC (p)
    CALL_80096A54 = 0x80096A54,              // this file
    CALLEE_80096CA0 = 0x80096CA0,            // (list, node) (not native)
    TREE_WALK_80096B70 = 0x80096B70,         // this file
    RETURN_ZERO_800973E4 = 0x800973E4,       // ReturnZero_800973E4
    COUNT_MATCHES_8009D358 = 0x8009D358,     // this file
    SELECT_TABLE_8009DEB0 = 0x8009DEB0,      // SelectTable801F4F38Word_8009DEB0 (i)
    TIMER_CLOCK_8009F19C = 0x8009F19C,       // TimerClock_8009F19C (1)
    TICKS_PER_SECOND_8009F1AC = 0x8009F1AC,  // TimerTicksPerSecond_8009F1AC (1)
    CLEAR_RECORDS_8009FCF0 = 0x8009FCF0,     // ClearRecords80475EB4_8009FCF0
    COLOUR_WORD_8009FE80 = 0x8009FE80,       // ColourWordFromFloats_8009FE80 (f1, f2, f3)
    SET_UP_800A1FD4 = 0x800A1FD4,            // this file
    CALLEE_80151BF4 = 0x80151BF4,            // (&word) (not native)
    CALLEE_800D4D10 = 0x800D4D10,            // () (not native)
    SET_UP_800DD198 = 0x800DD198,            // this file
    STORE_TABLE_800EB93C = 0x800EB93C,       // StoreTable80228058_800EB93C (p)
    CALLEE_800E561C = 0x800E561C,            // (p, f1) (not native)
    COPY_ADVANCE_800EBE98 = 0x800EBE98,      // this file
    CALLEE_800F289C = 0x800F289C,            // (p, x, out1, out2) (not native)

    WORD_805D8B0C = 0x805D8B0C,              // r13 - 0x6474
    TABLE_80436CB4 = 0x80436CB4,
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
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

static float as_float(uint32_t bits) {
    float f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

// The common 0x10-byte frame with r31 saved at sp - 4: back chain, return address at
// sp + 4, r31's slot, r1 at the frame. Returns the caller's sp.
static uint32_t enter16_r31(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, g_gpr(31));
    g_set_gpr(1, sp - 0x10);
    return sp;
}

// The 0x10-byte frame with no saved register.
static uint32_t enter16(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    return sp;
}

// 8009689C (p) -> r3: x = GetField1C_8008B24C (p); when x is 0, returns 0. Otherwise
// walks up first (this function on x, so the outermost record comes first), then
// 80075F08 (the word at x + 0x24, the word at 805D8B0C, the word at x + 0x20) and stores
// the word at x + 0x24 (read again) at 805D8B0C. So it calls 80075F08 for each record of
// a chain through +0x1C, from the far end, each time with the previous record's +0x24:
// a chain of transforms composed, by the look of it (a guess). r3 as 80075F08 leaves it.
// Callers: 800968B8 (itself), 80096908 (in 800968E8).
// Frame 0x10: r31 saved at sp - 4; r31 = x during the second and third call.
// Time: 5 before the first call, 2 at the test; 6 more when x is 0 (13); otherwise 1
// before the recursive call, 4 before 80075F08, 2 and 6 after it.
void ChainWalk805D8B0C_8009689C(void) {
    uint32_t saved31 = g_gpr(31);
    g_charge(5);
    uint32_t sp = enter16_r31();
    g_call(GET_FIELD1C_8008B24C);
    uint32_t x = g_gpr(3);
    g_charge(2);
    if (x == 0) {
        g_set_gpr(1, sp);
        g_charge(6);
        return;
    }
    g_set_gpr(31, x);
    g_charge(1);
    g_call(TREE_WALK_8009689C);
    g_charge(4);
    g_set_gpr(3, g_read32(x + 0x24));
    g_set_gpr(4, g_read32(WORD_805D8B0C));
    g_set_gpr(5, g_read32(x + 0x20));
    g_call(CALLEE_80075F08);
    g_charge(2);
    g_write32(WORD_805D8B0C, g_read32(x + 0x24));
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 800968E8 (p) -> r3: the word at 805D8B0C = the word at 80436CB4, then
// ChainWalk805D8B0C_8009689C (p) (with r4 = 80430000, as the original leaves it), then
// 80075F08 (the word at p + 0x24, the word at 805D8B0C, the word at p + 0x20). r3 as
// 80075F08 leaves it. 19 direct callers in 80033AE4-80130408.
// Frame 0x10: r31 saved at sp - 4; r31 = p during both calls.
// Time: 9 before the first call, 4 before the second, 6 after.
void ChainWalkFrom80436CB4_800968E8(void) {
    uint32_t p = G_ARG(0), saved31 = g_gpr(31);
    g_charge(9);
    uint32_t sp = enter16_r31();
    g_set_gpr(31, p);
    g_set_gpr(4, 0x80430000u);
    g_write32(WORD_805D8B0C, g_read32(TABLE_80436CB4));
    g_call(TREE_WALK_8009689C);
    g_charge(4);
    g_set_gpr(3, g_read32(p + 0x24));
    g_set_gpr(4, g_read32(WORD_805D8B0C));
    g_set_gpr(5, g_read32(p + 0x20));
    g_call(CALLEE_80075F08);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80096A54 (p) -> r3: 80075964 (t, the word at (the word at p + 0x1C) + 0x24), where t
// is a temporary in this function's frame (r1 - 0x70 + 8), then 80075F08 (the word at
// p + 0x20, t, the word at p + 0x24). r3 as 80075F08 leaves it. 41 direct callers in
// 80032234-801306C8.
// Frame 0x70: r31 saved at sp - 4, the temporary at sp - 0x68 (written by the first
// callee); r31 = p during both calls.
// Time: 9 before the first call, 4 before the second, 6 after.
void CallWithTemp_80096A54(void) {
    uint32_t p = G_ARG(0), saved31 = g_gpr(31);
    uint32_t sp = g_gpr(1), frame = sp - 0x70, temp = frame + 8;
    g_charge(9);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, frame);
    g_set_gpr(31, p);
    g_set_gpr(3, temp);
    g_set_gpr(4, g_read32(g_read32(p + 0x1C) + 0x24));
    g_call(CALLEE_80075964);
    g_charge(4);
    g_set_gpr(3, g_read32(p + 0x20));
    g_set_gpr(4, temp);
    g_set_gpr(5, g_read32(p + 0x24));
    g_call(CALLEE_80075F08);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80096A9C (node, list, flag) -> r3: takes node out of its siblings and its parent:
// prev = the word at node + 0x14, next = the word at node + 0x18; prev's +0x18 = next
// when prev is not 0, next's +0x14 = prev when next is not 0; parent = the word at
// node + 0x1C, when not 0: its count at +0x10 goes down by 1, its first (+8) becomes
// prev when it was node, its last (+0xC) becomes next when it was node (each word read
// again as the original does). Then +0x14, +0x18 and +0x1C of node = 0, and node goes to
// list: 80096CA0 (list, node) when the low byte of flag is not 0, else
// List_MoveNodeToEnd_80088934 (list, node); then CallWithTemp_80096A54 (node). The
// names prev/next/parent are guesses from the links. r3 as 80096A54 leaves it. r6 = the
// old parent word (as loaded) during the first call, as the original leaves it.
// Callers: 800374C4 (in 800374A8), 80037558 (in 800374D8), 800375FC (in 800375AC),
// 8011D4FC (in 8011D340), 80129BBC, 80129C08 (in 80129B00).
// Frame 0x10: r31 saved at sp - 4; r31 = node during the calls.
// Time: 8; 2 when prev is not 0; 3; 2 when next is not 0; 3; with a parent 7, 2 when
// its first was node, 4, 2 when its last was node; 6; 3 + 1 (80096CA0) or 3; 2 before
// 80096A54; 6 after.
void NodeUnlinkAndMove_80096A9C(void) {
    uint32_t node = G_ARG(0), list = G_ARG(1), flag = G_ARG(2);
    uint32_t saved31 = g_gpr(31);
    g_charge(8);
    uint32_t sp = enter16_r31();
    g_set_gpr(31, node);
    uint32_t prev = g_read32(node + 0x14);
    if (prev != 0) {
        g_charge(2);
        g_write32(prev + 0x18, g_read32(node + 0x18));
    }
    g_charge(3);
    uint32_t next = g_read32(node + 0x18);
    if (next != 0) {
        g_charge(2);
        g_write32(next + 0x14, g_read32(node + 0x14));
    }
    g_charge(3);
    uint32_t parent = g_read32(node + 0x1C);
    g_set_gpr(6, parent);
    if (parent != 0) {
        g_charge(7);
        g_write32(parent + 0x10, g_read32(parent + 0x10) - 1);
        uint32_t q = g_read32(node + 0x1C);
        if (g_read32(q + 8) == node) {
            g_charge(2);
            g_write32(q + 8, g_read32(node + 0x14));
        }
        g_charge(4);
        q = g_read32(node + 0x1C);
        if (g_read32(q + 0xC) == node) {
            g_charge(2);
            g_write32(q + 0xC, g_read32(node + 0x18));
        }
    }
    g_charge(6);
    g_write32(node + 0x14, 0);
    g_write32(node + 0x18, 0);
    g_write32(node + 0x1C, 0);
    g_set_gpr(3, list);
    g_set_gpr(4, node);
    if ((flag & 0xFF) != 0) {
        g_charge(3);
        g_call(CALLEE_80096CA0);
        g_charge(1);
    } else {
        g_charge(3);
        g_call(LIST_MOVE_TO_END_80088934);
    }
    g_charge(2);
    g_set_gpr(3, node);
    g_call(CALL_80096A54);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80096B70 (p) -> r3: PushOrCopyThenPush_800969BC (p), then this function on each child
// of p (the first at p + 8, the next of each at +0x14), then PtrStack_Pop (80095118)
// with r3 as the last call left it. A depth-first walk of a tree, with a stack pushed
// before and popped after each node (by the look of it). r3 as 80095118 leaves it. 15
// direct callers in 80034050-8012CACC, one of them itself.
// Frame 0x10: r31 saved at sp - 4; r31 = p during the first call, the child during its
// call, 0 during the last.
// Time: 6 before the first call; 2; per child 2 (the test), 2 before its call, 1 after;
// 2 for the last test, 1 before the last call, 6 after.
void TreeWalkPushPop_80096B70(void) {
    uint32_t p = G_ARG(0), saved31 = g_gpr(31);
    g_charge(6);
    uint32_t sp = enter16_r31();
    g_set_gpr(31, p);
    g_call(PUSH_OR_COPY_800969BC);
    g_charge(2);
    uint32_t child = g_read32(p + 8);
    g_set_gpr(31, child);
    for (;;) {
        g_charge(2);
        if (child == 0)
            break;
        g_charge(2);
        g_set_gpr(3, child);
        g_call(TREE_WALK_80096B70);
        g_charge(1);
        child = g_read32(child + 0x14);
        g_set_gpr(31, child);
    }
    g_charge(1);
    g_call(PTR_STACK_POP_80095118);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8009739C () -> 802595C8: copies the string at 8021EFF4 to 802595C8
// (strcpy, 800186E8) and returns 802595C8. 23 direct callers in 80039688-80154C80.
// Frame 0x10, no saved register. Time: 8 before the call, 7 after.
void CopyString8021EFF4_8009739C(void) {
    g_charge(8);
    uint32_t sp = enter16();
    g_set_gpr(3, 0x802595C8u);
    g_set_gpr(4, 0x8021EFF4u);
    g_call(STRCPY_800186E8);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(0x802595C8u);
}

// 800995BC (a, s1, s2, src, n) -> 2: the word at 805D8BA0 = a; strcpy (80473720, s1);
// strcpy (8045941C, s2); the word at 805D8BD8 = n; then, when the word at 805D8B5C (read
// before that store) is 0, n bytes are copied from src to 80473760 (800031EC) and the word
// at 805D8B9C = 80473760, else the word at 805D8B9C = src; the byte at 805D85B5 = 2 and the
// word at 805D8B7C = 0. Returns 2 (r3 as the original leaves it). r8 = 80470000 during
// the first call, as the original sets it. Callers: 8003A100, 8003A150 (in 80039688),
// 80154CD0 (in 80154C80).
// Frame 0x20: r31 (sp - 4) = n, r30 (sp - 8) = src, r29 (sp - 0xC) = s2 during the
// calls. Time: 13 before the first call, 4 before the second, 4 at the test; 5 before
// the copy and 4 after it, or 1; 12 at the end.
void SetStringsAndBuffer_800995BC(void) {
    uint32_t a = G_ARG(0), s1 = G_ARG(1), s2 = G_ARG(2), src = G_ARG(3), n = G_ARG(4);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_charge(13);
    g_write32(frame, sp);
    g_set_gpr(8, 0x80470000u);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, n);
    g_write32(sp - 8, saved30);
    g_set_gpr(30, src);
    g_write32(sp - 0xC, saved29);
    g_set_gpr(29, s2);
    g_write32(0x805D8BA0u, a);
    g_set_gpr(1, frame);
    g_set_gpr(3, 0x80473720u);
    g_set_gpr(4, s1);
    g_call(STRCPY_800186E8);
    g_charge(4);
    g_set_gpr(3, 0x8045941Cu);
    g_set_gpr(4, s2);
    g_call(STRCPY_800186E8);
    g_charge(4);
    uint32_t mode = g_read32(0x805D8B5Cu);
    g_write32(0x805D8BD8u, n);
    if (mode == 0) {
        g_charge(5);
        g_set_gpr(3, 0x80473760u);
        g_set_gpr(4, src);
        g_set_gpr(5, n);
        g_call(COPY_800031EC);
        g_charge(4);
        g_write32(0x805D8B9Cu, 0x80473760u);
    } else {
        g_charge(1);
        g_write32(0x805D8B9Cu, src);
    }
    g_write8(0x805D85B5u, 2);
    g_write32(0x805D8B7Cu, 0);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    g_charge(12);
    G_RETURN(2);
}

// 8009D358 () -> r3: the singles at 80474780 and 80474788 = 500.0; then, when the word at
// 805D8B3C (a record) is not 0: count = 1 + the number of times the string at 805D74B0
// is found in the record's string (800182F0, strstr by its use: each search starts one
// byte after the last match), plus 2 when the word at record + 0x224 is not 0; the single
// at 80474784 = 500 - 20 * count. A height from a number of lines, by the look of it (a
// guess). r3: 0 when there is no record, else 80474780.
// Float registers: f0 = 500.0 (both halves) without a record; with one, f0 = the result,
// f1 = count as a single, f3 = 20.0 (all both halves), f2 = 2^52 (the first half only, as
// lfd leaves it). Caller: 8009D43C (in 8009D404).
// Frame 0x20: r31 saved at sp - 4, r31 = the count so far (1 at the first call) during
// the calls; the count conversion writes count at sp - 0x14 and 43300000 at sp - 0x18,
// in that order. Time: 12; 6 more without a record (18); else 2 before the first call,
// 1, 2 per test, 4 before each further call, 4 at the +0x224 test, 1 when it adds 2, 12,
// 6.
void CountLinesHeight_8009D358(void) {
    uint32_t sp = g_gpr(1), frame = sp - 0x20, saved31 = g_gpr(31);
    g_charge(12);
    g_set_fpr_single(0, 500.0);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    uint32_t record = g_read32(0x805D8B3Cu);
    g_write32(0x80474780u, 0x43FA0000u);
    g_write32(0x80474788u, 0x43FA0000u);
    if (record == 0) {
        g_charge(6);
        G_RETURN(0);
        return;
    }
    g_set_gpr(1, frame);
    uint32_t count = 1;
    g_set_gpr(31, count);
    g_charge(2);
    g_set_gpr(3, record);
    g_set_gpr(4, 0x805D74B0u);
    g_call(STRSTR_800182F0);
    g_charge(1);
    for (;;) {
        g_charge(2);
        uint32_t found = g_gpr(3);
        if (found == 0)
            break;
        g_charge(4);
        count++;
        g_set_gpr(31, count);
        g_set_gpr(3, found + 1);
        g_set_gpr(4, 0x805D74B0u);
        g_call(STRSTR_800182F0);
    }
    g_charge(4);
    if (g_read32(g_read32(0x805D8B3Cu) + 0x224) != 0) {
        g_charge(1);
        count += 2;
    }
    g_charge(12);
    g_write32(frame + 0xC, count);
    g_write32(frame + 8, 0x43300000u);
    float f1 = g_single((double)count);  // (2^52 + count) - 2^52, rounded to single
    float f0 = g_fnmsubs(20.0f, f1, 500.0f);
    g_write32(0x80474784u, float_bits(f0));
    g_set_fpr(2, 4503599627370496.0);
    g_set_fpr_single(3, 20.0);
    g_set_fpr_single(1, (double)f1);
    g_set_fpr_single(0, (double)f0);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(0x80474780u);
}

// 8009D404 (i, k) -> r3: the word at 805D7430 = i; record = 801FC224 + (k & 0xFF) * 0x6F90
// + i * 0x230 (32-bit products); the word at 805D8B3C = record, the word at 805D8B40 = the
// word at record + 0x228; then CountLinesHeight_8009D358 (with r3 = record, r4 = 801FC224,
// r5 = (k & 0xFF) * 0x6F90 as the original leaves them); then the word at 805D8B90 = 0
// when the byte at 805D8B44 is not 0. A table of 0x230-byte records in blocks of 0x6F90,
// by k (a language?) and i (a guess). r3 as 8009D358 leaves it. Callers: 80097E04 (in
// 80097DC8), 8009C31C (in 8009C2E0).
// Frame 0x10, no saved register. Time: 19 before the call (two mulli), 3, 2 when the
// byte is set, 5.
void SelectRecord801FC224_8009D404(void) {
    uint32_t i = G_ARG(0), k = G_ARG(1) & 0xFF;
    g_charge(19);
    uint32_t sp = enter16();
    uint32_t block = k * 0x6F90u;
    g_write32(0x805D7430u, i);
    uint32_t record = 0x801FC224u + block + i * 0x230u;
    g_write32(0x805D8B3Cu, record);
    g_write32(0x805D8B40u, g_read32(record + 0x228));
    g_set_gpr(3, record);
    g_set_gpr(4, 0x801FC224u);
    g_set_gpr(5, block);
    g_call(COUNT_MATCHES_8009D358);
    g_charge(3);
    if (g_read8(0x805D8B44u) != 0) {
        g_charge(2);
        g_write32(0x805D8B90u, 0);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8009DE54 () -> 0 or 1: when the word at 805D8BE0 is 1, returns 0. Otherwise
// x = ReturnZero_800973E4 (), the word at 805D8BE0 = 1, SelectTable801F4F38Word_8009DEB0
// (0), and returns 1 when x is 1, else 0. A one-time start-up step (a guess). Caller:
// 8003BF24 (in 8003BDE4).
// Frame 0x10: r31 saved at sp - 4, r31 = x during the second call (the caller's r31 during
// the first). Time: 7; 2 and 6 when already done (15); else 1 before the first call, 5
// before the second, 3 and 6 after.
void InitOnce805D8BE0_8009DE54(void) {
    uint32_t saved31 = g_gpr(31);
    g_charge(7);
    uint32_t sp = enter16_r31();
    if ((int32_t)g_read32(0x805D8BE0u) == 1) {
        g_set_gpr(1, sp);
        g_charge(2 + 6);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_call(RETURN_ZERO_800973E4);
    g_charge(5);
    uint32_t x = g_gpr(3);
    g_set_gpr(31, x);
    g_write32(0x805D8BE0u, 1);
    g_set_gpr(3, 0);
    g_call(SELECT_TABLE_8009DEB0);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(3 + 6);
    G_RETURN(x == 1);
}

// 8009F0B8 () -> 0: when the halfword at 805D8BF2 is not 0, returns 0 at once. Otherwise
// 0x240 bytes at 80475C2C are cleared (80003100), the halfword at 805D8BF0 = 0, the word
// at 80475E88 = TimerClock_8009F19C (1), the word at 80475E94 =
// TimerTicksPerSecond_8009F1AC (1) (with r4 = 80475E84 as the original leaves it); then,
// when the halfword at 805D8BF4 (read before that store) is 0: when the byte at 805D74C8
// is FF it becomes CountUp805D84E0ClearFirst_800306E8 () (r3 = the ticks, r4 = 80475E90
// as left), and the halfword at 805D8BF4 = 1; last, the halfword at 805D8BF2 goes up by 1
// (so the set-up is done once until something clears it) and 0 is returned. A timer's
// set-up (by the look of it). Callers: 80034764 (in 80034758), 8013C518 (in 8013C4B4).
// Frame 0x10, no saved register. Time: 6; 2 and 5 when already set up (13); else 5, 4
// and 5 before the three calls, 6 at the test, 3 at the byte test, 1 before and 1 after
// 800306E8, 2 at the store of 1, then 4 and 5.
void TimerSetUpOnce_8009F0B8(void) {
    g_charge(6);
    uint32_t sp = enter16();
    if ((int16_t)g_read16(0x805D8BF2u) != 0) {
        g_set_gpr(1, sp);
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(5);
    g_set_gpr(3, 0x80475C2Cu);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x240);
    g_call(FILL_80003100);
    g_charge(4);
    g_write16(0x805D8BF0u, 0);
    g_set_gpr(3, 1);
    g_call(TIMER_CLOCK_8009F19C);
    g_charge(5);
    g_write32(0x80475E88u, g_gpr(3));
    g_set_gpr(4, 0x80475E84u);
    g_set_gpr(3, 1);
    g_call(TICKS_PER_SECOND_8009F1AC);
    g_charge(6);
    int16_t started = (int16_t)g_read16(0x805D8BF4u);
    g_set_gpr(4, 0x80475E90u);
    g_write32(0x80475E94u, g_gpr(3));
    if (started == 0) {
        g_charge(3);
        if (g_read8(0x805D74C8u) == 0xFF) {
            g_charge(1);
            g_call(COUNT_UP_800306E8);
            g_charge(1);
            g_write8(0x805D74C8u, (uint8_t)g_gpr(3));
        }
        g_charge(2);
        g_write16(0x805D8BF4u, 1);
    }
    g_charge(4);
    g_write16(0x805D8BF2u, (uint16_t)((int32_t)(int16_t)g_read16(0x805D8BF2u) + 1));
    g_set_gpr(1, sp);
    g_charge(5);
    G_RETURN(0);
}

// 8009F4C0 (name, b1, b2) -> r3: in the record at 80475E9C (a count at +0, a table of
// 8-byte entries whose first word is a string at +0xC): the bytes at +0x15 and +0x16 =
// b1 and b2, the byte at +0x17 = 0; then for each entry i in order, StrICmp_800270F0
// (entry string, name), and the byte at +0x14 = i when it gives 0 (so the last match
// wins). Picks an entry by name (by the look of it). r3: name when the table is empty,
// else as the last StrICmp leaves it. r6 = 80470000 during the calls (as the original
// sets it). Callers: 80061910 (in 8006183C), 80062030 (in 80061FF4), 80062080 (in
// 8006204C), 80122688 (in 801225EC).
// Frame 0x20: r31 (sp - 4) = 80475E9C, r30 (sp - 8) = 8 * i, r29 (sp - 0xC) = i, r28
// (sp - 0x10) = name during the calls. Time: 16; 3 per test of i; per entry 4 before the
// call, 2, 1 when it matches, 2; 9 at the end.
void SelectEntryByName80475E9C_8009F4C0(void) {
    uint32_t name = G_ARG(0), b1 = G_ARG(1), b2 = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved[4] = {g_gpr(31), g_gpr(30), g_gpr(29), g_gpr(28)};
    const uint32_t base = 0x80475E9Cu;
    g_charge(16);
    g_write32(frame, sp);
    g_set_gpr(6, 0x80470000u);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved[0]);
    g_write32(sp - 8, saved[1]);
    g_write32(sp - 0xC, saved[2]);
    g_write32(sp - 0x10, saved[3]);
    g_set_gpr(31, base);
    g_set_gpr(28, name);
    g_write8(base + 0x15, (uint8_t)b1);
    g_write8(base + 0x16, (uint8_t)b2);
    g_write8(base + 0x17, 0);
    g_set_gpr(1, frame);
    for (uint32_t i = 0;; i++) {
        g_charge(3);
        if (!(i < g_read32(base)))
            break;
        g_charge(4);
        g_set_gpr(30, i * 8);
        g_set_gpr(29, i);
        g_set_gpr(3, g_read32(g_read32(base + 0xC) + i * 8));
        g_set_gpr(4, name);
        g_call(STRICMP_800270F0);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_charge(1);
            g_write8(base + 0x14, (uint8_t)i);
        }
        g_charge(2);
    }
    g_set_gpr(31, saved[0]);
    g_set_gpr(30, saved[1]);
    g_set_gpr(29, saved[2]);
    g_set_gpr(28, saved[3]);
    g_set_gpr(1, sp);
    g_charge(9);
}

// 800A1FD4 () -> r3: the bytes at 805D8C38 and 805D8C39 = 0; ColourWordFromFloats_8009FE80
// (1.0, 1.0, 1.0), then ClearRecords80475EB4_8009FCF0 (). r3 as the second leaves it.
// Float registers before the call, as the original sets them: f1 = 1.0 (both halves),
// f2 and f3 = 1.0 in the first half only (fmr); what the callees leave stays. Caller:
// 800A201C (in 800A2010).
// Frame 0x10, no saved register. Time: 10 before the first call, 1 before the second, 5.
void ResetColourAndRecords_800A1FD4(void) {
    g_charge(10);
    uint32_t sp = enter16();
    g_set_fpr_single(1, 1.0);
    g_set_fpr(2, 1.0);
    g_set_fpr(3, 1.0);
    g_write8(0x805D8C38u, 0);
    g_write8(0x805D8C39u, 0);
    g_call(COLOUR_WORD_8009FE80);
    g_charge(1);
    g_call(CLEAR_RECORDS_8009FCF0);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800A2010 () -> r3: ResetColourAndRecords_800A1FD4 (); r3 as it leaves it. Caller:
// 80031ECC (in 80031EC0). Frame 0x10, no saved register. Time: 4 before the call, 5
// after.
void CallResetColour_800A2010(void) {
    g_charge(4);
    uint32_t sp = enter16();
    g_call(SET_UP_800A1FD4);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800C8AA0 () -> r3: for the 20 records of 0x20 bytes at 804AB4DC: when the byte at
// 805D7645 is 0 (read for each record) and the record's word at +0x18 is not 0,
// 80151BF4 (record + 0x18); then the word at +0x18 = 0. At the end the byte at 805D7645
// = 0. Releases a handle in each record unless a flag says not to (a guess). r3 =
// 804B0000 when no call is made, else as the last call leaves it. Caller: 800C8090 (in
// 800C8038).
// Frame 0x20: r31 (sp - 4) = 0, r30 (sp - 8) = the record, r29 (sp - 0xC) = records done
// so far, during the calls. Time: 10; per record 3, 3 more when the byte is 0, 2 more
// before a call, 5; 10 at the end.
void ReleaseRecords804AB4DC_800C8AA0(void) {
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_charge(10);
    g_write32(frame, sp);
    g_set_gpr(3, 0x804B0000u);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, 0);
    g_write32(sp - 8, saved30);
    g_write32(sp - 0xC, saved29);
    g_set_gpr(1, frame);
    uint32_t record = 0x804AB4DCu;
    for (int32_t n = 0; n < 0x14;) {
        g_charge(3);
        if (g_read8(0x805D7645u) == 0) {
            g_charge(3);
            if (g_read32(record + 0x18) != 0) {
                g_charge(2);
                g_set_gpr(30, record);
                g_set_gpr(29, (uint32_t)n);
                g_set_gpr(3, record + 0x18);
                g_call(CALLEE_80151BF4);
            }
        }
        g_charge(5);
        n++;
        g_write32(record + 0x18, 0);
        record += 0x20;
    }
    g_write8(0x805D7645u, 0);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    g_charge(10);
}

// 800D4D90 () -> r3: the word at 805D90D8 = 0, then SetUpBuffer8028C140_800DD198 () and
// 800D4D10 (). r3 as the second leaves it. Callers: 800C8098 (in 800C8038), 800D4DE8 (in
// 800D4DBC). Frame 0x10, no saved register. Time: 6 before the first call, 1 before the
// second, 5.
void ResetAndSetUp_800D4D90(void) {
    g_charge(6);
    uint32_t sp = enter16();
    g_write32(0x805D90D8u, 0);
    g_call(SET_UP_800DD198);
    g_charge(1);
    g_call(CALLEE_800D4D10);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800DD198 () -> r3: the words at 805D7648 = 1, 805D90E0 = 0, 805D764C = 1 and 802759E0 =
// 8028C140; 0x100000 bytes at 8028C140 are cleared (80003100, with r6 = 802759E0, r7 =
// 1, r8 = 0 as the original leaves them); then the words at 802759E4 = 8038C140 (the
// buffer's end) and 802759E8 = 0x100000 (its size). A 1 MB buffer's start, end and size
// (by the values). r3 as 80003100 leaves it. Caller: 800D4DA4 (in 800D4D90).
// Frame 0x10, no saved register. Time: 19 before the call, 15 after.
void SetUpBuffer8028C140_800DD198(void) {
    g_charge(19);
    uint32_t sp = enter16();
    g_write32(0x805D7648u, 1);
    g_write32(0x805D90E0u, 0);
    g_write32(0x805D764Cu, 1);
    g_write32(0x802759E0u, 0x8028C140u);
    g_set_gpr(3, 0x8028C140u);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x100000);
    g_set_gpr(6, 0x802759E0u);
    g_set_gpr(7, 1);
    g_set_gpr(8, 0);
    g_call(FILL_80003100);
    g_write32(0x802759E4u, 0x8038C140u);
    g_write32(0x802759E8u, 0x100000u);
    g_set_gpr(1, sp);
    g_charge(15);
}

// 800E5590 (p) -> p: StoreTable80228058_800EB93C (p); the word at p + 0x1C = 80227E8C;
// when the single at 805D9128 equals 0.0 (fcmpu; -0.0 too, a NaN not), 800E561C (p, f1 =
// 16.25); then the word at p + 0x20 = 1, the singles at 805D912C = 0.0 and 805D9130 =
// 1.0, the words at p + 0x24, p + 0x44, p + 0x40 and 805D9114 = 0 and the singles at
// p + 0x28 and p + 0x54 = 0.0, in that order. Returns p (r3 as the original leaves it).
// Float registers: f0 = 1.0 and f1 = 0.0 at the end (both halves); before 800E561C, f0 =
// the single at 805D9128 and f1 = 16.25 (both halves). Callers: 800EAB2C, 800EAC14 (in
// 800E9868).
// Frame 0x10: r31 saved at sp - 4, r31 = p during the calls. Time: 6 before the first
// call, 7 at the test, 3 before 800E561C, 20 at the end.
void ResetState_800E5590(void) {
    uint32_t p = G_ARG(0), saved31 = g_gpr(31);
    g_charge(6);
    uint32_t sp = enter16_r31();
    g_set_gpr(31, p);
    g_call(STORE_TABLE_800EB93C);
    g_charge(7);
    g_set_gpr(3, 0x80220000u);
    g_set_fpr_single(1, 0.0);
    g_write32(p + 0x1C, 0x80227E8Cu);
    double level = widen_single(g_read32(0x805D9128u));
    g_set_fpr_single(0, level);
    if (level == 0.0) {
        g_charge(3);
        g_set_fpr_single(1, 16.25);
        g_set_gpr(3, p);
        g_call(CALLEE_800E561C);
    }
    g_write32(p + 0x20, 1);
    g_write32(0x805D912Cu, 0);
    g_write32(0x805D9130u, 0x3F800000u);
    g_write32(p + 0x24, 0);
    g_write32(p + 0x28, 0);
    g_write32(p + 0x44, 0);
    g_write32(p + 0x40, 0);
    g_write32(0x805D9114u, 0);
    g_write32(p + 0x54, 0);
    g_set_fpr_single(1, 0.0);
    g_set_fpr_single(0, 1.0);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(20);
    G_RETURN(p);
}

// 800EBB34 () -> f1: 8001DB78 (), its f1 result rounded to single (frsp: both halves).
// Callers: 800E2A70 (in 800E298C), 800E8938 (in 800E86D4).
// Frame 0x10, no saved register. Time: 4 before the call, 6 after.
void SingleOf8001DB78_800EBB34(void) {
    g_charge(4);
    uint32_t sp = enter16();
    g_call(CALLEE_8001DB78);
    g_set_gpr(1, sp);
    g_charge(6);
    g_set_fpr_single(1, (double)g_single(g_fpr(1)));
}

// 800EBE98 (kind, count, pp, dst) -> r3: size = the halfword at 80228070 + 2 * kind
// times count (32-bit); copies size bytes from the word at pp to dst (800031EC, with
// r7 = 80230000 as the original leaves it), then the word at pp goes up by size (the
// halfword and the word at pp read again). Reads records of kind's size from a cursor
// (by the look of it). r3 = the cursor before the advance. 23 direct callers in
// 800EC780-800ED3D0.
// Frame 0x20: r31 (sp - 4) = 80228070, r30 (sp - 8) = 2 * kind, r29 (sp - 0xC) = pp,
// r28 (sp - 0x10) = count during the call. Time: 21 before the call (mullw counts 5),
// 18 after.
void ReadRecordsAdvance_800EBE98(void) {
    uint32_t kind = G_ARG(0), count = G_ARG(1), pp = G_ARG(2), dst = G_ARG(3);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved[4] = {g_gpr(31), g_gpr(30), g_gpr(29), g_gpr(28)};
    const uint32_t sizes = 0x80228070u;
    uint32_t at = sizes + (kind << 1);
    g_charge(21);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved[0]);
    g_write32(sp - 8, saved[1]);
    g_write32(sp - 0xC, saved[2]);
    g_write32(sp - 0x10, saved[3]);
    g_set_gpr(7, 0x80230000u);
    g_set_gpr(31, sizes);
    g_set_gpr(30, kind << 1);
    g_set_gpr(29, pp);
    g_set_gpr(28, count);
    uint32_t size = (uint32_t)g_read16(at) * count;
    g_set_gpr(3, dst);
    g_set_gpr(4, g_read32(pp));
    g_set_gpr(5, size);
    g_set_gpr(1, frame);
    g_call(COPY_800031EC);
    size = (uint32_t)g_read16(at) * count;
    uint32_t cursor = g_read32(pp);
    g_write32(pp, cursor + size);
    g_set_gpr(31, saved[0]);
    g_set_gpr(30, saved[1]);
    g_set_gpr(29, saved[2]);
    g_set_gpr(28, saved[3]);
    g_set_gpr(1, sp);
    g_charge(18);
    G_RETURN(cursor);
}

// 800ED044 (pp, a, b) -> r3: ReadRecordsAdvance_800EBE98 (0xBE, b * 13, pp, 804189E8 +
// a * 0x104), with r7 = a * 0x104 and r8 = pp as the original leaves them. r3 as it
// leaves it. Callers: 800ED01C (in 800EC780), 800ED264 (in 800ED204), 800EDFE4 (in
// 800ED3D0). Frame 0x10, no saved register. Time: 16 before the call (two mulli), 5.
void ReadRecordsBE_800ED044(void) {
    uint32_t pp = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(16);
    uint32_t sp = enter16();
    uint32_t offset = a * 0x104u;
    g_set_gpr(7, offset);
    g_set_gpr(8, pp);
    g_set_gpr(4, b * 0xDu);
    g_set_gpr(3, 0xBE);
    g_set_gpr(5, pp);
    g_set_gpr(6, 0x804189E8u + offset);
    g_call(COPY_ADVANCE_800EBE98);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800ED2B8 (s) -> r3: the word at 805D9180 = 1 and the words at 805D9184, 805D9188 and
// 805D918C = 0; s is copied into a buffer in this function's frame (r1 - 0x120 + 8), each
// byte mapped by 80013FE4 (a case change, by the look of it), up to its zero byte, which
// is written too; then each of three flags is set to 1 when 800182F0 (buffer, t) (strstr
// by its use) finds t in it: 805D9184 for the string at 8022831C, 805D9188 for 805D76E0,
// 805D918C for 805D76E8. Looks for keywords in a name (a guess). r3 as the last search
// leaves it. The first call gets r4 = 1, as the original leaves it. Caller: 800ED3EC (in
// 800ED3D0).
// Frame 0x120: r31 (sp - 4) = s + i, r30 (sp - 8) = the buffer + i, r29 (sp - 0xC) = i
// (the bytes done) during the calls; the buffer at sp - 0x118. Time: 16; per byte 3 at
// the test, 1 before the call, 4 after; 6 before the first search; per search 2 at its
// test, 2 when found, 3 before the next; 8 at the end.
void FlagKeywords_800ED2B8(void) {
    uint32_t s = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x120, buffer = frame + 8;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_charge(16);
    g_write32(frame, sp);
    g_set_gpr(4, 1);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_write32(sp - 8, saved30);
    g_write32(sp - 0xC, saved29);
    g_write32(0x805D9180u, 1);
    g_write32(0x805D9184u, 0);
    g_write32(0x805D9188u, 0);
    g_write32(0x805D918Cu, 0);
    g_set_gpr(1, frame);
    uint32_t i = 0;
    for (;;) {
        g_charge(3);
        uint8_t c = g_read8(s + i);
        if ((int8_t)c == 0)
            break;
        g_charge(1);
        g_set_gpr(31, s + i);
        g_set_gpr(30, buffer + i);
        g_set_gpr(29, i);
        g_set_gpr(3, c);
        g_call(CALLEE_80013FE4);
        g_charge(4);
        g_write8(buffer + i, (uint8_t)g_gpr(3));
        i++;
    }
    g_set_gpr(31, s + i);
    g_set_gpr(30, buffer + i);
    g_set_gpr(29, i);
    g_charge(6);
    g_write8(buffer + i, 0);
    static const uint32_t keys[3] = {0x8022831Cu, 0x805D76E0u, 0x805D76E8u};
    static const uint32_t flags[3] = {0x805D9184u, 0x805D9188u, 0x805D918Cu};
    for (int k = 0; k < 3; k++) {
        if (k > 0)
            g_charge(3);
        g_set_gpr(3, buffer);
        g_set_gpr(4, keys[k]);
        g_call(STRSTR_800182F0);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(2);
            g_write32(flags[k], 1);
        }
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 800EE54C () -> r3: strcpy (804E72A0, the string at 805D7700). No direct caller (reached
// through a pointer). Frame 0x10, no saved register. Time: 7 before the call, 5 after.
void CopyString805D7700_800EE54C(void) {
    g_charge(7);
    uint32_t sp = enter16();
    g_set_gpr(3, 0x804E72A0u);
    g_set_gpr(4, 0x805D7700u);
    g_call(STRCPY_800186E8);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800EE678 () -> r3: strcpy (804E72A0, the string at 805D7710). No direct caller (reached
// through a pointer). Frame 0x10, no saved register. Time: 7 before the call, 5 after.
void CopyString805D7710_800EE678(void) {
    g_charge(7);
    uint32_t sp = enter16();
    g_set_gpr(3, 0x804E72A0u);
    g_set_gpr(4, 0x805D7710u);
    g_call(STRCPY_800186E8);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800F2A40 (p) -> r3: o = the word at p + 0xC; when o's word at +0x6C is not 0, the
// halfword at o + 0x72 gets bit 2 set. Then 800F289C (p, o's word at +0x68, p + 0x50,
// p + 0x44); then, when (o read again)'s word at +0x6C is not 0, 800F289C (p, that word,
// p + 0x68, p + 0x5C) and the six singles at p + 0x50..0x58 and p + 0x44..0x4C each move
// towards the single 0x18 bytes after it by the factor t = the single at (the word at
// p + 8) + 0x58 (read again each time): x = t * (y - x) + x (fsubs, then fmadds). Blends
// two results of 800F289C, two vectors each (positions? a guess), by a weight. r3: o
// read again when there is no second, else the word at p + 8.
// Float registers: unchanged without a second; with one, f0 = the last blend, f1 = the
// last t, f2 = the old single at p + 0x4C (all both halves). Callers: 800F41FC (in
// 800F4188), 800F4904 (in 800F46EC), 800F5870 (in 800F57C0), 800F5A4C (in 800F5974),
// 800F782C (in 800F7738), 800F7AE8 (in 800F7930), 801004CC (in 80100454), 80100E6C (in
// 80100E18), 80102074 (in 80101FEC).
// Frame 0x10: r31 saved at sp - 4, r31 = p during the calls. Time: 9, 3 when the bit is
// set, 6 before the first call, 4 at the test; 6 more without a second (25 or 28), else
// 4 before the call, 42, 6.
void BlendTwoResults_800F2A40(void) {
    uint32_t p = G_ARG(0), saved31 = g_gpr(31);
    g_charge(9);
    uint32_t sp = enter16_r31();
    g_set_gpr(31, p);
    uint32_t o = g_read32(p + 0xC);
    if (g_read32(o + 0x6C) != 0) {
        g_charge(3);
        g_write16(o + 0x72, (uint16_t)(g_read16(o + 0x72) | 2));
    }
    g_charge(6);
    g_set_gpr(3, p);
    g_set_gpr(5, p + 0x50);
    g_set_gpr(6, p + 0x44);
    g_set_gpr(4, g_read32(g_read32(p + 0xC) + 0x68));
    g_call(CALLEE_800F289C);
    g_charge(4);
    o = g_read32(p + 0xC);
    uint32_t second = g_read32(o + 0x6C);
    if (second == 0) {
        g_set_gpr(3, o);
        g_set_gpr(4, second);
        g_set_gpr(31, saved31);
        g_set_gpr(1, sp);
        g_charge(6);
        return;
    }
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, second);
    g_set_gpr(5, p + 0x68);
    g_set_gpr(6, p + 0x5C);
    g_call(CALLEE_800F289C);
    g_charge(42);
    static const uint32_t fields[6] = {0x50, 0x54, 0x58, 0x44, 0x48, 0x4C};
    uint32_t t_bits = 0, x_bits = 0, owner = 0;
    float blended = 0.0f;
    for (int k = 0; k < 6; k++) {
        uint32_t at = p + fields[k];
        owner = g_read32(p + 8);
        x_bits = g_read32(at);
        uint32_t y_bits = g_read32(at + 0x18);
        t_bits = g_read32(owner + 0x58);
        float x = as_float(x_bits);
        float diff = g_single((double)as_float(y_bits) - (double)x);
        blended = g_fmadds(as_float(t_bits), diff, x);
        g_write32(at, float_bits(blended));
    }
    g_set_fpr_single(2, widen_single(x_bits));
    g_set_fpr_single(1, widen_single(t_bits));
    g_set_fpr_single(0, (double)blended);
    g_set_gpr(3, owner);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}
