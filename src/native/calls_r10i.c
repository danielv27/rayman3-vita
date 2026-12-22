// Functions of 801859FC-8018B800 that call other game functions: two walks that call a
// recompiled test on every element of a list or a tree and combine the answers, a walk
// that calls a recompiled update on every element of a tree, one step of a tree
// iterator, two in-place constructions of a pair, and small wrappers that read through
// one helper and store through another. What the records are is not known unless a
// comment says so; "tree" and "iterator" are guesses from the shape of the code (the
// node 80238FC8 that ends a chain, as an ordered tree's nil node).
//
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; a block with a `bl` is charged before
// the call and the callee passes its own time. Each function builds the original's stack
// frame (since round 12; docs/NATIVE.md, "The stack frame"): back chain, return address,
// saved registers in their slots, r1 at the frame and the saved registers holding the
// original's values during the calls; temporaries whose address goes to a callee sit at
// the original's addresses in it.
// Each callee gets the argument registers the original sets and the others as they
// stand (as the previous callee left them, where the original sets nothing between).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    RETURN_SECOND_ARG_801861D4 = 0x801861D4,      // native: (unused, value) -> value
    TEST_801861DC = 0x801861DC,                   // recompiled: (record) -> a byte
    NOTHING_RETURN_SELF_80187520 = 0x80187520,    // native: (p) -> p
    READ_WORD_PLUS10_80187340 = 0x80187340,       // native: (p) -> (word at p) + 0x10
    WORDS_DIFFER_8018764C = 0x8018764C,           // native: (a, b) -> words at a, b differ
    TOP_OF_CHAIN_80187744 = 0x80187744,           // native: (node) -> node ending the chain
    READ_WORD_C_80187764 = 0x80187764,            // native: (p) -> word at p + 0xC
    RETURN_SECOND_ARG_801877F4 = 0x801877F4,      // native: (unused, value) -> value
    COPY_WORD_FWD_801877FC = 0x801877FC,          // native
    COPY_WORD_RETURN_DST_80187828 = 0x80187828,   // native: (dst, src) -> dst
    STORE_DEREF_FWD_801878E0 = 0x801878E0,        // native
    COPY_PAIR_801879A8 = 0x801879A8,              // native: (dst, src), two words
    UPDATE_80187BC0 = 0x80187BC0,                 // recompiled: (record)
    COPY_WORD_THEN_STEP_80186CD0 = 0x80186CD0,    // native: (dst, it, 0)
    COPY_WORD_THEN_STEP_80188B98 = 0x80188B98,    // native: (dst, it, 0)
    READ_WORD_80188EE4 = 0x80188EE4,              // native: (p) -> word at p
    READ_WORD_VIA_80188EE4_80189064 = 0x80189064, // native: (p) -> word at p
    STORE_WORD_RETURN_P_801892F0 = 0x801892F0,    // native: (p, value) -> p
    READ_WORD_80189484 = 0x80189484,              // native: (p) -> word at p
    READ_WORD_VIA_80189484_80189604 = 0x80189604, // native: (p) -> word at p
    STORE_WORD_RETURN_P_80189890 = 0x80189890,    // native: (p, value) -> p
    READ_WORD_80189C4C = 0x80189C4C,              // native: (p) -> word at p
    READ_WORD_VIA_80189C4C_80189DCC = 0x80189DCC, // native: (p) -> word at p
    COPY_VIA_STORE_80189F34 = 0x80189F34,         // native: (p, q) -> p, word at q to p
    CHAIN_STEP_RETURN_SELF_8018A058 = 0x8018A058, // native: (p) -> p, node at p moved on
    STORE_WORD_RETURN_SELF_8018A0CC = 0x8018A0CC, // native: (p, value) -> p
    READ_WORD_PLUS10_8018A278 = 0x8018A278,       // native: (p) -> (word at p) + 0x10
    NOTHING_RETURN_SELF_8018A484 = 0x8018A484,    // native: (p) -> p
    COPY_WORD_FWD_8018AAE4 = 0x8018AAE4,          // native
    COPY_WORD_RETURN_SELF_8018AB10 = 0x8018AB10,  // native: (dst, src) -> dst
    STORE_DEREF_FWD_8018ABC0 = 0x8018ABC0,        // native
    COPY_WORD_PAIR_8018B160 = 0x8018B160,         // native: (dst, src), two words
    COPY_WORD_8018B7C0 = 0x8018B7C0,              // native: (p, q), word at q to p
    READ_WORD8_8018B828 = 0x8018B828,             // native: (p) -> word at p + 8
    TEST_80190F24 = 0x80190F24,                   // recompiled: (record, flag) -> a byte
    STORE_F2_F1_F3_8019E6B4 = 0x8019E6B4,         // native: (p, f1, f2, f3)
    CHAIN_END_80238FC8 = 0x80238FC8,              // .data: the node that ends a chain
    VEC3_805D6D38 = 0x805D6D38,                   // .sdata (r13 - 0x8248): three singles
    TEN_805DBEC8 = 0x805DBEC8,                    // .sdata2 (r2 - 0x5B18): 10.0
    HUNDRED_805DBECC = 0x805DBECC,                // .sdata2 (r2 - 0x5B14): 100.0
    MINUS_HUNDRED_805DBED0 = 0x805DBED0,          // .sdata2 (r2 - 0x5B10): -100.0
};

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

