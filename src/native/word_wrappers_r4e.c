// More thin wrappers around the one-word helpers of 80185xxx-8018Dxxx (ReadWord,
// StoreWordReturnP/Self, CopyWord, ChainStep, WordsEqual, already native). Each builds a
// stack frame, calls one or two helpers and returns either a helper's result (sometimes
// plus a constant) or its own first argument. Several groups below are the same code at
// different addresses, each group bound to its own copies of the helpers; they belong
// with word_wrappers_r3e.c and word_helpers_r3d.c. What the one-word objects are (a
// handle, an iterator or a reference wrapper) is a guess from the shape, not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each wrapper's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, and the `mtlr` counts 2. The helpers pass their own time. Callers listed are
// all direct `bl` sites in the binary. Every function here has one path.
//
// Frames (since round 12): each builds the original's 0x10-byte frame around its calls:
// the back chain at sp - 0x10, the return address at sp + 4, r1 at the frame during the
// calls; the ones that keep their first argument save r31 at sp - 4 (frame + 0xC) and
// hold the argument in r31 during the calls. r1 and r31 are put back before returning.
#include "guest/guest.h"
#include "native.h"

enum {
    RETURN_ONE_80148870 = 0x80148870,
    STORE_WORD_RETURN_P_80185E5C = 0x80185E5C,  // (p, value) -> p, value stored at p
    WORDS_EQUAL_80185F58 = 0x80185F58,          // (a, b) -> *a == *b
    COPY_WORD_8018611C = 0x8018611C,            // (dst, src): *dst = *src
    CHAIN_STEP_801875AC = 0x801875AC,           // (p): moves the node at *p along a chain
    READ_WORD_80186988 = 0x80186988,
    READ_WORD_VIA_80186988_80186B08 = 0x80186B08,
    STORE_WORD_RETURN_P_80186D94 = 0x80186D94,
    READ_WORD_80188850 = 0x80188850,
    READ_WORD_VIA_80188850_801889D0 = 0x801889D0,
    STORE_WORD_RETURN_SELF_80188C5C = 0x80188C5C,
    READ_WORD_8018BD54 = 0x8018BD54,
    READ_WORD_VIA_8018BD54_8018BED4 = 0x8018BED4,
    STORE_WORD_RETURN_SELF_8018C160 = 0x8018C160,
    READ_WORD_8018C094 = 0x8018C094,
    READ_WORD_8018D2D8 = 0x8018D2D8,
    READ_WORD_VIA_8018D2D8_8018D458 = 0x8018D458,
    STORE_WORD_RETURN_SELF_8018D6E4 = 0x8018D6E4,
    READ_WORD_8018D618 = 0x8018D618,
};

// stwu r1, -0x10(r1) and the return address at sp + 4; r1 = the frame. Returns the
// caller's sp.
static uint32_t open_frame(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    return sp;
}

// As open_frame, and r31 saved at sp - 4 and set to `self`. Returns the caller's sp; the
// saved r31 goes to *saved31.
static uint32_t open_frame_r31(uint32_t self, uint32_t *saved31) {
    uint32_t sp = open_frame();
    *saved31 = g_gpr(31);
    g_write32(sp - 4, *saved31);
    g_set_gpr(31, self);
    return sp;
}

// Calls `callee` with r3 (and r4) as given and returns p, its first argument: 6 before,
// 7 after.
static void call_return_self(uint32_t callee) {
    uint32_t p = G_ARG(0), saved31;
    g_charge(6);
    uint32_t sp = open_frame_r31(p, &saved31);
    g_call(callee);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(p);
}

// Calls `callee` with r3 as given and returns its r3 plus `offset`: 4 before, 6 after.
static void forward_read_plus(uint32_t callee, uint32_t offset) {
    g_charge(4);
    uint32_t sp = open_frame();
    g_call(callee);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) + offset);
}

