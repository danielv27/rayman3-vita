// Round 11 batch j: functions of 8018FC40-80198CF0, most of which call other game
// functions: two ordered-tree searches keyed by strings, the wrappers around them, two
// static initialisers, a mutex pool, a random-number scale and a millisecond clock.
// Left out (docs/NATIVE.md, "Writing a batch"): 80196D7C, whose list is empty on every
// recorded call, and 80197168, a path cleaner that never finds anything to change.
// What the records are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `lmw`/`stmw` 11, `mulli`
// 3, `mullw`/`mulhwu` 5. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Stack frames (since round 11): a function that calls others builds the original's
// frame as StoreWordBehindViaHelpers_80195C48 does: the back chain at sp - size, the
// return address g_lr() at sp + 4, every register the original saves written to its
// slot, r1 at the frame during the calls, and each callee-saved register holding during
// a call what the original has in it; r1 and those registers are put back before
// returning. The frame is written on every path, as the original's prologue runs on
// every path, also on a path without a call. Each callee gets the argument registers
// as the original leaves them (registers the original does not set are left alone).
#include "guest/guest.h"
#include "native.h"

enum {
    STRCMP_80018504 = 0x80018504,       // (a, b) -> <0, 0, >0 by the bytes of a and b
    STRLEN_800187A0 = 0x800187A0,       // strlen (s)
    MEMSET_80003100 = 0x80003100,       // (dst, byte, n), by its arguments
    MEMCMP_801969BC = 0x801969BC,       // (a, b, n) -> 0 when equal (through 80014B8C)
    RAND_800171D8 = 0x800171D8,         // () -> 0..0x7FFF, a linear congruential step
    OS_GET_TIME_800C5978 = 0x800C5978,  // OSGetTime () -> r3:r4
    DIV2I_8001E62C = 0x8001E62C,        // __div2i (r3:r4 / r5:r6) -> r3:r4, signed
    OS_INIT_MUTEX_800C2CE0 = 0x800C2CE0, // OSInitMutex (mutex)
    REGISTER_GLOBAL_8001DF18 = 0x8001DF18, // __register_global_object (obj, dtor, rec)
    INIT_8019BCCC = 0x8019BCCC,         // (p, a, b, c, d, e, f): fills p, -> p

    // Callees that are native (their names say what they do).
    READ_WORD_PLUS4_8018FCC8 = 0x8018FCC8,
    READ_WORD_8018FACC = 0x8018FACC,
    ADDRESS_PLUS10_8018FBD4 = 0x8018FBD4,
    LESS_8018FD28 = 0x8018FD28,          // this file
    OBJECT1C_START_80190428 = 0x80190428,
    CLEAR_SEVEN_WORDS_801906D0 = 0x801906D0,
    SET_WORD_80236EDC_80191F04 = 0x80191F04,
    SET_WORD_80236E90_80191F7C = 0x80191F7C,  // this file
    SET_WORD_80236DAC_80191EC8 = 0x80191EC8,  // this file
    SET_WORD_80236EC8_80191F40 = 0x80191F40,  // this file
    TREE_ITERATOR_STEP_801876A0 = 0x801876A0,
    WORDS_EQUAL_80187678 = 0x80187678,
    COPY_SELF_80189F34 = 0x80189F34,
    READ_WORD_80189C4C = 0x80189C4C,
    READ_WORD_8018A000 = 0x8018A000,
    COPY_WORD_8018A090 = 0x8018A090,
    STORE_WORD_RETURN_SELF_8018A0CC = 0x8018A0CC,
    STORE_DEREF_8018A0FC = 0x8018A0FC,
    READ_WORD_8018E798 = 0x8018E798,
    ADDRESS_PLUS10_80193B54 = 0x80193B54,
    LOWER_BOUND_80193B80 = 0x80193B80,   // this file
    LOWER_BOUND_80193BC0 = 0x80193BC0,   // this file
    READ_WORD_PLUS4_80193C48 = 0x80193C48,
    FIND_80193A84 = 0x80193A84,          // this file
    LESS_8019415C = 0x8019415C,          // this file
    LESS_80194388 = 0x80194388,          // this file
    IS_GLOBAL_801941D8 = 0x801941D8,     // WordEqualsGlobal805D83A8_801941D8
    STORE_WORD_BEHIND_80195C48 = 0x80195C48,

