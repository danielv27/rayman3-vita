// Round 14 batch l: the sorted containers. The game has several copies of one container's
// code, one per element type (four of insert, two of the rest), each word for word the
// same but for the functions it calls and four bytes of .sbss it passes on; each copy is
// written out here in full, from one reference, so that tools/g_call_check.py can follow
// every call. The container: its word +0 is the header node, +4 a byte (duplicates
// allowed, by its use in insert), +8 the count, +0xC an allocator, +0xD the comparison
// object; a node's word +0 is its left child, +4 its parent, +8 its right child, the
// value from +0x10; the end node (a sentinel for every tree of this kind) is 80238FC8,
// and 80240000, the upper half of its address, is left in r4 where the original leaves
// it. That this is a red-black tree in the manner of std::map is a guess from the shapes
// (insert, erase of a range, a rebalance at 801DBE24), as in calls_r11k.c.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block that ends
// in a call is charged before the call; `mtlr` counts 2 and `lmw`/`stmw` 11. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds its original's stack frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves in its slot, r1 at the frame during the calls, each callee-saved
// register holding during a call what the original has in it there, the iterators the
// callees fill at the original's offsets; at the end the saved registers are loaded back
// from their slots and r1 is put back. Every call names its site (g_call_from).
#include "guest/guest.h"
#include "native.h"

enum { TREE_END = 0x80238FC8 };  // the end node of every tree here

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz back, as the epilogue does.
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

// 8018BC84 (tree, flag) -> tree: empties a sorted container (the tree layout of the
// file's header) and frees it when flag, as a signed halfword, is above 0; nothing
// when tree is 0. 8018C124 (frame + 8, tree) and 8018C190 (frame + 0xC, tree) make two
// iterators (by their code: the node at the tree's word +0, and the left-most node,
// the header's word +0); 8018BD5C (frame + 0x10, tree, frame + 0xC, frame + 8) erases
// that range; 8018BD54 (tree) -> the header, 8018BD2C (tree, header) (8018C9A0 (tree +
// 0xC, header, 1): frees the header node, by the shape), 8018BD24 (tree, 0) clears the
// word +0; the count at +8 = 0; 80010508 (tree) when flag > 0 (a delete, by its use).
// That this is a map's destructor is a guess from the shapes. Frame 0x20, r31 at +0x1C
// (= flag), r30 at +0x18 (= tree). Time: 8; not 0: 3, 3, 5, 2, 3, 3, 4, (2); 8.
// Callers: 8018B8F0 in 8018B8CC.
void Destroy_8018BC84(void) {
    uint32_t tree = G_ARG(0), flag = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, flag);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, tree);
    g_charge(8);
    if (tree != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 8);
        g_call_from(0x8018C124, 0x8018BCAC);
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0xC);
        g_call_from(0x8018C190, 0x8018BCB8);
        g_charge(5);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0x10);
        g_set_gpr(5, frame + 0xC);
        g_set_gpr(6, frame + 8);
        g_call_from(0x8018BD5C, 0x8018BCCC);
        g_charge(2);
        g_set_gpr(3, tree);
        g_call_from(0x8018BD54, 0x8018BCD4);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, tree);
        g_call_from(0x8018BD2C, 0x8018BCE0);
        g_charge(3);
        g_set_gpr(3, tree);
        g_set_gpr(4, 0);
        g_call_from(0x8018BD24, 0x8018BCEC);
        g_charge(4);
        g_set_gpr(3, 0);
        g_write32(tree + 8, 0);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x80010508, 0x8018BD04);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
    G_RETURN(tree);
}

// 80192EA0: the same code as Destroy_8018BC84, above, word for word, with its own call
// sites and these in place of the reference's: 8018BD24 -> 80192F40, 8018BD2C ->
// 80192F48, 8018BD54 -> 80192C7C, 8018BD5C -> 80192F70, 8018C124 -> 80192CA8, 8018C190
// -> 80192964. Same frame, registers, paths and time. Callers: 80193404 in 801933E0.
void Destroy_80192EA0(void) {
    uint32_t tree = G_ARG(0), flag = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, flag);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, tree);
    g_charge(8);
    if (tree != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 8);
        g_call_from(0x80192CA8, 0x80192EC8);
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0xC);
        g_call_from(0x80192964, 0x80192ED4);
        g_charge(5);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0x10);
        g_set_gpr(5, frame + 0xC);
        g_set_gpr(6, frame + 8);
        g_call_from(0x80192F70, 0x80192EE8);
        g_charge(2);
        g_set_gpr(3, tree);
        g_call_from(0x80192C7C, 0x80192EF0);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, tree);
        g_call_from(0x80192F48, 0x80192EFC);
        g_charge(3);
        g_set_gpr(3, tree);
        g_set_gpr(4, 0);
        g_call_from(0x80192F40, 0x80192F08);
        g_charge(4);
        g_set_gpr(3, 0);
        g_write32(tree + 8, 0);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x80010508, 0x80192F20);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
    G_RETURN(tree);
}

