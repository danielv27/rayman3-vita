// Functions of round 8 batch g, 80189F34-80194C2C, that call other game functions (all
// of them native already): wrappers around the one-word helpers, a find in an ordered
// tree, a construct-in-place of a one-word object, the start of a 0x1C-byte object and
// a choice between two lists. Like word_wrappers_r3e.c, tree_wrappers_r6c.c and
// tree_wrappers_r7d.c, with which they belong. That the one-word objects are iterators
// into a tree or list is the likeliest reading of the shape, a guess, not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; the `mtlr` counts 2. Callers named are
// every direct `bl` site in the binary (tools/blocks.py --callers). Each builds the
// original's stack frame on every path (docs/NATIVE.md, "The stack frame"): back chain,
// return address, saved registers and the temporaries whose addresses go to a callee
// (8018D914, 8018FBD4) at the original's addresses, r1 at the frame during the calls.
// None has a float instruction.
#include <stdbool.h>

#include "guest/guest.h"
#include "native.h"

enum {
    RETURN_SECOND_ARG_801861D4 = 0x801861D4,        // (unused, value) -> value
    STORE_WORD_801875A4 = 0x801875A4,               // (p, value): the word at p = value
    WORDS_EQUAL_80187678 = 0x80187678,              // (p, q) -> the words at p and q equal
    SIGNED_WORD_LESS_801879BC = 0x801879BC,         // (unused, a, b) -> word at a < word at b
    STORE_WORD_8018B384 = 0x8018B384,               // (p, value): the word at p = value
    COPY_WORD_8018B5B0 = 0x8018B5B0,                // (p, q): the word at q to p
    WORDS_EQUAL_8018B5E8 = 0x8018B5E8,              // (p, q) -> the words at p and q equal
    COPY_VIA_STORE_8018D54C = 0x8018D54C,           // (p, q) -> p, the word at q to p
    READ_WORD_8018D618 = 0x8018D618,                // (p) -> the word at p
    COPY_WORD_VIA_HELPERS_8018D6A8 = 0x8018D6A8,    // (p, q) -> p, the word at q to p
    ADDRESS_PLUS_10_8018D9E4 = 0x8018D9E4,          // (node) -> node + 0x10
    LOWER_BOUND_TO_OUT_8018DA10 = 0x8018DA10,       // (out, tree, key) -> out
    WORD_PAIR_EQUAL_8018E618 = 0x8018E618,          // (p, q) -> both words at p and q equal
    RETURN_SECOND_ARG_8018F9F4 = 0x8018F9F4,        // (unused, value) -> value
    READ_WORD_8018FACC = 0x8018FACC,                // (p) -> the word at p
    GET_WORD_805D9948_80190000 = 0x80190000,        // () -> the word at 805D9948
    SET_WORD_80236E68_80190480 = 0x80190480,        // (p): the word at p = 80236E68
    DLIST_INSERT_BEFORE_801906AC = 0x801906AC,      // (node, head): node in front of the list
    READ_WORD_VIA_80192C7C_801929A4 = 0x801929A4,   // (p) -> the word at p
    STORE_WORD_RETURN_P_801929C4 = 0x801929C4,      // (p, value) -> p, the word at p = value
    CONSTRUCT_COPY_IN_PLACE_80192BA0 = 0x80192BA0,  // (p, q) -> p, the word at q to p
    TREE_LOWER_BOUND_80192DF4 = 0x80192DF4,         // (tree, key) -> node

    WORD_80236E58 = 0x80236E58,  // stored at +0 by 80190428 (a class table, a guess)
    LIST_805D6E3C = 0x805D6E3C,  // a list head (.bss): nodes whose word at +0x1C is not -1
    LIST_805D6EA4 = 0x805D6EA4,  // a list head (.bss): nodes whose word at +0x1C is -1
    PAIR_805D9730 = 0x805D9730,  // two words (.sbss, r13 - 0x5850), as in reads_r7e.c
};