    TREE_END_80238FC8 = 0x80238FC8,      // the node both searches stop at (an end marker)
    WORD_805D7CD8 = 0x805D7CD8,          // r13 - 0x72A8: index of the top free mutex, or -1
    WORD_805D96F0 = 0x805D96F0,          // r13 - 0x5890: mutexes handed out of the array
    FREE_MUTEXES_803B5638 = 0x803B5638,  // words: addresses of freed mutexes
    MUTEXES_803B4AF8 = 0x803B4AF8,       // 0x18-byte mutexes
    BUS_CLOCK_800000F8 = 0x800000F8,     // the OS's bus clock in Hz (low memory)
};

// The prologue every function here with a frame starts with: the back chain at
// sp - size and the return address at sp + 4. Returns the frame's address.
static uint32_t open_frame(uint32_t sp, uint32_t size) {
    uint32_t frame = sp - size;
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    return frame;
}

// A frame of 0x10 bytes that saves r31 at frame + 0xC and keeps value in r31 during
// one call of callee, the argument registers left as they came; r3 as the callee leaves
// it. Used by the one-call wrappers below; `before` and `after` are their two blocks.
static void call_keeping_r31(uint32_t callee, uint32_t value, uint32_t before, uint32_t after) {
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(before);
    uint32_t frame = open_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, value);
    g_set_gpr(1, frame);
    g_call(callee);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(after);
}

// --- Two tree searches -----------------------------------------------------------------
//
// 8018FC40 and 80193BC0 have one shape: a search down a binary tree whose nodes have
// their left child at +0 and their right child at +8, ending at the node 80238FC8 (an
// end marker), for the first node whose key is not less than the one asked for: a
// lower bound, by the look of it. Each keeps the original's 0x20-byte frame: the back
// chain, the return address at sp + 4, r27-r31 as they came at frame + 0xC..0x1C (the
// stmw), and during the calls r27 = the tree, r28 = the key, r29 = the best node so far
// (from the second call on), r30 = the node visited, r31 = 80238FC8 (from the second
// call on; before that the caller's). Time: 17 to the first call, 3 to the second, 4
// before the loop, 2 per loop test, per node 2 + 4 + 2 and 2 for the branch taken, 17
// at the end (the lmw counts 11).

// 8018FC40 (tree, key) -> node: node = the word at ReadWordPlus4_8018FCC8 (tree, key)
// (r4 = key passed on, as the original leaves it), best = ReadWord_8018FACC (tree); then
// while node != 80238FC8: the word at AddressPlus10Via8018F9F4_8018FBD4 (node) (a key
// kept in the node, by the look of it) is compared with the word at key by
// StringLess_8018FD28 (tree + 0xD, that word, the word at key); if less, node = its
// right child (+8), else best = node and node = its left child (+0). Returns best.
// r4 at the first AddressPlus10Via8018F9F4_8018FBD4 call is 80240000, as the original
// leaves it; later ones get what StringLess_8018FD28 left. Callers: 8018FC1C (in
// 8018FC00), 801B24BC (in 801B2490), and 801B6AB4, 801B6B48, 801B6BDC, 801B6C70,
// 801B6D04, 801B6D98, 801B6E2C, 801B6EC0 (each in a function 0x10 before it).
void TreeLowerBound_8018FC40(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved[5];
    for (int i = 0; i < 5; i++)
        saved[i] = g_gpr(27 + i);
    g_charge(17);
    open_frame(sp, 0x20);
    for (int i = 0; i < 5; i++)
        g_write32(frame + 0xC + 4 * i, saved[i]);
    g_set_gpr(1, frame);
    g_set_gpr(27, tree);
    g_set_gpr(28, key);
    g_call(READ_WORD_PLUS4_8018FCC8);
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(30, node);
    g_set_gpr(3, tree);
    g_call(READ_WORD_8018FACC);
    g_charge(4);
    g_set_gpr(4, 0x80240000u);
    uint32_t best = g_gpr(3);
    g_set_gpr(29, best);
    g_set_gpr(31, TREE_END_80238FC8);
    for (;;) {
        g_charge(2);
        if (node == TREE_END_80238FC8)
            break;
        g_charge(2);
        g_set_gpr(3, node);
        g_call(ADDRESS_PLUS10_8018FBD4);
        g_charge(4);
        uint32_t node_key = g_read32(g_gpr(3));
        g_set_gpr(4, node_key);
        g_set_gpr(3, tree + 0xD);
        g_set_gpr(5, g_read32(key));
        g_call(LESS_8018FD28);
        g_charge(2 + 2);
        if ((g_gpr(3) & 0xFF) != 0) {
            node = g_read32(node + 8);
        } else {
            best = node;
            g_set_gpr(29, best);
            node = g_read32(node);
        }
        g_set_gpr(30, node);
    }
    g_charge(17);
    for (int i = 0; i < 5; i++)
        g_set_gpr(27 + i, saved[i]);
    g_set_gpr(1, sp);
    G_RETURN(best);
}