// (p, q) -> p. value = read(q) (a helper returning the word at q); then store(p, value),
// which stores it at p and returns p, returned as it comes. In effect the word at q is
// copied to p. Time: 7 before the first call, 3 before the second, 6 after.
static void store_read(uint32_t read, uint32_t store) {
    uint32_t p = G_ARG(0), saved31;
    g_charge(7);
    uint32_t sp = open_frame_r31(p, &saved31);
    g_set_gpr(3, G_ARG(1));
    g_call(read);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(store);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// (p, q) -> p. a = read(q) (a helper returning the word at q); then store(p, the word
// at a), which stores it at p and returns p, returned as it comes. The word at a is read
// after the first call. Time: 7 before the first call, 4 before the second, 6 after.
static void store_read_deref(uint32_t read, uint32_t store) {
    uint32_t p = G_ARG(0), saved31;
    g_charge(7);
    uint32_t sp = open_frame_r31(p, &saved31);
    g_set_gpr(3, G_ARG(1));
    g_call(read);
    g_charge(4);
    uint32_t a = g_gpr(3);
    g_set_gpr(3, p);
    g_set_gpr(4, g_read32(a));
    g_call(store);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8013CCE8: () -> 1, the result of ReturnOne_80148870 returned as it comes. Caller:
// 800366C0. Time: 4 before the call, 5 after.
void ReturnOneVia80148870_8013CCE8(void) {
    g_charge(4);
    uint32_t sp = open_frame();
    g_call(RETURN_ONE_80148870);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80185F08: (p, q) -> p. Reads the word at q + 4 and stores it at p through
// StoreWordReturnP_80185E5C, whose result (p) it returns. Callers: 80185E28, 8018FEA4.
// Time: 5 before the call, 5 after.
void StoreField4ReturnSelf_80185F08(void) {
    g_charge(5);
    uint32_t sp = open_frame();
    g_set_gpr(4, g_read32(G_ARG(1) + 4));
    g_call(STORE_WORD_RETURN_P_80185E5C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80185F2C: (a, b) -> 1 if WordsEqual_80185F58 (a, b) returns 0 in its low byte, else 0:
// 1 if the words at a and b differ. Callers: 80185E34, 8018FF7C. Time: 4 before the call,
// 8 after.
void WordsDiffer_80185F2C(void) {
    g_charge(4);
    uint32_t sp = open_frame();
    g_call(WORDS_EQUAL_80185F58);
    g_set_gpr(1, sp);
    g_charge(8);
    G_RETURN((g_gpr(3) & 0xFF) == 0);
}

// 801860EC: (dst, src) -> dst. CopyWord_8018611C (dst, src) copies the word at src to
// dst. Callers: 80185DBC, 80185E00.
void CopyWordReturnSelf_801860EC(void) { call_return_self(COPY_WORD_8018611C); }

// 80186128: (p, q) -> p. Reads the word at q + 4, then the word that one points to, and
// stores the second at p through StoreWordReturnP_80185E5C, whose result (p) it returns.
// Callers: 80185DB0, 8018FEB8. Time: 6 before the call, 5 after.
void StoreDerefField4ReturnSelf_80186128(void) {
    g_charge(6);
    uint32_t sp = open_frame();
    g_set_gpr(4, g_read32(g_read32(G_ARG(1) + 4)));
    g_call(STORE_WORD_RETURN_P_80185E5C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// (p) -> p after ChainStep_801875AC (p), which moves the node held in the word at p along
// its chain (list_calls_r3d.c). Four copies:
// 80186D20. Caller: 80186CF8.
void ChainStepReturnSelf_80186D20(void) { call_return_self(CHAIN_STEP_801875AC); }
// 80188BE8. Caller: 80188BC0.
void ChainStepReturnSelf_80188BE8(void) { call_return_self(CHAIN_STEP_801875AC); }
// 8018C0EC. Caller: 8018C0C4.
void ChainStepReturnSelf_8018C0EC(void) { call_return_self(CHAIN_STEP_801875AC); }
// 8018D670. Caller: 8018D648.
void ChainStepReturnSelf_8018D670(void) { call_return_self(CHAIN_STEP_801875AC); }

// (p, q) -> p, the word at q copied to p: store_read above.
// 80186D58: ReadWord_80186988, StoreWordReturnP_80186D94. Callers: 801868E0, 801869F4,
// 801873AC, 801873FC, 80187810.
void CopyWordViaHelpers_80186D58(void) {
    store_read(READ_WORD_80186988, STORE_WORD_RETURN_P_80186D94);
}
// 80188C20: ReadWord (80188850), StoreWordReturnSelf_80188C5C. Callers: 801887A8,
// 801888BC, 8018A2E4, 8018A334, 8018AAF8.
void CopyWordViaHelpers_80188C20(void) {
    store_read(READ_WORD_80188850, STORE_WORD_RETURN_SELF_80188C5C);
}
// 8018C124: ReadWord_8018BD54, StoreWordReturnSelf_8018C160. Callers: 8018BCAC, 8018BDC0,
// 8018C328, 8018C82C, 8018C87C, 8018CA54.
void CopyWordViaHelpers_8018C124(void) {
    store_read(READ_WORD_8018BD54, STORE_WORD_RETURN_SELF_8018C160);
}
// 8018D6A8: ReadWord_8018D2D8, StoreWordReturnSelf_8018D6E4. Callers: 8018D230, 8018D344,
// 8018D95C, 8018D9AC, 8018DF64.
void CopyWordViaHelpers_8018D6A8(void) {
    store_read(READ_WORD_8018D2D8, STORE_WORD_RETURN_SELF_8018D6E4);
}

// (p, q) -> p, the word at (the word at q) stored at p: store_read_deref above.
// 80186DC4: ReadWordVia80186988_80186B08, StoreWordReturnP_80186D94. Callers: 801868EC,
// 801869D4, 80186AC0, 80187030, 801878F4.
void StoreDerefViaHelpers_80186DC4(void) {
    store_read_deref(READ_WORD_VIA_80186988_80186B08, STORE_WORD_RETURN_P_80186D94);
}
// 80188C8C: ReadWordVia80188850_801889D0, StoreWordReturnSelf_80188C5C. Callers:
// 801887B4, 8018889C, 80188988, 8018A5A4, 8018ABD4.
void StoreDerefViaHelpers_80188C8C(void) {
    store_read_deref(READ_WORD_VIA_80188850_801889D0, STORE_WORD_RETURN_SELF_80188C5C);
}
// 8018C190: ReadWordVia8018BD54_8018BED4, StoreWordReturnSelf_8018C160. Callers:
// 8018BCB8, 8018BDA0, 8018BE8C, 8018C334, 8018C4D4, 8018CA80.
void StoreDerefViaHelpers_8018C190(void) {
    store_read_deref(READ_WORD_VIA_8018BD54_8018BED4, STORE_WORD_RETURN_SELF_8018C160);
}
// 8018D714: ReadWordVia8018D2D8_8018D458, StoreWordReturnSelf_8018D6E4. Callers:
// 8018D23C, 8018D324, 8018D410, 8018DBEC, 8018DF90.
void StoreDerefViaHelpers_8018D714(void) {
    store_read_deref(READ_WORD_VIA_8018D2D8_8018D458, STORE_WORD_RETURN_SELF_8018D6E4);
}

// (p) -> (the word at p) + a constant, the word read through a ReadWord helper.
// 8018C360: + 0x10 through ReadWord_8018C094. Callers: 8018B968, 8018BAFC, 8018BC3C.
void ReadWordPlus10_8018C360(void) { forward_read_plus(READ_WORD_8018C094, 0x10); }
// 8018D890: + 0x10 through ReadWord_8018D618. Callers: 8018CD88, 8018CE38, 8018CF1C,
// 8018D04C, 8018D108.
void ReadWordPlus10_8018D890(void) { forward_read_plus(READ_WORD_8018D618, 0x10); }
// 8018DAD8: + 4 through ReadWord_8018D2D8. Caller: 8018DA68.
void ReadWordPlus4_8018DAD8(void) { forward_read_plus(READ_WORD_8018D2D8, 4); }

// 8018E024: (unused, value) -> value. No call; 2. Callers: 8018D9FC, 8018DB58, 8018DC40,
// 8018DD84.
void ReturnSecondArg_8018E024(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}