// The original's stack frame (docs/NATIVE.md, "The stack frame"), as open_frame and
// close_frame in calls_r11k.c.
typedef struct {
    uint32_t sp;        // the caller's r1
    uint32_t frame;     // sp - size
    int first;          // first saved register (r14-r31), 32 when none
    uint32_t saved[18]; // their values on entry
} Frame;

// stwu r1, -size(r1); the return address at sp + 4; registers first..31 saved at
// frame + at, upwards; r1 = the frame.
static void open_frame(Frame *f, uint32_t size, int first, uint32_t at) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->first = first;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int r = first; r < 32; r++) {
        f->saved[r - first] = g_gpr(r);
        g_write32(f->frame + at + 4 * (uint32_t)(r - first), f->saved[r - first]);
    }
    g_set_gpr(1, f->frame);
}

// The saved registers and r1 back as they came.
static void close_frame(const Frame *f) {
    for (int r = f->first; r < 32; r++) g_set_gpr(r, f->saved[r - f->first]);
    g_set_gpr(1, f->sp);
}

// 801859FC (p) -> 1 if Test_80190F24 (node, 0) gives a non-zero low byte for any node of
// the list whose first node is the word at p + 0xC (linked through the word at +0 of
// each node, read after the call), else 0; every node is tested, also after a hit. r3
// and r4 are set for each call, nothing else. Caller: 80187BE0 (in 80187BC0, itself
// called by 801885C4 in 80188580 below). Time: 9, then for each node 4 before the call;
// after it 2, and 1 for a non-zero result, else 2 and 1 more when an earlier node hit;
// then 2; 2 for each test of the node (the last finds 0); 9.
// Frame 0x20 as the original's: r29 to r31 saved at +0x14 to +0x1C; during each call
// r29 = the node, r30 = the answer so far, r31 = 0.
// 80190F24 can switch threads (tools/g_call_check.py); such calls are run once.
void ListAnyTest80190F24_801859FC(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x20, 29, 0x14);
    uint32_t any = 0;
    g_set_gpr(30, 0);
    uint32_t node = g_read32(p + 0xC);
    g_set_gpr(29, node);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(4);
        g_set_gpr(3, node);
        g_set_gpr(31, 0);
        g_set_gpr(4, 0);
        g_call(TEST_80190F24);
        g_charge(2);
        uint32_t hit = 0;
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(1);
            hit = 1;
        } else {
            g_charge(2);
            if ((any & 0xFF) != 0) {
                g_charge(1);
                hit = 1;
            }
        }
        g_charge(2);
        any = hit;
        g_set_gpr(31, hit);
        g_set_gpr(30, any);
        node = g_read32(node);
        g_set_gpr(29, node);
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(any);
}

