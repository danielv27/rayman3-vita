// Round 14 batch m: five functions on sorted trees whose nodes have the word at +0 to
// the left, +4 up, +8 to the right and the value from +0x10 on, the end node being
// 80238FC8 (the same layout as in calls_r11k.c). By their shape these are a sorted
// container's insert, erase of a range, erase of a key and find (a red-black map, a
// guess from the code: 801DBE24 is called with the new node after it is linked, as a
// rebalance would be). The small accessors they call (80195F94, 80195F9C, 80195F68,
// 80195C88, 80195E38 and others) are not native and not read here beyond what their
// use shows. Which container each function serves is not known.
//
// Time, frames and calls as in calls_r14m.c: each block's own charge before the call
// that ends it; the original's frame built around the calls (back chain, return
// address, saved registers, r1 lowered), the callee-saved registers holding during each
// call what the original has in them, and the temporaries in the frame left to the
// callees that fill them (their addresses passed as the original passes them). Every
// call names its site (g_call_from): most callees here are called from several places
// or in a loop.
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRCMP_80018504 = 0x80018504,       // (a, b) -> <0, 0, >0 (strcmp, by what it does)
    EQUAL_8018764C = 0x8018764C,        // (&iterator, &iterator) -> byte, by its use
    CALL_80187598 = 0x80187598,
    EQUAL_80187678 = 0x80187678,        // (&iterator, &iterator) -> byte, by its use
    LESS_8018FD28 = 0x8018FD28,         // (_, a, b) -> 1 when strcmp (a, b) < 0, else 0
    LESS_80195694 = 0x80195694,         // (compare, key a, key b) -> byte, by its use
    KEY_80195900 = 0x80195900,          // (&temporary, value) -> key, by its use
    RESULT_801959D8 = 0x801959D8,       // (out, &iterator, &flag byte)
    ITERATOR_80195A1C = 0x80195A1C,     // (&out, iterator)
    ITERATOR_80195C10 = 0x80195C10,
    DECREMENT_80195C18 = 0x80195C18,
    BEGIN_80195C48 = 0x80195C48,        // (&out, tree)
    LEFTMOST_80195C88 = 0x80195C88,     // (tree) -> &word, by its use
    ITERATOR_80195CA8 = 0x80195CA8,     // (&out, node)
    INSERT_80195CD8 = 0x80195CD8,       // (out, tree, x, y, value) (in this batch)
    RIGHTMOST_80195E38 = 0x80195E38,    // (tree) -> &word, by its use
    CONSTRUCT_80195E5C = 0x80195E5C,    // (tree, at, value)
    NEW_NODE_80195F14 = 0x80195F14,     // (tree, y, 0) -> node
    NODE_KEY_80195F68 = 0x80195F68,     // (node) -> key, by its use
    HEADER_80195F94 = 0x80195F94,       // (tree) -> its header (end) node, by its use
    ROOT_80195F9C = 0x80195F9C,         // (tree) -> &root, by its use
    DESTROY_80196168 = 0x80196168,      // (tree, node): a subtree's nodes, by its use
    ERASE_80196240 = 0x80196240,
    SIZE_801962D8 = 0x801962D8,
    END_801962E0 = 0x801962E0,
    NEXT_8019631C = 0x8019631C,
    HEADER_80197C10 = 0x80197C10,
    ERASE_80198668 = 0x80198668,
    LESS_801988BC = 0x801988BC,
    NODE_KEY_801988D8 = 0x801988D8,
    ROOT_801988E0 = 0x801988E0,
    NODE_VALUE_8019B964 = 0x8019B964,
    HEADER_8019B96C = 0x8019B96C,
    ROOT_8019BA58 = 0x8019BA58,
    CALL_8019BC30 = 0x8019BC30,         // (the found node's word +0x14); calls through
                                        // a pointer (g_call_check.py: pointer)
    REBALANCE_801DBE24 = 0x801DBE24,    // (tree, x, y, node)

    TREE_END = 0x80238FC8,              // the end node
    HI_80240000 = 0x80240000,           // the `lis` half of TREE_END, left in a register
};

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

