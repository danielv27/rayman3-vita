// Wrappers of 80192670-8019631C around helpers that are already native: one-word
// accessors, a postfix step of a one-word iterator (twice), a lower bound in an ordered
// tree, a construct-in-place of a one-word object, and an unsigned compare of two keys.
// Like tree_wrappers_r6c.c and word_wrappers_r6d.c, with which they belong. That the
// one-word objects are iterators into a tree or list is the likeliest reading of the
// shape, a guess, not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each wrapper's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time. Callers named are every direct `bl` site in
// the binary (tools/blocks.py --callers). Each function builds the original's stack
// frame around its calls (since round 12; docs/NATIVE.md, "The stack frame"): the back
// chain, the return address at sp + 4, the saved registers in their slots and holding
// during the calls what the original has in them, temporaries at the original's
// address, r1 at the frame; r1 and the registers are put back before returning.
#include "guest/guest.h"
#include "native.h"

enum {
    RETURN_SECOND_ARG_801861D4 = 0x801861D4,        // (unused, value) -> value
    COPY_WORD_80187858 = 0x80187858,                // (p, q): the word at q to p
    COPY_WORD_RETURN_P_80192738 = 0x80192738,       // (p, q) -> p, the word at q to p
    ADDRESS_PLUS_10_80192C50 = 0x80192C50,          // (node) -> node + 0x10
    READ_WORD_80192C7C = 0x80192C7C,                // (p) -> the word at p
    COPY_WORD_VIA_80192C7C_80192CA8 = 0x80192CA8,   // (p, q) -> p, the word at q to p
    READ_WORD_PLUS_4_80192E7C = 0x80192E7C,         // (p) -> the word at p, plus 4
    NOTHING_80193170 = 0x80193170,                  // returns at once
    CHAIN_STEP_RETURN_SELF_80193264 = 0x80193264,   // (p) -> p, the node at p stepped on
    WORD_BELOW_UNSIGNED_801933A4 = 0x801933A4,      // (unused, a, b) -> word at a < word at b
    COPY_WORD_RETURN_P_80195A1C = 0x80195A1C,       // (p, q) -> p, the word at q to p
    STORE_WORD_READ_AT_801962E0 = 0x801962E0,       // (p, q) -> p, the word at q to p
    STEP_RETURN_SELF_8019636C = 0x8019636C,         // (p) -> p, the node at p stepped on
    READ_WORD_801965FC = 0x801965FC,                // (p) -> the word at p
    READ_FIELD4_80196604 = 0x80196604,              // (p) -> the word at p + 4

    TREE_END_80238FC8 = 0x80238FC8,  // the tree's end node (as in tree_wrappers_r6c.c)
};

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

// (p, ...) -> callee (p, ...) with every argument register as it came, its result
// returned as it comes. Time: `before` before the call, `after` after. Frame 0x10: the
// back chain and the return address, and with save_p r31 saved at +0xC and holding p
// during the call.
static void pass_through(uint32_t callee, unsigned before, unsigned after, bool save_p) {
    Frame f;
    g_charge(before);
    if (save_p) {
        open_frame(&f, 0x10, 31, 0xC);
        g_set_gpr(31, G_ARG(0));
    } else {
        open_frame(&f, 0x10, 32, 0);
    }
    g_call(callee);
    close_frame(&f);
    g_charge(after);
}

// 80192670 (p, q) -> p: CopyWordVia80192C7C_80192CA8 (p, q). Callers: 801924E8, 801925C0,
// 801936D8, 80193724, 80193794, 80193880. Time: 6 before the call, 6 after. Frame 0x10,
// r31 = p.
void CopyWordVia80192CA8_80192670(void) {
    pass_through(COPY_WORD_VIA_80192C7C_80192CA8, 6, 6, true);
}

// 801929A4 (p) -> the word at p, through ReadWord_80192C7C. Callers: 8019297C, 80192ADC,
// 80192AF0, 80193078, 80194124. Time: 4 before the call, 5 after. Frame 0x10.
void ReadWordVia80192C7C_801929A4(void) { pass_through(READ_WORD_80192C7C, 4, 5, false); }