// 80186628 (container) -> 1 if Test_801861DC gives a non-zero low byte for every element
// of the container, else 0 (an empty one gives 1); every element is tested, also after a
// miss. The walk is the generic iterator code the game has many copies of: it = begin
// (two helpers and a copy into a temporary), end (a copy into another temporary), and
// while the two differ, the record is the word at ((the word at it) + 0x10) + 4, and the
// iterator is moved on by CopyWordThenStep (old value into a third temporary, unused).
// The temporaries are at 8, 0xC, 0x10 and 0x14 in the original's 0x30-byte frame, and
// the calls are made with r1 lowered to it. Caller: 8018F618 (in 8018F5E8).
// Time: 9, 4, 3 and 1 before the loop; each test of the iterator 3 + 3 before its two
// calls and 2 after; for each element 2 before the first call, 3 before the test; 2
// after it, then 2 more when it is not zero and 1 more when every earlier one was; 5
// before the step; 9 at the end.
// Frame 0x30 as the original's: r29 to r31 saved at +0x24 to +0x2C; r29 = container
// from the first call on, r30 = 1 from the second (then the answer so far), r31 = 0 for
// the test and its result after it (the caller's r31 until the first test).
// 801861DC calls through a pointer (tools/g_call_check.py); a thread switch there cannot
// be ruled out, and such calls are run once.
void TreeAllTest801861DC_80186628(void) {
    uint32_t container = G_ARG(0);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x30, 29, 0x24);
    uint32_t frame = f.frame;
    uint32_t end = frame + 8, old = frame + 0xC, first = frame + 0x10, it = frame + 0x14;
    g_set_gpr(29, container);
    g_set_gpr(3, it);
    g_call(NOTHING_RETURN_SELF_80187520);
    g_charge(4);
    g_set_gpr(4, container);
    g_set_gpr(3, first);
    uint32_t all = 1;
    g_set_gpr(30, all);
    g_call(STORE_DEREF_FWD_801878E0);
    g_charge(3);
    g_set_gpr(3, it);
    g_set_gpr(4, first);
    g_call(COPY_WORD_RETURN_DST_80187828);
    g_charge(1);
    for (;;) {
        g_charge(3);
        g_set_gpr(4, container);
        g_set_gpr(3, end);
        g_call(COPY_WORD_FWD_801877FC);
        g_charge(3);
        g_set_gpr(3, it);
        g_set_gpr(4, end);
        g_call(WORDS_DIFFER_8018764C);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0)
            break;
        g_charge(2);
        g_set_gpr(3, it);
        g_call(READ_WORD_PLUS10_80187340);
        g_charge(3);
        g_set_gpr(3, g_read32(g_gpr(3) + 4));
        g_set_gpr(31, 0);
        g_call(TEST_801861DC);
        g_charge(2);
        uint32_t hit = 0;
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            if ((all & 0xFF) != 0) {
                g_charge(1);
                hit = 1;
            }
        }
        all = hit;
        g_set_gpr(31, hit);
        g_set_gpr(30, all);
        g_charge(5);
        g_set_gpr(3, old);
        g_set_gpr(4, it);
        g_set_gpr(5, 0);
        g_call(COPY_WORD_THEN_STEP_80186CD0);
    }
    close_frame(&f);
    g_charge(9);
    G_RETURN(all);
}

// 80188580 (container): calls Update_80187BC0 on every element of the container, the
// record being the word at ((the word at it) + 0x10) + 4; the walk as in 80186628 above,
// with the other container type's helpers. Temporaries at 8, 0xC, 0x10 and 0x14 in the
// original's 0x20-byte frame, the calls made with r1 lowered to it. r3 is left as the
// last WordsDiffer leaves it (0 in its low byte); the caller (8018F63C in 8018F5E8)
// calls on without reading it, and the function is INT so the test compares it.
// Time: 7, 3, 3 and 1 before the loop; each test of the iterator 3 + 3 before its two
// calls and 2 after; for each element 2 before the first call, 2 before the update and
// 4 before the step; 6 at the end.
// Frame 0x20 as the original's: r31 saved at +0x1C and = container during the calls.
// 80187BC0 can switch threads (tools/g_call_check.py); such calls are run once.
void TreeForEachUpdate80187BC0_80188580(void) {
    uint32_t container = G_ARG(0);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x20, 31, 0x1C);
    uint32_t frame = f.frame;
    uint32_t end = frame + 8, old = frame + 0xC, first = frame + 0x10, it = frame + 0x14;
    g_set_gpr(31, container);
    g_set_gpr(3, it);
    g_call(NOTHING_RETURN_SELF_8018A484);
    g_charge(3);
    g_set_gpr(4, container);
    g_set_gpr(3, first);
    g_call(STORE_DEREF_FWD_8018ABC0);
    g_charge(3);
    g_set_gpr(3, it);
    g_set_gpr(4, first);
    g_call(COPY_WORD_RETURN_SELF_8018AB10);
    g_charge(1);
    for (;;) {
        g_charge(3);
        g_set_gpr(4, container);
        g_set_gpr(3, end);
        g_call(COPY_WORD_FWD_8018AAE4);
        g_charge(3);
        g_set_gpr(3, it);
        g_set_gpr(4, end);
        g_call(WORDS_DIFFER_8018764C);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0)
            break;
        g_charge(2);
        g_set_gpr(3, it);
        g_call(READ_WORD_PLUS10_8018A278);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3) + 4));
        g_call(UPDATE_80187BC0);
        g_charge(4);
        g_set_gpr(3, old);
        g_set_gpr(4, it);
        g_set_gpr(5, 0);
        g_call(COPY_WORD_THEN_STEP_80188B98);
    }
    close_frame(&f);
    g_charge(6);
}

