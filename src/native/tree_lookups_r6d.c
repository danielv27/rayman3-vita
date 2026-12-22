// Lookups in the sorted binary trees of tree_helpers_r5e.c (nodes: +0 left, +4 parent,
// +8 right, the key from +0x10; the sentinel node 80238FC8 ends every branch), with the
// helpers of that file, all native. Reading the trees as map containers (a header node
// whose +0 is the leftmost node, a "find" and an in-order walk) is a guess from the
// shape of the code; what the keys and values stand for is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks, as the generated code charges them; the block with a call is charged before
// it, the callee passes its own time. `stmw`/`lmw` count 11. 801988EC and 8019A884
// build the original's stack frame (docs/NATIVE.md, "The stack frame"), described at
// each: back chain, return address, saved registers in their slots and holding the
// original's values during the calls, the words the original keeps in the frame (the
// key 801988EC passes by address; the node or header both choose through the frame);
// r1 at the frame during the calls. The calls are named by their sites (those in the
// walk are made more than once).
#include "guest/guest.h"
#include "native.h"

enum {
    SENTINEL = 0x80238FC8,
    WORD_LESS_801988BC = 0x801988BC,         // (unused, a, b) -> *a < *b, unsigned
    ADDRESS_PLUS_10_801988D8 = 0x801988D8,   // (node) -> node + 0x10
    READ_WORD_PLUS_4_801988E0 = 0x801988E0,  // (p) -> *p + 4
    READ_WORD_80197C10 = 0x80197C10,         // (p) -> *p
    PAIR_LESS_8019A020 = 0x8019A020,         // (unused, a, b) -> pair at a < pair at b
    ADDRESS_PLUS_10_8019A060 = 0x8019A060,   // (node) -> node + 0x10
    READ_WORD_8019A068 = 0x8019A068,         // (p) -> *p
    READ_WORD_PLUS_4_8019A070 = 0x8019A070,  // (p) -> *p + 4
};

// 801988EC (obj, key) -> the word at +0x14 of the node whose key (the word at +0x10)
// equals key, or 0 when there is none. The tree's header is the word at obj + 4; the
// root is the word at (header + 4) (ReadWordPlus4_801988E0 (obj + 4), then read), and
// the result starts as the header (ReadWord_80197C10 (obj + 4)). From the root: when
// WordLess_801988BC (obj + 0x11, node + 0x10, &key) says the node's key is below key,
// go right (+8); otherwise remember the node and go left (+0), until the sentinel. The
// remembered node is the answer unless it is the header (read again) or key is below
// its key (key read back from the frame); then the header is, and the header gives 0.
// The key lives at 8 in a 0x30-byte frame, whose address goes to WordLess. No direct
// caller (reached through a pointer).
//
// Time: 11 before the first call, 3 before the second, 4; per node: 2 for the sentinel
// test, 2 and 4 before the two calls, 2 for the branch and 2 for the step; 2 for the
// last sentinel test; then 7, and when the remembered node is not the header 4 and 1
// more when key is not below its key; then 2, 3 when the header is chosen or 1 when the
// node is, 4, 2 for 0 or 1 for the read, and 9.
// Frame 0x30: the back chain, the return address, r31-r28 saved at frame + 0x2C down to
// + 0x20, key at + 8. r31 = obj during all calls; r28 = the root from the second call
// on, then the node; r29 = the remembered node and r30 = the sentinel in the walk. After
// the walk the remembered node is written at + 0xC and, when the header is chosen, the
// header at + 0x10 (the result is read through one or the other).
void TreeFindValue_801988EC(void) {
    uint32_t obj = G_ARG(0), key = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x30, key_at = frame + 8;
    uint32_t saved[4];
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    for (int r = 31; r >= 28; r--) {
        saved[r - 28] = g_gpr(r);
        g_write32(frame + 0x20 + 4 * (uint32_t)(r - 28), saved[r - 28]);
    }
    g_set_gpr(31, obj);
    g_set_gpr(1, frame);
    g_charge(11);
    g_write32(key_at, key);
    g_set_gpr(3, obj + 4);
    g_call_from(READ_WORD_PLUS_4_801988E0, 0x80198914);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(28, node);
    g_charge(3);
    g_set_gpr(3, obj + 4);
    g_call_from(READ_WORD_80197C10, 0x80198920);
    uint32_t found = g_gpr(3);
    g_set_gpr(29, found);
    g_set_gpr(30, SENTINEL);
    g_charge(4);
    for (;;) {
        g_charge(2);
        if (node == SENTINEL)
            break;
        g_charge(2);
        g_set_gpr(28, node);
        g_set_gpr(29, found);
        g_set_gpr(3, node);
        g_call_from(ADDRESS_PLUS_10_801988D8, 0x80198938);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, obj + 0x11);
        g_set_gpr(5, key_at);
        g_call_from(WORD_LESS_801988BC, 0x80198948);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            node = g_read32(node + 8);
        } else {
            g_charge(2);
            found = node;
            node = g_read32(node + 0);
        }
    }
    for (int r = 28; r <= 31; r++)
        g_set_gpr(r, saved[r - 28]);
    g_set_gpr(1, sp);
    unsigned charge = 7;
    g_write32(frame + 0xC, found);
    uint32_t header = g_read32(obj + 4);
    bool use_header = true;
    if (found != header) {
        charge += 4;
        uint32_t k = g_read32(key_at);
        if (!(k < g_read32(found + 0x10))) {
            charge += 1;
            use_header = false;
        }
    }
    charge += 2;
    uint32_t r;
    if (use_header) {
        charge += 3;
        g_write32(frame + 0x10, header);
        r = header;
    } else {
        charge += 1;
        r = found;
    }
    charge += 4;
    uint32_t result;
    if (r == g_read32(obj + 4)) {
        charge += 2;
        result = 0;
    } else {
        charge += 1;
        result = g_read32(r + 0x14);
    }
    g_charge(charge + 9);
    G_RETURN(result);
}