// 8018BD5C (out, tree, &first, &last): erases the nodes from first up to last. When
// the tree is not empty (8018C11C: its count, the word +8), first is the left-most
// node (8018C190 into frame + 0x14, compared by 8018764C, which gives 1 when two
// iterators differ) and last is the end (8018C124 into frame + 0x10), the whole tree
// is cleared at once: 8018BEF4 (tree, the root: the word at 8018BFA4's result) frees
// the nodes, the header's parent word (80187598 (tree): header + 4) = the end node
// 80238FC8, the count = 0, the header's left (8018BED4) and right (8018BEB0) words =
// the header (8018BD54), and 8018C190 (out, tree) gives the result. Otherwise the
// nodes are taken out one at a time: while 8018764C (first, last) says they differ,
// 8018C09C (frame + 8, first, 0) (a post-increment, by the shape) and 8018BFFC (frame
// + 0xC, tree, frame + 8) (erases that node), then 8018BFC8 (out, first). By the
// calls, std::map's erase (first, last), a guess. Frame 0x30, r31 at +0x2C (= last,
// then the end node and the header), r30 at +0x28 (= first), r29 at +0x24 (= tree),
// r28 at +0x20 (= out). r3 is left as the last callee leaves it. Time: 13, 2; not
// empty: 3, 3, 2, (3, 3, 2, (not the end: 1)); a test: 3, 2; a node: 4, 4; after the
// loop 3, 1; cleared: 2, 4, 4, 5, 3, 3, 3, 4; then 9.
// Callers: 8018BCCC in 8018BC84, 8018C348 in 8018C30C.
void EraseRange_8018BD5C(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), first = G_ARG(2), last = G_ARG(3);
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
    g_charge(13);
    g_call_from(0x8018C11C, 0x8018BD8C);
    g_charge(2);
    bool clear = false;
    if (g_gpr(3) != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0x14);
        g_call_from(0x8018C190, 0x8018BDA0);
        g_charge(3);
        g_set_gpr(3, first);
        g_set_gpr(4, frame + 0x14);
        g_call_from(0x8018764C, 0x8018BDAC);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            g_charge(3);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0x10);
            g_call_from(0x8018C124, 0x8018BDC0);
            g_charge(3);
            g_set_gpr(3, last);
            g_set_gpr(4, frame + 0x10);
            g_call_from(0x8018764C, 0x8018BDCC);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0)
                clear = true;
            else
                g_charge(1);
        }
    }
    if (!clear) {
        for (;;) {
            g_charge(3);
            g_set_gpr(3, first);
            g_set_gpr(4, last);
            g_call_from(0x8018764C, 0x8018BE04);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) break;
            g_charge(4);
            g_set_gpr(4, first);
            g_set_gpr(3, frame + 8);
            g_set_gpr(5, 0);
            g_call_from(0x8018C09C, 0x8018BDE8);
            g_charge(4);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0xC);
            g_set_gpr(5, frame + 8);
            g_call_from(0x8018BFFC, 0x8018BDF8);
        }
        g_charge(3);
        g_set_gpr(3, out);
        g_set_gpr(4, first);
        g_call_from(0x8018BFC8, 0x8018BE18);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, tree);
        g_call_from(0x8018BFA4, 0x8018BE24);
        g_charge(4);
        g_set_gpr(4, g_read32(g_gpr(3)));
        g_set_gpr(3, tree);
        g_call_from(0x8018BEF4, 0x8018BE34);
        g_charge(4);
        g_set_gpr(4, 0x80240000);
        g_set_gpr(3, tree);
        g_set_gpr(31, TREE_END);
        g_call_from(0x80187598, 0x8018BE44);
        g_charge(5);
        g_write32(g_gpr(3), TREE_END);
        g_write32(tree + 8, 0);
        g_set_gpr(3, tree);
        g_call_from(0x8018BD54, 0x8018BE58);
        g_charge(3);
        uint32_t header = g_gpr(3);
        g_set_gpr(31, header);
        g_set_gpr(3, tree);
        g_call_from(0x8018BED4, 0x8018BE64);
        g_charge(3);
        g_write32(g_gpr(3), header);
        g_set_gpr(3, tree);
        g_call_from(0x8018BD54, 0x8018BE70);
        g_charge(3);
        header = g_gpr(3);
        g_set_gpr(31, header);
        g_set_gpr(3, tree);
        g_call_from(0x8018BEB0, 0x8018BE7C);
        g_charge(4);
        g_write32(g_gpr(3), header);
        g_set_gpr(3, out);
        g_set_gpr(4, tree);
        g_call_from(0x8018C190, 0x8018BE8C);
    }
    g_charge(9);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    load_reg(28, frame + 0x20);
    g_set_gpr(1, sp);
}

// 80192F70: the same code as EraseRange_8018BD5C, above, word for word, with its own
// call sites and these in place of the reference's: 8018BD54 -> 80192C7C, 8018BEB0 ->
// 80192B54, 8018BED4 -> 801929A4, 8018BEF4 -> 801930C4, 8018BFA4 -> 80192C84, 8018BFC8
// -> 80192738, 8018BFFC -> 80193174, 8018C09C -> 80193214, 8018C11C -> 8019320C,
// 8018C124 -> 80192CA8, 8018C190 -> 80192964. Same frame, registers, paths and time.
// Callers: 80192EE8 in 80192EA0.
void EraseRange_80192F70(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), first = G_ARG(2), last = G_ARG(3);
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
    g_charge(13);
    g_call_from(0x8019320C, 0x80192FA0);
    g_charge(2);
    bool clear = false;
    if (g_gpr(3) != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0x14);
        g_call_from(0x80192964, 0x80192FB4);
        g_charge(3);
        g_set_gpr(3, first);
        g_set_gpr(4, frame + 0x14);
        g_call_from(0x8018764C, 0x80192FC0);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            g_charge(3);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0x10);
            g_call_from(0x80192CA8, 0x80192FD4);
            g_charge(3);
            g_set_gpr(3, last);
            g_set_gpr(4, frame + 0x10);
            g_call_from(0x8018764C, 0x80192FE0);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0)
                clear = true;
            else
                g_charge(1);
        }
    }
    if (!clear) {
        for (;;) {
            g_charge(3);
            g_set_gpr(3, first);
            g_set_gpr(4, last);
            g_call_from(0x8018764C, 0x80193018);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) break;
            g_charge(4);
            g_set_gpr(4, first);
            g_set_gpr(3, frame + 8);
            g_set_gpr(5, 0);
            g_call_from(0x80193214, 0x80192FFC);
            g_charge(4);
            g_set_gpr(4, tree);
            g_set_gpr(3, frame + 0xC);
            g_set_gpr(5, frame + 8);
            g_call_from(0x80193174, 0x8019300C);
        }
        g_charge(3);
        g_set_gpr(3, out);
        g_set_gpr(4, first);
        g_call_from(0x80192738, 0x8019302C);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, tree);
        g_call_from(0x80192C84, 0x80193038);
        g_charge(4);
        g_set_gpr(4, g_read32(g_gpr(3)));
        g_set_gpr(3, tree);
        g_call_from(0x801930C4, 0x80193048);
        g_charge(4);
        g_set_gpr(4, 0x80240000);
        g_set_gpr(3, tree);
        g_set_gpr(31, TREE_END);
        g_call_from(0x80187598, 0x80193058);
        g_charge(5);
        g_write32(g_gpr(3), TREE_END);
        g_write32(tree + 8, 0);
        g_set_gpr(3, tree);
        g_call_from(0x80192C7C, 0x8019306C);
        g_charge(3);
        uint32_t header = g_gpr(3);
        g_set_gpr(31, header);
        g_set_gpr(3, tree);
        g_call_from(0x801929A4, 0x80193078);
        g_charge(3);
        g_write32(g_gpr(3), header);
        g_set_gpr(3, tree);
        g_call_from(0x80192C7C, 0x80193084);
        g_charge(3);
        header = g_gpr(3);
        g_set_gpr(31, header);
        g_set_gpr(3, tree);
        g_call_from(0x80192B54, 0x80193090);
        g_charge(4);
        g_write32(g_gpr(3), header);
        g_set_gpr(3, out);
        g_set_gpr(4, tree);
        g_call_from(0x80192964, 0x801930A0);
    }
    g_charge(9);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    load_reg(28, frame + 0x20);
    g_set_gpr(1, sp);
}

