// Functions of 80133750-80187764: four that the game reaches only through pointers (no
// direct call in the binary: methods of some kind of object, each in a row of such
// two- and four-instruction functions), a store into a table found through a chain of
// calls, two walks over linked lists and a walk up a chain of parents. What the
// objects, lists and tables are is not known unless a comment says so.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers). The two that call others build the original's stack frame around their
// calls (since round 12; docs/NATIVE.md, "The stack frame"). Time: each block as the generated code
// charges it, the block with the `bl` before the call; a callee passes its own.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD4_8006C4CC = 0x8006C4CC,       // native: GetWord4_8006C4CC (p) -> word at p + 4
    READ_WORD0_800FF5F8 = 0x800FF5F8,      // native: ReadWord0_800FF5F8 (p) -> word at p
    FIND_VALUE_80138D04 = 0x80138D04,      // native: FindValueInList18_80138D04 (owner, key, out)
    PARENT_END_80238FC8 = 0x80238FC8,      // what the parent word of the top of the chain holds
};

// 80134990 -> 1. No direct caller (reached through a pointer). Time: 2.
// NOT LISTED in natives.def: not a function but case 1 of the jump-table switch in
// 80134958 (table at 8022CD20); it becomes dead code when 80134958 is native.
void ReturnOne_80134990(void) {
    g_charge(2);
    G_RETURN(1);
}

// 801349A0 -> 2. No direct caller (reached through a pointer). Time: 2.
// NOT LISTED in natives.def: not a function but case 3 of the jump-table switch in
// 80134958 (table at 8022CD20); it becomes dead code when 80134958 is native.
void ReturnTwo_801349A0(void) {
    g_charge(2);
    G_RETURN(2);
}

// 80134A20 -> 4. No direct caller (reached through a pointer). Time: 2.
// NOT LISTED in natives.def: not a function but case 10 of the jump-table switch in
// 80134958 (table at 8022CD20); it becomes dead code when 80134958 is native.
void ReturnFour_80134A20(void) {
    g_charge(2);
    G_RETURN(4);
}

// 80135044 (dst, unused, src) -> 1: the word at src is copied to dst. No direct caller
// (reached through a pointer; its neighbours at 80135034 and 80135054 are the same
// code). Time: 4.
void CopyWordReturnOne_80135044(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(2);
    g_charge(4);
    g_write32(dst, g_read32(src));
    G_RETURN(1);
}

// 80133750 (column, obj, value) -> r3 as the original leaves it: stores value in a
// table that obj leads to. t = ReadWord0_800FF5F8 (the word at GetWord4_8006C4CC (obj)
// + 0xC); when the byte at t + 0x14 is not 0, the chain is followed again (both calls)
// and d = the word at t' + 4, else (again both calls) the word at t' + 8; then
// e = the word at d + 0x10, and the word at
//   (the word at e) + (the byte at e + 6) * 0x68 + (column & 0xFF) * 0xC
// = value. The original leaves (the byte at e + 6) * 0x68 in r3, and so does this. That
// e describes rows of 0x68 bytes, with a current row number at e + 6, and columns of
// 0xC bytes, is what the arithmetic suggests. Callers: 800EE91C (in 800EE82C),
// 8013349C (in 80133360).
// Time: 11 before the first call, 2 before the second, 3 to the test, then 2 + 2 + 2
// (byte not 0) or 2 + 2 + 1 (byte 0) around the two calls of the chain again, and 20
// at the end.
// Frame 0x20 bytes: r31 saved at +0x1C, r30 at +0x18, r29 at +0x14; r31 = value,
// r30 = obj, r29 = column during the calls. The chain's second pair of calls is the
// one at 80133794/8013379C (byte not 0) or at 801337AC/801337B4 (byte 0).
void StoreInRowColumn_80133750(void) {
    uint32_t column = G_ARG(0), obj = G_ARG(1), value = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_charge(11);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x1C, saved31);
    g_set_gpr(31, value);
    g_write32(frame + 0x18, saved30);
    g_set_gpr(30, obj);
    g_write32(frame + 0x14, saved29);
    g_set_gpr(29, column);
    g_set_gpr(1, frame);
    g_set_gpr(3, obj);
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call(READ_WORD0_800FF5F8);
    g_charge(3);
    uint8_t flag = g_read8(g_gpr(3) + 0x14);
    g_charge(2);
    g_set_gpr(3, obj);
    g_call_from(GET_WORD4_8006C4CC, flag != 0 ? 0x80133794 : 0x801337AC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call_from(READ_WORD0_800FF5F8, flag != 0 ? 0x8013379C : 0x801337B4);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    uint32_t d;
    if (flag != 0) {
        g_charge(2);
        d = g_read32(g_gpr(3) + 4);
    } else {
        g_charge(1);
        d = g_read32(g_gpr(3) + 8);
    }
    g_charge(20);
    uint32_t e = g_read32(d + 0x10);
    uint32_t col = (column & 0xFF) * 0xC;
    uint32_t row = (uint32_t)g_read8(e + 6) * 0x68;
    uint32_t base = g_read32(e);
    g_write32(base + row + col, value);
    G_RETURN(row);
}

