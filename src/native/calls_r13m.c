// Round 13 batch m: short functions of 8019447C-801972B8 that call other game functions.
// Many of them work on the sorted containers of round 11 (a tree whose end node is
// 80238FC8; a node has its left child at +0, its right child at +8 and its key from
// +0x10) and on counted strings (a word holding the text's address, where the word at
// 805D83A8 stands for "no text of its own"); what the containers hold is not known.
// Several take the memory-allocation path: 80196798 and 80196808 call 800101AC once
// (guarded by the byte at 805D96E8) and then 8006D264 (n), which by the callers here
// hands out n bytes; 801968E4 and 80196964 give a block back through 8006D374 and
// 80010688. That they allocate and free is a guess from how the results are used.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block holding a call is charged
// before the call, the callee passes its own time; `mtlr` counts 2. Callers named are
// every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds its original's stack frame around its calls on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there, and
// temporaries whose address goes to a callee written where the original writes them.
// At the end the saved registers are loaded back from their slots, as the original
// does, and r1 is put back. Each callee gets the argument registers as the original
// leaves them; registers the original does not set before a call are left as they
// are. Every function is declared INT: r3 is left on every path as the original
// leaves it (the function's own result, or what the last callee left).
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ALLOC_INIT_800101AC = 0x800101AC,    // (): run once before the first allocation
    CALL_80010508 = 0x80010508,
    CALL_800105E4 = 0x800105E4,          // (p): on the other thread's path of 8019691C
    FREE_80010688 = 0x80010688,          // (block): gives a block back (a guess)
    IS_THREAD_803D10D0_80010C98 = 0x80010C98,  // IsThread803D10D0 (native)
    STRLEN_800187A0 = 0x800187A0,        // strlen
    CALL_8001EB04 = 0x8001EB04,          // only on the unreachable handler path
    ALLOC_8006D264 = 0x8006D264,         // (n) -> block (a guess)
    CALL_8006D374 = 0x8006D374,          // (&block)
    CALL_801861D0 = 0x801861D0,          // only on the unreachable handler path
    STORE_FIELD0C_80187690 = 0x80187690, // StoreField0C (native)
    SET_BYTE4_80187698 = 0x80187698,     // SetByte4 (native)
    READ_WORD_8018E798 = 0x8018E798,     // ReadWord (native)
    CALL_801920B0 = 0x801920B0,
    ASSIGN_TEXT_80192114 = 0x80192114,   // (string, text, length)
    STRING_LENGTH16_80192180 = 0x80192180,  // StringLength16 (native)
    STORE_TWO_WORDS_801921B8 = 0x801921B8,  // StoreTwoWords (native)
    COPY_WORD_RETURN_P_80192738 = 0x80192738,  // CopyWordReturnP (native)
    CALL_80193174 = 0x80193174,
    CALL_80194074 = 0x80194074,
    CALL_801941F0 = 0x801941F0,
    CALL_8019454C = 0x8019454C,          // in this batch
    CALL_80194BC4 = 0x80194BC4,          // in this batch
    EQUALS_PAIR_80194C2C = 0x80194C2C,   // EqualsPair805D9730 (native)
    CALL_80194CC0 = 0x80194CC0,
    CALL_80194FC4 = 0x80194FC4,
    CALL_801951B0 = 0x801951B0,
    CALL_80195334 = 0x80195334,          // in this batch
    CALL_80195A50 = 0x80195A50,
    STORE_WORD_BEHIND_80195C48 = 0x80195C48,  // StoreWordBehindViaHelpers (native)
    READ_WORD_VIA_80195C88 = 0x80195C88, // ReadWordVia80195F94 (native)
    READ_WORD_PLUS8_80195E38 = 0x80195E38,  // ReadWordPlus8 (native)
    CALL_80195E84 = 0x80195E84,          // in this batch
    NEW_NODE_80195F14 = 0x80195F14,      // in this batch
    READ_WORD_80195F94 = 0x80195F94,     // ReadWord (native)
    CALL_80195FC0 = 0x80195FC0,          // in this batch
    COPY_WORD_AND_BYTE_FROM_801959D8 = 0x801959D8,  // CopyWordAndByteFrom (native)
    CALL_80196014 = 0x80196014,
    ERASE_TREE_80196168 = 0x80196168,    // in this batch (calls itself)
    DESTROY_NODE_801961F0 = 0x801961F0,  // in this batch
    CALL_EMPTY_WITH_SECOND_80196218 = 0x80196218,  // CallEmptyWithSecond (native)
    STORE_WORD_READ_AT_801962E0 = 0x801962E0,  // StoreWordReadAt (native)
    STORE_WORD_801964C0 = 0x801964C0,    // StoreWord (native)
    INIT_TREE_801964C8 = 0x801964C8,     // in this batch
    RESET_TREE_8019652C = 0x8019652C,    // in this batch
    COPY_WORD_AND_BYTE_801965B0 = 0x801965B0,  // CopyWordAndByte (native)
    RETURN_SECOND_ARG_801965F4 = 0x801965F4,   // ReturnSecondArg (native)
    ALLOCATE_8019660C = 0x8019660C,      // in this batch
    DEALLOCATE_80196630 = 0x80196630,    // in this batch
    CALL_801966A8 = 0x801966A8,
    ALLOC_80196798 = 0x80196798,         // in this batch
    FREE_VIA_LOCAL_801967E0 = 0x801967E0,  // Call8006D374OnLocalCopy (native)
    ALLOC_80196808 = 0x80196808,         // in this batch
    CALL_80196878 = 0x80196878,
    FREE_801968E4 = 0x801968E4,          // in this batch
    FILL_BYTES_801969FC = 0x801969FC,    // FillBytes (native)
    COPY_PAIR_80199064 = 0x80199064,     // CopyPair (native)
    CALL_8019A07C = 0x8019A07C,
    TREE_FIND_PAIR_VALUE_8019A884 = 0x8019A884,  // TreeFindPairValue (native)
    CALL_8019ABA8 = 0x8019ABA8,
    INIT_WITH_PARTS_801D1598 = 0x801D1598,  // InitWithParts (native)
    SET_FIELD8_FROM_CALL_801D145C = 0x801D145C,  // SetField8FromCall (native)

    TREE_END = 0x80238FC8,               // the end node of every tree
    HI_80240000 = 0x80240000,            // the `lis` half of TREE_END, left in r4
    NO_TEXT_805D83A8 = 0x805D83A8,       // a word: the text of a string with none
    BYTE_805D96C8 = 0x805D96C8,
    ALLOC_READY_805D96E8 = 0x805D96E8,   // byte: 800101AC has run
    FREE_LIST_805D96FC = 0x805D96FC,     // a list of blocks linked by their word +0xC
    FREE_LIST_805D9700 = 0x805D9700,     // a list of blocks linked by their word +0
    BUFFER_805D9708 = 0x805D9708,        // a 0x20-byte block, made on first use
};