// (place, src) -> the pair constructed at place: place is ReturnSecondArg_801861D4 (8,
// place), an in-place allocation of 8 bytes that returns its second argument; when it is
// not 0 the two words at src are copied to it (`copy`) and r3 is left as place (the
// copy leaves it); when it is 0 nothing more is done and 0 is returned. Time: 10
// before the first call, 2; 3 before the copy when place is not 0; 9.
// Frame 0x30 as the original's: r30 and r31 saved at +0x28 and +0x2C; r31 = the frame
// and r30 = src during the calls; before the copy the frame's own address is stored at
// +0x1C (a marker of the frame, perhaps for unwinding; a guess).
static void construct_pair(uint32_t copy) {
    uint32_t place = G_ARG(0), src = G_ARG(1);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x30, 30, 0x28);
    g_set_gpr(31, f.frame);
    g_set_gpr(30, src);
    g_set_gpr(4, place);
    g_set_gpr(3, 8);
    g_call(RETURN_SECOND_ARG_801861D4);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(3);
        g_write32(f.frame + 0x1C, f.frame);
        g_set_gpr(4, src);
        g_call(copy);
    }
    close_frame(&f);
    g_charge(9);
}

// 801872B8, with CopyPair_801879A8. Caller: 801872A4 (in 80187290).
void ConstructPairAt_801872B8(void) { construct_pair(COPY_PAIR_801879A8); }
// 8018A82C, with CopyWordPair_8018B160. Caller: 8018A818 (in 8018A804).
void ConstructPairAt_8018A82C(void) { construct_pair(COPY_WORD_PAIR_8018B160); }

// 80187314 (p) -> p + 0x10, through ReturnSecondArg_801877F4 (unused, p + 0x10), whose
// unused first argument is the address of a temporary at 8 in the original's 0x10-byte
// frame (passed as the original passes it; the callee neither reads nor writes it).
// r4 is left at p + 0x10. Callers: 80186F8C, 80187094 (in 80186F40), 801871B8 (in
// 80187130), 801873CC (in 80187364), 801874B0 (in 80187474). Time: 7, call, 5.
// Frame 0x10 as the original's: back chain and return address, no saved register.
void AddressPlus10_80187314(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, f.frame + 8);
    g_set_gpr(4, p + 0x10);
    g_call(RETURN_SECOND_ARG_801877F4);
    close_frame(&f);
    g_charge(5);
}

// 801876A0 (it): moves the node held in the word at it one step, as an ordered tree's
// iterator does (which direction is a guess; the words at +0, +4 and +8 of a node are
// read as two links and a parent, names not known). With node = the word at it:
// - if ReadWordC_80187764 (node), the word at node + 0xC, is 0, and the word at
//   (n4 + 4) is node, n4 being the word at node + 4: the word at it = the word at
//   node + 8, and r3 is left as n4;
// - else, if the word at node + 0 is not the chain's end 80238FC8: the word at it =
//   TopOfChain_80187744 (that word), called with r4 = node, and r3 is left as its result;
// - else, with q = the word at node + 4: while the word at it equals the word at q + 0,
//   the word at it = q and q = the word at (the word at it) + 4; then the word at it = q,
//   and r3 is left as the word at it read last.
// The word at it is read again where the original reads it. r3 is not read by any of
// the callers (each puts its own r31 in r3 after the call), so the function is VOID.
// Callers: 80187114, 8018A688, 8018C5B8, 8018DCD0, 80192948, 80193E40, 80195C2C.
// Time: 7 before the call, 2 after; first case 5 and 3; second 5 (when the call gave 0
// and the parent test failed) or nothing, then 6, 1 before the call, 2 after; third
// likewise 5 or nothing, then 6, 2, 4, 3 for each step, 1; 6 at the end on every path.
// Frame 0x10 as the original's: r31 saved at +0xC and = it during the calls.
void TreeIteratorStep_801876A0(void) {
    uint32_t it = G_ARG(0);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, it);
    g_set_gpr(3, g_read32(it));
    g_call(READ_WORD_C_80187764);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(5);
        uint32_t node = g_read32(it);
        uint32_t n4 = g_read32(node + 4);
        g_set_gpr(3, n4);
        if (g_read32(n4 + 4) == node) {
            g_charge(3);
            g_write32(it, g_read32(node + 8));
            close_frame(&f);
            g_charge(6);
            return;
        }
    }
    g_charge(6);
    uint32_t node = g_read32(it);
    uint32_t first = g_read32(node);
    g_set_gpr(3, first);
    if (first != CHAIN_END_80238FC8) {
        g_charge(1);
        g_set_gpr(4, node);
        g_call(TOP_OF_CHAIN_80187744);
        g_charge(2);
        g_write32(it, g_gpr(3));
        close_frame(&f);
        g_charge(6);
        return;
    }
    g_charge(2);
    uint32_t q = g_read32(node + 4);
    g_charge(4);
    uint32_t held = g_read32(it);
    while (held == g_read32(q)) {
        g_charge(3);
        g_write32(it, q);
        q = g_read32(g_read32(it) + 4);
        held = g_read32(it);
    }
    g_set_gpr(3, held);
    g_set_gpr(4, q);
    g_charge(1);
    g_write32(it, q);
    close_frame(&f);
    g_charge(6);
}

