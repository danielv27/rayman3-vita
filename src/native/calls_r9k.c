// Round 9 batch k: functions of 8018CC7C-801963F0 that call one other game function,
// native already: wrappers around the one-word helpers of word_wrappers_r3e.c,
// word_helpers_r2e.c and word_wrappers_r8g.c, with which they belong. Three copy a
// word through a helper and then the byte at +4 themselves (a word and a flag byte,
// perhaps an iterator and a "valid" byte: a guess).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, the callee passes its own time; the `mtlr` counts 2. Callers named are
// every direct `bl` site in the binary (tools/blocks.py --callers). Each function builds
// the original's stack frame (round 12): 0x10 bytes, the back chain, the return address
// at the caller's sp + 4, the registers the original saves in their slots and holding
// the original's values during the call, r1 at the frame during the call. Each callee
// gets r3 and r4 as they came. None has a float instruction.
#include "guest/guest.h"
#include "native.h"

enum {
    NOTHING_8018776C = 0x8018776C,                // (p): does nothing
    COPY_WORD_80187858 = 0x80187858,              // (p, q): the word at q to p
    COPY_VIA_STORE_80189F34 = 0x80189F34,         // (p, q) -> p, the word at q to p
    COPY_VIA_STORE_8018BFC8 = 0x8018BFC8,         // (p, q) -> p, the word at q to p
    READ_WORD_8018D2D8 = 0x8018D2D8,              // (p) -> the word at p
    COPY_VIA_STORE_8018D54C = 0x8018D54C,         // (p, q) -> p, the word at q to p
    COPY_WORD_BEHIND_80192964 = 0x80192964,       // (p, q) -> p, the word at the word at q
};

// The original's prologue (stwu r1, -size, and the return address saved): the back
// chain at sp - size, g_lr() at sp + 4, r1 lowered to the frame. Returns the caller's
// sp.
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

// The frame of the functions below that keep their r3 for after the call: r31 saved at
// +0xC and holding p during the call.
static uint32_t enter_frame_keeping(uint32_t p) {
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 0x10 + 0xC);
    g_set_gpr(31, p);
    return sp;
}
static void leave_frame_keeping(uint32_t sp) {
    load_reg(31, sp - 0x10 + 0xC);
    g_set_gpr(1, sp);
}

// (p, q) -> p: callee (p, q) copies the word at q to p; then the byte at q + 4 to
// p + 4. The result is p as it came (the original keeps it in a saved register), not
// the callee's. Time: 8 before the call, 10 after. Frame 0x10 bytes: r31 and r30 saved
// at +0xC and +8, holding q and p during the call.
static void copy_word_then_byte4(uint32_t callee) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, q);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(8);
    g_call(callee);
    g_charge(10);
    g_write8(p + 4, g_read8(q + 4));
    G_RETURN(p);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8018CC7C, through CopyViaStoreWordReturnSelf_8018BFC8. Caller: 8018CA98 (at 8018CABC,
// the only direct one).
void CopyWordAndByte4_8018CC7C(void) { copy_word_then_byte4(COPY_VIA_STORE_8018BFC8); }
// 8018E0BC, through CopyViaStoreWordReturnSelf_8018D54C. Caller: 8018E02C (at 8018E050,
// the only direct one).
void CopyWordAndByte4_8018E0BC(void) { copy_word_then_byte4(COPY_VIA_STORE_8018D54C); }
// 801943F4, through CopyViaStoreWordReturnSelf_80189F34. Caller: 801942EC (at 80194310,
// the only direct one).
void CopyWordAndByte4_801943F4(void) { copy_word_then_byte4(COPY_VIA_STORE_80189F34); }

// 8018D434 (p) -> ReadWord_8018D2D8 (p) + 8: the word at p, plus 8. Callers (all
// direct): 8018D2E0 (at 8018D400), 8018D7B8 (at 8018D81C), 8018DCEC (at 8018DDC4,
// 8018DDFC and 8018DE10). Time: 4 before the call, 6 after. Frame 0x10 bytes, no saved
// register.
void ReadWordPlus8Via8018D2D8_8018D434(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(READ_WORD_8018D2D8);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) + 8);
}

// 801926C8 (p, q) -> CopyWordBehind_80192964 (p, q) as it comes (p): the word at p =
// the word at the address held at q. The original saves p in r31 and never uses it.
// Callers (all direct): 8019253C (at 8019256C), 801935C4 (at 80193698). Time: 6 before
// the call, 6 after. Frame 0x10 bytes: r31 saved at +0xC, r31 = p during the call.
void CopyWordBehindVia80192964_801926C8(void) {
    uint32_t sp = enter_frame_keeping(G_ARG(0));
    g_charge(6);
    g_call(COPY_WORD_BEHIND_80192964);
    leave_frame_keeping(sp);
    g_charge(6);
}

// 801963C0 (p, q) -> p: CopyWord_80187858 (p, q), the word at q to p; returns p as it
// came. Caller: 8019577C (at 80195800, the only direct one). Time: 6 before the call, 7
// after. Frame 0x10 bytes: r31 saved at +0xC, r31 = p during the call.
void CopyWordReturnSelf_801963C0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame_keeping(p);
    g_charge(6);
    g_call(COPY_WORD_80187858);
    leave_frame_keeping(sp);
    g_charge(7);
    G_RETURN(p);
}

// 801963F0 (p) -> p: Nothing_8018776C (p), which does nothing; returns p as it came.
// Caller: 8019577C (at 801957B8, the only direct one). Time: 6 before the call, 7 after.
// Frame 0x10 bytes: r31 saved at +0xC, r31 = p during the call.
void NothingReturnSelf_801963F0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame_keeping(p);
    g_charge(6);
    g_call(NOTHING_8018776C);
    leave_frame_keeping(sp);
    g_charge(7);
    G_RETURN(p);
}
