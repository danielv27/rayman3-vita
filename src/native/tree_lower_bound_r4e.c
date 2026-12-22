// 8018A3D8 (obj, key) -> a node: a search down a binary tree of nodes, through the
// one-word helpers of 80188xxx-8018Axxx (already native).
//
// The word at obj is a head node; ReadWordPlus4_8018A460 (obj) gives the address of the
// word at head + 4, which holds the first node. 80238FC8 ends a path (the same end value
// ChainStep_801875AC tests for). Starting with result = head, at each node n:
// SignedWordLess_801879BC (obj + 0xD, n + 0x10, key) (the field at n + 0x10 taken
// as the node's key, n + 0x10 computed through AddressPlus10_8018A36C) says whether n's
// key is less than the word at key, both signed. If so, the search goes on with the word
// at n + 8; otherwise result = n and it goes on with the word at n + 0. Returns result,
// the head when no node's key is >= the word at key. That is a lower bound in an ordered
// tree with left link at +0 and right link at +8 (the shape of a sorted map); what the
// tree holds and what obj is are not known. The first argument obj + 0xD passed to the
// comparison is not read by it; it is set as the original sets it. Caller: 8018A3B4 (the
// only direct one).
//
// Time, from the generated code: 17 before the first call, 3 before the second, 4 to
// set up the loop; for each node 2 for the loop test, 2 before the first call, 4 before
// the second, 2 for the test of its result, and 2 for either branch; then 2 for the last
// loop test and 17 to return. The callees pass their own time.
//
// Frame 0x20, as the original's: the back chain at sp - 0x20, the return address at
// sp + 4, r27-r31 saved at frame + 0xC to + 0x1C (stmw). During the calls r27 = obj and
// r28 = key; from the second call r30 = the node; in the loop r29 = result and r31 =
// 80238FC8. r1 and r27-r31 are put back before returning.
#include "guest/guest.h"
#include "native.h"

enum {
    PATH_END_80238FC8 = 0x80238FC8,
    READ_WORD_80188850 = 0x80188850,
    ADDRESS_PLUS_10_8018A36C = 0x8018A36C,
    READ_WORD_PLUS_4_8018A460 = 0x8018A460,
    SIGNED_WORD_LESS_801879BC = 0x801879BC,
};

void TreeLowerBound_8018A3D8(void) {
    uint32_t obj = G_ARG(0), key = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, saved[5];
    g_charge(17);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    for (int r = 27; r < 32; r++) {
        saved[r - 27] = g_gpr(r);
        g_write32(frame + 0xC + 4 * (uint32_t)(r - 27), saved[r - 27]);
    }
    g_set_gpr(1, frame);
    g_set_gpr(27, obj);
    g_set_gpr(28, key);
    g_call(READ_WORD_PLUS_4_8018A460);
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(30, node);
    g_set_gpr(3, obj);
    g_call(READ_WORD_80188850);
    g_charge(4);
    uint32_t result = g_gpr(3);
    g_set_gpr(29, result);
    g_set_gpr(31, PATH_END_80238FC8);
    for (;;) {
        g_charge(2);
        if (node == PATH_END_80238FC8)
            break;
        g_charge(2);
        g_set_gpr(3, node);
        g_call(ADDRESS_PLUS_10_8018A36C);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, key);
        g_set_gpr(3, obj + 0xD);
        g_call(SIGNED_WORD_LESS_801879BC);
        g_charge(2);
        bool less = (g_gpr(3) & 0xFF) != 0;
        g_charge(2);
        if (less) {
            node = g_read32(node + 8);
        } else {
            result = node;
            node = g_read32(node + 0);
        }
        g_set_gpr(29, result);
        g_set_gpr(30, node);
    }
    g_charge(17);
    for (int r = 27; r < 32; r++) g_set_gpr(r, saved[r - 27]);
    g_set_gpr(1, sp);
    G_RETURN(result);
}