// 80195CD8 (out, tree, x, y, v): links a new node for v under y. node = 80195F14 (tree,
// y, 0); its words +0 and +8 = 80238FC8; 80195E5C (tree, node + 0x10, v); the count at
// tree + 8 goes up by one. The node goes to y's left (y +0 = node) when y is the header
// (80195F94 (tree)), or x is not the end node, or 80195694 (tree + 0xD, the key of v
// (80195900 (frame + 8, v)), the key of y (80195F68 (y))) is not 0; then, when y is the
// header, the root (80195F9C) and the word 80195E38 gives are set to node, else the
// word 80195C88 gives when it held y. Otherwise to y's right (y +8 = node), and the word
// 80195E38 gives is set to node when it held y. Then 801DBE24 (tree, x, y, node) and
// 80195CA8 (out, node). r3 as 80195CA8 leaves it (INT). Frame 0x30, r25-r31 saved by
// stmw at +0x14; r25 = v, r26 = node, r27 = y's key (on that path only), r28 = out,
// r29 = tree, r30 = x, r31 = y; a temporary at frame + 8 that 80195900 fills. Callers:
// 80195B00, 80195B6C, 80195BD4 (in 80195A50). Time: 23, 9, 5, 2 (4; 2, 4, 4, 2); to
// the left 3, 2 and 2, 3, 2, or 2, 3 (and 2, 2); to the right 3, 3 (and 2, 1); 5, 3, 16.
void TreeInsertNode_80195CD8(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), x = G_ARG(2), y = G_ARG(3), v = G_ARG(4);
    g_charge(23);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(25, frame + 0x14);
    g_set_gpr(30, x);
    g_set_gpr(29, tree);
    g_set_gpr(31, y);
    g_set_gpr(28, out);
    g_set_gpr(25, v);
    g_set_gpr(3, tree);
    g_set_gpr(4, y);
    g_set_gpr(5, 0);
    g_call_from(NEW_NODE_80195F14, 0x80195D08);
    g_charge(9);
    uint32_t node = g_gpr(3);
    g_set_gpr(26, node);
    g_set_gpr(3, tree);
    g_write32(node, TREE_END);
    g_set_gpr(5, v);
    g_set_gpr(4, node + 0x10);
    g_write32(node + 8, TREE_END);
    g_call_from(CONSTRUCT_80195E5C, 0x80195D2C);
    g_charge(5);
    uint32_t count = g_read32(tree + 8);
    g_set_gpr(3, tree);
    g_write32(tree + 8, count + 1);
    g_call_from(HEADER_80195F94, 0x80195D40);
    g_charge(2);
    int left = 1;
    if (y != g_gpr(3)) {
        g_charge(4);
        g_set_gpr(3, HI_80240000);
        if (x == TREE_END) {
            g_charge(2);
            g_set_gpr(3, y);
            g_call_from(NODE_KEY_80195F68, 0x80195D60);
            g_charge(4);
            g_set_gpr(27, g_gpr(3));
            g_set_gpr(4, v);
            g_set_gpr(3, frame + 8);
            g_call_from(KEY_80195900, 0x80195D70);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, g_gpr(27));
            g_set_gpr(3, tree + 0xD);
            g_call_from(LESS_80195694, 0x80195D80);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) left = 0;
        }
    }
    if (left) {
        g_charge(3);
        g_write32(y, node);
        g_set_gpr(3, tree);
        g_call_from(HEADER_80195F94, 0x80195D94);
        g_charge(2);
        if (y == g_gpr(3)) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(ROOT_80195F9C, 0x80195DA4);
            g_charge(3);
            g_write32(g_gpr(3), node);
            g_set_gpr(3, tree);
            g_call_from(RIGHTMOST_80195E38, 0x80195DB0);
            g_charge(2);
            g_write32(g_gpr(3), node);
        } else {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(LEFTMOST_80195C88, 0x80195DC0);
            g_charge(3);
            if (y == g_read32(g_gpr(3))) {
                g_charge(2);
                g_set_gpr(3, tree);
                g_call_from(LEFTMOST_80195C88, 0x80195DD4);
                g_charge(2);
                g_write32(g_gpr(3), node);
            }
        }
    } else {
        g_charge(3);
        g_write32(y + 8, node);
        g_set_gpr(3, tree);
        g_call_from(RIGHTMOST_80195E38, 0x80195DE8);
        g_charge(3);
        if (y == g_read32(g_gpr(3))) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(RIGHTMOST_80195E38, 0x80195DFC);
            g_charge(1);
            g_write32(g_gpr(3), node);
        }
    }
    g_charge(5);
    g_set_gpr(3, tree);
    g_set_gpr(4, x);
    g_set_gpr(5, y);
    g_set_gpr(6, node);
    g_call_from(REBALANCE_801DBE24, 0x80195E14);
    g_charge(3);
    g_set_gpr(3, out);
    g_set_gpr(4, node);
    g_call_from(ITERATOR_80195CA8, 0x80195E20);
    g_charge(16);
    load_regs_from(25, frame + 0x14);
    g_set_gpr(1, sp);
}