// 8018C3E4 (out, tree, &value): inserts value unless its key is there already (by the
// calls, std::map's insert (value) -> (iterator, bool), a guess). Walks down from the
// root (the word at 8018BFA4's result) to the end node 80238FC8, y the last node
// passed (starting at the header, 8018BD54): for each node x, 801879BC (tree + 0xD,
// key of value, key of x) compares (keys through 8018C7B8 (x) and 8018CAE4 (frame +
// 0xC, &value), which give addresses), going to x's word +0 when it says yes (low byte
// not 0), else +8. Then: when the tree's byte +4 is set (duplicates allowed, by the
// shape), 8018C5D4 (frame + 0x20, tree, x, y, &value) inserts and 8018CC38 (out, frame +
// 0x20, 805D7C20) makes the result. Otherwise j = y (8018C160 (frame + 0x1C, y), copied
// to frame + 0x24 by 8018BFC8); when the last comparison said yes and j is the
// left-most node (8018C190 (frame + 0x18, tree), 80187678 (frame + 0x24, frame + 0x18)
// says equal), 8018C5D4 into frame + 0x14 and 8018CC38 (out, frame + 0x14, 805D7C21);
// else, after 8018C5A4 (frame + 0x24) (a step back) when it said yes, 801879BC (tree +
// 0xD, key of j (8018C094, 8018C7B8), key of value (8018CAE4 into frame + 8)) decides:
// yes, 8018C5D4 into frame + 0x10 and 8018CC38 (out, frame + 0x10, 805D7C22); no (the
// key is there), 8018CC38 (out, frame + 0x24, 805D7C23). The bytes at 805D7C20-23 are
// not read here (what they hold is not known). Frame 0x50, r25-r31 by stmw at +0x34:
// r25 = the comparison, r26 = the end node then j's key, r27 = out, r28 = tree, r29 =
// &value, r30 = y, r31 = x. r3 is left as the last callee leaves it. Time: 19, 3, 5; a
// test 2; a node: 3, 4, 4, 3, then 2 (yes) or 1; after: 3; byte set: 6, 4, 1; else 3,
// 3, 2, (yes: 3, 3, 2, (left-most: 6, 4, 1; else 2)), 3, 3, 1, 4, 2, (yes: 6, 4, 1; no:
// 4); then 16.
// Callers: 8018CAB0 in 8018CA98.
void InsertUnique_8018C3E4(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), valuep = G_ARG(2);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_regs_from(25, frame + 0x34);
    g_set_gpr(28, tree);
    g_set_gpr(27, out);
    g_set_gpr(29, valuep);
    g_set_gpr(3, tree);
    g_charge(19);
    g_call_from(0x8018BFA4, 0x8018C404);
    g_charge(3);
    uint32_t x = g_read32(g_gpr(3));
    g_set_gpr(31, x);
    g_set_gpr(3, tree);
    g_call_from(0x8018BD54, 0x8018C410);
    g_charge(5);
    g_set_gpr(4, 0x80240000);
    uint32_t y = g_gpr(3);
    g_set_gpr(30, y);
    uint32_t comp = 1;
    g_set_gpr(25, comp);
    g_set_gpr(26, TREE_END);
    for (;;) {
        g_charge(2);
        if (x == TREE_END) break;
        g_charge(3);
        y = x;
        g_set_gpr(30, y);
        g_set_gpr(3, x);
        g_call_from(0x8018C7B8, 0x8018C430);
        g_charge(4);
        comp = g_gpr(3);
        g_set_gpr(25, comp);
        g_set_gpr(4, valuep);
        g_set_gpr(3, frame + 0xC);
        g_call_from(0x8018CAE4, 0x8018C440);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, comp);
        g_set_gpr(3, tree + 0xD);
        g_call_from(0x801879BC, 0x8018C450);
        g_charge(3);
        comp = g_gpr(3);
        g_set_gpr(25, comp);
        if ((comp & 0xFF) != 0) {
            g_charge(2);
            x = g_read32(x);
        } else {
            g_charge(1);
            x = g_read32(x + 8);
        }
        g_set_gpr(31, x);
    }
    g_charge(3);
    if (g_read8(tree + 4) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, x);
        g_set_gpr(6, y);
        g_set_gpr(7, valuep);
        g_set_gpr(3, frame + 0x20);
        g_call_from(0x8018C5D4, 0x8018C494);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x20);
        g_set_gpr(5, 0x805D7C20);
        g_call_from(0x8018CC38, 0x8018C4A4);
        g_charge(1);
        goto done;
    }
    g_charge(3);
    g_set_gpr(4, y);
    g_set_gpr(3, frame + 0x1C);
    g_call_from(0x8018C160, 0x8018C4B4);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, frame + 0x24);
    g_call_from(0x8018BFC8, 0x8018C4C0);
    g_charge(2);
    if ((comp & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0x18);
        g_call_from(0x8018C190, 0x8018C4D4);
        g_charge(3);
        g_set_gpr(3, frame + 0x24);
        g_set_gpr(4, frame + 0x18);
        g_call_from(0x80187678, 0x8018C4E0);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(6);
            g_set_gpr(4, tree);
            g_set_gpr(5, x);
            g_set_gpr(6, y);
            g_set_gpr(7, valuep);
            g_set_gpr(3, frame + 0x14);
            g_call_from(0x8018C5D4, 0x8018C500);
            g_charge(4);
            g_set_gpr(3, out);
            g_set_gpr(4, frame + 0x14);
            g_set_gpr(5, 0x805D7C21);
            g_call_from(0x8018CC38, 0x8018C510);
            g_charge(1);
            goto done;
        }
        g_charge(2);
        g_set_gpr(3, frame + 0x24);
        g_call_from(0x8018C5A4, 0x8018C51C);
    }
    g_charge(3);
    g_set_gpr(4, valuep);
    g_set_gpr(3, frame + 8);
    g_call_from(0x8018CAE4, 0x8018C528);
    g_charge(3);
    uint32_t key = g_gpr(3);
    g_set_gpr(26, key);
    g_set_gpr(3, frame + 0x24);
    g_call_from(0x8018C094, 0x8018C534);
    g_charge(1);
    g_call_from(0x8018C7B8, 0x8018C538);
    g_charge(4);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(5, key);
    g_set_gpr(3, tree + 0xD);
    g_call_from(0x801879BC, 0x8018C548);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, x);
        g_set_gpr(6, y);
        g_set_gpr(7, valuep);
        g_set_gpr(3, frame + 0x10);
        g_call_from(0x8018C5D4, 0x8018C568);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x10);
        g_set_gpr(5, 0x805D7C22);
        g_call_from(0x8018CC38, 0x8018C578);
        g_charge(1);
    } else {
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x24);
        g_set_gpr(5, 0x805D7C23);
        g_call_from(0x8018CC38, 0x8018C58C);
    }
done:
    g_charge(16);
    load_regs_from(25, frame + 0x34);
    g_set_gpr(1, sp);
}