// 8019A7C0 (obj, out, max) -> the number of nodes counted. Walks the tree whose header
// is the word at obj + 0x10 in order, from the header's +0 (the leftmost node) to the
// header (read again at every step). For each node, r = the word at node + 0x1C; when
// the signed word at r + 0 is above 0 and the word at r + 0xC is 0, the node counts:
// while fewer than max (unsigned) have counted before it, the words at r + 4 and r + 8
// are stored at out and out + 4; out moves on 8 bytes for every node that counts,
// stored or not. The step to the next node: with a right child (+8 not the sentinel),
// its leftmost descendant (down +0); otherwise up the parents (+4) while the node is
// its parent's right child, then the parent, unless the node's right is that parent
// (the step from the rightmost node to the header). Caller: 801924D4.
//
// Time: 6 to enter; per node 4, 3 more when the first word is above 0, 2 more when the
// word at +0xC is 0, 4 more when it is stored, 2 for the count; then 3 for the right
// test; down the right child 3 + 3 + 1 per further step down, then 2; up the parents
// 2 + 3 + 2 per further step up, then 3, and 1 more for the move to the parent; then 3
// for the end test; 3 for the last end test and 2 to return.
void TreeCollectPairs_8019A7C0(void) {
    uint32_t obj = G_ARG(0), out = G_ARG(1), max = G_ARG(2);
    uint32_t count = 0;
    unsigned charge = 6;
    uint32_t node = g_read32(g_read32(obj + 0x10));
    for (;;) {
        charge += 3;
        if (node == g_read32(obj + 0x10))
            break;
        charge += 4;
        uint32_t r = g_read32(node + 0x1C);
        if ((int32_t)g_read32(r + 0) > 0) {
            charge += 3;
            if (g_read32(r + 0xC) == 0) {
                charge += 2;
                if (count < max) {
                    charge += 4;
                    g_write32(out + 0, g_read32(r + 4));
                    g_write32(out + 4, g_read32(r + 8));
                }
                charge += 2;
                out += 8;
                count += 1;
            }
        }
        charge += 3;
        uint32_t right = g_read32(node + 8);
        if (right != SENTINEL) {
            charge += 3 + 3;
            uint32_t n = right;
            uint32_t left = g_read32(n + 0);
            while (left != SENTINEL) {
                charge += 1;
                n = left;
                left = g_read32(n + 0);
            }
            charge += 2;
            node = n;
        } else {
            charge += 2 + 3;
            uint32_t parent = g_read32(node + 4);
            while (node == g_read32(parent + 8)) {
                charge += 2;
                node = parent;
                parent = g_read32(parent + 4);
            }
            charge += 3;
            if (g_read32(node + 8) != parent) {
                charge += 1;
                node = parent;
            }
        }
    }
    g_charge(charge + 2);
    G_RETURN(count);
}

