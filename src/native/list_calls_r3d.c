// A function that moves a link along a chain whose end marker is 80238FC8, calling the
// chain walk that is native already (FindLinkTo80238FC8_8018762C, list_walks_r2e.c).
//
// What the chain, its nodes and the marker are is not established.
//
// Original: 801875AC (32 instructions). Time is charged as the recompiled original
// charges it, block by block; the callee passes its own. The original's stack frame is
// built (docs/NATIVE.md, "The stack frame").
#include "guest/guest.h"
#include "native.h"

enum {
    CHAIN_END_80238FC8 = 0x80238FC8,
    FIND_LINK_TO_80238FC8 = 0x8018762C,
};

// 801875AC: (p) -> nothing. p points to a word holding a node. If the node's word at
// +0x8 is not 80238FC8, calls FindLinkTo80238FC8_8018762C with r3 = that word and r4 =
// the node, and stores the result at p. Otherwise takes next = the node's word at +0x4
// and, while the word at p equals next's word at +0x8, stores next at p and takes the
// word at +0x4 of the node now at p as next; then, unless the word at +0x8 of the node
// at p equals next, stores next at p. All its call sites (nine) set r3 afresh after it.
// Time: on the call path 12 before the call and 8 after; otherwise 17, 3 for each pass
// of the loop, 3, 1 if the last store is made, and 6.
// Frame 0x10 bytes (on both paths): the back chain, the return address, r31 saved at
// +0xC; r31 = p during the call.
void ChainStep_801875AC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    uint32_t node = g_read32(p);
    uint32_t link = g_read32(node + 0x8);
    if (link != CHAIN_END_80238FC8) {
        g_charge(12);
        g_set_gpr(3, link);
        g_set_gpr(4, node);
        g_call(FIND_LINK_TO_80238FC8);
        g_charge(8);
        g_write32(p, g_gpr(3));
        g_set_gpr(31, saved31);
        g_set_gpr(1, sp);
        return;
    }
    unsigned charge = 17;
    uint32_t next = g_read32(node + 0x4);
    uint32_t current = g_read32(p);
    while (current == g_read32(next + 0x8)) {
        charge += 3;
        g_write32(p, next);
        next = g_read32(g_read32(p) + 0x4);
        current = g_read32(p);
    }
    charge += 3;
    if (g_read32(current + 0x8) != next) {
        charge += 1;
        g_write32(p, next);
    }
    g_charge(charge + 6);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
}