// 8018DAFC: the same code as InsertUnique_8018C3E4, above, word for word, with its own
// call sites and these in place of the reference's: 8018BD54 -> 8018D2D8, 8018BFA4 ->
// 8018D528, 8018BFC8 -> 8018D54C, 8018C094 -> 8018D618, 8018C160 -> 8018D6E4, 8018C190
// -> 8018D714, 8018C5A4 -> 8018DCBC, 8018C5D4 -> 8018DCEC, 8018C7B8 -> 8018D9E4,
// 8018CAE4 -> 8018E024, 8018CC38 -> 8018E078, 805D7C20 -> 805D7C28, 805D7C21 ->
// 805D7C29, 805D7C22 -> 805D7C2A, 805D7C23 -> 805D7C2B. Same frame, registers, paths
// and time. Callers: 8018E044 in 8018E02C.
void InsertUnique_8018DAFC(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), valuep = G_ARG(2);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_regs_from(25, frame + 0x34);
    g_set_gpr(28, tree);
    g_set_gpr(27, out);
    g_set_gpr(29, valuep);
    g_set_gpr(3, tree);
    g_charge(19);
    g_call_from(0x8018D528, 0x8018DB1C);
    g_charge(3);
    uint32_t x = g_read32(g_gpr(3));
    g_set_gpr(31, x);
    g_set_gpr(3, tree);
    g_call_from(0x8018D2D8, 0x8018DB28);
    g_charge(5);
    g_set_gpr(4, 0x80240000);
    uint32_t y = g_gpr(3);
    g_set_gpr(30, y);
    uint32_t comp = 1;
    g_set_gpr(25, comp);
    g_set_gpr(26, TREE_END);
    for (;;) {
        g_charge(2);
        if (x == TREE_END) break;
        g_charge(3);
        y = x;
        g_set_gpr(30, y);
        g_set_gpr(3, x);
        g_call_from(0x8018D9E4, 0x8018DB48);
        g_charge(4);
        comp = g_gpr(3);
        g_set_gpr(25, comp);
        g_set_gpr(4, valuep);
        g_set_gpr(3, frame + 0xC);
        g_call_from(0x8018E024, 0x8018DB58);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, comp);
        g_set_gpr(3, tree + 0xD);
        g_call_from(0x801879BC, 0x8018DB68);
        g_charge(3);
        comp = g_gpr(3);
        g_set_gpr(25, comp);
        if ((comp & 0xFF) != 0) {
            g_charge(2);
            x = g_read32(x);
        } else {
            g_charge(1);
            x = g_read32(x + 8);
        }
        g_set_gpr(31, x);
    }
    g_charge(3);
    if (g_read8(tree + 4) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, x);
        g_set_gpr(6, y);
        g_set_gpr(7, valuep);
        g_set_gpr(3, frame + 0x20);
        g_call_from(0x8018DCEC, 0x8018DBAC);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x20);
        g_set_gpr(5, 0x805D7C28);
        g_call_from(0x8018E078, 0x8018DBBC);
        g_charge(1);
        goto done;
    }
    g_charge(3);
    g_set_gpr(4, y);
    g_set_gpr(3, frame + 0x1C);
    g_call_from(0x8018D6E4, 0x8018DBCC);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, frame + 0x24);
    g_call_from(0x8018D54C, 0x8018DBD8);
    g_charge(2);
    if ((comp & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0x18);
        g_call_from(0x8018D714, 0x8018DBEC);
        g_charge(3);
        g_set_gpr(3, frame + 0x24);
        g_set_gpr(4, frame + 0x18);
        g_call_from(0x80187678, 0x8018DBF8);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(6);
            g_set_gpr(4, tree);
            g_set_gpr(5, x);
            g_set_gpr(6, y);
            g_set_gpr(7, valuep);
            g_set_gpr(3, frame + 0x14);
            g_call_from(0x8018DCEC, 0x8018DC18);
            g_charge(4);
            g_set_gpr(3, out);
            g_set_gpr(4, frame + 0x14);
            g_set_gpr(5, 0x805D7C29);
            g_call_from(0x8018E078, 0x8018DC28);
            g_charge(1);
            goto done;
        }
        g_charge(2);
        g_set_gpr(3, frame + 0x24);
        g_call_from(0x8018DCBC, 0x8018DC34);
    }
    g_charge(3);
    g_set_gpr(4, valuep);
    g_set_gpr(3, frame + 8);
    g_call_from(0x8018E024, 0x8018DC40);
    g_charge(3);
    uint32_t key = g_gpr(3);
    g_set_gpr(26, key);
    g_set_gpr(3, frame + 0x24);
    g_call_from(0x8018D618, 0x8018DC4C);
    g_charge(1);
    g_call_from(0x8018D9E4, 0x8018DC50);
    g_charge(4);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(5, key);
    g_set_gpr(3, tree + 0xD);
    g_call_from(0x801879BC, 0x8018DC60);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, x);
        g_set_gpr(6, y);
        g_set_gpr(7, valuep);
        g_set_gpr(3, frame + 0x10);
        g_call_from(0x8018DCEC, 0x8018DC80);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x10);
        g_set_gpr(5, 0x805D7C2A);
        g_call_from(0x8018E078, 0x8018DC90);
        g_charge(1);
    } else {
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x24);
        g_set_gpr(5, 0x805D7C2B);
        g_call_from(0x8018E078, 0x8018DCA4);
    }
done:
    g_charge(16);
    load_regs_from(25, frame + 0x34);
    g_set_gpr(1, sp);
}

