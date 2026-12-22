// More wrappers around the one-word helpers of 80186xxx-8018Dxxx (CopyWordReturnP,
// CopyViaStoreWordReturnSelf, ChainStepReturnSelf, CopyWordViaHelpers,
// StoreDerefViaHelpers, TreeLowerBound, ReturnSecondArg: all already native). Several
// groups below are the same code at different addresses, each bound to its own copies
// of the helpers; they belong with word_wrappers_r3e.c and word_wrappers_r4e.c. What
// the one-word objects are (an iterator into a list or tree is the likeliest reading:
// "copy, then step" is a postfix increment) is a guess from the shape, not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each wrapper's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it. The helpers pass their own time. Callers listed are every direct `bl` site
// in the binary. Every function here has one path.
//
// Each builds the original's stack frame (docs/NATIVE.md, "The stack frame"): the back
// chain, the return address at sp + 4, the saved registers in their slots and holding
// the original's values during the calls, r1 at the frame during the calls; a temporary
// whose address goes to a callee sits at the original's address in that frame.
#include "guest/guest.h"
#include "native.h"

enum {
    COPY_WORD_RETURN_P_80186BFC = 0x80186BFC,         // (p, src) -> p, *p = *src
    CHAIN_STEP_RETURN_SELF_80186D20 = 0x80186D20,     // (p) -> p, *p stepped along
    COPY_WORD_VIA_HELPERS_80186D58 = 0x80186D58,      // (p, q) -> p, *p = *q
    STORE_DEREF_VIA_HELPERS_80186DC4 = 0x80186DC4,    // (p, q) -> p, *p = **q
    COPY_VIA_STORE_80188AC4 = 0x80188AC4,             // (p, src) -> p, *p = *src
    CHAIN_STEP_RETURN_SELF_80188BE8 = 0x80188BE8,
    COPY_WORD_VIA_HELPERS_80188C20 = 0x80188C20,
    STORE_WORD_RETURN_SELF_80188C5C = 0x80188C5C,     // (p, value) -> p, *p = value
    STORE_DEREF_VIA_HELPERS_80188C8C = 0x80188C8C,
    TREE_LOWER_BOUND_8018A3D8 = 0x8018A3D8,           // (obj, key) -> node
    COPY_VIA_STORE_8018BFC8 = 0x8018BFC8,
    CHAIN_STEP_RETURN_SELF_8018C0EC = 0x8018C0EC,
    COPY_WORD_VIA_HELPERS_8018C124 = 0x8018C124,
    STORE_DEREF_VIA_HELPERS_8018C190 = 0x8018C190,
    COPY_VIA_STORE_8018D54C = 0x8018D54C,
    CHAIN_STEP_RETURN_SELF_8018D670 = 0x8018D670,
    COPY_WORD_VIA_HELPERS_8018D6A8 = 0x8018D6A8,
    STORE_DEREF_VIA_HELPERS_8018D714 = 0x8018D714,
    RETURN_SECOND_ARG_8018E024 = 0x8018E024,          // (unused, value) -> value
};

// (p, q) -> p: the word at q is copied to a temporary (copy (temp, q)), q is stepped
// (step (q)), and the temporary is copied to p (copy (p, temp)), whose result, p, is
// returned as it comes. In effect *p = the old *q, then *q moves on: a postfix
// increment. The temporary is at 8 in a 0x20-byte frame. The step is called with r3 = q
// and r4 as the first copy left it, as in the original. Time: 9 before the first call,
// 2 before the second, 3 before the third, 7 after.
// Frame 0x20: the back chain, the return address, r31 and r30 saved at sp - 4 and sp - 8
// and holding q and p during the calls, the temporary at frame + 8. The copy is called
// from two places, base + 0x20 and base + 0x34 (base: the function's address).
static void copy_then_step(uint32_t base, uint32_t copy, uint32_t step) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, temp = frame + 8;
    uint32_t saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, q);
    g_write32(sp - 8, saved30);
    g_set_gpr(30, p);
    g_set_gpr(1, frame);
    g_charge(9);
    g_set_gpr(3, temp);
    g_call_from(copy, base + 0x20);
    g_charge(2);
    g_set_gpr(3, q);
    g_call_from(step, base + 0x28);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, temp);
    g_call_from(copy, base + 0x34);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80186CD0. Callers: 801866A4, 80186A1C, 80186C64, 80190E2C.
