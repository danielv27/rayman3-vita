// Three functions that call native functions: a list search through a field, a link
// after a fixed node, and a lookup in a tree that returns the value found.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Stack frames (and the saves of r30
// and r31) are not reproduced, except the temporaries of 801881B0, whose addresses go
// to its callees.
#include "guest/guest.h"
#include "native.h"

enum {
    LIST_FIND_VALUE_80137A8C = 0x80137A8C,          // (list, key, out) -> 0 or -1
    LINK_AFTER_801857E0 = 0x801857E0,               // (node, at): r3 left as node
    WORDS_DIFFER_8018764C = 0x8018764C,             // (a, b) -> 1 if the words differ
    READ_WORD_PLUS_10_8018A278 = 0x8018A278,        // (p) -> the word at p, plus 0x10
    NOTHING_RETURN_SELF_8018A484 = 0x8018A484,      // (p) -> p
    COPY_WORD_FWD_8018AAE4 = 0x8018AAE4,            // (p, q) -> p, the word at q copied
    COPY_WORD_RETURN_SELF_8018AB10 = 0x8018AB10,    // (dst, src) -> dst, a word copied
    CALL_TREE_FIND_8018AB40 = 0x8018AB40,           // (out, tree, key_ptr) -> out
    NODE_805D6BE4 = 0x805D6BE4,                     // a list node (.bss)
};

// 80138D04 (owner, key, out) -> 0 or -1: ListFindValue_80137A8C (the word at
// owner + 0x18, key, out) as it comes, r5 passed on untouched; -1 without a call when
// owner or key is null. Callers (all direct): 80138118, 801388E8, 80138B9C, 80138C08,
// 80138F40, 80138FE4, 801390D0. Time: 9 before the call and 6 after; 11 for a null
// owner, 13 for a null key.
void FindValueInList18_80138D04(void) {
    uint32_t owner = G_ARG(0), key = G_ARG(1);
    g_charge(5);
    if (owner != 0) {
        g_charge(2);
        if (key != 0) {
            g_charge(2);
            g_set_gpr(3, g_read32(owner + 0x18));
            g_call(LIST_FIND_VALUE_80137A8C);
            g_charge(6);
            return;
        }
    }
    g_charge(6);
    G_RETURN(0xFFFFFFFFu);
}

// 80185AD0 (node): LinkAfter7478_801857E0 (node, 805D6BE4): links node in after the
// fixed node at 805D6BE4. r3 comes back as the callee leaves it (node). Callers (all
// direct): 80185B34, 80187C08, 80190118. Time: 6 before the call, 5 after.
void LinkAfter805D6BE4_80185AD0(void) {
    g_charge(6);
    g_set_gpr(4, NODE_805D6BE4);
    g_call(LINK_AFTER_801857E0);
    g_charge(5);
}

// 801881B0 (tree, key) -> the value stored under key, or 0 when the tree has no such
// key. In the original's steps: key goes to a temporary; an iterator is made
// (NothingReturnSelf_8018A484, which does nothing); CallTreeFind_8018AB40 (found, tree,
// &key) looks key up; the result is copied to the iterator (CopyWordReturnSelf_8018AB10);
// CopyWordFwd_8018AAE4 (end, tree) takes the tree's end; when the two differ
// (WordsDiffer_8018764C, low byte of its result), the result is the word at
// ReadWordPlus10_8018A278 (iterator) + 4, the second word of the node's entry at +0x10.
// The shape is a keyed tree's find followed by "the entry's value, or null" (a
// std::map-like container is a guess; the tree's layout is the callees' business).
//
// The four temporaries are in the original's 0x20-byte stack frame, and their addresses
// go to the callees, so they are written where the original has them (the caller's r1
// - 0x20: key at +8, end at +0xC, found at +0x10, the iterator at +0x14), with r1 set to
// the frame for the calls and put back at the end. Each callee gets the argument
// registers the original sets and the others as they stand (the first is called with
// r4 still holding key).
// Callers (all direct): 8018ED24, 8018F2BC, 8018F354, 8018F414, 8018F838, 80190194.
// Time: 9, 5, 3, 3 and 3 before the five calls; then 2; when found, 2 before the sixth
// call and 1 after; 8 at the end.
void TreeFindValueOrNull_801881B0(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t key_temp = frame + 8, end = frame + 0xC, found = frame + 0x10, iterator = frame + 0x14;
    uint32_t result = 0;
    g_charge(9);
    g_set_gpr(1, frame);
    g_set_gpr(3, iterator);
    g_write32(key_temp, key);
    g_call(NOTHING_RETURN_SELF_8018A484);
    g_charge(5);
    g_set_gpr(4, tree);
    g_set_gpr(3, found);
    g_set_gpr(5, key_temp);
    g_call(CALL_TREE_FIND_8018AB40);
    g_charge(3);
    g_set_gpr(3, iterator);
    g_set_gpr(4, found);
    g_call(COPY_WORD_RETURN_SELF_8018AB10);
    g_charge(3);
    g_set_gpr(4, tree);
    g_set_gpr(3, end);
    g_call(COPY_WORD_FWD_8018AAE4);
    g_charge(3);
    g_set_gpr(3, iterator);
    g_set_gpr(4, end);
    g_call(WORDS_DIFFER_8018764C);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        g_set_gpr(3, iterator);
        g_call(READ_WORD_PLUS_10_8018A278);
        g_charge(1);
        result = g_read32(g_gpr(3) + 4);
    }
    g_charge(8);
    g_set_gpr(1, sp);
    G_RETURN(result);
}