// 8018FD28 (x, a, b) -> 1 if the string at a sorts before the string at b by 80018504
// (a byte compare, strcmp by what it does), else 0: the sign bit of its result. x is
// not read. The callee gets r3 = a, r4 = b and r5 = b as the original leaves them. Its
// 0x10-byte frame: the back chain and the return address at sp + 4; nothing saved.
// Callers: 8018FB7C (in 8018FB04), 8018FC8C (in 8018FC40), 8019B6A4 and 8019B754 (in
// 8019B650), 8019BAB0 (in 8019BA64), 801A03B0 (in 801A0360), 801A0F1C (in 801A0ED0),
// 801AA3B4 (in 801AA364), 801ABEA4 and 801ABF9C (in 801ABE38), 801AC988, 801ACAE0 and
// 801ACCA4 (in 801AC890). Time: 6 before the call, 6 after.
void StringLess_8018FD28(void) {
    uint32_t a = G_ARG(1), b = G_ARG(2);
    uint32_t sp = g_gpr(1);
    g_charge(6);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(1, frame);
    g_call(STRCMP_80018504);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) >> 31);
}

// --- Static initialisers -----------------------------------------------------------------

// 80191E50 (): a static initialiser, run once at start-up (no direct caller; it is
// reached through the DOL's table of constructors, by the look of it). In order:
// SetWord80236EC8_80191F40 (805D96BC), Object1C_Start_80190428 (805D6D50),
// SetWord80236DAC_80191EC8 (805D96C0), then twice ClearSevenWordsStart4C_801906D0 (o)
// and __register_global_object (what it returned, 80190A80, record) for o = 805D6E3C
// with record 803B4AD0 and o = 805D6EA4 with record 803B4ADC: two objects whose
// destructor is 80190A80, by the shape of the call. r3 is left as the last callee
// leaves it. Its 0x10-byte frame: the back chain and the return address at sp + 4;
// nothing saved. Time: 5, 3, 2, 3, 5, 3, 5 before the calls, 5 after.
void StaticInit_80191E50(void) {
    uint32_t sp = g_gpr(1);
    g_charge(5);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(1, frame);
    g_set_gpr(3, 0x805D96BCu);
    g_call(SET_WORD_80236EC8_80191F40);
    g_charge(3);
    g_set_gpr(3, 0x805D6D50u);
    g_call(OBJECT1C_START_80190428);
    g_charge(2);
    g_set_gpr(3, 0x805D96C0u);
    g_call(SET_WORD_80236DAC_80191EC8);
    g_charge(3);
    g_set_gpr(3, 0x805D6E3Cu);
    g_call(CLEAR_SEVEN_WORDS_801906D0);
    g_charge(5);
    g_set_gpr(4, 0x80190A80u);
    g_set_gpr(5, 0x803B4AD0u);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_charge(3);
    g_set_gpr(3, 0x805D6EA4u);
    g_call(CLEAR_SEVEN_WORDS_801906D0);
    g_charge(5);
    g_set_gpr(4, 0x80190A80u);
    g_set_gpr(5, 0x803B4ADCu);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80191EC8 (p) -> p: SetWord80236EDCAfterBase_80191F04 (p), then 80236DAC is stored at
// p over what it left (a table address: an object's type pointer set by each
// constructor in turn, by the look of it). Frame 0x10: the back chain, the return
// address at sp + 4, r31 saved at frame + 0xC and holding p during the call. Caller:
// 80191E74 (in 80191E50). Time: 6 before the call, 10 after.
void SetWord80236DAC_80191EC8(void) {
    uint32_t p = G_ARG(0);
    call_keeping_r31(SET_WORD_80236EDC_80191F04, p, 6, 10);
    g_write32(p, 0x80236DACu);
    G_RETURN(p);
}

// 80191F40 (p) -> p: SetWord80236E90_80191F7C (p), then 80236EC8 is stored at p over
// it. Frame as 80191EC8's. Caller: 80191E60 (in 80191E50). Time: 6 before the call, 10
// after.
void SetWord80236EC8_80191F40(void) {
    uint32_t p = G_ARG(0);
    call_keeping_r31(SET_WORD_80236E90_80191F7C, p, 6, 10);
    g_write32(p, 0x80236EC8u);
    G_RETURN(p);
}

// 80191F7C (p): 80236E90 is stored at p; r3 stays p. No frame. Caller: 80191F54 (in
// 80191F40). Time: 4.
void SetWord80236E90_80191F7C(void) {
    g_charge(4);
    g_write32(G_ARG(0), 0x80236E90u);
}

// --- Strings, keys and wrappers --------------------------------------------------------

// 80192180 (p) -> the length of the string at the word at p (strlen), low 16 bits, or 0
// when that word is 0. Frame 0x10 (the back chain, the return address at sp + 4),
// written on both paths as the original's prologue is. Callers: 801920D4 (in 801920B0),
// 80195084 (in 80195048), 801951DC (in 801951B0). Time: 6, then 1 + strlen + 2 + 5, or
// 1 + 5 without a string.
void StringLength16_80192180(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1);
    g_charge(6);
    uint32_t frame = open_frame(sp, 0x10);
    uint32_t s = g_read32(p);
    if (s == 0) {
        g_charge(1 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_set_gpr(3, s);
    g_set_gpr(1, frame);
    g_call(STRLEN_800187A0);
    g_set_gpr(1, sp);
    g_charge(2 + 5);
    G_RETURN(g_gpr(3) & 0xFFFF);
}

// 801922E8 (p, data, n) -> 1 if the record p holds n bytes equal to data, else 0. The
// word at p + 0x14 is a size, the word at p + 0x10 the data (or, for a size of 0 or
// less, a value compared with data itself). Different size: 0. Size <= 0 (signed): 1 if
// the word at p + 0x10 equals data. Otherwise 801969BC (the word at p + 0x10, data, n),
// a byte compare (memcmp by its arguments), and 1 when it returns 0. Frame 0x10 (back
// chain, return address), on every path. Caller: 801921F8 (in 801921C4). Time: 6, then
// 2 + 5 for a different size, 2 + 5 + 5 for a size <= 0, 2 + 3 + memcmp + 2 + 5.
void RecordDataEquals_801922E8(void) {
    uint32_t p = G_ARG(0), data = G_ARG(1), n = G_ARG(2);
    uint32_t sp = g_gpr(1);
    g_charge(6);
    uint32_t frame = open_frame(sp, 0x10);
    int32_t size = (int32_t)g_read32(p + 0x14);
    if (size != (int32_t)n) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    if (size <= 0) {
        g_charge(2 + 5 + 5);
        G_RETURN(g_read32(p + 0x10) == data);
        return;
    }
    g_charge(2 + 3);
    g_set_gpr(3, g_read32(p + 0x10));
    g_set_gpr(5, (uint32_t)size);
    g_set_gpr(1, frame);
    g_call(MEMCMP_801969BC);
    g_set_gpr(1, sp);
    g_charge(2 + 5);
    G_RETURN(g_gpr(3) == 0);
}

// 80192934 (p) -> p: TreeIteratorStep_801876A0 (p), registers as they came. Frame 0x10
// with r31 saved at frame + 0xC and holding p during the call. Caller: 801928A4 (in
// 8019276C). Time: 6 before the call, 7 after.
void TreeIteratorStepReturnSelf_80192934(void) {
    uint32_t p = G_ARG(0);
    call_keeping_r31(TREE_ITERATOR_STEP_801876A0, p, 6, 7);
    G_RETURN(p);
}

// 80193A84 (out, tree, key) -> out: a find. it = LowerBound_80193B80 (frame + 0x10,
// tree, key), copied to frame + 0x14 (CopyViaStoreWordReturnSelf_80189F34);
// end = CopyWordViaHelpers_8018A090 (frame + 0xC, tree). If it equals end
// (WordsEqual), or the key sorts before the node's key (StringLess_80194388 (tree + 0xD,
// key, AddressPlus10Via801942E4_80193B54 (ReadWord_8018A000 (frame + 0x14))), then
// CopyWordViaHelpers_8018A090 (frame + 8, tree) and out gets the word at frame + 8 (the
// end, again); otherwise out gets it, the word at frame + 0x14
// (CopyViaStoreWordReturnSelf_80189F34 (out, ...)). r3 is left as that last callee
// leaves it. The original's 0x30-byte frame is built: the back chain, the return address
// at sp + 4, r31, r30, r29, r28 saved at frame + 0x2C, 0x28, 0x24, 0x20 (in that
// order), and the four temporaries at frame + 8..0x14 that the callees write and read
// (their addresses go to them). During the calls r28 = out, r29 = tree, r30 = key, and
// r31 = the caller's for the first two calls, 0 from the third, 1 for the last two once
// the end was picked. Caller: 801942CC (in 801942B8). Time: 12, 3, 4, 3 before the first
// four calls; 2; then on the not-equal path 2, 1, 4 before the next three calls and 2;
// 1 when the end is picked; 2; 3 before the call and 2, or 1; 2 before the last call;
// 9 after.
void TreeFind_80193A84(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x30;
    uint32_t saved28 = g_gpr(28), saved29 = g_gpr(29), saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_charge(12);
    open_frame(sp, 0x30);
    g_write32(frame + 0x2C, saved31);
    g_write32(frame + 0x28, saved30);
    g_set_gpr(30, key);
    g_write32(frame + 0x24, saved29);
    g_set_gpr(29, tree);
    g_write32(frame + 0x20, saved28);
    g_set_gpr(28, out);
    g_set_gpr(1, frame);
    g_set_gpr(3, frame + 0x10);
    g_call(LOWER_BOUND_80193B80);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call(COPY_SELF_80189F34);
    g_charge(4);
    g_set_gpr(4, tree);
    g_set_gpr(3, frame + 0xC);
    uint32_t found = 0;
    g_set_gpr(31, 0);
    g_call(COPY_WORD_8018A090);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0xC);
    g_call(WORDS_EQUAL_80187678);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        found = 1;
    } else {
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(READ_WORD_8018A000);
        g_charge(1);
        g_call(ADDRESS_PLUS10_80193B54);
        g_charge(4);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(4, key);
        g_set_gpr(3, tree + 0xD);
        g_call(LESS_80194388);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(1);
            found = 1;
        }
    }
    g_set_gpr(31, found);
    g_charge(2);
    uint32_t from;
    if (found) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 8);
        g_call(COPY_WORD_8018A090);
        g_charge(2);
        from = frame + 8;
    } else {
        g_charge(1);
        from = frame + 0x14;
    }
    g_set_gpr(4, from);
    g_charge(2);
    g_set_gpr(3, out);
    g_call(COPY_SELF_80189F34);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(28, saved28);
    g_set_gpr(1, sp);
    g_charge(9);
}