// 80195A50 (out, tree, v): insert v. Walks down from the root (80195F9C (tree)) to the
// end node, y the last node passed, going left when 80195694 (tree + 0xD, the key of v
// (80195900 (frame + 0xC, v)), the node's key (80195F68)) is not 0, else right. When the
// byte at tree + 4 is not 0 the node is always inserted: 80195CD8 (frame + 0x20, tree,
// x, y, v), 801959D8 (out, frame + 0x20, 805D7CD0). Otherwise an iterator at y
// (80195CA8, 80195A1C into frame + 0x24) is stepped back (80195C18) when the last
// compare went left and it is not the first (80195C48 into frame + 0x18, 80187678), and
// the node is inserted when the key it then names is less than v's, giving 801959D8
// (out, ..., 805D7CD1 or 805D7CD2); else 801959D8 (out, frame + 0x24, 805D7CD3) for the
// key already there. That is a unique-key insert with a "was inserted" byte, by its
// shape (a guess). r3 as 801959D8 leaves it (INT). Frame 0x50, r25-r31 saved by stmw at
// +0x34; r27 = out, r28 = tree, r29 = v, r31 the node walked, r30 = y, r25 the last
// compare (1 before any; the node's key first during the two calls of each pass), r26 =
// 80238FC8 and later v's key; temporaries at frame + 8 to
// + 0x24 that the callees fill. Caller: 801958CC (in 801958B4), the only direct one.
// Time: 19, 3, 5; a pass 2 + 3, 4, 4, 3, then 2 left or 1 right; 2 at the end of the
// walk; 3; then as the paths below; 16 at the end.
void TreeInsertUnique_80195A50(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), v = G_ARG(2);
    g_charge(19);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_regs_from(25, frame + 0x34);
    g_set_gpr(28, tree);
    g_set_gpr(27, out);
    g_set_gpr(29, v);
    g_set_gpr(3, tree);
    g_call_from(ROOT_80195F9C, 0x80195A70);
    g_charge(3);
    uint32_t n = g_read32(g_gpr(3));
    g_set_gpr(31, n);
    g_set_gpr(3, tree);
    g_call_from(HEADER_80195F94, 0x80195A7C);
    g_charge(5);
    uint32_t y = g_gpr(3);
    g_set_gpr(4, HI_80240000);
    g_set_gpr(30, y);
    uint32_t less = 1;
    g_set_gpr(25, less);
    g_set_gpr(26, TREE_END);
    for (;;) {
        g_charge(2);
        if (n == TREE_END) break;
        g_charge(3);
        y = n;
        g_set_gpr(30, y);
        g_set_gpr(3, n);
        g_call_from(NODE_KEY_80195F68, 0x80195A9C);
        g_charge(4);
        uint32_t node_key = g_gpr(3);
        g_set_gpr(25, node_key);
        g_set_gpr(4, v);
        g_set_gpr(3, frame + 0xC);
        g_call_from(KEY_80195900, 0x80195AAC);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, node_key);
        g_set_gpr(3, tree + 0xD);
        g_call_from(LESS_80195694, 0x80195ABC);
        g_charge(3);
        less = g_gpr(3);
        g_set_gpr(25, less);
        if ((less & 0xFF) != 0) {
            g_charge(2);
            n = g_read32(n);
        } else {
            g_charge(1);
            n = g_read32(n + 8);
        }
        g_set_gpr(31, n);
    }
    g_charge(3);
    if (g_read8(tree + 4) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, n);
        g_set_gpr(6, y);
        g_set_gpr(7, v);
        g_set_gpr(3, frame + 0x20);
        g_call_from(INSERT_80195CD8, 0x80195B00);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x20);
        g_set_gpr(5, 0x805D7CD0);
        g_call_from(RESULT_801959D8, 0x80195B10);
        g_charge(1);
    } else {
        g_charge(3);
        g_set_gpr(4, y);
        g_set_gpr(3, frame + 0x1C);
        g_call_from(ITERATOR_80195CA8, 0x80195B20);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, frame + 0x24);
        g_call_from(ITERATOR_80195A1C, 0x80195B2C);
        g_charge(2);
        int done = 0;
        if ((less & 0xFF) != 0) {
            g_charge(3);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0x18);
            g_call_from(BEGIN_80195C48, 0x80195B40);
            g_charge(3);
            g_set_gpr(3, frame + 0x24);
            g_set_gpr(4, frame + 0x18);
            g_call_from(EQUAL_80187678, 0x80195B4C);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(6);
                g_set_gpr(4, tree);
                g_set_gpr(5, n);
                g_set_gpr(6, y);
                g_set_gpr(7, v);
                g_set_gpr(3, frame + 0x14);
                g_call_from(INSERT_80195CD8, 0x80195B6C);
                g_charge(4);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 0x14);
                g_set_gpr(5, 0x805D7CD1);
                g_call_from(RESULT_801959D8, 0x80195B7C);
                g_charge(1);
                done = 1;
            } else {
                g_charge(2);
                g_set_gpr(3, frame + 0x24);
                g_call_from(DECREMENT_80195C18, 0x80195B88);
            }
        }
        if (!done) {
            g_charge(3);
            g_set_gpr(4, v);
            g_set_gpr(3, frame + 8);
            g_call_from(KEY_80195900, 0x80195B94);
            g_charge(3);
            uint32_t key = g_gpr(3);
            g_set_gpr(26, key);
            g_set_gpr(3, frame + 0x24);
            g_call_from(ITERATOR_80195C10, 0x80195BA0);
            g_charge(1);
            g_call_from(NODE_KEY_80195F68, 0x80195BA4);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, key);
            g_set_gpr(3, tree + 0xD);
            g_call_from(LESS_80195694, 0x80195BB4);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(6);
                g_set_gpr(4, tree);
                g_set_gpr(5, n);
                g_set_gpr(6, y);
                g_set_gpr(7, v);
                g_set_gpr(3, frame + 0x10);
                g_call_from(INSERT_80195CD8, 0x80195BD4);
                g_charge(4);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 0x10);
                g_set_gpr(5, 0x805D7CD2);
                g_call_from(RESULT_801959D8, 0x80195BE4);
                g_charge(1);
            } else {
                g_charge(4);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 0x24);
                g_set_gpr(5, 0x805D7CD3);
                g_call_from(RESULT_801959D8, 0x80195BF8);
            }
        }
    }
    g_charge(16);
    load_regs_from(25, frame + 0x34);
    g_set_gpr(1, sp);
}