// 801380B0 (owner, key, match, out) -> the result of FindValueInList18_80138D04, or -1:
// -1 when owner, key or match is null. Otherwise the list whose first node is the
// word at owner (each node's next is its word +0) is searched for the first node m
// whose word at +0xC is match; -1 when there is none. Then the same list is searched
// from its start for the first node k whose word at +0xC is key, and the result is
// FindValueInList18_80138D04 (k, m, out), r6 passed on as it came; -1 when there is no
// such node. Callers: 8004D964 (in 8004D8CC), 80113F54 (in 80113DF0), 80138790 (in
// 801383E4).
// Time: 11 for a null owner, 13 for a null key, 15 for a null match. Otherwise 9 + 3;
// in the first search 2 + 3 for each node looked at, 1 more for each that does not
// match, 2 for the test that ends the list; then 2, and 1 + 5 when no node matched.
// Then 1; in the second search the same, 2 + 3 per node and 1 more per miss (2 at the
// end of the list); 3 before the call and 1 + 5 after it, or 1 + 5 when no node is k.
// Frame 0x10 bytes, no saved register: the back chain and the return address are written
// on every path (the original's prologue), r1 is lowered for the call only.
void FindPairAndLookUp_801380B0(void) {
    uint32_t owner = G_ARG(0), key = G_ARG(1), match = G_ARG(2);
    uint32_t sp = g_gpr(1);
    g_charge(5);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    if (owner == 0) {
        g_charge(6);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    g_charge(2);
    if (key == 0) {
        g_charge(6);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    g_charge(2);
    if (match == 0) {
        g_charge(6);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    g_charge(3);
    uint32_t head = g_read32(owner);
    uint32_t m = head;
    for (;;) {
        g_charge(2);
        if (m == 0)
            break;
        g_charge(3);
        if (g_read32(m + 0xC) == match)
            break;
        g_charge(1);
        m = g_read32(m);
    }
    g_charge(2);
    if (m == 0) {
        g_charge(6);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    g_charge(1);
    for (uint32_t k = head;;) {
        g_charge(2);
        if (k == 0)
            break;
        g_charge(3);
        if (g_read32(k + 0xC) == key) {
            g_charge(3);
            g_set_gpr(3, k);
            g_set_gpr(4, m);
            g_set_gpr(5, G_ARG(3));
            g_set_gpr(1, sp - 0x10);
            g_call(FIND_VALUE_80138D04);
            g_set_gpr(1, sp);
            g_charge(1 + 5);
            return;
        }
        g_charge(1);
        k = g_read32(k);
    }
    g_charge(6);
    G_RETURN(0xFFFFFFFFu);
}

// 80138140 (owner) -> owner, or 0: for each node a of the list whose first node is the
// word at owner (next: the word at +0): the word at a + 0x10 = the word at a + 0x14;
// then for each node b of the list whose first node is the word at (the word at
// a + 0x18): the word at b + 0x10 = the word at b + 0x14 and the word at b + 0x18 = the
// word at b + 0x1C. Nothing when owner is null. Looks like each node's current values
// being set back to saved ones; what they are is not known. The original leaves 0 in
// r3 when the outer list has a node, owner otherwise, and so does this. Callers:
// 8012DF44 (in 8012DF20), 801381B4 (in 80138190).
// Time: 2 for a null owner; else 7, and for each outer node 10 + 5 per inner node.
void ResetListValues_80138140(void) {
    uint32_t owner = G_ARG(0);
    g_charge(2);
    if (owner == 0)
        return;
    g_charge(2);
    uint32_t a = g_read32(owner);
    for (;;) {
        g_charge(2);
        if (a == 0)
            break;
        g_charge(5);
        g_write32(a + 0x10, g_read32(a + 0x14));
        uint32_t b = g_read32(g_read32(a + 0x18));
        g_charge(2);
        while (b != 0) {
            g_charge(5);
            g_write32(b + 0x10, g_read32(b + 0x14));
            g_write32(b + 0x18, g_read32(b + 0x1C));
            b = g_read32(b);
        }
        G_RETURN(0);  // the inner walk ends with 0 in r3
        g_charge(1);
        a = g_read32(a);
    }
    g_charge(1);
}

// 80187744 (node) -> the first node, from node on, whose word at +8 is 80238FC8:
// follows the words at +8 (parents?) until the one that holds 80238FC8, an address in
// .data that marks the end (a sentinel node, as an ordered tree's nil node; a guess).
// Never ends if no node holds it, as the original. Callers: 801876FC (in 801876A0),
// 801AD850 (in 801AD758), 801AD9B0 (in 801AD8B8).
// Time: 7, and 1 for each step up.
void TopOfChain_80187744(void) {
    uint32_t node = G_ARG(0);
    g_charge(3 + 3);
    uint32_t next = g_read32(node + 8);
    while (next != PARENT_END_80238FC8) {
        g_charge(1);
        node = next;
        next = g_read32(node + 8);
    }
    g_charge(1);
    G_RETURN(node);
}