// 8019A884 (obj, key) -> the word at +0xC of the record that the word at +0x1C of the
// found node points to, or 0. key points to a pair of words. As 801988EC with the
// header at obj + 0x10: root through ReadWordPlus4_8019A070 (obj + 0x10) then read, the
// start through ReadWord_8019A068 (obj + 0x10), PairLess_8019A020 (obj + 0x1D, node +
// 0x10, key) as the compare. The remembered node is the answer unless it is the header
// (read once, after the walk) or the key pair is below the node's (first words
// compared, the second ones only when the first are equal, unsigned); then the header
// is, and the header (read again) gives 0. Callers: 80191884, 80192468, 80195764,
// 801A0D3C, 801B5EAC.
//
// Time: 18 before the first call, 3 before the second, 4; per node: 2 for the sentinel
// test, 2 and 4 before the two calls, 2 for the branch and 2 for the step; 2 for the
// last sentinel test; then 7, and when the remembered node is not the header 4 and 7
// when the first words are equal or 4 when they differ; then 2, 3 when the header is
// chosen or 1 when the node is, 4, 2 for 0 or 2 for the reads, and 16.
// Frame 0x30: the back chain, the return address, r27-r31 saved at frame + 0x1C (stmw).
// r31 = obj and r27 = key during all calls; r28 = the root from the second call on, then
// the node; r29 = the remembered node and r30 = the sentinel in the walk. After the walk
// the remembered node is written at + 8 and, when the header is chosen, the header at
// + 0xC (the result is read through one or the other).
void TreeFindPairValue_8019A884(void) {
    uint32_t obj = G_ARG(0), key = G_ARG(1);
    g_charge(18);
    uint32_t sp = g_gpr(1), frame = sp - 0x30;
    uint32_t saved[5];
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    for (int r = 27; r <= 31; r++) {
        saved[r - 27] = g_gpr(r);
        g_write32(frame + 0x1C + 4 * (uint32_t)(r - 27), saved[r - 27]);
    }
    g_set_gpr(31, obj);
    g_set_gpr(27, key);
    g_set_gpr(1, frame);
    g_set_gpr(3, obj + 0x10);
    g_call_from(READ_WORD_PLUS_4_8019A070, 0x8019A8A0);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(28, node);
    g_charge(3);
    g_set_gpr(3, obj + 0x10);
    g_call_from(READ_WORD_8019A068, 0x8019A8AC);
    uint32_t found = g_gpr(3);
    g_set_gpr(29, found);
    g_set_gpr(30, SENTINEL);
    g_charge(4);
    for (;;) {
        g_charge(2);
        if (node == SENTINEL)
            break;
        g_charge(2);
        g_set_gpr(28, node);
        g_set_gpr(29, found);
        g_set_gpr(3, node);
        g_call_from(ADDRESS_PLUS_10_8019A060, 0x8019A8C4);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, key);
        g_set_gpr(3, obj + 0x1D);
        g_call_from(PAIR_LESS_8019A020, 0x8019A8D4);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            node = g_read32(node + 8);
        } else {
            g_charge(2);
            found = node;
            node = g_read32(node + 0);
        }
    }
    for (int r = 27; r <= 31; r++)
        g_set_gpr(r, saved[r - 27]);
    g_set_gpr(1, sp);
    unsigned charge = 7;
    g_write32(frame + 8, found);
    uint32_t header = g_read32(obj + 0x10);
    bool use_header = true;
    if (found != header) {
        charge += 4;
        uint32_t n0 = g_read32(found + 0x10);
        uint32_t k0 = g_read32(key + 0);
        if (n0 == k0) {
            charge += 7;
            uint32_t k1 = g_read32(key + 4);
            uint32_t n1 = g_read32(found + 0x14);
            use_header = k1 < n1;
        } else {
            charge += 4;
            use_header = k0 < n0;
        }
    }
    charge += 2;
    uint32_t r;
    if (use_header) {
        charge += 3;
        g_write32(frame + 0xC, header);
        r = header;
    } else {
        charge += 1;
        r = found;
    }
    charge += 4;
    uint32_t result;
    if (r == g_read32(obj + 0x10)) {
        charge += 2;
        result = 0;
    } else {
        charge += 2;
        result = g_read32(g_read32(r + 0x1C) + 0xC);
    }
    g_charge(charge + 16);
    G_RETURN(result);
}