void CopyWordThenStep_80186CD0(void) {
    copy_then_step(0x80186CD0, COPY_WORD_RETURN_P_80186BFC, CHAIN_STEP_RETURN_SELF_80186D20);
}
// 80188B98. Callers: 8018842C, 801885D4, 801888E4, 80188B2C, 8018F584, 80190130,
// 80193908.
void CopyWordThenStep_80188B98(void) {
    copy_then_step(0x80188B98, COPY_VIA_STORE_80188AC4, CHAIN_STEP_RETURN_SELF_80188BE8);
}
// 8018C09C. Callers: 8018B980, 8018BB54, 8018BDE8, 8018C030.
void CopyWordThenStep_8018C09C(void) {
    copy_then_step(0x8018C09C, COPY_VIA_STORE_8018BFC8, CHAIN_STEP_RETURN_SELF_8018C0EC);
}
// 8018D620. Callers: 8018CDA4, 8018D064, 8018D36C, 8018D5B4.
void CopyWordThenStep_8018D620(void) {
    copy_then_step(0x8018D620, COPY_VIA_STORE_8018D54C, CHAIN_STEP_RETURN_SELF_8018D670);
}

// Calls `callee` with r3 and r4 as given and returns its result as it comes: `before`
// before the call, `after` after it. Frame 0x10: the back chain, the return address,
// r31 saved at sp - 4 and holding r3 (p) during the call.
static void forward(uint32_t callee, unsigned before, unsigned after) {
    g_charge(before);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, G_ARG(0));
    g_set_gpr(1, sp - 0x10);
    g_call(callee);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(after);
}

// (p, q) -> p, the word at q copied to p, through a CopyWordViaHelpers. Time: 6 before
// the call, 6 after.
// 801877FC. Callers: 80186524, 801866B0, 80190E44, 80190E68.
void CopyWordFwd_801877FC(void) { forward(COPY_WORD_VIA_HELPERS_80186D58, 6, 6); }
// 8018AAE4. Callers: 801881FC, 8018839C, 80188438, 801885E0, 8018F590, 8019013C,
// 80193914.
void CopyWordFwd_8018AAE4(void) { forward(COPY_WORD_VIA_HELPERS_80188C20, 6, 6); }
// 8018CA40. Callers: 8018B98C, 8018BA1C, 8018BB60, 8018BC20.
void CopyWordFwd_8018CA40(void) { forward(COPY_WORD_VIA_HELPERS_8018C124, 6, 6); }
// 8018DF50. Callers: 8018CDB0, 8018CE70, 8018CF00, 8018D070, 8018D0EC.
void CopyWordFwd_8018DF50(void) { forward(COPY_WORD_VIA_HELPERS_8018D6A8, 6, 6); }

// (p, q) -> p, the word at (the word at q) stored at p, through a StoreDerefViaHelpers.
// Time: 6 before the call, 6 after.
// 801878E0. Callers: 80186658, 80190DD4, 80190E78.
void StoreDerefFwd_801878E0(void) { forward(STORE_DEREF_VIA_HELPERS_80186DC4, 6, 6); }
// 8018ABC0. Callers: 801883F8, 801885A4, 8018F514, 801900A4, 801937E8.
void StoreDerefFwd_8018ABC0(void) { forward(STORE_DEREF_VIA_HELPERS_80188C8C, 6, 6); }
// 8018CA6C. Callers: 8018B950, 8018BAE4.
void StoreDerefFwd_8018CA6C(void) { forward(STORE_DEREF_VIA_HELPERS_8018C190, 6, 6); }
// 8018DF7C. Callers: 8018CD70, 8018CE30, 8018CE50, 8018CE7C, 8018D034.
void StoreDerefFwd_8018DF7C(void) { forward(STORE_DEREF_VIA_HELPERS_8018D714, 6, 6); }

// 8018A398 (p, obj, key) -> p: node = TreeLowerBound_8018A3D8 (obj, key), then
// StoreWordReturnSelf_80188C5C (p, node) stores node at p; its result, p, is returned as
// it comes. The second call has r5 still holding key, as in the original. Caller:
// 8018A2C8. Time: 8 before the first call, 3 before the second, 6 after.
// Frame 0x10: the back chain, the return address, r31 saved at sp - 4 and holding p
// during both calls.
void StoreLowerBound_8018A398(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, p);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, G_ARG(1));
    g_set_gpr(4, G_ARG(2));
    g_call(TREE_LOWER_BOUND_8018A3D8);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(STORE_WORD_RETURN_SELF_80188C5C);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8018D9E4 (p) -> p + 0x10, through ReturnSecondArg_8018E024 (frame + 8, p + 0x10),
// whose first argument (the address of a slot in the original's 0x10-byte frame) it
// does not read. Callers: 8018D97C, 8018DA8C, 8018DB48, 8018DC50, 8018DD74. Time: 7
// before the call, 5 after. Frame 0x10: the back chain and the return address.
void AddressPlus10Via8018E024_8018D9E4(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, frame);
    g_charge(7);
    g_set_gpr(3, frame + 8);
    g_set_gpr(4, p + 0x10);
    g_call(RETURN_SECOND_ARG_8018E024);
    g_set_gpr(1, sp);
    g_charge(5);
}
