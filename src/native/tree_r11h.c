// Round 11 batch h: 801864D8 and 80187290-80187864, a search in a binary tree of
// records and the functions around it. Every callee is native already (small word
// copies and comparisons; names in the enum). By their use here: 80187474 walks nodes
// from a root (the word at the address 801874FC gives) down through +0 (left) or +8
// (right), keeping the last node whose key is not less than the searched key, with the
// end marker 80238FC8: a lower-bound search in a sorted tree (a guess from the shape of
// the code; what the records hold is not known). 801879BC is the comparison (a signed
// word less-than), 80187314 a node's key address (node + 0x10).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own; `mtlr` counts 2, `lmw`/`stmw` 11. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames (since round 11): each function builds the original's frame: the back chain at
// sp - size, the return address at sp + 4, each saved register in its slot, r1 at the
// frame during the calls, and the callee-saved registers the original changes before a
// call holding during it what the original has in them; the temporaries whose addresses
// go to callees are in the frame where the original has them (the callees write them).
// r1 and the saved registers are put back before return.
#include "guest/guest.h"
#include "native.h"

enum {
    NOTHING_RETURN_SELF_80187520 = 0x80187520,
    COPY_WORD_RETURN_DST_80187828 = 0x80187828,
    COPY_WORD_FWD_801877FC = 0x801877FC,
    WORDS_DIFFER_8018764C = 0x8018764C,
    READ_WORD_PLUS10_80187340 = 0x80187340,
    COPY_WORD_RETURN_P_80186BFC = 0x80186BFC,
    COPY_WORD_VIA_HELPERS_80186D58 = 0x80186D58,
    WORDS_EQUAL_80187678 = 0x80187678,
    READ_WORD_80186CC8 = 0x80186CC8,
    ADDRESS_PLUS10_80187314 = 0x80187314,
    SIGNED_WORD_LESS_801879BC = 0x801879BC,
    STORE_WORD_RETURN_P_80186D94 = 0x80186D94,
    READ_WORD_PLUS4_801874FC = 0x801874FC,
    READ_WORD_80186988 = 0x80186988,
    LOWER_BOUND_80187474 = 0x80187474,
    LOWER_BOUND_INTO_80187434 = 0x80187434,
    FIND_80187364 = 0x80187364,
    FIND_VIA_80187864 = 0x80187864,

    END_80238FC8 = 0x80238FC8,  // .data: the end marker the search stops at
};

// 80187474 (tree, key) -> node: from the word at (ReadWordPlus4_801874FC (tree, key)),
// with best = ReadWord_80186988 (tree), while the node is not 80238FC8: when
// SignedWordLess_801879BC (tree + 0xD, AddressPlus10_80187314 (node), key) (low byte
// nonzero) the node goes to the word at node + 8, otherwise best = node and node goes
// to the word at node. Returns best. Caller: 80187450 (in 80187434). Frame 0x20: back
// chain, return address, r27-r31 at frame + 0xC .. 0x1C (stmw); r27 = tree and
// r28 = key during all calls, r30 = the node during the second call and the loop, r29 =
// best and r31 = 80238FC8 in the loop. Time: 17 (stmw 11), 3, 4; a pass 2 + 2 + 4 + 2 +
// 2 and its two calls; 2 for the last test; 17 (lmw 11).
void TreeLowerBound_80187474(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved[5];
    for (int i = 0; i < 5; i++)
        saved[i] = g_gpr(27 + i);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    for (int i = 0; i < 5; i++)
        g_write32(frame + 0xC + 4 * (uint32_t)i, saved[i]);
    g_charge(17);
    g_set_gpr(1, frame);
    g_set_gpr(27, tree);
    g_set_gpr(28, key);
    g_call(READ_WORD_PLUS4_801874FC);
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(30, node);
    g_set_gpr(3, tree);
    g_call(READ_WORD_80186988);
    g_charge(4);
    uint32_t best = g_gpr(3);
    g_set_gpr(4, 0x80240000);
    g_set_gpr(29, best);
    g_set_gpr(31, END_80238FC8);
    for (;;) {
        g_charge(2);
        if (node == END_80238FC8)
            break;
        g_charge(2);
        g_set_gpr(3, node);
        g_call(ADDRESS_PLUS10_80187314);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, key);
        g_set_gpr(3, tree + 0xD);
        g_call(SIGNED_WORD_LESS_801879BC);
        g_charge(2);
        g_charge(2);
        if (g_gpr(3) & 0xFF) {
            node = g_read32(node + 8);
        } else {
            best = node;
            g_set_gpr(29, best);
            node = g_read32(node);
        }
        g_set_gpr(30, node);
    }
    g_charge(17);
    G_RETURN(best);
    for (int i = 0; i < 5; i++)
        g_set_gpr(27 + i, saved[i]);
    g_set_gpr(1, sp);
}

// 80187434 (out, tree, key): StoreWordReturnP_80186D94 (out, TreeLowerBound_80187474
// (tree, key)). r3 as that leaves it. Caller: 80187390 (in 80187364). Frame 0x10: back
// chain, return address, r31 at sp - 4 (= out during the calls). Time: 8, 3, 6.
void StoreLowerBound_80187434(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    uint32_t sp = g_gpr(1), s31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, s31);
    g_charge(8);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, out);
    g_set_gpr(3, tree);
    g_set_gpr(4, key);
    g_call(LOWER_BOUND_80187474);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, out);
    g_call(STORE_WORD_RETURN_P_80186D94);
    g_charge(6);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
}