// ---------------------------------------------------------------------------------
// Frames

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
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

// ---------------------------------------------------------------------------------
// Frames of 0x10 bytes with nothing saved: one call, its result returned as it comes

// 8019452C (...) -> 80196878 (...), the arguments as they come. Caller: 80193534 (in
// 80193508). Time: 4, 5.
void Call80196878_8019452C(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80196878);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80194B30 (p) -> 801968E4 (p). Caller: 80194B10 (in 80194AC0). Time: 4, 5.
void Call801968E4_80194B30(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(FREE_801968E4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80195908 (p) -> 80195FC0 (p). Caller: 80195874 (in 8019577C). Time: 4, 5.
void Call80195FC0_80195908(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80195FC0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80194F7C (p) -> 80194CC0 (p, the word at p + 0x34). Callers: 80194CA4 (in 80194C50),
// 80194EF0 (in 80194E30). Time: 5, 5.
void CallWithWord34_80194F7C(void) {
    uint32_t p = G_ARG(0);
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(4, g_read32(p + 0x34));
    g_call(CALL_80194CC0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80195E5C (_, a, b) -> 80195E84 (a, b), r5 left = b. Caller: 80195D2C (in 80195CD8).
// Time: 6, 5.
void CallWithSecondThird_80195E5C(void) {
    uint32_t a = G_ARG(1), b = G_ARG(2);
    g_charge(6);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80195E84);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801961F0 (tree, node) -> 80196630 (tree + 0xC, node, 1): gives a tree's node back
// through the tree's allocator at +0xC (by 80196630, a guess). Callers: 801961C0 (in
// 80196168), 801962A8 (in 80196240), 8019647C (in 80196420). Time: 6, 5.
void DestroyNode_801961F0(void) {
    uint32_t t = G_ARG(0);
    g_charge(6);
    g_set_gpr(5, 1);
    g_set_gpr(3, t + 0xC);
    uint32_t sp = enter_frame(0x10);
    g_call(DEALLOCATE_80196630);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8019660C (_, n) -> 80196798 (n): r4 left = n. Caller: 80195F38 (in 80195F14).
// Time: 5, 5.
void AllocateSecond_8019660C(void) {
    uint32_t n = G_ARG(1);
    g_charge(5);
    g_set_gpr(3, n);
    uint32_t sp = enter_frame(0x10);
    g_call(ALLOC_80196798);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80196630 (_, block, _) -> 801967E0 (block): r4 left = block. Callers: 80196204 (in
// 801961F0), 801BF1F0 (in 801BF128). Time: 5, 5.
void DeallocateSecond_80196630(void) {
    uint32_t p = G_ARG(1);
    g_charge(5);
    g_set_gpr(3, p);
    uint32_t sp = enter_frame(0x10);
    g_call(FREE_VIA_LOCAL_801967E0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Frames of 0x10 bytes with r31 (at +0xC) and maybe r30 (at +8) saved

// 8019447C (a, b) -> a: 801920B0 (a, b), then a's word +4 = b's word +4. r31 = b and
// r30 = a during the call. Caller: 80194028 (in 80193FE4). Time: 8, 10.
void CallThenCopyWord4_8019447C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, b);
    save_reg(30, fr + 8);
    g_set_gpr(30, a);
    g_call(CALL_801920B0);
    g_charge(10);
    g_write32(a + 4, g_read32(b + 4));
    G_RETURN(a);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 8019454C (a, b, c) -> a: 80194074 (a, b, 0, c). r31 = a during the call. Caller:
// 801944F8 (in 801944C0). Time: 8, 7.
void CallWithZeroThird_8019454C(void) {
    uint32_t a = G_ARG(0), c = G_ARG(2);
    g_charge(8);
    g_set_gpr(6, c);
    g_set_gpr(5, 0);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, a);
    g_call(CALL_80194074);
    g_charge(7);
    G_RETURN(a);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 801959A0 (a, b, c) -> a: 801964C8 (a, b, 0, c). r31 = a during the call. Caller:
// 80196704 (in 801966C8). Time: 8, 7.
void InitTreeWithZero_801959A0(void) {
    uint32_t a = G_ARG(0), c = G_ARG(2);
    g_charge(8);
    g_set_gpr(6, c);
    g_set_gpr(5, 0);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, a);
    g_call(INIT_TREE_801964C8);
    g_charge(7);
    G_RETURN(a);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// The guarded pair 80194B70 and 80196654 (p, s) -> p: when p is not 0, first (p's
// word +0, for 80194B70; p, 0, for 80196654), and when s as a signed halfword is above
// 0, then second (p). r31 = s and r30 = p during the calls. Time: 8; 2, the call, 2;
// 2, the call; 8.
static void guarded_pair(int word0, uint32_t first, uint32_t second) {
    uint32_t p = G_ARG(0), s = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, s);
    save_reg(30, fr + 8);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(2);
        if (word0) {
            g_set_gpr(3, g_read32(p));
            g_call(CALL_80194BC4);
        } else {
            g_set_gpr(4, 0);
            g_call(CALL_80194FC4);
        }
        g_charge(2);
        if ((int16_t)s > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            if (second == CALL_80010508)
                g_call(CALL_80010508);
            else
                g_call(CALL_801966A8);
        }
    }
    g_charge(8);
    G_RETURN(p);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
    (void)first;
}

// 80194B70 (p, s) -> p: 80194BC4 (p's word +0), then 80010508 (p) when s > 0 (signed
// halfword). By the shape a destructor (release what p holds, free p when asked), a
// guess. Callers: 80194AF4 (in 80194AC0), 801B473C (in 801B3BAC), 801B48C0 (in
// 801B4808), 801CF350 (in 801CF2F4), 801CFC60 (in 801CFC04).
void ReleaseAndMaybeFree_80194B70(void) {
    guarded_pair(1, CALL_80194BC4, CALL_80010508);
}

// 80196654 (p, s) -> p: 80194FC4 (p, 0), then 801966A8 (p) when s > 0 (signed
// halfword). Caller: 80195638 (in 8019555C).
void ReleaseAndMaybeFree_80196654(void) {
    guarded_pair(0, CALL_80194FC4, CALL_801966A8);
}

// 80194BC4 (p): unless 80194C2C (p + 4) returns a nonzero low byte, p's word +0 is
// counted down (read again after the store); when it reaches 0 and p's word +0xC is 0,
// 8019A07C (8019ABA8 (), p). By the shape a reference count whose last release hands p
// to an owner (a guess). r3 is left as the original leaves it: 80194C2C's result, the
// count before the decrement, or 8019A07C's result. r31 = p during the calls. Caller:
// 80194B94 (in 80194B70). Time: 7, the call, 2; then 6 on a nonzero byte; else 6,
// and 6 when the count is not 0; else 3, and 6 when the word +0xC is not 0; else 1,
// the call, 2, the call, 6.
void ReleaseReference_80194BC4(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(3, p + 4);
    g_call(EQUALS_PAIR_80194C2C);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(6);
        uint32_t count = g_read32(p);
        g_set_gpr(3, count);
        g_write32(p, count - 1);
        if ((int32_t)g_read32(p) == 0) {
            g_charge(3);
            if (g_read32(p + 0xC) == 0) {
                g_charge(1);
                g_call(CALL_8019ABA8);
                g_charge(2);
                g_set_gpr(4, p);
                g_call(CALL_8019A07C);
            }
        }
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 80195170 (a, b) -> a: 801951B0 (a, ReadWord (b)); r4 = b during the first call.
// r31 = a during the calls. Caller: 80194EA0 (in 80194E30). Time: 7, 3, 7.
void AssignFromWord_80195170(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, a);
    g_set_gpr(3, b);
    g_call(READ_WORD_8018E798);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, a);
    g_call(CALL_801951B0);
    g_charge(7);
    G_RETURN(a);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 80195234 (s, text): when s's word +0 is not the word at 805D83A8, 801967E0 (that
// word, text) gives it back; then s's word +0 = text, or the word at 805D83A8 (read
// again) when text is 0. r3 is left as 801967E0 leaves it, or s's old word when there
// was no call. r31 = text and r30 = s during the call. Caller: 80195218 (in 801951B0).
// Time: 11; 1, the call; 2; 3 (text 0) or 1; 7.
void SetText_80195234(void) {
    uint32_t s = G_ARG(0), text = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, text);
    save_reg(30, fr + 8);
    g_set_gpr(30, s);
    uint32_t none = g_read32(NO_TEXT_805D83A8);
    uint32_t old = g_read32(s);
    g_set_gpr(3, old);
    if (old != none) {
        g_charge(1);
        g_call(FREE_VIA_LOCAL_801967E0);
    }
    g_charge(2);
    if (text == 0) {
        g_charge(3);
        g_write32(s, g_read32(NO_TEXT_805D83A8));
    } else {
        g_charge(1);
        g_write32(s, text);
    }
    g_charge(7);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 80195294 (s, text, n) -> s: 80192114 (s, text, n), then, when n is not 0, the byte at
// s's word +0 plus n = 0 (the end of the copied text, by the look of it). r31 = n and
// r30 = s during the call. Caller: 80194E94 (in 80194E30). Time: 8; 2; 3 when n is
// not 0; 8.
void AssignTextAndEnd_80195294(void) {
    uint32_t s = G_ARG(0), n = G_ARG(2);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, n);
    save_reg(30, fr + 8);
    g_set_gpr(30, s);
    g_call(ASSIGN_TEXT_80192114);
    g_charge(2);
    if (n != 0) {
        g_charge(3);
        uint32_t text = g_read32(s);
        g_set_gpr(3, text);
        g_write8(text + n, 0);
    }
    g_charge(8);
    G_RETURN(s);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 801952E4 (s, text) -> s: 80195334 (s, text, strlen (text)); r4 = text during strlen.
// r31 = text and r30 = s during the calls. Caller: 80194E6C (in 80194E30). Time: 9, 4,
// 8.
void AssignString_801952E4(void) {
    uint32_t s = G_ARG(0), text = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, text);
    save_reg(30, fr + 8);
    g_set_gpr(30, s);
    g_set_gpr(3, text);
    g_call(STRLEN_800187A0);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, s);
    g_set_gpr(4, text);
    g_call(CALL_80195334);
    g_charge(8);
    G_RETURN(s);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 80195334 (s, text, n): 80192114 (s, text, n), then, when s's word +0 as it was before
// that call is not the word at 805D83A8, 801967E0 (that old word) gives it back (r4 as
// 80192114 left it). r3 is left as the last callee leaves it. r31 = the old word during
// both calls. Caller: 80195314 (in 801952E4). Time: 6; 3; 2 and the call; 6.
void AssignTextFreeOld_80195334(void) {
    uint32_t s = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    uint32_t old = g_read32(s);
    g_set_gpr(31, old);
    g_call(ASSIGN_TEXT_80192114);
    g_charge(3);
    if (old != g_read32(NO_TEXT_805D83A8)) {
        g_charge(2);
        g_set_gpr(3, old);
        g_call(FREE_VIA_LOCAL_801967E0);
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 80195048 (a, b) -> a: InitWithParts (a, 1); 801941F0 (a + 0x20, b); the byte at
// a + 0x24 = 0; and when StringLength16 (a + 0x20) has a nonzero low halfword, the byte
// at a + 0x24 = SetField8FromCall (a, ReadWord (a + 0x20)). r31 = b and r30 = a during
// the calls. Caller: 80194C64 (in 80194C50). Time: 9, 3, 4, 2; 2, 3, 1; 8.
void InitWithText_80195048(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, b);
    g_set_gpr(4, 1);
    save_reg(30, fr + 8);
    g_set_gpr(30, a);
    g_call(INIT_WITH_PARTS_801D1598);
    g_charge(3);
    g_set_gpr(4, b);
    g_set_gpr(3, a + 0x20);
    g_call(CALL_801941F0);
    g_charge(4);
    g_set_gpr(3, a + 0x20);
    g_write8(a + 0x24, 0);
    g_call(STRING_LENGTH16_80192180);
    g_charge(2);
    if ((g_gpr(3) & 0xFFFF) != 0) {
        g_charge(2);
        g_set_gpr(3, a + 0x20);
        g_call(READ_WORD_8018E798);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, a);
        g_call(SET_FIELD8_FROM_CALL_801D145C);
        g_charge(1);
        g_write8(a + 0x24, (uint8_t)g_gpr(3));
    }
    g_charge(8);
    G_RETURN(a);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 80195F14 (tree, parent, value) -> node: node = 8019660C (tree + 0xC, 0x18) (a new
// node of 0x18 bytes from the tree's allocator at +0xC, r5 = value left set), its word
// +4 = parent, then StoreField0C (node, value). r31 = value and r30 = parent during the
// first call, r31 = node during the second. Callers: 80195D08 (in 80195CD8), 80196550
// (in 8019652C). Time: 10, 4, 8.
void NewNode_80195F14(void) {
    uint32_t t = G_ARG(0), parent = G_ARG(1), value = G_ARG(2);
    g_charge(10);
    g_set_gpr(3, t + 0xC);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, value);
    save_reg(30, fr + 8);
    g_set_gpr(30, parent);
    g_set_gpr(4, 0x18);
    g_call(ALLOCATE_8019660C);
    g_charge(4);
    uint32_t node = g_gpr(3);
    g_write32(node + 4, parent);
    g_set_gpr(4, value);
    g_set_gpr(31, node);
    g_call(STORE_FIELD0C_80187690);
    g_charge(8);
    G_RETURN(node);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 8019652C (tree): an empty tree: header = 80195F14 (tree, 80238FC8, 0); StoreWord
// (tree, header); the word +8 = 0; then the word at 80195C88 (tree) = ReadWord (tree)
// and the word at 80195E38 (tree) = ReadWord (tree) (the header's links pointing at
// itself, by the look of it). r3 is left as 80195E38 leaves it. r30 = tree during the
// calls; r31 = the first ReadWord during 80195C88 and the second ReadWord, the second
// during 80195E38. Caller: 80196508 (in 801964C8). Time: 10, 3, 4, 3, 3, 3, 8.
void ResetTree_8019652C(void) {
    uint32_t t = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_set_gpr(4, TREE_END);
    g_set_gpr(5, 0);
    save_reg(31, fr + 0xC);
    save_reg(30, fr + 8);
    g_set_gpr(30, t);
    g_call(NEW_NODE_80195F14);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, t);
    g_call(STORE_WORD_801964C0);
    g_charge(4);
    g_set_gpr(3, t);
    g_write32(t + 8, 0);
    g_call_from(READ_WORD_80195F94, 0x8019656C);
    g_charge(3);
    uint32_t first = g_gpr(3);
    g_set_gpr(31, first);
    g_set_gpr(3, t);
    g_call(READ_WORD_VIA_80195C88);
    g_charge(3);
    g_write32(g_gpr(3), first);
    g_set_gpr(3, t);
    g_call_from(READ_WORD_80195F94, 0x80196584);
    g_charge(3);
    uint32_t second = g_gpr(3);
    g_set_gpr(31, second);
    g_set_gpr(3, t);
    g_call(READ_WORD_PLUS8_80195E38);
    g_charge(8);
    g_write32(g_gpr(3), second);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 80196798 and 80196808 (n): once (the byte at 805D96E8 is 0: it is set to 1 first)
// 800101AC (n), then 8006D264 (n), whose result is left in r3. r31 = n during the
// calls. Time: 8; 3 and the call; 2; 6.
static void allocate(void) {
    uint32_t n = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, n);
    if (g_read8(ALLOC_READY_805D96E8) == 0) {
        g_charge(3);
        g_write8(ALLOC_READY_805D96E8, 1);
        g_call(ALLOC_INIT_800101AC);
    }
    g_charge(2);
    g_set_gpr(3, n);
    g_call(ALLOC_8006D264);
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 80196798 (n) -> block. 178 direct callers (8019214C in 80192114, 8019661C in
// 8019660C, ...).
void Allocate_80196798(void) { allocate(); }

// 80196808 (n) -> block, the same code at another address. 6 direct callers
// (80196E5C in 80196E34, 80196E98 in 80196E70, ...).
void Allocate_80196808(void) { allocate(); }

// 801968E4 and 80196964 (block): the block is stored at frame + 8 and 8006D374 (frame
// + 8) is called with its address; then, when the word there (read again) is not 0,
// 80010688 (that word). r3 is left as the word, or as 80010688 leaves it. Time: 6; 3;
// 1 and the call; 5.
static void free_block(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_write32(fr + 8, p);
    g_set_gpr(3, fr + 8);
    g_call(CALL_8006D374);
    g_charge(3);
    uint32_t w = g_read32(fr + 8);
    g_set_gpr(3, w);
    if (w != 0) {
        g_charge(1);
        g_call(FREE_80010688);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801968E4 (block). 172 direct callers (80194B3C in 80194B30, ...).
void FreeBlock_801968E4(void) { free_block(); }

// 80196964 (block), the same code at another address. 33 direct callers.
void FreeBlock_80196964(void) { free_block(); }

// 8019691C (n) -> block: 8006D264 (n) when IsThread803D10D0 (n) has a nonzero low byte,
// else 800105E4 (n). r31 = n during the calls. 12 direct callers. Time: 6; 2; 2, the
// call, 1 or 2, the call; 6.
void AllocateByThread_8019691C(void) {
    uint32_t n = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, n);
    g_call(IS_THREAD_803D10D0_80010C98);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        g_set_gpr(3, n);
        g_call(ALLOC_8006D264);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, n);
        g_call(CALL_800105E4);
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 80196E34 and 80196E70 (n) -> block: the first block of the list at `head` (taken
// off: the head = its word at +`link`), or, when the list is empty, 80196808 (n) (r4 =
// 0). Time: 6; 4 or 1 and the call; 5.
static void take_or_allocate(uint32_t head, uint32_t link) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t first = g_read32(head);
    g_set_gpr(4, first);
    if (first != 0) {
        g_charge(4);
        uint32_t next = g_read32(first + link);
        g_set_gpr(3, first);
        g_write32(head, next);
    } else {
        g_charge(1);
        g_call(ALLOC_80196808);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80196E34 (n) -> block: from the list at 805D96FC, linked by the word +0xC. Callers:
// 2 direct.
void TakeOrAllocate805D96FC_80196E34(void) { take_or_allocate(FREE_LIST_805D96FC, 0xC); }

// 80196E70 (n) -> block: from the list at 805D9700, linked by the word +0. Callers: 2
// direct.
void TakeOrAllocate805D9700_80196E70(void) { take_or_allocate(FREE_LIST_805D9700, 0); }

// 8019726C () -> 0 when the word at 805D9708 is set already; else it = 80196878 (0x20)
// and FillBytes (it, 0, 0x20), and 1. Caller: 1 direct. Time: 6; 2; or 2, 4, 1; 5.
void MakeBuffer805D9708_8019726C(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read32(BUFFER_805D9708) != 0) {
        g_charge(2);
        g_set_gpr(3, 0);
    } else {
        g_charge(2);
        g_set_gpr(3, 0x20);
        g_call(CALL_80196878);
        g_charge(4);
        uint32_t b = g_gpr(3);
        g_write32(BUFFER_805D9708, b);
        g_set_gpr(4, 0);
        g_set_gpr(5, 0x20);
        g_call(FILL_BYTES_801969FC);
        g_charge(1);
        g_set_gpr(3, 1);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Larger frames

// 801944C0 (a, b, c) -> a: the byte at 805D96C8 is put at frame + 8, 8019454C (a,
// frame + 0xC, frame + 8), then a's word +0x10 = c and 801941F0 (a + 0x14, b). Frame
// 0x20: r31 (= c) at +0x1C, r30 (= b) at +0x18, r29 (= a) at +0x14. Caller: 80193548
// (in 80193508). Time: 15, 4, 9.
void InitWithByte_801944C0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    g_charge(15);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, c);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, b);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, a);
    g_set_gpr(5, fr + 8);
    g_set_gpr(4, fr + 0xC);
    g_write8(fr + 8, g_read8(BYTE_805D96C8));
    g_call(CALL_8019454C);
    g_charge(4);
    g_write32(a + 0x10, c);
    g_set_gpr(4, b);
    g_set_gpr(3, a + 0x14);
    g_call(CALL_801941F0);
    g_charge(9);
    G_RETURN(a);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 80194584 (a, b, c): 80193174 (a, b, CopyWordReturnP (frame + 8, c)), whose result is
// left in r3. Frame 0x20: r31 (= b) at +0x1C, r30 (= a) at +0x18. Caller: 80193708
// (in 801935C4). Time: 10, 4, 7.
void CallWithCopiedWord_80194584(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, b);
    g_set_gpr(4, c);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, a);
    g_set_gpr(3, fr + 8);
    g_call(COPY_WORD_RETURN_P_80192738);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_call(CALL_80193174);
    g_charge(7);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    g_set_gpr(1, sp);
}

// 80195738 (x): TreeFindPairValue (8019ABA8 (), StoreTwoWords (frame + 8, 1, x)), whose
// result is left in r3 (8019ABA8 gets r4 as StoreTwoWords leaves it). Frame 0x20: r31
// at +0x1C, = StoreTwoWords's result during the last two calls. Callers: 7 direct
// (80050C70 in 80050C08, 8006A584 in 8006A540, 8006A798 in 8006A784, 800ECE24 in
// 800EC780, 800EE198, 800EE1CC and 800EE210 in 800ED3D0). Time: 8, 2, 2, 6.
void FindByPair_80195738(void) {
    uint32_t x = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    g_set_gpr(5, x);
    g_set_gpr(4, 1);
    g_set_gpr(3, fr + 8);
    save_reg(31, fr + 0x1C);
    g_call(STORE_TWO_WORDS_801921B8);
    g_charge(2);
    uint32_t key = g_gpr(3);
    g_set_gpr(31, key);
    g_call(CALL_8019ABA8);
    g_charge(2);
    g_set_gpr(4, key);
    g_call(TREE_FIND_PAIR_VALUE_8019A884);
    g_charge(6);
    load_reg(31, fr + 0x1C);
    g_set_gpr(1, sp);
}

// 801958B4 (p): 80195A50 (frame + 8), CopyWordAndByte (frame + 0x10, frame + 8), then
// CopyWordAndByteFrom (p, frame + 0x10, frame + 0x14), whose result is left in r3.
// Frame 0x20: r31 (= p) at +0x1C. Caller: 8019561C (in 8019555C). Time: 7, 3, 4, 6.
void CopyThroughTemporaries_801958B4(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, fr + 8);
    g_call(CALL_80195A50);
    g_charge(3);
    g_set_gpr(3, fr + 0x10);
    g_set_gpr(4, fr + 8);
    g_call(COPY_WORD_AND_BYTE_801965B0);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, fr + 0x10);
    g_set_gpr(5, fr + 0x14);
    g_call(COPY_WORD_AND_BYTE_FROM_801959D8);
    g_charge(6);
    load_reg(31, fr + 0x1C);
    g_set_gpr(1, sp);
}

// 80195FC0 (p): StoreWordReadAt (frame + 8, p), StoreWordBehindViaHelpers (frame + 0xC,
// p), then 80196014 (frame + 0x10, p, frame + 0xC, frame + 8), whose result is left in
// r3. Frame 0x20: r31 (= p) at +0x1C. Caller: 80195914 (in 80195908). Time: 8, 3, 5, 6.
void CallWithTwoTemporaries_80195FC0(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, fr + 8);
    g_set_gpr(4, p);
    g_call(STORE_WORD_READ_AT_801962E0);
    g_charge(3);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0xC);
    g_call(STORE_WORD_BEHIND_80195C48);
    g_charge(5);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0x10);
    g_set_gpr(5, fr + 0xC);
    g_set_gpr(6, fr + 8);
    g_call(CALL_80196014);
    g_charge(6);
    load_reg(31, fr + 0x1C);
    g_set_gpr(1, sp);
}

// 801964C8 (tree, a, b, c) -> tree: SetByte4 (tree, b) (r5 = b, r6 = c left set), the
// byte at tree + 0xC = the byte at c, the byte at tree + 0xD = the byte at a, then
// ResetTree (tree). Frame 0x20: r31 (= c) at +0x1C, r30 (= a) at +0x18, r29 (= tree)
// at +0x14. Caller: 801959BC (in 801959A0). Time: 11, 6, 9.
void InitTree_801964C8(void) {
    uint32_t t = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    g_charge(11);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, c);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, a);
    g_set_gpr(4, b);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, t);
    g_call(SET_BYTE4_80187698);
    g_charge(6);
    uint8_t cc = g_read8(c);
    g_set_gpr(3, t);
    g_write8(t + 0xC, cc);
    uint8_t ac = g_read8(a);
    g_write8(t + 0xD, ac);
    g_call(RESET_TREE_8019652C);
    g_charge(9);
    G_RETURN(t);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 80195E84 (a, b) -> r3: q = ReturnSecondArg (8, a) (that is a); when q is not 0, the
// frame's own address is stored at frame + 0x1C and CopyPair (q, b), whose r3 is left;
// else r3 = 0. The original keeps a frame pointer in r31 and has a handler block after
// the call (80195ED0: 801861D0 (q, a), then 8001EB04 (0, 0, 0)) that no branch reaches,
// by its shape an exception landing pad; it is not written. Frame 0x30: r31 (= the
// frame) at +0x2C, r30 (= q from the first call on) at +0x28, r29 (= b) at +0x24, r28
// (= a) at +0x20; the epilogue takes r1 back from the back chain. Caller: 80195E70 (in
// 80195E5C). Time: 13; 2; 3, the call, 1 when q is not 0; 11.
void NewPairCopy_80195E84(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(13);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_reg(31, fr + 0x2C);
    g_set_gpr(31, fr);
    save_reg(30, fr + 0x28);
    save_reg(29, fr + 0x24);
    g_set_gpr(29, b);
    save_reg(28, fr + 0x20);
    g_set_gpr(28, a);
    g_set_gpr(4, a);
    g_set_gpr(3, 8);
    g_call(RETURN_SECOND_ARG_801965F4);
    g_charge(2);
    uint32_t q = g_gpr(3);
    g_set_gpr(30, q);
    if (q != 0) {
        g_charge(3);
        g_write32(fr + 0x1C, fr);
        g_set_gpr(4, b);
        g_call(COPY_PAIR_80199064);
        g_charge(1);
    }
    g_charge(11);
    load_reg(31, fr + 0x2C);
    load_reg(30, fr + 0x28);
    load_reg(29, fr + 0x24);
    load_reg(28, fr + 0x20);
    g_set_gpr(1, g_read32(fr));
    (void)sp;
}

// 80196168 (tree, node): erases the subtree at node: while node is not the end node
// 80238FC8, erase (tree, node's right child at +8), then, the left child at +0 being
// the next node, CallEmptyWithSecond (tree, node + 0x10) and 801961F0 (tree, node)
// (destroys the value, then gives the node back, by the names of the callees). r3 is
// left as the last call leaves it (tree when the loop does not run). Frame 0x20: r31
// (= 80238FC8) at +0x1C, r30 (the node, then the next one) at +0x18, r29 (the node) at
// +0x14, r28 (= tree) at +0x10. Callers: 801960EC (in 80196014) and itself (801961A4).
// Time: 13; per node 2 (the test), 3, the call, 4, the call, 3, the call, 1; 2 for the
// last test; 9.
void EraseSubtree_80196168(void) {
    uint32_t t = G_ARG(0), node = G_ARG(1);
    g_charge(13);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, node);
    g_set_gpr(4, HI_80240000);
    save_reg(28, fr + 0x10);
    g_set_gpr(28, t);
    g_set_gpr(30, node);
    g_set_gpr(31, TREE_END);
    for (;;) {
        g_charge(2);
        if (node == TREE_END) break;
        g_charge(3);
        g_set_gpr(4, g_read32(node + 8));
        g_set_gpr(3, t);
        g_call_from(ERASE_TREE_80196168, 0x801961A4);
        g_charge(4);
        uint32_t next = g_read32(node);
        g_set_gpr(30, next);
        g_set_gpr(3, t);
        g_set_gpr(4, node + 0x10);
        g_call_from(CALL_EMPTY_WITH_SECOND_80196218, 0x801961B4);
        g_charge(3);
        g_set_gpr(3, t);
        g_set_gpr(4, node);
        g_call_from(DESTROY_NODE_801961F0, 0x801961C0);
        g_charge(1);
        node = next;
        g_set_gpr(29, node);
    }
    g_charge(9);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    load_reg(28, fr + 0x10);
    g_set_gpr(1, sp);
}
