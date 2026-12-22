// Functions of 80192xxx-80195xxx that call native functions: a find in an ordered tree
// keyed by an unsigned word, calls of an empty function or a one-word copy that return
// their first argument, and one-word accessors through helpers. Like the tree wrappers of
// tree_wrappers_r6c.c and word_wrappers_r8g.c (with which several belong); what the
// one-word objects are (iterators into a tree, the likeliest reading) is a guess from
// the shape, not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, and the callee passes its own time. Callers listed are every direct `bl`
// site in the binary (tools/blocks.py --callers). Each builds the original's stack
// frame around its calls (since round 12; docs/NATIVE.md, "The stack frame"): the back
// chain, the return address, the saved registers in their slots and holding the
// original's values during the calls, and the temporaries whose address goes to a
// callee at the original's address; r1 is set to that frame for the calls and put back
// at the end.
#include "guest/guest.h"
#include "native.h"

// The original's prologue: the back chain at sp - size, the return address at sp + 4,
// r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

enum {
    NOTHING_8018776C = 0x8018776C,                   // (p): does nothing
    WORDS_EQUAL_80187678 = 0x80187678,               // (a, b) -> *a == *b
    COPY_WORD_80187858 = 0x80187858,                 // (dst, src): *dst = *src
    READ_WORD_80189C4C = 0x80189C4C,                 // (p) -> *p
    COPY_VIA_STORE_80189F34 = 0x80189F34,            // (p, q) -> p, *p = *q
    COPY_WORD_RETURN_P_80192738 = 0x80192738,        // (p, src) -> p, *p = *src
    READ_WORD_8019292C = 0x8019292C,                 // (p) -> *p
    ADDRESS_PLUS_10_80192C50 = 0x80192C50,           // (p) -> p + 0x10
    COPY_WORD_VIA_80192CA8 = 0x80192CA8,             // (p, q) -> p, *p = *q
    LOWER_BOUND_TO_OUT_80192DB4 = 0x80192DB4,        // (out, tree, key) -> out
    WORD_BELOW_UNSIGNED_801933A4 = 0x801933A4,       // (unused, a, b) -> *a < *b
    RETURN_SECOND_ARG_801942E4 = 0x801942E4,         // (unused, value) -> value
    READ_WORD_80195F94 = 0x80195F94,                 // (p) -> *p
};

// 80192CE4 (out, tree, key) -> out: the word at out = the node of tree whose key equals
// the unsigned word at key, or tree's end when there is none. In the original's steps:
// LowerBoundToOut_80192DB4 (t10, tree, key) puts the first node not below key in t10,
// which CopyWordReturnP_80192738 copies to the iterator t14; CopyWordVia80192C7C_80192CA8
// (t0C, tree) puts the word at tree (the end, as the rest uses it) in t0C. The end is
// the answer when WordsEqual_80187678 (t14, t0C) is not 0 in its low byte, or else when
// WordBelowUnsigned_801933A4 (tree + 0xD, key, node + 0x10) is (the node from
// ReadWord_8019292C (t14), + 0x10 through AddressPlus10Via80192668_80192C50): key below
// the node's key. Then the end is fetched again (CopyWordVia80192C7C_80192CA8 (t08,
// tree)) and copied to out; otherwise the iterator is (CopyWordReturnP_80192738 (out,
// ...)), whose result, out, is returned as it comes. That this is a std::map-like find
// is a guess from the shape; what tree + 0xD is (passed where a comparison object would
// be, and not read by the callee) is not known.
//
// The temporaries are in the original's 0x30-byte frame (the caller's r1 - 0x30: t08 at
// +8, t0C at +0xC, t10 at +0x10, t14 at +0x14). Each callee gets the argument registers
// the original sets and the others as the previous callee leaves them: the first is
// called with r4 and r5 still holding tree and key, which it reads.
// Caller: 801926B0 (in 8019269C, the only direct one). Time: 12, 3, 4 and 3 before the
// first four calls, then 2; end found: 1 and 2; else 2 and 1 before the next two calls,
// 4 before the comparison, 2 after it, then 1 and 2 when key is below the node's key,
// 2 when not. Then 3 before fetching the end again and 2 after, or 1 for the iterator;
// 2 before the last call and 9 after it.
// Frame 0x30 bytes: r31 saved at +0x2C, r30 at +0x28, r29 at +0x24, r28 at +0x20; during
// the calls r30 = key, r29 = tree, r28 = out, and r31 is as it came for the first two,
// 0 from the third on, and 1 or 0 (the end found or not) for the last two.
void TreeFindOrEnd_80192CE4(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29),
             saved28 = g_gpr(28);
    uint32_t sp = g_gpr(1), frame = sp - 0x30;
    uint32_t t08 = frame + 8, t0C = frame + 0xC, t10 = frame + 0x10, t14 = frame + 0x14;
    int use_end = 0;
    g_charge(12);
    enter_frame(0x30);
    g_write32(frame + 0x2C, saved31);
    g_write32(frame + 0x28, saved30);
    g_set_gpr(30, key);
    g_write32(frame + 0x24, saved29);
    g_set_gpr(29, tree);
    g_write32(frame + 0x20, saved28);
    g_set_gpr(28, out);
    g_set_gpr(3, t10);
    g_call(LOWER_BOUND_TO_OUT_80192DB4);
    g_charge(3);
    g_set_gpr(3, t14);
    g_set_gpr(4, t10);
    g_call(COPY_WORD_RETURN_P_80192738);
    g_charge(4);
    g_set_gpr(4, tree);
    g_set_gpr(3, t0C);
    g_set_gpr(31, 0);
    g_call(COPY_WORD_VIA_80192CA8);
    g_charge(3);
    g_set_gpr(3, t14);
    g_set_gpr(4, t0C);
    g_call(WORDS_EQUAL_80187678);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        use_end = 1;
    } else {
        g_charge(2);
        g_set_gpr(3, t14);
        g_call(READ_WORD_8019292C);
        g_charge(1);
        g_call(ADDRESS_PLUS_10_80192C50);
        g_charge(4);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(4, key);
        g_set_gpr(3, tree + 0xD);
        g_call(WORD_BELOW_UNSIGNED_801933A4);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(1);
            use_end = 1;
        }
    }
    g_set_gpr(31, (uint32_t)use_end);
    g_charge(2);
    uint32_t from;
    if (use_end) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, t08);
        g_call(COPY_WORD_VIA_80192CA8);
        g_charge(2);
        from = t08;
    } else {
        g_charge(1);
        from = t14;
    }
    g_charge(2);
    g_set_gpr(4, from);
    g_set_gpr(3, out);
    g_call(COPY_WORD_RETURN_P_80192738);
    g_charge(9);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(28, saved28);
    g_set_gpr(1, sp);
}