// 80193B80 (out, tree, key) -> out: StoreWordReturnSelf_8018A0CC (out,
// TreeLowerBound_80193BC0 (tree, key)): the lower bound kept in the word at out. The
// first callee gets r3 = tree, r4 = key and r5 = key, as the original leaves them.
// Frame 0x10: the back chain, the return address at sp + 4, r31 saved at frame + 0xC and
// holding out during both calls. r3 as the second callee leaves it. Caller: 80193AB0 (in
// 80193A84). Time: 8, 3 before the calls, 6 after.
void LowerBound_80193B80(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(8);
    uint32_t frame = open_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, out);
    g_set_gpr(3, tree);
    g_set_gpr(4, key);
    g_set_gpr(1, frame);
    g_call(LOWER_BOUND_80193BC0);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, out);
    g_call(STORE_WORD_RETURN_SELF_8018A0CC);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80193BC0 (tree, key) -> node: the search of 8018FC40 (see there; frame, registers and
// time the same) with other helpers: node = the word at ReadWordPlus4Via80189C4C_80193C48
// (tree, key), best = ReadWord_80189C4C (tree), and the node's key is
// AddressPlus10Via801942E4_80193B54 (node) itself, compared by StringLess_80194388
// (tree + 0xD, that, key) (key itself, not the word at it). Caller: 80193B9C (in
// 80193B80).
void TreeLowerBound_80193BC0(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved[5];
    for (int i = 0; i < 5; i++)
        saved[i] = g_gpr(27 + i);
    g_charge(17);
    open_frame(sp, 0x20);
    for (int i = 0; i < 5; i++)
        g_write32(frame + 0xC + 4 * i, saved[i]);
    g_set_gpr(1, frame);
    g_set_gpr(27, tree);
    g_set_gpr(28, key);
    g_call(READ_WORD_PLUS4_80193C48);
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(30, node);
    g_set_gpr(3, tree);
    g_call(READ_WORD_80189C4C);
    g_charge(4);
    g_set_gpr(4, 0x80240000u);
    uint32_t best = g_gpr(3);
    g_set_gpr(29, best);
    g_set_gpr(31, TREE_END_80238FC8);
    for (;;) {
        g_charge(2);
        if (node == TREE_END_80238FC8)
            break;
        g_charge(2);
        g_set_gpr(3, node);
        g_call(ADDRESS_PLUS10_80193B54);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, key);
        g_set_gpr(3, tree + 0xD);
        g_call(LESS_80194388);
        g_charge(2 + 2);
        if ((g_gpr(3) & 0xFF) != 0) {
            node = g_read32(node + 8);
        } else {
            best = node;
            g_set_gpr(29, best);
            node = g_read32(node);
        }
        g_set_gpr(30, node);
    }
    g_charge(17);
    for (int i = 0; i < 5; i++)
        g_set_gpr(27 + i, saved[i]);
    g_set_gpr(1, sp);
    G_RETURN(best);
}