// 8019276C: the same code as InsertUnique_8018C3E4, above, word for word, with its own
// call sites and these in place of the reference's: 801879BC -> 801933A4, 8018BD54 ->
// 80192C7C, 8018BFA4 -> 80192C84, 8018BFC8 -> 80192738, 8018C094 -> 8019292C, 8018C160
// -> 801929C4, 8018C190 -> 80192964, 8018C5A4 -> 80192934, 8018C5D4 -> 801929F4,
// 8018C7B8 -> 80192C50, 8018CAE4 -> 80192668, 8018CC38 -> 801926F4, 805D7C20 ->
// 805D7CB0, 805D7C21 -> 805D7CB1, 805D7C22 -> 805D7CB2, 805D7C23 -> 805D7CB3. Same
// frame, registers, paths and time. Callers: 80192634 in 8019261C.
void InsertUnique_8019276C(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), valuep = G_ARG(2);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_regs_from(25, frame + 0x34);
    g_set_gpr(28, tree);
    g_set_gpr(27, out);
    g_set_gpr(29, valuep);
    g_set_gpr(3, tree);
    g_charge(19);
    g_call_from(0x80192C84, 0x8019278C);
    g_charge(3);
    uint32_t x = g_read32(g_gpr(3));
    g_set_gpr(31, x);
    g_set_gpr(3, tree);
    g_call_from(0x80192C7C, 0x80192798);
    g_charge(5);
    g_set_gpr(4, 0x80240000);
    uint32_t y = g_gpr(3);
    g_set_gpr(30, y);
    uint32_t comp = 1;
    g_set_gpr(25, comp);
    g_set_gpr(26, TREE_END);
    for (;;) {
        g_charge(2);
        if (x == TREE_END) break;
        g_charge(3);
        y = x;
        g_set_gpr(30, y);
        g_set_gpr(3, x);
        g_call_from(0x80192C50, 0x801927B8);
        g_charge(4);
        comp = g_gpr(3);
        g_set_gpr(25, comp);
        g_set_gpr(4, valuep);
        g_set_gpr(3, frame + 0xC);
        g_call_from(0x80192668, 0x801927C8);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, comp);
        g_set_gpr(3, tree + 0xD);
        g_call_from(0x801933A4, 0x801927D8);
        g_charge(3);
        comp = g_gpr(3);
        g_set_gpr(25, comp);
        if ((comp & 0xFF) != 0) {
            g_charge(2);
            x = g_read32(x);
        } else {
            g_charge(1);
            x = g_read32(x + 8);
        }
        g_set_gpr(31, x);
    }
    g_charge(3);
    if (g_read8(tree + 4) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, x);
        g_set_gpr(6, y);
        g_set_gpr(7, valuep);
        g_set_gpr(3, frame + 0x20);
        g_call_from(0x801929F4, 0x8019281C);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x20);
        g_set_gpr(5, 0x805D7CB0);
        g_call_from(0x801926F4, 0x8019282C);
        g_charge(1);
        goto done;
    }
    g_charge(3);
    g_set_gpr(4, y);
    g_set_gpr(3, frame + 0x1C);
    g_call_from(0x801929C4, 0x8019283C);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, frame + 0x24);
    g_call_from(0x80192738, 0x80192848);
    g_charge(2);
    if ((comp & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0x18);
        g_call_from(0x80192964, 0x8019285C);
        g_charge(3);
        g_set_gpr(3, frame + 0x24);
        g_set_gpr(4, frame + 0x18);
        g_call_from(0x80187678, 0x80192868);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(6);
            g_set_gpr(4, tree);
            g_set_gpr(5, x);
            g_set_gpr(6, y);
            g_set_gpr(7, valuep);
            g_set_gpr(3, frame + 0x14);
            g_call_from(0x801929F4, 0x80192888);
            g_charge(4);
            g_set_gpr(3, out);
            g_set_gpr(4, frame + 0x14);
            g_set_gpr(5, 0x805D7CB1);
            g_call_from(0x801926F4, 0x80192898);
            g_charge(1);
            goto done;
        }
        g_charge(2);
        g_set_gpr(3, frame + 0x24);
        g_call_from(0x80192934, 0x801928A4);
    }
    g_charge(3);
    g_set_gpr(4, valuep);
    g_set_gpr(3, frame + 8);
    g_call_from(0x80192668, 0x801928B0);
    g_charge(3);
    uint32_t key = g_gpr(3);
    g_set_gpr(26, key);
    g_set_gpr(3, frame + 0x24);
    g_call_from(0x8019292C, 0x801928BC);
    g_charge(1);
    g_call_from(0x80192C50, 0x801928C0);
    g_charge(4);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(5, key);
    g_set_gpr(3, tree + 0xD);
    g_call_from(0x801933A4, 0x801928D0);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, x);
        g_set_gpr(6, y);
        g_set_gpr(7, valuep);
        g_set_gpr(3, frame + 0x10);
        g_call_from(0x801929F4, 0x801928F0);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x10);
        g_set_gpr(5, 0x805D7CB2);
        g_call_from(0x801926F4, 0x80192900);
        g_charge(1);
    } else {
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x24);
        g_set_gpr(5, 0x805D7CB3);
        g_call_from(0x801926F4, 0x80192914);
    }
done:
    g_charge(16);
    load_regs_from(25, frame + 0x34);
    g_set_gpr(1, sp);
}

// 80193C6C: the same code as InsertUnique_8018C3E4, above, word for word, with its own
// call sites and these in place of the reference's: 801879BC -> 80194388, 8018BD54 ->
// 80189C4C, 8018BFA4 -> 80189F10, 8018BFC8 -> 80189F34, 8018C094 -> 8018A000, 8018C160
// -> 8018A0CC, 8018C190 -> 8018A0FC, 8018C5A4 -> 80193E2C, 8018C5D4 -> 80193E5C,
// 8018C7B8 -> 80193B54, 8018CAE4 -> 801942E4, 8018CC38 -> 801943B0, 805D7C20 ->
// 805D7CB8, 805D7C21 -> 805D7CB9, 805D7C22 -> 805D7CBA, 805D7C23 -> 805D7CBB. Same
// frame, registers, paths and time. Callers: 80194304 in 801942EC.
void InsertUnique_80193C6C(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), valuep = G_ARG(2);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_regs_from(25, frame + 0x34);
    g_set_gpr(28, tree);
    g_set_gpr(27, out);
    g_set_gpr(29, valuep);
    g_set_gpr(3, tree);
    g_charge(19);
    g_call_from(0x80189F10, 0x80193C8C);
    g_charge(3);
    uint32_t x = g_read32(g_gpr(3));
    g_set_gpr(31, x);
    g_set_gpr(3, tree);
    g_call_from(0x80189C4C, 0x80193C98);
    g_charge(5);
    g_set_gpr(4, 0x80240000);
    uint32_t y = g_gpr(3);
    g_set_gpr(30, y);
    uint32_t comp = 1;
    g_set_gpr(25, comp);
    g_set_gpr(26, TREE_END);
    for (;;) {
        g_charge(2);
        if (x == TREE_END) break;
        g_charge(3);
        y = x;
        g_set_gpr(30, y);
        g_set_gpr(3, x);
        g_call_from(0x80193B54, 0x80193CB8);
        g_charge(4);
        comp = g_gpr(3);
        g_set_gpr(25, comp);
        g_set_gpr(4, valuep);
        g_set_gpr(3, frame + 0xC);
        g_call_from(0x801942E4, 0x80193CC8);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, comp);
        g_set_gpr(3, tree + 0xD);
        g_call_from(0x80194388, 0x80193CD8);
        g_charge(3);
        comp = g_gpr(3);
        g_set_gpr(25, comp);
        if ((comp & 0xFF) != 0) {
            g_charge(2);
            x = g_read32(x);
        } else {
            g_charge(1);
            x = g_read32(x + 8);
        }
        g_set_gpr(31, x);
    }
    g_charge(3);
    if (g_read8(tree + 4) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, x);
        g_set_gpr(6, y);
        g_set_gpr(7, valuep);
        g_set_gpr(3, frame + 0x20);
        g_call_from(0x80193E5C, 0x80193D1C);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x20);
        g_set_gpr(5, 0x805D7CB8);
        g_call_from(0x801943B0, 0x80193D2C);
        g_charge(1);
        goto done;
    }
    g_charge(3);
    g_set_gpr(4, y);
    g_set_gpr(3, frame + 0x1C);
    g_call_from(0x8018A0CC, 0x80193D3C);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, frame + 0x24);
    g_call_from(0x80189F34, 0x80193D48);
    g_charge(2);
    if ((comp & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 0x18);
        g_call_from(0x8018A0FC, 0x80193D5C);
        g_charge(3);
        g_set_gpr(3, frame + 0x24);
        g_set_gpr(4, frame + 0x18);
        g_call_from(0x80187678, 0x80193D68);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(6);
            g_set_gpr(4, tree);
            g_set_gpr(5, x);
            g_set_gpr(6, y);
            g_set_gpr(7, valuep);
            g_set_gpr(3, frame + 0x14);
            g_call_from(0x80193E5C, 0x80193D88);
            g_charge(4);
            g_set_gpr(3, out);
            g_set_gpr(4, frame + 0x14);
            g_set_gpr(5, 0x805D7CB9);
            g_call_from(0x801943B0, 0x80193D98);
            g_charge(1);
            goto done;
        }
        g_charge(2);
        g_set_gpr(3, frame + 0x24);
        g_call_from(0x80193E2C, 0x80193DA4);
    }
    g_charge(3);
    g_set_gpr(4, valuep);
    g_set_gpr(3, frame + 8);
    g_call_from(0x801942E4, 0x80193DB0);
    g_charge(3);
    uint32_t key = g_gpr(3);
    g_set_gpr(26, key);
    g_set_gpr(3, frame + 0x24);
    g_call_from(0x8018A000, 0x80193DBC);
    g_charge(1);
    g_call_from(0x80193B54, 0x80193DC0);
    g_charge(4);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(5, key);
    g_set_gpr(3, tree + 0xD);
    g_call_from(0x80194388, 0x80193DD0);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, x);
        g_set_gpr(6, y);
        g_set_gpr(7, valuep);
        g_set_gpr(3, frame + 0x10);
        g_call_from(0x80193E5C, 0x80193DF0);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x10);
        g_set_gpr(5, 0x805D7CBA);
        g_call_from(0x801943B0, 0x80193E00);
        g_charge(1);
    } else {
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 0x24);
        g_set_gpr(5, 0x805D7CBB);
        g_call_from(0x801943B0, 0x80193E14);
    }