// 80195928 (p, q) -> p: StoreWordReadAt_801962E0 (p, q), the word at q stored at p.
// Caller: 80195854. Time: 6 before the call, 6 after. Frame 0x10, r31 = p.
void StoreWordVia801962E0_80195928(void) { pass_through(STORE_WORD_READ_AT_801962E0, 6, 6, true); }

// 80192BA0 (p, q) -> where = ReturnSecondArg_801861D4 (4, p), which is p; if that is not
// null, the word at q is stored at it. Returns where. (A one-word object built in place
// at p as a copy of the one at q, by the shape: the 4 reads as the object's size.) The
// original also stores its frame address in its own frame (at +0x1C) when where is not
// null. Caller: 80192B8C. Time: 10 before the call, then 2, 3 for the store, 9 at the
// end: 21 or 24.
// Frame 0x30: r31 saved at +0x2C and r30 at +0x28, r31 = the frame and r30 = q during
// the call; the frame's own address at +0x1C (where not null), after q is read and
// before the store.
void ConstructCopyInPlace_80192BA0(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x30, 30, 0x28);
    g_set_gpr(31, f.frame);
    g_set_gpr(30, q);
    g_set_gpr(3, 4);
    g_set_gpr(4, p);
    g_call(RETURN_SECOND_ARG_801861D4);
    uint32_t where = g_gpr(3);
    if (where != 0) {
        g_charge(14);
        uint32_t word = g_read32(q);
        g_write32(f.frame + 0x1C, f.frame);
        g_write32(where, word);
    } else {
        g_charge(11);
    }
    close_frame(&f);
}

// 80192DF4 (tree, key) -> the lower bound of key in an ordered tree: node = the word at
// ReadWordPlus4_80192E7C (tree), the root; result = ReadWord_80192C7C (tree), the header.
// While node is not the end node 80238FC8: if WordBelowUnsigned_801933A4 (tree + 0xD,
// node + 0x10 from AddressPlus10_80192C50, key), that is, if node's key is below key,
// node = the word at node + 8 (its right child), else result = node and node = the word
// at node + 0 (its left child). Which child is which is a reading of the shape. Caller:
// 80192DD0. Time: 17 before the first call, 3 before the second, 4 after it, then 12 for
// each node visited and 2 for the last test, 17 at the end.
// Frame 0x20: r27-r31 saved at +0xC to +0x1C (stmw); during the calls r27 = tree,
// r28 = key, then r30 = node from the second call on, r29 = result and r31 = 80238FC8
// in the loop.
void TreeLowerBound_80192DF4(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    Frame f;
    open_frame(&f, 0x20, 27, 0xC);
    g_set_gpr(27, tree);
    g_set_gpr(28, key);
    g_charge(17);
    g_call(READ_WORD_PLUS_4_80192E7C);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(30, node);
    g_charge(3);
    g_set_gpr(3, tree);
    g_call(READ_WORD_80192C7C);
    uint32_t result = g_gpr(3);
    g_set_gpr(29, result);
    g_set_gpr(31, TREE_END_80238FC8);
    g_charge(4);
    for (;;) {
        g_charge(2);
        if (node == TREE_END_80238FC8)
            break;
        g_charge(2);
        g_set_gpr(3, node);
        g_call(ADDRESS_PLUS_10_80192C50);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, key);
        g_set_gpr(3, tree + 0xD);
        g_call(WORD_BELOW_UNSIGNED_801933A4);
        g_charge(4);
        if ((g_gpr(3) & 0xFF) != 0) {
            node = g_read32(node + 8);
        } else {
            result = node;
            node = g_read32(node);
        }
        g_set_gpr(29, result);
        g_set_gpr(30, node);
    }
    close_frame(&f);
    g_charge(17);
    G_RETURN(result);
}

// 8019314C (unused, q) -> q: Nothing_80193170 is called with r3 = q, and q is left in r3
// (declared INT so that the test compares it). Callers: 80193110, 801931D0. Time: 5
// before the call, 5 after. Frame 0x10: back chain and return address.
void NothingReturnSecond_8019314C(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(NOTHING_80193170);
    close_frame(&f);
    g_charge(5);
}