// 8019415C (a, b) -> 1 if a sorts before b, else 0, where a and b are addresses of
// words holding string addresses, and the word at 805D83A8 (WordEqualsGlobal805D83A8_
// 801941D8) stands for a key above every other: b is that one: 0; else a is: 1; else
// strcmp (the word at a, ReadWord_8018E798 (b)) < 0. The first callee gets r3 = b and
// r4 = b as it came; the second r3 = a and r4 as the first left it; ReadWord_8018E798
// r3 = b and r4 as left. Frame 0x10: the back chain, the return address at sp + 4, r31
// saved at frame + 0xC and holding b, r30 saved at frame + 8 and holding a during the
// calls. Caller: 8019439C (in 80194388). Time: 9; 2; then 2 + 7, or 2, 2; 2 + 7, or 2,
// 3, 1 + 7 around the calls.
void KeyLess_8019415C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(9);
    uint32_t frame = open_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, b);
    g_write32(frame + 8, saved30);
    g_set_gpr(30, a);
    g_set_gpr(1, frame);
    g_set_gpr(3, b);
    g_call(IS_GLOBAL_801941D8);
    uint32_t result;
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(2);
        g_set_gpr(3, a);
        g_call(IS_GLOBAL_801941D8);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            result = 1;
        } else {
            g_charge(2);
            g_set_gpr(3, b);
            g_call(READ_WORD_8018E798);
            g_charge(3);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(3, g_read32(a));
            g_call(STRCMP_80018504);
            g_charge(1);
            result = g_gpr(3) >> 31;
        }
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(result);
}