done:
    g_charge(16);
    load_regs_from(25, frame + 0x34);
    g_set_gpr(1, sp);
}

// 8018C5D4 (out, tree, x, y, &value): makes a node for value under y and links it in:
// 8018C2B8 (tree, y, 0) -> node (its words +0 and +8 = the end node 80238FC8, value
// built at node + 0x10 by 8018C734 (tree, node + 0x10, &value)); the count at tree + 8
// goes up by one; the node becomes y's left child (+0) when y is the header (8018BD54),
// or x is not the end node, or 801879BC (tree + 0xD, key of value (8018CAE4 into frame
// + 8), key of y (8018C7B8)) says yes (low byte not 0), and then also the header's
// left-most (8018BED4) when y was it, or the root (8018BFA4) and right-most (8018BEB0)
// when y is the header; otherwise y's right child (+8), and the right-most when y was
// it; then 801DBE24 (tree, x, y, node) (a rebalance, by the shape) and 8018C160 (out,
// node). By the calls, std::map's _M_insert, a guess. Frame 0x30, r25-r31 by stmw at
// +0x14: r25 = &value, r26 = node, r27 = y's key, r28 = out, r29 = tree, r30 = x, r31 =
// y. r3 is left as the last callee leaves it. Time: 23, 9, 5, 2, (4, (2, 4, 4, 2)); left:
// 3, 2, then the header: 2, 3, 2; else 2, 3, (2, 2); right: 3, 3, (2, 1); then 5, 3,
// 16.
// Callers: 8018C494 in 8018C3E4, 8018C500 in 8018C3E4, 8018C568 in 8018C3E4.
void InsertNode_8018C5D4(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), x = G_ARG(2), y = G_ARG(3);
    uint32_t valuep = G_ARG(4);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(25, frame + 0x14);
    g_set_gpr(30, x);
    g_set_gpr(29, tree);
    g_set_gpr(31, y);
    g_set_gpr(28, out);
    g_set_gpr(25, valuep);
    g_set_gpr(3, tree);
    g_set_gpr(4, y);
    g_set_gpr(5, 0);
    g_charge(23);
    g_call_from(0x8018C2B8, 0x8018C604);
    g_charge(9);
    uint32_t node = g_gpr(3);
    g_set_gpr(26, node);
    g_write32(node, TREE_END);
    g_write32(node + 8, TREE_END);
    g_set_gpr(3, tree);
    g_set_gpr(5, valuep);
    g_set_gpr(4, node + 0x10);
    g_call_from(0x8018C734, 0x8018C628);
    g_charge(5);
    uint32_t count = g_read32(tree + 8);
    g_set_gpr(4, count);
    g_set_gpr(3, tree);
    g_write32(tree + 8, count + 1);
    g_call_from(0x8018BD54, 0x8018C63C);
    g_charge(2);
    bool left = true;
    if (y != g_gpr(3)) {
        g_charge(4);
        if (x == TREE_END) {
            g_charge(2);
            g_set_gpr(3, y);
            g_call_from(0x8018C7B8, 0x8018C65C);
            g_charge(4);
            uint32_t key = g_gpr(3);
            g_set_gpr(27, key);
            g_set_gpr(4, valuep);
            g_set_gpr(3, frame + 8);
            g_call_from(0x8018CAE4, 0x8018C66C);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, key);
            g_set_gpr(3, tree + 0xD);
            g_call_from(0x801879BC, 0x8018C67C);
            g_charge(2);
            left = (g_gpr(3) & 0xFF) != 0;
        }
    }
    if (left) {
        g_charge(3);
        g_write32(y, node);
        g_set_gpr(3, tree);
        g_call_from(0x8018BD54, 0x8018C690);
        g_charge(2);
        if (y == g_gpr(3)) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x8018BFA4, 0x8018C6A0);
            g_charge(3);
            g_write32(g_gpr(3), node);
            g_set_gpr(3, tree);
            g_call_from(0x8018BEB0, 0x8018C6AC);
            g_charge(2);
            g_write32(g_gpr(3), node);
        } else {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x8018BED4, 0x8018C6BC);
            g_charge(3);
            if (y == g_read32(g_gpr(3))) {
                g_charge(2);
                g_set_gpr(3, tree);
                g_call_from(0x8018BED4, 0x8018C6D0);
                g_charge(2);
                g_write32(g_gpr(3), node);
            }
        }
    } else {
        g_charge(3);
        g_write32(y + 8, node);
        g_set_gpr(3, tree);
        g_call_from(0x8018BEB0, 0x8018C6E4);
        g_charge(3);
        if (y == g_read32(g_gpr(3))) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x8018BEB0, 0x8018C6F8);
            g_charge(1);
            g_write32(g_gpr(3), node);
        }
    }
    g_charge(5);
    g_set_gpr(3, tree);
    g_set_gpr(4, x);
    g_set_gpr(5, y);
    g_set_gpr(6, node);
    g_call_from(0x801DBE24, 0x8018C710);
    g_charge(3);
    g_set_gpr(3, out);
    g_set_gpr(4, node);
    g_call_from(0x8018C160, 0x8018C71C);
    g_charge(16);
    load_regs_from(25, frame + 0x14);
    g_set_gpr(1, sp);
}