// (p, q) -> p: the word at p = read (q) through `store` (p, value), whose result, p, is
// returned as it comes. The reader is called with r3 = q and r4 = q as it came. The
// same shape as CopyWordViaHelpers_80186D58 in word_wrappers_r4e.c. Time: 7 before the
// first call, 3 before the second, 6 after.
// Frame 0x10 as the original's: r31 saved at +0xC and = p during the calls.
static void copy_word_via(uint32_t read, uint32_t store) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_set_gpr(3, q);
    g_call(read);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(store);
    close_frame(&f);
    g_charge(6);
}

// (p, q) -> p: the word at p = the word at (read (q)), stored through `store` (p,
// value), whose result, p, is returned as it comes. The reader is called with r3 = q
// and r4 = q as it came. The same shape as StoreDerefViaHelpers_80186DC4 in
// word_wrappers_r4e.c. Time: 7 before the first call, 4 before the second, 6 after.
// Frame 0x10 as the original's: r31 saved at +0xC and = p during the calls.
static void store_deref_via(uint32_t read, uint32_t store) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_set_gpr(3, q);
    g_call(read);
    g_charge(4);
    uint32_t at = g_gpr(3);
    g_set_gpr(3, p);
    g_set_gpr(4, g_read32(at));
    g_call(store);
    close_frame(&f);
    g_charge(6);
}

// 801892B4: ReadWord_80188EE4, StoreWordReturnP_801892F0. Callers: 80188E30 (in
// 80188E08), 80188F50 (in 80188EEC), 801C95B0 (in 801C9550).
void CopyWordViaHelpers_801892B4(void) {
    copy_word_via(READ_WORD_80188EE4, STORE_WORD_RETURN_P_801892F0);
}
// 80189320: ReadWordVia80188EE4_80189064, StoreWordReturnP_801892F0. Callers: 80188E3C
// (in 80188E08), 80188F30, 8018901C (in 80188EEC), 801C9590, 801C967C (in 801C9550).
void StoreDerefViaHelpers_80189320(void) {
    store_deref_via(READ_WORD_VIA_80188EE4_80189064, STORE_WORD_RETURN_P_801892F0);
}
// 80189854: ReadWord_80189484, StoreWordReturnP_80189890. Callers: 801893DC (in
// 801893B4), 801894F0 (in 8018948C), 801C9430 (in 801C93D0).
void CopyWordViaHelpers_80189854(void) {
    copy_word_via(READ_WORD_80189484, STORE_WORD_RETURN_P_80189890);
}
// 801898C0: ReadWordVia80189484_80189604, StoreWordReturnP_80189890. Callers: 801893E8
// (in 801893B4), 801894D0, 801895BC (in 8018948C), 801C9410, 801C94FC (in 801C93D0).
void StoreDerefViaHelpers_801898C0(void) {
    store_deref_via(READ_WORD_VIA_80189484_80189604, STORE_WORD_RETURN_P_80189890);
}
// 8018A0FC: ReadWordVia80189C4C_80189DCC, StoreWordReturnSelf_8018A0CC. Callers:
// 80189BB0 (in 80189B7C), 80189C98, 80189D84 (in 80189C54), 801939D4 (in 801939AC),
// 80193D5C (in 80193C6C), 801942A0 (in 8019428C).
void StoreDerefViaHelpers_8018A0FC(void) {
    store_deref_via(READ_WORD_VIA_80189C4C_80189DCC, STORE_WORD_RETURN_SELF_8018A0CC);
}