// stwu r1, -size(r1) and the return address at sp + 4, as the prologue writes them;
// r1 = the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }

// lwz rN from its slot, as the epilogue does.
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// Calls `callee` with r3 and r4 as given and returns the original r3: 6 before, 7 after.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = r3 during the call).
static void call_return_self(uint32_t callee) {
    uint32_t self = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, self);
    g_charge(6);
    g_call(callee);
    g_charge(7);
    G_RETURN(self);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80189F34 (p, q) -> p: reads the word at q and passes it to StoreWord (p, word) in r4
// (left there, as the original leaves it). The same code as the group of 80188AC4 in
// word_wrappers_r3e.c. 11 callers: 80189D10, 80189FDC, 8018A028, 8018A03C, 80193950,
// 80193ABC, 80193B30, 80193D48, 8019435C, 801943CC, 80194410. Time: 7 before the call,
// 7 after. Frame 0x10: back chain, return address, r31 at +0xC (r31 = p during the call).
void CopyViaStoreWordReturnSelf_80189F34(void) {
    uint32_t self = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, self);
    g_charge(7);
    g_set_gpr(4, g_read32(G_ARG(1)));
    g_call(STORE_WORD_801875A4);
    g_charge(7);
    G_RETURN(self);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8018A0CC (p, value) -> p: StoreWord (p, value). Callers: 8018A0B4, 8018A124, 80193BA8,
// 80193D3C, 80193FA4. Time: 6 before the call, 7 after.
void StoreWordReturnSelf_8018A0CC(void) { call_return_self(STORE_WORD_801875A4); }

// 8018B354 (p, value) -> p: StoreWord_8018B384 (p, value). Callers: 8018B330, 8018B410,
// 8018B724. Time: 6 before the call, 7 after.
void StoreWordReturnSelf_8018B354(void) { call_return_self(STORE_WORD_8018B384); }

// 8018B580 (p, q) -> p: CopyWord_8018B5B0 (p, q). Callers: 8018B55C, 8018B68C, 8018B6D0,
// 8018B6E4. Time: 6 before the call, 7 after.
void CopyWordReturnSelf_8018B580(void) { call_return_self(COPY_WORD_8018B5B0); }

// 8018FA9C (p, value) -> p: StoreWord (p, value). 11 callers: 8018FA84, 8018FC28,
// 801B24C8, 801B6AC0, 801B6B54, 801B6BE8, 801B6C7C, 801B6D10, 801B6DA4, 801B6E38,
// 801B6ECC. Time: 6 before the call, 7 after.
void StoreWordReturnSelf_8018FA9C(void) { call_return_self(STORE_WORD_801875A4); }

// 8018A960 (unused, where, src) -> where: p = ReturnSecondArg_801861D4 (4, where),
// which is where; if that is not null, the word at src is stored at it. Returns p. (A
// one-word object built in place at `where` as a copy of the one at src, by the shape:
// the 4 reads as the object's size. The same code as ConstructCopyInPlace_80192BA0
// with the arguments one register on.) Caller:
// 8018B318 (in 8018B2B4). Time: 9 before the call, then 2, 3 for the store, 9 at the
// end: 20 or 23.
// Frame 0x30, as the original's: back chain, return address, r31 at +0x2C and r30 at
// +0x28 (r31 = the frame's address, r30 = src during the call); when p is not null the
// frame's address is also stored at +0x1C, before the store at p.
void ConstructCopyInPlace_8018A960(void) {
    uint32_t src = G_ARG(2);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, frame);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, src);
    g_charge(9);
    g_set_gpr(3, 4);
    g_call(RETURN_SECOND_ARG_801861D4);
    uint32_t p = g_gpr(3);
    if (p != 0) {
        g_charge(14);
        uint32_t word = g_read32(src);
        g_write32(frame + 0x1C, frame);
        g_write32(p, word);
    } else {
        g_charge(11);
    }
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    g_set_gpr(1, sp);
}