// Calls callee (p, other registers as they come) and returns p, as the original keeps it
// across the call. Time: 6 before the call, 7 after. Frame 0x10 bytes: r31 saved at
// +0xC, r31 = p during the call.
static void call_return_self(uint32_t callee) {
    uint32_t self = G_ARG(0), saved31 = g_gpr(31);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_set_gpr(31, self);
    g_call(callee);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(self);
}

// 801932E8 (p) -> p: Nothing_8018776C (p), which does nothing. Callers: 80192560,
// 80193684, 8019368C. Time: 6 before the call, 7 after.
void NothingReturnSelf_801932E8(void) { call_return_self(NOTHING_8018776C); }

// 80193A24 (p, src) -> p: CopyWord_80187858 (p, src) copies the word at src to p.
// Callers: 80193470, 8019360C, 80193664. Time: 6 before the call, 7 after.
void CopyWordReturnSelf_80193A24(void) { call_return_self(COPY_WORD_80187858); }

// 80193A54 (p) -> p: Nothing_8018776C (p), which does nothing; the same code as
// 801932E8. Callers: 80193458, 801935E0, 8019364C. Time: 6 before the call, 7 after.
void NothingReturnSelf_80193A54(void) { call_return_self(NOTHING_8018776C); }

// 80193B54 (p) -> p + 0x10, through ReturnSecondArg_801942E4 (frame + 8, p + 0x10), whose
// first argument (a slot in the original's 0x10-byte frame) it does not read. Callers:
// 80193AEC, 80193BFC, 80193CB8, 80193DC0, 80193EE4. Time: 7 before the call, 5 after.
// Frame 0x10 bytes, no saved register.
void AddressPlus10Via801942E4_80193B54(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    g_charge(7);
    enter_frame(0x10);
    g_set_gpr(3, frame + 8);
    g_set_gpr(4, p + 0x10);
    g_call(RETURN_SECOND_ARG_801942E4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80193C48 (p) -> the word at p (ReadWord_80189C4C) + 4. Caller: 80193BD8 (the only
// direct one). Time: 4 before the call, 6 after. Frame 0x10 bytes, no saved register.
void ReadWordPlus4Via80189C4C_80193C48(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(READ_WORD_80189C4C);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) + 4);
}

// 801943B0 (p, q, b) -> p: CopyViaStoreWordReturnSelf_80189F34 (p, q) copies the word at
// q to p (called with r5 still holding b), then the byte at p + 4 = the byte at b. A
// word and a byte flag, as 8019B840 and 8019FF1C store directly: what they are is not
// known. Callers: 80193D2C, 80193D98, 80193E00, 80193E14, 80194320. Time: 8 before the
// call, 10 after. Frame 0x10 bytes: r31 saved at +0xC, r30 at +8; r31 = b, r30 = p
// during the call.
void CopyWordAndByte4_801943B0(void) {
    uint32_t p = G_ARG(0), b = G_ARG(2);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 0x10 + 0xC, saved31);
    g_set_gpr(31, b);
    g_write32(sp - 0x10 + 8, saved30);
    g_set_gpr(30, p);
    g_call(COPY_VIA_STORE_80189F34);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(10);
    g_write8(p + 4, g_read8(b));
    G_RETURN(p);
}

// 80195C88 (p) -> the word at p, from ReadWord_80195F94 as it comes. Callers: 80195C60,
// 80195DC0, 80195DD4, 8019611C, 80196578. Time: 4 before the call, 5 after. Frame 0x10
// bytes, no saved register.
void ReadWordVia80195F94_80195C88(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(READ_WORD_80195F94);
    g_set_gpr(1, sp);
    g_charge(5);
}