// 8019428C (p): StoreDerefViaHelpers_8018A0FC (p), registers as they came; r3 as it
// leaves it. Frame 0x10 with r31 saved at frame + 0xC and holding p during the call.
// Callers: 80193464 (in 80193434), 80193658 (in 801935C4). Time: 6 before, 6 after.
void StoreDerefWrapper_8019428C(void) {
    call_keeping_r31(STORE_DEREF_8018A0FC, G_ARG(0), 6, 6);
}

// 801942B8 (out, tree, key): TreeFind_80193A84 (out, tree, key); r3 as it leaves it.
// Frame 0x10 with r31 saved at frame + 0xC and holding out during the call. Callers:
// 80193588 (in 80193508), 80193600 (in 801935C4). Time: 6 before, 6 after.
void TreeFindWrapper_801942B8(void) {
    call_keeping_r31(FIND_80193A84, G_ARG(0), 6, 6);
}

// 80194388 (x, a, b) -> KeyLess_8019415C (a, b) (r3 = a, r4 = b, r5 = b as left); x is
// not read; r3 as the callee leaves it. Frame 0x10: the back chain and the return
// address at sp + 4. Callers: 80193AFC (in 80193A84), 80193C0C (in 80193BC0), 80193CD8
// and 80193DD0 (in 80193C6C), 80193F04 (in 80193E5C), 801C710C and 801C7204 (in
// 801C70A0). Time: 6 before, 5 after.
void KeyLessWrapper_80194388(void) {
    uint32_t a = G_ARG(1), b = G_ARG(2);
    uint32_t sp = g_gpr(1);
    g_charge(6);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(1, frame);
    g_call(LESS_8019415C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80195954 (p, q): StoreWordBehindViaHelpers_80195C48 (p, q), registers as they came;
// r3 as it leaves it. Frame 0x10 with r31 saved at frame + 0xC and holding p during the
// call. Caller: 801957F4 (in 8019577C). Time: 6 before, 6 after.
void StoreWordBehindWrapper_80195954(void) {
    call_keeping_r31(STORE_WORD_BEHIND_80195C48, G_ARG(0), 6, 6);
}

// 801964C0 (p, v): v is stored at p; r3 stays p. No frame. Callers: 80196488 (in
// 80196420), 8019655C (in 8019652C). Time: 2.
void StoreWord_801964C0(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 801969FC (dst, v, n): 80003100 (dst, v & 0xFF, n), a fill of n bytes by its
// arguments (memset); r3 as the callee leaves it. Frame 0x10: the back chain and the
// return address at sp + 4. 20 direct callers in 801972A0-801DA78C. Time: 5 before, 5
// after.
void FillBytes_801969FC(void) {
    uint32_t sp = g_gpr(1);
    g_charge(5);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(4, G_ARG(1) & 0xFF);
    g_set_gpr(1, frame);
    g_call(MEMSET_80003100);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80196A20 () -> a mutex: a pool. When the word at 805D7CD8 (the index of the top of a
// stack of freed mutexes at 803B5638) is 0 or more, it is lowered by one and the mutex
// there is returned (no call). Otherwise the next 0x18-byte mutex of the array at
// 803B4AF8 is taken (the count at 805D96F0 goes up by one), OSInitMutex (it), and it
// is returned. Frame 0x10 on both paths: the back chain, the return address at sp + 4,
// r31 saved at frame + 0xC and holding the mutex during the call. Callers: 8018EE3C (in
// 8018EE14), 801DB6C8 (in 801DB69C), 801DB724 (in 801DB704), 801DC3C8 (in 801DC3B4).
// Time: 7, then 7 + 7 from the stack, or 11 (the mulli counts 3) + OSInitMutex + 7.
void MutexPoolTake_80196A20(void) {
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(7);
    uint32_t frame = open_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    int32_t top = (int32_t)g_read32(WORD_805D7CD8);
    uint32_t mutex;
    if (top >= 0) {
        g_charge(7);
        g_write32(WORD_805D7CD8, (uint32_t)(top - 1));
        mutex = g_read32(FREE_MUTEXES_803B5638 + ((uint32_t)top << 2));
    } else {
        g_charge(11);
        uint32_t count = g_read32(WORD_805D96F0);
        g_write32(WORD_805D96F0, count + 1);
        mutex = MUTEXES_803B4AF8 + count * 0x18;
        g_set_gpr(31, mutex);
        g_set_gpr(3, mutex);
        g_set_gpr(4, count * 0x18);  // as the original leaves them for the call
        g_set_gpr(5, count);
        g_set_gpr(1, frame);
        g_call(OS_INIT_MUTEX_800C2CE0);
        g_set_gpr(1, sp);
        g_set_gpr(31, saved31);
    }
    g_charge(7);
    G_RETURN(mutex);
}

// 80196FB8 (n) -> rand () * n / 0x7FFF, unsigned, the product's low 32 bits (the
// division is done by the original as a multiply by 0x20005 and shifts; it is written
// the same way here). 800171D8 returns 15 bits (a linear congruential step), so the
// result is 0..n: a random number up to n (a guess at the use). Frame 0x10: the back
// chain, the return address at sp + 4, r31 saved at frame + 0xC and holding n during
// the call. Caller: 801CF210 (in 801CF1F0). Time: 6 before the call, 22 after (mullw
// and mulhwu count 5).
void RandomUpTo_80196FB8(void) {
    uint32_t n = G_ARG(0);
    call_keeping_r31(RAND_800171D8, n, 6, 22);
    uint32_t product = g_gpr(3) * n;
    uint32_t high = (uint32_t)(((uint64_t)0x20005u * product) >> 32);
    G_RETURN(((((product - high) >> 1) + high) >> 14));
}

// 80197220 () -> OSGetTime () * 1000 / (the bus clock at 800000F8 / 4), the low word of
// the signed 64-bit quotient (__div2i): the time in milliseconds. __div2i gets r3:r4 =
// the ticks times 1000 (64 bits), r5:r6 = 0:(bus clock >> 2), and r7, r8 as the original
// leaves them (the high word of the low product, 1000). r3 and r4 are both left as the
// quotient's low word. Frame 0x10: the back chain and the return address at sp + 4.
// Callers: 801953B8 (in 801953AC), 80195570 (in 8019555C), 8019579C and 80195878 (in
// 8019577C), 801B5648 (in 801B5624), 801D0D34 (in 801D0CFC), 801D0E94 (in 801D0E54).
// Time: 4 before OSGetTime, 20 before __div2i (mulhwu and mullw count 5, mulli 3), 6
// after.
void Milliseconds_80197220(void) {
    uint32_t sp = g_gpr(1);
    g_charge(4);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(1, frame);
    g_call(OS_GET_TIME_800C5978);
    g_charge(20);
    uint32_t hi = g_gpr(3), lo = g_gpr(4);
    uint32_t clock = g_read32(BUS_CLOCK_800000F8);
    uint32_t r7 = (uint32_t)(((uint64_t)lo * 1000u) >> 32);
    g_set_gpr(8, 1000);
    g_set_gpr(7, r7);
    g_set_gpr(5, 0);
    g_set_gpr(6, clock >> 2);
    g_set_gpr(4, lo * 1000u);
    g_set_gpr(3, r7 + hi * 1000u);
    g_call(DIV2I_8001E62C);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(4));
}

// 80198CF0 (): a static initialiser, run once at start-up (no direct caller): 8019BCCC
// (803B5854, 805DBF28, 0xC, 1, 803B594C, 0, 0), which fills the record at 803B5854
// from its arguments and returns it, then __register_global_object (it, 8019BC90,
// 803B5848): a global object whose destructor is 8019BC90, by the shape of the call.
// r3 as the last callee leaves it. Frame 0x10: the back chain and the return address at
// sp + 4. Time: 13, 5 before the calls, 5 after.
void StaticInit_80198CF0(void) {
    uint32_t sp = g_gpr(1);
    g_charge(13);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(7, 0x803B594Cu);
    g_set_gpr(3, 0x803B5854u);
    g_set_gpr(4, 0x805DBF28u);
    g_set_gpr(5, 0xC);
    g_set_gpr(6, 1);
    g_set_gpr(8, 0);
    g_set_gpr(9, 0);
    g_set_gpr(1, frame);
    g_call(INIT_8019BCCC);
    g_charge(5);
    g_set_gpr(4, 0x8019BC90u);
    g_set_gpr(5, 0x803B5848u);
    g_call(REGISTER_GLOBAL_8001DF18);
    g_set_gpr(1, sp);
    g_charge(5);
}