// 8018B5BC (p, q) -> 1 when the words at p and q differ, 0 when they are equal: the
// low byte of WordsEqual_8018B5E8 (p, q), turned round. Callers: 8018855C (in
// 80188494), 8018B548 (in 8018B4E8). Time: 4 before the call, 8 after.
// Frame 0x10: back chain, return address.
void WordsDiffer_8018B5BC(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(WORDS_EQUAL_8018B5E8);
    g_charge(8);
    G_RETURN((g_gpr(3) & 0xFF) == 0 ? 1 : 0);
    g_set_gpr(1, sp);
}

// 8018D914 (out, tree, key) -> out: a find in the ordered tree at `tree`; key points to
// the key (a signed word). It takes it = the lower bound of key
// (LowerBoundToOut_8018DA10) and end (the word at tree, through
// CopyWordViaHelpers_8018D6A8); if it equals end, or the key is less than the word at
// it's node + 0x10 (SignedWordLess_801879BC (tree + 0xD, key, node + 0x10)), the result
// is end (fetched again from tree), otherwise it. The result is copied to out
// (CopyViaStoreWordReturnSelf_8018D54C), whose result, out, is returned as it comes.
// The same code as TreeFind_8018A29C with other helpers. The temporaries are in the
// original's 0x30-byte frame: the lower bound at +0x10, its copy at +0x14, end at +0xC,
// the second end at +8. Calls pass r4/r5 as the original leaves them (r4 and r5 still
// holding tree and key for the first, r5 as the previous callee leaves it for the
// others that do not set it). Caller: 8018E00C (in 8018DFF8).
// Time: 12 + 3 + 4 + 3 + 2 before the branch; then when it equals end 1 + 2 + 3, 2, 2
// and 9 (43 in all); when key is less 2, 1, 4, 2, 1, then 2 + 3, 2, 2 and 9 (52); when
// it is found 2, 1, 4, 2, then 2 + 1, 2 and 9 (47).
// The rest of the frame as the original's: back chain, return address, r31 at +0x2C,
// r30 +0x28, r29 +0x24, r28 +0x20 (r30 = key, r29 = tree, r28 = out during the calls;
// r31 = 0 from the third call on, 1 once the result is end). The two callees called
// twice name their sites.
void TreeFind_8018D914(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, key);
    save_reg(29, frame + 0x24);
    g_set_gpr(29, tree);
    save_reg(28, frame + 0x20);
    g_set_gpr(28, out);
    g_charge(12);
    g_set_gpr(3, frame + 0x10);
    g_call(LOWER_BOUND_TO_OUT_8018DA10);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call_from(COPY_VIA_STORE_8018D54C, 0x8018D94C);
    g_charge(4);
    g_set_gpr(4, tree);
    g_set_gpr(3, frame + 0xC);
    g_set_gpr(31, 0);
    g_call_from(COPY_WORD_VIA_HELPERS_8018D6A8, 0x8018D95C);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0xC);
    g_call(WORDS_EQUAL_80187678);
    g_charge(2);
    bool use_end;
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        use_end = true;
    } else {
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(READ_WORD_8018D618);
        g_charge(1);
        g_call(ADDRESS_PLUS_10_8018D9E4);
        g_charge(4);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(4, key);
        g_set_gpr(3, tree + 0xD);
        g_call(SIGNED_WORD_LESS_801879BC);
        g_charge(2);
        use_end = (g_gpr(3) & 0xFF) != 0;
        if (use_end)
            g_charge(1);
    }
    if (use_end)
        g_set_gpr(31, 1);
    g_charge(2);
    uint32_t source;
    if (use_end) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 8);
        g_call_from(COPY_WORD_VIA_HELPERS_8018D6A8, 0x8018D9AC);
        g_charge(2);
        source = frame + 8;
    } else {
        g_charge(1);
        source = frame + 0x14;
    }
    g_charge(2);
    g_set_gpr(4, source);
    g_set_gpr(3, out);
    g_call_from(COPY_VIA_STORE_8018D54C, 0x8018D9C0);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    load_reg(28, frame + 0x20);
    g_set_gpr(1, sp);
    g_charge(9);
}