// (p, it) -> p, a postfix step: the word at it is copied (copy) into a temporary at
// frame + 8 of the original's 0x20-byte frame, the iterator at it is stepped (step, with
// r3 = it), then the temporary is copied to p (copy (p, frame + 8)), whose result
// returns as it comes. r4 stays as the first copy left it for the step, as in the
// original. Time: 9 before the first call, 2 before the second, 3 before the third, 7
// after. Frame 0x20: r31 saved at +0x1C and r30 at +0x18, r31 = it and r30 = p during
// the calls; the temporary at +8. copy is called from the function's address + 0x20 and
// + 0x34.
static void postfix_step(uint32_t self, uint32_t copy, uint32_t step) {
    uint32_t p = G_ARG(0), it = G_ARG(1);
    Frame f;
    open_frame(&f, 0x20, 30, 0x18);
    uint32_t frame = f.frame;
    g_set_gpr(31, it);
    g_set_gpr(30, p);
    g_charge(9);
    g_set_gpr(3, frame + 8);
    g_call_from(copy, self + 0x20);
    g_charge(2);
    g_set_gpr(3, it);
    g_call(step);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call_from(copy, self + 0x34);
    close_frame(&f);
    g_charge(7);
}

// 80193214 (p, it) -> p: postfix step through CopyWordReturnP_80192738 and
// ChainStepReturnSelf_80193264. Callers: 801925B4, 80192FFC, 801931A8, 80193718.
void PostfixStep_80193214(void) {
    postfix_step(0x80193214, COPY_WORD_RETURN_P_80192738, CHAIN_STEP_RETURN_SELF_80193264);
}

// 8019631C (p, it) -> p: postfix step through CopyWordReturnP_80195A1C and
// StepReturnSelf_8019636C. Callers: 80195848, 801960A0, 80196274.
void PostfixStep_8019631C(void) {
    postfix_step(0x8019631C, COPY_WORD_RETURN_P_80195A1C, STEP_RETURN_SELF_8019636C);
}

// 801932B8 (p, q) -> p: CopyWord_80187858 (p, q), the word at q to p. Callers: 80192578,
// 801936A4, 801936CC. Time: 6 before the call, 7 after. Frame 0x10: r31 saved at +0xC,
// r31 = p during the call.
void CopyWordReturnP_801932B8(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(COPY_WORD_80187858);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// 80195694 (unused, a, b) -> 1 if a's key is below b's, unsigned, else 0. The key is the
// word at +4 (ReadField4_80196604); when a's and b's are equal, the word at +0
// (ReadWord_801965FC) decides. Each pair is read b first, then a, and the first pair is
// read twice (the original calls the readers again rather than keep the values). Callers:
// 80195ABC, 80195BB4, 80195D80. Time: 10, 3, 2 to the test; then 2, 3 and 5 on the +4
// path, 2, 3 and 4 on the +0 path; 8 at the end.
// Frame 0x20: r29-r31 saved at +0x14 to +0x1C; r30 = b and r29 = a during the calls,
// r31 the last value read of b from the second call on; each call names its site (the
// second pair is 801956D4/E0 on the +4 path, 801956FC/80195708 on the +0 path).
void KeyPairBelow_80195694(void) {
    uint32_t a = G_ARG(1), b = G_ARG(2);
    Frame f;
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(30, b);
    g_set_gpr(29, a);
    g_charge(10);
    g_set_gpr(3, b);
    g_call_from(READ_FIELD4_80196604, 0x801956B8);
    uint32_t kb = g_gpr(3);
    g_set_gpr(31, kb);
    g_charge(3);
    g_set_gpr(3, a);
    g_call_from(READ_FIELD4_80196604, 0x801956C4);
    uint32_t ka = g_gpr(3);
    g_charge(2);
    uint32_t reader = READ_FIELD4_80196604;
    uint32_t site = 0x801956D4;
    unsigned last = 5;
    if (ka == kb) {
        reader = READ_WORD_801965FC;
        site = 0x801956FC;
        last = 4;
    }
    g_charge(2);
    g_set_gpr(3, b);
    g_call_from(reader, site);
    kb = g_gpr(3);
    g_set_gpr(31, kb);
    g_charge(3);
    g_set_gpr(3, a);
    g_call_from(reader, site + 0xC);
    ka = g_gpr(3);
    close_frame(&f);
    g_charge(last + 8);
    G_RETURN(kb > ka ? 1 : 0);
}