// 80187364 (out, tree, key): it = the lower bound of key (80187434 into a temporary
// at frame + 0x10, copied to frame + 0x14); end = 80186D58 (tree) at frame + 0xC. When
// it equals end (WordsEqual_80187678), or key is less than it's key
// (SignedWordLess_801879BC (tree + 0xD, key, AddressPlus10_80187314 (ReadWord_80186CC8
// (&it)))), out gets end again (80186D58 (tree) into frame + 8, then
// CopyWordReturnP_80186BFC (out, that)); otherwise out gets it. A map's find by the
// look of it (a guess). r3 as the last callee leaves it. Caller: 80187878 (in
// 80187864). Frame 0x30: back chain, return address, r31, r30, r29, r28 at sp - 4 ..
// sp - 0x10; r30 = key, r29 = tree, r28 = out during all calls; r31 as it came during
// the first two calls, then 0, and 1 (found nothing) for the last two. Time: 12, 3, 4,
// 3, 2; then 1 (equal) or 2, 1, 4, 2 and 1 when less; 2; then 3, 2 (nothing found) or
// 1; 2 before the last call, 9 after.
void TreeFind_80187364(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x30;
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30), s29 = g_gpr(29), s28 = g_gpr(28);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(sp - 0xC, s29);
    g_write32(sp - 0x10, s28);
    g_charge(12);
    g_set_gpr(1, frame);
    g_set_gpr(30, key);
    g_set_gpr(29, tree);
    g_set_gpr(28, out);
    g_set_gpr(3, frame + 0x10);
    g_call(LOWER_BOUND_INTO_80187434);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call(COPY_WORD_RETURN_P_80186BFC);
    g_charge(4);
    g_set_gpr(4, tree);
    g_set_gpr(3, frame + 0xC);
    g_set_gpr(31, 0);
    g_call(COPY_WORD_VIA_HELPERS_80186D58);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0xC);
    g_call(WORDS_EQUAL_80187678);
    g_charge(2);
    bool none;
    if (g_gpr(3) & 0xFF) {
        g_charge(1);
        none = true;
    } else {
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(READ_WORD_80186CC8);
        g_charge(1);
        g_call(ADDRESS_PLUS10_80187314);
        g_charge(4);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(4, key);
        g_set_gpr(3, tree + 0xD);
        g_call(SIGNED_WORD_LESS_801879BC);
        g_charge(2);
        none = (g_gpr(3) & 0xFF) != 0;
        if (none)
            g_charge(1);
    }
    if (none)
        g_set_gpr(31, 1);
    g_charge(2);
    if (none) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 8);
        g_call(COPY_WORD_VIA_HELPERS_80186D58);
        g_charge(2);
        g_set_gpr(4, frame + 8);
    } else {
        g_charge(1);
        g_set_gpr(4, frame + 0x14);
    }
    g_charge(2);
    g_set_gpr(3, out);
    g_call(COPY_WORD_RETURN_P_80186BFC);
    g_charge(9);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(28, s28);
    g_set_gpr(1, sp);
}

// 80187864 (out, tree, key) -> TreeFind_80187364 (out, tree, key), r3 as it leaves it.
// Callers: 8018650C (in 801864D8), 801865A0 (in 80186564). Frame 0x10: back chain,
// return address, r31 at sp - 4 (= out during the call). Time: 6, 6.
void TreeFindVia_80187864(void) {
    uint32_t out = G_ARG(0);
    uint32_t sp = g_gpr(1), s31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, s31);
    g_charge(6);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, out);
    g_call(FIND_80187364);
    g_charge(6);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
}

// 801864D8 (tree, key) -> the word at +4 of the found entry's record, or 0: key is put
// in the frame (frame + 8), it = TreeFindVia_80187864 (frame + 0x10, tree, &key) copied
// to frame + 0x14 (after NothingReturnSelf_80187520 on it), end = CopyWordFwd_801877FC
// (frame + 0xC, tree); when WordsDiffer_8018764C (&it, &end), the result is the word at
// ReadWordPlus10_80187340 (&it) + 4. A map lookup returning a value or 0 (a guess).
// Caller: 80186588 (in 80186564). Frame 0x20: back chain, return address, r31 at
// sp - 4, r30 at sp - 8 (= tree during all calls), key at frame + 8; r31 as it came
// during the first call, 0 after. Time: 9, 5, 3, 3, 3, 2; 2 and 1 around the last call
// (found); 8.
void TreeLookupValue_801864D8(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(frame + 8, key);
    g_charge(9);
    g_set_gpr(1, frame);
    g_set_gpr(30, tree);
    g_set_gpr(3, frame + 0x14);
    g_call(NOTHING_RETURN_SELF_80187520);
    g_charge(5);
    g_set_gpr(4, tree);
    g_set_gpr(3, frame + 0x10);
    g_set_gpr(5, frame + 8);
    g_set_gpr(31, 0);
    g_call(FIND_VIA_80187864);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call(COPY_WORD_RETURN_DST_80187828);
    g_charge(3);
    g_set_gpr(4, tree);
    g_set_gpr(3, frame + 0xC);
    g_call(COPY_WORD_FWD_801877FC);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0xC);
    g_call(WORDS_DIFFER_8018764C);
    g_charge(2);
    uint32_t result = 0;
    if (g_gpr(3) & 0xFF) {
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(READ_WORD_PLUS10_80187340);
        g_charge(1);
        result = g_read32(g_gpr(3) + 4);
    }
    g_charge(8);
    G_RETURN(result);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
}