// 80189DA8 (p) -> (ReadWord_80189C4C (p), the word at p) + 8, the callee called with the
// registers as they came. Callers: 80189D74 (in 80189C54), 8018A204 (in 8018A1A0),
// 80193F34, 80193F6C, 80193F80 (in 80193E5C). Time: 4, call, 6. Frame 0x10 as the
// original's: back chain and return address, no saved register.
void ReadWordPlus8_80189DA8(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(READ_WORD_80189C4C);
    close_frame(&f);
    g_charge(6);
    G_RETURN(g_gpr(3) + 8);
}

// 8018A008 (p, q) -> p: the word at q is copied to a temporary (CopyViaStore_80189F34
// (temp, q)), q is stepped (ChainStepReturnSelf_8018A058 (q), with r4 as the copy left
// it), and the temporary is copied to p (CopyViaStore_80189F34 (p, temp)), whose result,
// p, is returned as it comes: a postfix increment. The temporary is at 8 in the
// original's 0x20-byte frame, the calls made with r1 lowered to it. The same code as
// copy_then_step in word_wrappers_r5c.c. Callers: 80189CE0 (in 80189C54), 80189F9C (in
// 80189F68), 80193498 (in 80193434), 80193748 (in 801935C4). Time: 9 before the first
// call, 2 before the second, 3 before the third, 7 after.
// Frame 0x20 as the original's: r30 and r31 saved at +0x18 and +0x1C; r31 = q and
// r30 = p during the calls.
void CopyWordThenStep_8018A008(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x20, 30, 0x18);
    uint32_t temp = f.frame + 8;
    g_set_gpr(31, q);
    g_set_gpr(30, p);
    g_set_gpr(3, temp);
    g_call(COPY_VIA_STORE_80189F34);
    g_charge(2);
    g_set_gpr(3, q);
    g_call(CHAIN_STEP_RETURN_SELF_8018A058);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, temp);
    g_call(COPY_VIA_STORE_80189F34);
    close_frame(&f);
    g_charge(7);
}

// 8018B030 (): the three singles at 805D6D38 = 100.0, 10.0, -100.0, through
// StoreF2F1F3_8019E6B4 (p, f1, f2, f3) with f1 = 10.0, f2 = 100.0 and f3 = -100.0 loaded
// from .sdata2 (805DBEC8, 805DBECC, 805DBED0). What the three values are is not known.
// No direct caller: reached through a pointer, once, at frame 0 (a static initialiser,
// by when it runs; a guess). Float registers: f1, f2 and f3 are left as loaded (lfs: both
// halves the single), the callee changing none; r3 is left at 805D6D38. Time: 9, call, 5.
// Frame 0x10 as the original's: back chain and return address, no saved register.
void InitVec3_805D6D38_8018B030(void) {
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, VEC3_805D6D38);
    g_set_fpr_single(1, load_single(TEN_805DBEC8));
    g_set_fpr_single(2, load_single(HUNDRED_805DBECC));
    g_set_fpr_single(3, load_single(MINUS_HUNDRED_805DBED0));
    g_call(STORE_F2_F1_F3_8019E6B4);
    close_frame(&f);
    g_charge(5);
}

// 8018B790 (p, q) -> p, after CopyWord_8018B7C0 (p, q) (the word at q to p) called with
// the registers as they came. Caller: 801884E4 (in 80188494). Time: 6, call, 7.
// Frame 0x10 as the original's: r31 saved at +0xC and = p during the call.
void CopyWordReturnSelf_8018B790(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(COPY_WORD_8018B7C0);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// 8018B800 (p) -> 1 if ReadWord8_8018B828 (p), the word at p + 8, is 0, else 0. Caller:
// 801884B8 (in 80188494). Time: 4, call, 7.
// Frame 0x10 as the original's: back chain and return address, no saved register.
void Word8IsZero_8018B800(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(READ_WORD8_8018B828);
    close_frame(&f);
    g_charge(7);
    G_RETURN(g_gpr(3) == 0 ? 1 : 0);
}