// 8018DCEC: the same code as InsertNode_8018C5D4, above, word for word, with its own
// call sites and these in place of the reference's: 8018BD54 -> 8018D2D8, 8018BEB0 ->
// 8018D434, 8018BED4 -> 8018D458, 8018BFA4 -> 8018D528, 8018C160 -> 8018D6E4, 8018C2B8
// -> 8018D83C, 8018C734 -> 8018DE4C, 8018C7B8 -> 8018D9E4, 8018CAE4 -> 8018E024. Same
// frame, registers, paths and time. Callers: 8018DBAC in 8018DAFC, 8018DC18 in
// 8018DAFC, 8018DC80 in 8018DAFC.
void InsertNode_8018DCEC(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), x = G_ARG(2), y = G_ARG(3);
    uint32_t valuep = G_ARG(4);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(25, frame + 0x14);
    g_set_gpr(30, x);
    g_set_gpr(29, tree);
    g_set_gpr(31, y);
    g_set_gpr(28, out);
    g_set_gpr(25, valuep);
    g_set_gpr(3, tree);
    g_set_gpr(4, y);
    g_set_gpr(5, 0);
    g_charge(23);
    g_call_from(0x8018D83C, 0x8018DD1C);
    g_charge(9);
    uint32_t node = g_gpr(3);
    g_set_gpr(26, node);
    g_write32(node, TREE_END);
    g_write32(node + 8, TREE_END);
    g_set_gpr(3, tree);
    g_set_gpr(5, valuep);
    g_set_gpr(4, node + 0x10);
    g_call_from(0x8018DE4C, 0x8018DD40);
    g_charge(5);
    uint32_t count = g_read32(tree + 8);
    g_set_gpr(4, count);
    g_set_gpr(3, tree);
    g_write32(tree + 8, count + 1);
    g_call_from(0x8018D2D8, 0x8018DD54);
    g_charge(2);
    bool left = true;
    if (y != g_gpr(3)) {
        g_charge(4);
        if (x == TREE_END) {
            g_charge(2);
            g_set_gpr(3, y);
            g_call_from(0x8018D9E4, 0x8018DD74);
            g_charge(4);
            uint32_t key = g_gpr(3);
            g_set_gpr(27, key);
            g_set_gpr(4, valuep);
            g_set_gpr(3, frame + 8);
            g_call_from(0x8018E024, 0x8018DD84);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, key);
            g_set_gpr(3, tree + 0xD);
            g_call_from(0x801879BC, 0x8018DD94);
            g_charge(2);
            left = (g_gpr(3) & 0xFF) != 0;
        }
    }
    if (left) {
        g_charge(3);
        g_write32(y, node);
        g_set_gpr(3, tree);
        g_call_from(0x8018D2D8, 0x8018DDA8);
        g_charge(2);
        if (y == g_gpr(3)) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x8018D528, 0x8018DDB8);
            g_charge(3);
            g_write32(g_gpr(3), node);
            g_set_gpr(3, tree);
            g_call_from(0x8018D434, 0x8018DDC4);
            g_charge(2);
            g_write32(g_gpr(3), node);
        } else {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x8018D458, 0x8018DDD4);
            g_charge(3);
            if (y == g_read32(g_gpr(3))) {
                g_charge(2);
                g_set_gpr(3, tree);
                g_call_from(0x8018D458, 0x8018DDE8);
                g_charge(2);
                g_write32(g_gpr(3), node);
            }
        }
    } else {
        g_charge(3);
        g_write32(y + 8, node);
        g_set_gpr(3, tree);
        g_call_from(0x8018D434, 0x8018DDFC);
        g_charge(3);
        if (y == g_read32(g_gpr(3))) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x8018D434, 0x8018DE10);
            g_charge(1);
            g_write32(g_gpr(3), node);
        }
    }
    g_charge(5);
    g_set_gpr(3, tree);
    g_set_gpr(4, x);
    g_set_gpr(5, y);
    g_set_gpr(6, node);
    g_call_from(0x801DBE24, 0x8018DE28);
    g_charge(3);
    g_set_gpr(3, out);
    g_set_gpr(4, node);
    g_call_from(0x8018D6E4, 0x8018DE34);
    g_charge(16);
    load_regs_from(25, frame + 0x14);
    g_set_gpr(1, sp);
}