// 80196014 (out, tree, first, last): erase [first, last). When the tree is not empty
// (801962D8 (tree) not 0) and first is its begin (80195C48 into frame + 0x14, then
// 8018764C) and last its end (801962E0 into frame + 0x10, 8018764C), it is cleared
// whole: 80196168 (tree, root) destroys the nodes, the word 80187598 (tree) gives =
// 80238FC8, the count at tree + 8 = 0, the words 80195C88 and 80195E38 give = the header
// (80195F94), and 80195C48 (out, tree). Otherwise, while 8018764C (first, last) is not
// 0: 8019631C (frame + 8, first, 0) (a copy taken, first stepped on, by its use) and
// 80196240 (frame + 0xC, tree, frame + 8) (that node erased); then 80195A1C (out,
// first). The meaning of 8018764C's result (equal or not equal) is taken from the
// branches only. r3 as the last callee leaves it (INT). Frame 0x30, r28-r31 saved at
// +0x20 to +0x2C; r28 = out, r29 = tree, r30 = first, r31 = last (later 80238FC8 and
// the header). Callers: 80195FFC (in 80195FC0), 80196468 (in 80196420). Time: 13, 2;
// 3, 3, 2; 3, 3, 2, 1; a pass 3, 2 + 4, 4; then 3, 1; or the clear: 2, 4, 4, 5, 3, 3,
// 3, 4; 9 at the end.
void TreeEraseRange_80196014(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), first = G_ARG(2), last = G_ARG(3);
    g_charge(13);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, last);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, first);
    save_reg(29, frame + 0x24);
    g_set_gpr(29, tree);
    save_reg(28, frame + 0x20);
    g_set_gpr(28, out);
    g_set_gpr(3, tree);
    g_call_from(SIZE_801962D8, 0x80196044);
    g_charge(2);
    int clear = 0;
    if (g_gpr(3) != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0x14);
        g_call_from(BEGIN_80195C48, 0x80196058);
        g_charge(3);
        g_set_gpr(3, first);
        g_set_gpr(4, frame + 0x14);
        g_call_from(EQUAL_8018764C, 0x80196064);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            g_charge(3);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0x10);
            g_call_from(END_801962E0, 0x80196078);
            g_charge(3);
            g_set_gpr(3, last);
            g_set_gpr(4, frame + 0x10);
            g_call_from(EQUAL_8018764C, 0x80196084);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0)
                clear = 1;
            else
                g_charge(1);
        }
    }
    if (!clear) {
        for (;;) {
            g_charge(3);
            g_set_gpr(3, first);
            g_set_gpr(4, last);
            g_call_from(EQUAL_8018764C, 0x801960BC);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) break;
            g_charge(4);
            g_set_gpr(4, first);
            g_set_gpr(3, frame + 8);
            g_set_gpr(5, 0);
            g_call_from(NEXT_8019631C, 0x801960A0);
            g_charge(4);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0xC);
            g_set_gpr(5, frame + 8);
            g_call_from(ERASE_80196240, 0x801960B0);
        }
        g_charge(3);
        g_set_gpr(3, out);
        g_set_gpr(4, first);
        g_call_from(ITERATOR_80195A1C, 0x801960D0);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, tree);
        g_call_from(ROOT_80195F9C, 0x801960DC);
        g_charge(4);
        uint32_t root_at = g_gpr(3);
        g_set_gpr(3, tree);
        g_set_gpr(4, g_read32(root_at));
        g_call_from(DESTROY_80196168, 0x801960EC);
        g_charge(4);
        g_set_gpr(4, HI_80240000);
        g_set_gpr(3, tree);
        g_set_gpr(31, TREE_END);
        g_call_from(CALL_80187598, 0x801960FC);
        g_charge(5);
        g_write32(g_gpr(3), TREE_END);
        g_set_gpr(3, tree);
        g_write32(tree + 8, 0);
        g_call_from(HEADER_80195F94, 0x80196110);
        g_charge(3);
        uint32_t h = g_gpr(3);
        g_set_gpr(31, h);
        g_set_gpr(3, tree);
        g_call_from(LEFTMOST_80195C88, 0x8019611C);
        g_charge(3);
        g_write32(g_gpr(3), h);
        g_set_gpr(3, tree);
        g_call_from(HEADER_80195F94, 0x80196128);
        g_charge(3);
        h = g_gpr(3);
        g_set_gpr(31, h);
        g_set_gpr(3, tree);
        g_call_from(RIGHTMOST_80195E38, 0x80196134);
        g_charge(4);
        g_write32(g_gpr(3), h);
        g_set_gpr(3, out);
        g_set_gpr(4, tree);
        g_call_from(BEGIN_80195C48, 0x80196144);
    }
    g_charge(9);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    load_reg(28, frame + 0x20);
    g_set_gpr(1, sp);
}

