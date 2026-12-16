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
// the binary (tools/blocks.py --callers). Stack frames and saved registers are not
// reproduced, except the temporary whose address goes to a callee (80193214, 8019631C):
// it sits at the original's address in the original's frame, and r1 is set to that frame
// for the calls.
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

// (p, ...) -> callee (p, ...) with every argument register as it came, its result
// returned as it comes. Time: `before` before the call, `after` after.
static void pass_through(uint32_t callee, unsigned before, unsigned after) {
    g_charge(before);
    g_call(callee);
    g_charge(after);
}

// 80192670 (p, q) -> p: CopyWordVia80192C7C_80192CA8 (p, q). Callers: 801924E8, 801925C0,
// 801936D8, 80193724, 80193794, 80193880. Time: 6 before the call, 6 after.
void CopyWordVia80192CA8_80192670(void) {
    pass_through(COPY_WORD_VIA_80192C7C_80192CA8, 6, 6);
}

// 801929A4 (p) -> the word at p, through ReadWord_80192C7C. Callers: 8019297C, 80192ADC,
// 80192AF0, 80193078, 80194124. Time: 4 before the call, 5 after.
void ReadWordVia80192C7C_801929A4(void) { pass_through(READ_WORD_80192C7C, 4, 5); }

// 80195928 (p, q) -> p: StoreWordReadAt_801962E0 (p, q), the word at q stored at p.
// Caller: 80195854. Time: 6 before the call, 6 after.
void StoreWordVia801962E0_80195928(void) { pass_through(STORE_WORD_READ_AT_801962E0, 6, 6); }

// 80192BA0 (p, q) -> where = ReturnSecondArg_801861D4 (4, p), which is p; if that is not
// null, the word at q is stored at it. Returns where. (A one-word object built in place
// at p as a copy of the one at q, by the shape: the 4 reads as the object's size.) The
// original also stores its frame address in its own frame, below the caller's stack
// pointer; that is not reproduced. Caller: 80192B8C. Time: 10 before the call, then 2,
// 3 for the store, 9 at the end: 21 or 24.
void ConstructCopyInPlace_80192BA0(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(10);
    g_set_gpr(3, 4);
    g_set_gpr(4, p);
    g_call(RETURN_SECOND_ARG_801861D4);
    uint32_t where = g_gpr(3);
    if (where != 0) {
        g_charge(14);
        g_write32(where, g_read32(q));
    } else {
        g_charge(11);
    }
}

// 80192DF4 (tree, key) -> the lower bound of key in an ordered tree: node = the word at
// ReadWordPlus4_80192E7C (tree), the root; result = ReadWord_80192C7C (tree), the header.
// While node is not the end node 80238FC8: if WordBelowUnsigned_801933A4 (tree + 0xD,
// node + 0x10 from AddressPlus10_80192C50, key), that is, if node's key is below key,
// node = the word at node + 8 (its right child), else result = node and node = the word
// at node + 0 (its left child). Which child is which is a reading of the shape. Caller:
// 80192DD0. Time: 17 before the first call, 3 before the second, 4 after it, then 12 for
// each node visited and 2 for the last test, 17 at the end.
void TreeLowerBound_80192DF4(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    g_charge(17);
    g_call(READ_WORD_PLUS_4_80192E7C);
    uint32_t node = g_read32(g_gpr(3));
    g_charge(3);
    g_set_gpr(3, tree);
    g_call(READ_WORD_80192C7C);
    uint32_t result = g_gpr(3);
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
    }
    g_charge(17);
    G_RETURN(result);
}

// 8019314C (unused, q) -> q: Nothing_80193170 is called with r3 = q, and q is left in r3
// (declared INT so that the test compares it). Callers: 80193110, 801931D0. Time: 5
// before the call, 5 after.
void NothingReturnSecond_8019314C(void) {
    g_charge(5);
    g_set_gpr(3, G_ARG(1));
    g_call(NOTHING_80193170);
    g_charge(5);
}

// (p, it) -> p, a postfix step: the word at it is copied (copy) into a temporary at
// frame + 8 of the original's 0x20-byte frame, the iterator at it is stepped (step, with
// r3 = it), then the temporary is copied to p (copy (p, frame + 8)), whose result
// returns as it comes. r4 stays as the first copy left it for the step, as in the
// original. Time: 9 before the first call, 2 before the second, 3 before the third, 7
// after.
static void postfix_step(uint32_t copy, uint32_t step) {
    uint32_t p = G_ARG(0), it = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    g_set_gpr(1, frame);
    g_charge(9);
    g_set_gpr(3, frame + 8);
    g_call(copy);
    g_charge(2);
    g_set_gpr(3, it);
    g_call(step);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 8);
    g_call(copy);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80193214 (p, it) -> p: postfix step through CopyWordReturnP_80192738 and
// ChainStepReturnSelf_80193264. Callers: 801925B4, 80192FFC, 801931A8, 80193718.
void PostfixStep_80193214(void) {
    postfix_step(COPY_WORD_RETURN_P_80192738, CHAIN_STEP_RETURN_SELF_80193264);
}

// 8019631C (p, it) -> p: postfix step through CopyWordReturnP_80195A1C and
// StepReturnSelf_8019636C. Callers: 80195848, 801960A0, 80196274.
void PostfixStep_8019631C(void) {
    postfix_step(COPY_WORD_RETURN_P_80195A1C, STEP_RETURN_SELF_8019636C);
}

// 801932B8 (p, q) -> p: CopyWord_80187858 (p, q), the word at q to p. Callers: 80192578,
// 801936A4, 801936CC. Time: 6 before the call, 7 after.
void CopyWordReturnP_801932B8(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    g_call(COPY_WORD_80187858);
    g_charge(7);
    G_RETURN(p);
}

// 80195694 (unused, a, b) -> 1 if a's key is below b's, unsigned, else 0. The key is the
// word at +4 (ReadField4_80196604); when a's and b's are equal, the word at +0
// (ReadWord_801965FC) decides. Each pair is read b first, then a, and the first pair is
// read twice (the original calls the readers again rather than keep the values). Callers:
// 80195ABC, 80195BB4, 80195D80. Time: 10, 3, 2 to the test; then 2, 3 and 5 on the +4
// path, 2, 3 and 4 on the +0 path; 8 at the end.
void KeyPairBelow_80195694(void) {
    uint32_t a = G_ARG(1), b = G_ARG(2);
    g_charge(10);
    g_set_gpr(3, b);
    g_call(READ_FIELD4_80196604);
    uint32_t kb = g_gpr(3);
    g_charge(3);
    g_set_gpr(3, a);
    g_call(READ_FIELD4_80196604);
    uint32_t ka = g_gpr(3);
    g_charge(2);
    uint32_t reader = READ_FIELD4_80196604;
    unsigned last = 5;
    if (ka == kb) {
        reader = READ_WORD_801965FC;
        last = 4;
    }
    g_charge(2);
    g_set_gpr(3, b);
    g_call(reader);
    kb = g_gpr(3);
    g_charge(3);
    g_set_gpr(3, a);
    g_call(reader);
    ka = g_gpr(3);
    g_charge(last + 8);
    G_RETURN(kb > ka ? 1 : 0);
}