// 8018F738 () -> the word at 805D9948 (GetWord805D9948) with 0 and 1 changed over: 1
// gives 0, 0 gives 1, 2 gives 2, and any other value (compared as signed) comes back as
// it is. What the word means is not known. Callers: 80039908, 8003ADA4, 80061C14,
// 80061C54, 80066694. Time: 4 before the call; after it 9 for 1, 12 for 0 and for 2,
// 10 for 3 and above, 11 for a negative value. Frame 0x10: back chain, return address.
void GetWord805D9948_Swap01_8018F738(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(GET_WORD_805D9948_80190000);
    g_set_gpr(1, sp);
    int32_t value = (int32_t)g_gpr(3);
    if (value == 1) {
        g_charge(9);
        G_RETURN(0);
    } else if (value >= 1) {
        if (value >= 3) {
            g_charge(10);
        } else {
            g_charge(12);
            G_RETURN(2);
        }
    } else if (value >= 0) {
        g_charge(12);
        G_RETURN(1);
    } else {
        g_charge(11);
    }
}

// 8018FBD4 (p) -> p + 0x10, through ReturnSecondArg_8018F9F4 (frame + 8, p + 0x10),
// whose first argument (the address of a slot in the original's 0x10-byte frame) it
// does not read. The same code as AddressPlus10Via8018E024_8018D9E4. Callers: 8018FB6C
// (in 8018FB04), 8018FC7C (in 8018FC40). Time: 7 before the call, 5 after.
// Frame 0x10: back chain, return address; the slot at +8 is not written.
void AddressPlus10Via8018F9F4_8018FBD4(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    g_charge(7);
    g_set_gpr(3, frame + 8);
    g_set_gpr(4, p + 0x10);
    g_call(RETURN_SECOND_ARG_8018F9F4);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8018FCC8 (p) -> the word at p (ReadWord_8018FACC), plus 4. Caller: 8018FC58 (in
// 8018FC40). Time: 4 before the call, 6 after. Frame 0x10: back chain, return address.
void ReadWordPlus4_8018FCC8(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(READ_WORD_8018FACC);
    g_charge(6);
    G_RETURN(g_gpr(3) + 4);
    g_set_gpr(1, sp);
}

// 80190428 (p) -> p: SetWord80236E68_80190480 (p) stores 80236E68 at p; then 80236E58
// goes to p + 0 and zero to the six words p + 4 to p + 0x18, in rising order. The start
// of a 0x1C-byte object by the shape (the callee the same for its base, the two words
// class tables; 80190574 calls this on 0x1C bytes it has just got and then calls
// through the table); a guess. Callers: 801905B4, 80190640, 80190708, 80190764,
// 80191E6C. Time: 6 before the call, 17 after.
// The original saves r31 in its frame, at the caller's stack pointer - 4, and the game
// later copies a byte of that dead word into data (805D6CBD): the whole-run comparison
// showed the byte (2026-12-16). Frame 0x10, as the original's: back chain, return
// address, r31 at +0xC (that word; r31 = p during the call).
void Object1C_Start_80190428(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    g_call(SET_WORD_80236E68_80190480);
    g_charge(17);
    g_write32(p, WORD_80236E58);
    for (uint32_t offset = 4; offset <= 0x18; offset += 4)
        g_write32(p + offset, 0);
    G_RETURN(p);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80191ABC (node): DListInsertBefore_801906AC (node, head) with head = 805D6EA4 when
// the word at node + 0x1C is -1, else 805D6E3C: the node goes to the front of one of
// two lists. What the word at +0x1C and the two lists are is not known. r3 is left as
// the callee leaves it, which is node (it does not change r3). Callers: 80185778 (in
// 80185748), 801858E8 (in 8018584C), 80191B48 and 80191B7C (in 80191B00). Time: 6 + 3
// before the call; after it 1 + 5 for -1, 5 otherwise.
// Frame 0x10: back chain, return address. The two calls name their sites.
void AddToListByField1C_80191ABC(void) {
    uint32_t node = G_ARG(0);
    uint32_t sp = enter_frame(0x10);
    if (g_read32(node + 0x1C) == 0xFFFFFFFF) {
        g_charge(9);
        g_set_gpr(4, LIST_805D6EA4);
        g_call_from(DLIST_INSERT_BEFORE_801906AC, 0x80191ADC);
        g_charge(6);
    } else {
        g_charge(9);
        g_set_gpr(4, LIST_805D6E3C);
        g_call_from(DLIST_INSERT_BEFORE_801906AC, 0x80191AEC);
        g_charge(5);
    }
    g_set_gpr(1, sp);
}

// 80192964 (p, q) -> p: x = ReadWordVia80192C7C_801929A4 (q), the word at q; then the
// word at x is read and stored at p by StoreWordReturnP_801929C4 (p, word), whose
// result, p, is returned as it comes. Callers: 801926DC, 8019285C, 80192ED4, 80192FB4,
// 801930A0. Time: 7 before the first call, 4 before the second, 6 after.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = p during the calls).
void CopyWordBehind_80192964(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(7);
    g_set_gpr(3, G_ARG(1));
    g_call(READ_WORD_VIA_80192C7C_801929A4);
    g_charge(4);
    g_set_gpr(4, g_read32(g_gpr(3)));
    g_set_gpr(3, p);
    g_call(STORE_WORD_RETURN_P_801929C4);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80192B78 (unused, p, q) -> p: ConstructCopyInPlace_80192BA0 (p, q), called with r5
// still holding q; its result is returned as it comes. Caller: 80192A48 (in 801929F4).
// Time: 6 before the call, 5 after. Frame 0x10: back chain, return address.
void CallConstructCopyInPlace_80192B78(void) {
    uint32_t sp = g_gpr(1);
    g_set_gpr(3, g_gpr(4));
    g_set_gpr(4, g_gpr(5));
    enter_frame(0x10);
    g_charge(6);
    g_call(CONSTRUCT_COPY_IN_PLACE_80192BA0);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80192DB4 (out, tree, key) -> out: node = TreeLowerBound_80192DF4 (tree, key), called
// with r5 still holding key; then StoreWordReturnP_801929C4 (out, node) as it comes,
// called with the other registers as the first callee leaves them. The same code as
// LowerBoundToOut_8018DA10 for another tree. Caller: 80192D10 (in 80192CE4). Time: 8
// before the first call, 3 before the second, 6 after.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = out during the calls).
void LowerBoundToOut_80192DB4(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    g_charge(8);
    g_set_gpr(3, tree);
    g_set_gpr(4, key);
    g_call(TREE_LOWER_BOUND_80192DF4);
    uint32_t node = g_gpr(3);
    g_charge(3);
    g_set_gpr(4, node);
    g_set_gpr(3, out);
    g_call(STORE_WORD_RETURN_P_801929C4);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80194C2C (p) -> 1 when the two words at p equal the two at 805D9730, else 0:
// WordPairEqual_8018E618 (p, 805D9730), its result returned as it comes. Caller:
// 80194BDC (in 80194BC4), with p = an object + 4. Time: 5 before the call, 5 after.
// Frame 0x10: back chain, return address.
void EqualsPair805D9730_80194C2C(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(5);
    g_set_gpr(4, PAIR_805D9730);
    g_call(WORD_PAIR_EQUAL_8018E618);
    g_set_gpr(1, sp);
    g_charge(5);
}
