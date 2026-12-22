// Word helpers from 80152DA4-80187B4C: copies, a comparison, a list search, and thin
// wrappers around word helpers that are native already (word_helpers_r2e.c,
// field_accessors_8013.c).
//
// What the pointers point to is not established.
//
// Wrappers: charged as the recompiled original does, the block that ends in the call
// before it and the rest after it; the callee passes its own time. Each builds the
// original's 0x10-byte stack frame around its call (docs/NATIVE.md, "The stack frame"):
// the back chain and the return address, and in the four that return their first
// argument, r31 saved at +0xC and holding that argument during the call.
#include "guest/guest.h"
#include "native.h"

enum {
    STORE_WORD_80185E8C = 0x80185E8C,
    READ_WORD_80186988 = 0x80186988,
    READ_WORD_80186CC8 = 0x80186CC8,
    STORE_WORD_801875A4 = 0x801875A4,
    WORDS_EQUAL_80187678 = 0x80187678,
    COPY_WORD_80187858 = 0x80187858,
};

// The prologue of the wrappers' 0x10-byte frame: the back chain at sp - 0x10, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame_10(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    return sp;
}

// The same with r31 saved at +0xC and set to r3 (the first argument). Returns the
// caller's sp; *saved31 is r31 as it came.
static uint32_t enter_frame_10_r31(uint32_t *saved31) {
    *saved31 = g_gpr(31);
    uint32_t sp = enter_frame_10();
    g_write32(sp - 4, *saved31);
    g_set_gpr(31, g_gpr(3));
    return sp;
}

// 80152DA4: (src, dst) -> nothing. Copies the four words at src+0xFC..+0x108 to
// dst+0x0..+0xC, two at a time: two reads, then two writes, twice. Seen called from
// 800362C0 (the only call site in the code).
void CopyFourWordsFC_80152DA4(void) {
    g_charge(9);
    uint32_t src = G_ARG(0), dst = G_ARG(1);
    uint32_t a = g_read32(src + 0xFC);
    uint32_t b = g_read32(src + 0x100);
    g_write32(dst + 0x0, a);
    g_write32(dst + 0x4, b);
    a = g_read32(src + 0x104);
    b = g_read32(src + 0x108);
    g_write32(dst + 0x8, a);
    g_write32(dst + 0xC, b);
}

// 80185F58: (a, b) -> 1 if the words at a and b are equal, else 0. The word at a is
// read first.
void WordsEqual_80185F58(void) {
    g_charge(6);
    uint32_t a = g_read32(G_ARG(0));
    uint32_t b = g_read32(G_ARG(1));
    G_RETURN(a == b);
}

// 8018611C: (dst, src) -> nothing. Copies the word at src to dst. Its only call site is
// 80186100.
void CopyWord_8018611C(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 80187B28: (owner, key) -> the first node of the list that starts at the word at
// owner+0x74 and goes on through each node's word at +0x74, whose word at +0x4 equals
// key; 0 if none does (a null link ends the list). Time: 2 to start, 6 for each node
// that does not match, then 5 for a match or 4 at the end of the list.
void FindNodeByField4_80187B28(void) {
    uint32_t key = G_ARG(1);
    uint32_t node = g_read32(G_ARG(0) + 0x74);
    unsigned charge = 2;
    while (node != 0) {
        if (g_read32(node + 0x4) == key) {
            g_charge(charge + 5);
            G_RETURN(node);
            return;
        }
        charge += 6;
        node = g_read32(node + 0x74);
    }
    g_charge(charge + 4);
    G_RETURN(0);
}


// 80186B08: (p) -> the result of ReadWord_80186988 (p), the word at p. Time: 4 before
// the call, 5 after.
void ReadWordVia80186988_80186B08(void) {
    uint32_t sp = enter_frame_10();
    g_charge(4);
    g_call(READ_WORD_80186988);
    g_set_gpr(1, sp);
    g_charge(5);
}



// 80187340: (p) -> the result of ReadWord_80186CC8 (p), the word at p, plus 0x10. Time:
// 4 before the call, 6 after.
void ReadWordPlus10_80187340(void) {
    uint32_t sp = enter_frame_10();
    g_charge(4);
    g_call(READ_WORD_80186CC8);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) + 0x10);
}

// 8018764C: (a, b) -> 1 if WordsEqual (80187678) on (a, b) returns 0 in its low byte,
// else 0: 1 if the words at a and b differ. Time: 4 before the call, 8 after.
void WordsDiffer_8018764C(void) {
    uint32_t sp = enter_frame_10();
    g_charge(4);
    g_call(WORDS_EQUAL_80187678);
    g_set_gpr(1, sp);
    g_charge(8);
    G_RETURN((g_gpr(3) & 0xFF) == 0);
}


// 80185E5C: (p, value) -> p. Calls StoreWord_80185E8C (p, value), which stores value at
// p. Time: 6 before the call, 7 after.
void StoreWordReturnP_80185E5C(void) {
    uint32_t saved31, sp = enter_frame_10_r31(&saved31);
    g_charge(6);
    uint32_t p = G_ARG(0);
    g_call(STORE_WORD_80185E8C);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(p);
}

// 80186BFC: (p, src) -> p. Reads the word at src and calls StoreWord (801875A4) with
// (p, that word), which stores it at p: a word copy from src to p. Time: 7 before the
// call, 7 after.
void CopyWordReturnP_80186BFC(void) {
    uint32_t saved31, sp = enter_frame_10_r31(&saved31);
    g_charge(7);
    uint32_t p = G_ARG(0);
    g_set_gpr(4, g_read32(G_ARG(1)));
    g_call(STORE_WORD_801875A4);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(p);
}

// 80186D94: (p, value) -> p. Calls StoreWord (801875A4) with (p, value), which stores
// value at p. Time: 6 before the call, 7 after.
void StoreWordReturnP_80186D94(void) {
    uint32_t saved31, sp = enter_frame_10_r31(&saved31);
    g_charge(6);
    uint32_t p = G_ARG(0);
    g_call(STORE_WORD_801875A4);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(p);
}

// 80187828: (dst, src) -> dst. Calls CopyWord_80187858 (dst, src), which copies the word
// at src to dst. Time: 6 before the call, 7 after.
void CopyWordReturnDst_80187828(void) {
    uint32_t saved31, sp = enter_frame_10_r31(&saved31);
    g_charge(6);
    uint32_t dst = G_ARG(0);
    g_call(COPY_WORD_80187858);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(dst);
}