// 80198558 (p, key) -> 1 when the tree at p + 4 holds key and it was erased, else 0.
// The key goes to a temporary at frame + 8. A lower bound: from the root (801988E0
// (p + 4)) down, y = the header (80197C10 (p + 4)) or the last node passed on a left
// turn, right when 801988BC (p + 0x11, the node's key (801988D8), frame + 8) is not 0,
// else left. y goes to frame + 0xC; the result names the end (the header word at p + 4,
// read once and written to frame + 0x10) when y is it or key is below y's word +0x10
// (unsigned), else y; when that word is the header word at p + 4 (read again) the result
// is 0, else 80198668 (p + 4, frame + 8) and 1. Called through a pointer (no direct
// caller). Frame 0x30, r28-r31 saved at +0x20 to +0x2C; r31 = p, r28 the node walked,
// r29 = y, r30 = 80238FC8. Time: 11, 3, 4; a pass 2 + 2, 4, 2, 2; 2 at the end of the
// walk; 7 (4 (and 1)); 2; 3 or 1; 4; 2, or 3 + 1; 9 at the end.
void TreeEraseKey_80198558(void) {
    uint32_t p = G_ARG(0), key = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, p);
    g_set_gpr(3, p + 4);
    save_reg(30, frame + 0x28);
    save_reg(29, frame + 0x24);
    save_reg(28, frame + 0x20);
    g_write32(frame + 8, key);
    g_call_from(ROOT_801988E0, 0x80198580);
    g_charge(3);
    uint32_t n = g_read32(g_gpr(3));
    g_set_gpr(28, n);
    g_set_gpr(3, p + 4);
    g_call_from(HEADER_80197C10, 0x8019858C);
    g_charge(4);
    uint32_t y = g_gpr(3);
    g_set_gpr(4, HI_80240000);
    g_set_gpr(29, y);
    g_set_gpr(30, TREE_END);
    for (;;) {
        g_charge(2);
        if (n == TREE_END) break;
        g_charge(2);
        g_set_gpr(3, n);
        g_call_from(NODE_KEY_801988D8, 0x801985A4);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, p + 0x11);
        g_set_gpr(5, frame + 8);
        g_call_from(LESS_801988BC, 0x801985B4);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            n = g_read32(n + 8);
        } else {
            g_charge(2);
            y = n;
            g_set_gpr(29, y);
            n = g_read32(n);
        }
        g_set_gpr(28, n);
    }
    g_charge(7);
    g_write32(frame + 0xC, y);
    uint32_t to_end = 1;
    g_set_gpr(4, 1);
    uint32_t header = g_read32(p + 4);
    g_set_gpr(5, header);
    if (header != y) {
        g_charge(4);
        uint32_t k = g_read32(frame + 8);
        uint32_t node_key = g_read32(y + 0x10);
        g_set_gpr(3, k);
        if (!(k < node_key)) {
            g_charge(1);
            to_end = 0;
            g_set_gpr(4, 0);
        }
    }
    g_charge(2);
    uint32_t at;
    if (to_end) {
        g_charge(3);
        g_write32(frame + 0x10, header);
        at = frame + 0x10;
    } else {
        g_charge(1);
        at = frame + 0xC;
    }
    g_charge(4);
    uint32_t found = g_read32(at);
    if (found == g_read32(p + 4)) {
        g_charge(2);
        G_RETURN(0);
    } else {
        g_charge(3);
        g_set_gpr(3, p + 4);
        g_set_gpr(4, frame + 8);
        g_call_from(ERASE_80198668, 0x80198640);
        g_charge(1);
        G_RETURN(1);
    }
    g_charge(9);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    load_reg(28, frame + 0x20);
    g_set_gpr(1, sp);
}