// 801929F4: the same code as InsertNode_8018C5D4, above, word for word, with its own
// call sites and these in place of the reference's: 801879BC -> 801933A4, 8018BD54 ->
// 80192C7C, 8018BEB0 -> 80192B54, 8018BED4 -> 801929A4, 8018BFA4 -> 80192C84, 8018C160
// -> 801929C4, 8018C2B8 -> 80192BFC, 8018C734 -> 80192B78, 8018C7B8 -> 80192C50,
// 8018CAE4 -> 80192668. Same frame, registers, paths and time. Callers: 8019281C in
// 8019276C, 80192888 in 8019276C, 801928F0 in 8019276C.
void InsertNode_801929F4(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), x = G_ARG(2), y = G_ARG(3);
    uint32_t valuep = G_ARG(4);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(25, frame + 0x14);
    g_set_gpr(30, x);
    g_set_gpr(29, tree);
    g_set_gpr(31, y);
    g_set_gpr(28, out);
    g_set_gpr(25, valuep);
    g_set_gpr(3, tree);
    g_set_gpr(4, y);
    g_set_gpr(5, 0);
    g_charge(23);
    g_call_from(0x80192BFC, 0x80192A24);
    g_charge(9);
    uint32_t node = g_gpr(3);
    g_set_gpr(26, node);
    g_write32(node, TREE_END);
    g_write32(node + 8, TREE_END);
    g_set_gpr(3, tree);
    g_set_gpr(5, valuep);
    g_set_gpr(4, node + 0x10);
    g_call_from(0x80192B78, 0x80192A48);
    g_charge(5);
    uint32_t count = g_read32(tree + 8);
    g_set_gpr(4, count);
    g_set_gpr(3, tree);
    g_write32(tree + 8, count + 1);
    g_call_from(0x80192C7C, 0x80192A5C);
    g_charge(2);
    bool left = true;
    if (y != g_gpr(3)) {
        g_charge(4);
        if (x == TREE_END) {
            g_charge(2);
            g_set_gpr(3, y);
            g_call_from(0x80192C50, 0x80192A7C);
            g_charge(4);
            uint32_t key = g_gpr(3);
            g_set_gpr(27, key);
            g_set_gpr(4, valuep);
            g_set_gpr(3, frame + 8);
            g_call_from(0x80192668, 0x80192A8C);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, key);
            g_set_gpr(3, tree + 0xD);
            g_call_from(0x801933A4, 0x80192A9C);
            g_charge(2);
            left = (g_gpr(3) & 0xFF) != 0;
        }
    }
    if (left) {
        g_charge(3);
        g_write32(y, node);
        g_set_gpr(3, tree);
        g_call_from(0x80192C7C, 0x80192AB0);
        g_charge(2);
        if (y == g_gpr(3)) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x80192C84, 0x80192AC0);
            g_charge(3);
            g_write32(g_gpr(3), node);
            g_set_gpr(3, tree);
            g_call_from(0x80192B54, 0x80192ACC);
            g_charge(2);
            g_write32(g_gpr(3), node);
        } else {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x801929A4, 0x80192ADC);
            g_charge(3);
            if (y == g_read32(g_gpr(3))) {
                g_charge(2);
                g_set_gpr(3, tree);
                g_call_from(0x801929A4, 0x80192AF0);
                g_charge(2);
                g_write32(g_gpr(3), node);
            }
        }
    } else {
        g_charge(3);
        g_write32(y + 8, node);
        g_set_gpr(3, tree);
        g_call_from(0x80192B54, 0x80192B04);
        g_charge(3);
        if (y == g_read32(g_gpr(3))) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x80192B54, 0x80192B18);
            g_charge(1);
            g_write32(g_gpr(3), node);
        }
    }
    g_charge(5);
    g_set_gpr(3, tree);
    g_set_gpr(4, x);
    g_set_gpr(5, y);
    g_set_gpr(6, node);
    g_call_from(0x801DBE24, 0x80192B30);
    g_charge(3);
    g_set_gpr(3, out);
    g_set_gpr(4, node);
    g_call_from(0x801929C4, 0x80192B3C);
    g_charge(16);
    load_regs_from(25, frame + 0x14);
    g_set_gpr(1, sp);
}

// 80193E5C: the same code as InsertNode_8018C5D4, above, word for word, with its own
// call sites and these in place of the reference's: 801879BC -> 80194388, 8018BD54 ->
// 80189C4C, 8018BEB0 -> 80189DA8, 8018BED4 -> 80189DCC, 8018BFA4 -> 80189F10, 8018C160
// -> 8018A0CC, 8018C2B8 -> 8018A224, 8018C734 -> 80193FBC, 8018C7B8 -> 80193B54,
// 8018CAE4 -> 801942E4. Same frame, registers, paths and time. Callers: 80193D1C in
// 80193C6C, 80193D88 in 80193C6C, 80193DF0 in 80193C6C.
void InsertNode_80193E5C(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), x = G_ARG(2), y = G_ARG(3);
    uint32_t valuep = G_ARG(4);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(25, frame + 0x14);
    g_set_gpr(30, x);
    g_set_gpr(29, tree);
    g_set_gpr(31, y);
    g_set_gpr(28, out);
    g_set_gpr(25, valuep);
    g_set_gpr(3, tree);
    g_set_gpr(4, y);
    g_set_gpr(5, 0);
    g_charge(23);
    g_call_from(0x8018A224, 0x80193E8C);
    g_charge(9);
    uint32_t node = g_gpr(3);
    g_set_gpr(26, node);
    g_write32(node, TREE_END);
    g_write32(node + 8, TREE_END);
    g_set_gpr(3, tree);
    g_set_gpr(5, valuep);
    g_set_gpr(4, node + 0x10);
    g_call_from(0x80193FBC, 0x80193EB0);
    g_charge(5);
    uint32_t count = g_read32(tree + 8);
    g_set_gpr(4, count);
    g_set_gpr(3, tree);
    g_write32(tree + 8, count + 1);
    g_call_from(0x80189C4C, 0x80193EC4);
    g_charge(2);
    bool left = true;
    if (y != g_gpr(3)) {
        g_charge(4);
        if (x == TREE_END) {
            g_charge(2);
            g_set_gpr(3, y);
            g_call_from(0x80193B54, 0x80193EE4);
            g_charge(4);
            uint32_t key = g_gpr(3);
            g_set_gpr(27, key);
            g_set_gpr(4, valuep);
            g_set_gpr(3, frame + 8);
            g_call_from(0x801942E4, 0x80193EF4);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(5, key);
            g_set_gpr(3, tree + 0xD);
            g_call_from(0x80194388, 0x80193F04);
            g_charge(2);
            left = (g_gpr(3) & 0xFF) != 0;
        }
    }
    if (left) {
        g_charge(3);
        g_write32(y, node);
        g_set_gpr(3, tree);
        g_call_from(0x80189C4C, 0x80193F18);
        g_charge(2);
        if (y == g_gpr(3)) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x80189F10, 0x80193F28);
            g_charge(3);
            g_write32(g_gpr(3), node);
            g_set_gpr(3, tree);
            g_call_from(0x80189DA8, 0x80193F34);
            g_charge(2);
            g_write32(g_gpr(3), node);
        } else {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x80189DCC, 0x80193F44);
            g_charge(3);
            if (y == g_read32(g_gpr(3))) {
                g_charge(2);
                g_set_gpr(3, tree);
                g_call_from(0x80189DCC, 0x80193F58);
                g_charge(2);
                g_write32(g_gpr(3), node);
            }
        }
    } else {
        g_charge(3);
        g_write32(y + 8, node);
        g_set_gpr(3, tree);
        g_call_from(0x80189DA8, 0x80193F6C);
        g_charge(3);
        if (y == g_read32(g_gpr(3))) {
            g_charge(2);
            g_set_gpr(3, tree);
            g_call_from(0x80189DA8, 0x80193F80);
            g_charge(1);
            g_write32(g_gpr(3), node);
        }
    }
    g_charge(5);
    g_set_gpr(3, tree);
    g_set_gpr(4, x);
    g_set_gpr(5, y);
    g_set_gpr(6, node);
    g_call_from(0x801DBE24, 0x80193F98);
    g_charge(3);
    g_set_gpr(3, out);
    g_set_gpr(4, node);
    g_call_from(0x8018A0CC, 0x80193FA4);
    g_charge(16);
    load_regs_from(25, frame + 0x14);
    g_set_gpr(1, sp);
}