// 8019BA64 (p, key) -> 8019BC30 (the found node's word +0x14), or 0: finds the string
// key in the tree at p (nodes' keys are string addresses, compared with 8018FD28 (p +
// 0x24, the node's key (the word at 8019B964 (node)), key) on the way down and with
// strcmp at the end). y = the header (8019B96C (p)) or the last node passed on a left
// turn goes to frame + 8; the result names the end (the word at p, written to frame +
// 0xC) when y is that word or strcmp (key, y's key at +0x10) < 0, else y; 0 when it is
// the end or its word +0x14 is 0. r3 as the last instruction or 8019BC30 leaves it
// (INT). Frame 0x30, r27-r31 saved by stmw at +0x1C; r31 = p, r27 = key, r28 the node
// walked then the "to the end" flag, r29 = y, r30 = 80238FC8. Callers: 2 direct ones.
// Time: 17, 3, 4; a pass 2 + 2, 4, 2, 2; 2 at the end of the walk; 7 (3, 2 (and 1)); 2;
// 4 or 1; 4; 2 + 2 when the end, else 1 + 2 and (2 or 1); 16 at the end.
void TreeFindString_8019BA64(void) {
    uint32_t p = G_ARG(0), key = G_ARG(1);
    g_charge(17);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(27, frame + 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(27, key);
    g_call_from(ROOT_8019BA58, 0x8019BA7C);
    g_charge(3);
    uint32_t n = g_read32(g_gpr(3));
    g_set_gpr(28, n);
    g_set_gpr(3, p);
    g_call_from(HEADER_8019B96C, 0x8019BA88);
    g_charge(4);
    uint32_t y = g_gpr(3);
    g_set_gpr(4, HI_80240000);
    g_set_gpr(29, y);
    g_set_gpr(30, TREE_END);
    for (;;) {
        g_charge(2);
        if (n == TREE_END) break;
        g_charge(2);
        g_set_gpr(3, n);
        g_call_from(NODE_VALUE_8019B964, 0x8019BAA0);
        g_charge(4);
        g_set_gpr(4, g_read32(g_gpr(3)));
        g_set_gpr(5, key);
        g_set_gpr(3, p + 0x24);
        g_call_from(LESS_8018FD28, 0x8019BAB0);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            n = g_read32(n + 8);
        } else {
            g_charge(2);
            y = n;
            g_set_gpr(29, y);
            n = g_read32(n);
        }
        g_set_gpr(28, n);
    }
    g_charge(7);
    g_write32(frame + 8, y);
    uint32_t to_end = 1;
    g_set_gpr(28, 1);
    if (g_read32(p) != y) {
        g_charge(3);
        g_set_gpr(4, g_read32(y + 0x10));
        g_set_gpr(3, key);
        g_call_from(STRCMP_80018504, 0x8019BAF8);
        g_charge(2);
        if ((int32_t)g_gpr(3) >= 0) {
            g_charge(1);
            to_end = 0;
            g_set_gpr(28, 0);
        }
    }
    g_charge(2);
    uint32_t at;
    if (to_end) {
        g_charge(4);
        g_write32(frame + 0xC, g_read32(p));
        at = frame + 0xC;
    } else {
        g_charge(1);
        at = frame + 8;
    }
    g_charge(4);
    uint32_t found = g_read32(at);
    uint32_t value;
    if (found == g_read32(p)) {
        g_charge(2);
        value = 0;
    } else {
        g_charge(1);
        value = g_read32(found + 0x14);
    }
    g_charge(2);
    if (value == 0) {
        g_charge(2);
        G_RETURN(0);
    } else {
        g_charge(1);
        g_set_gpr(3, value);
        g_call_from(CALL_8019BC30, 0x8019BB50);
    }
    g_charge(16);
    load_regs_from(27, frame + 0x1C);
    g_set_gpr(1, sp);
}
