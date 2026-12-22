// Thin wrappers around StoreWord (801875A4, already native) in 80192xxx-80195xxx: each
// builds a stack frame, stores a word through StoreWord and returns its own first
// argument. They are the same code as CopyWordReturnP_80186BFC and
// StoreWordReturnP_80186D94 in word_helpers_r3d.c and belong with them. What the
// one-word objects are (a handle, an iterator, a reference wrapper) is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each wrapper's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the `mtlr` counts 2. StoreWord passes its own time. Callers listed are
// all direct `bl` sites in the binary (tools/blocks.py --callers). Each function has one
// path. Each builds the original's stack frame (docs/NATIVE.md, "The stack frame"):
// 0x10 bytes, the back chain, the return address, r31 saved at sp - 4 and holding p
// during the call; r1 at the frame during the call, r1 and r31 back after it.
#include "guest/guest.h"
#include "native.h"

enum { STORE_WORD_801875A4 = 0x801875A4 };  // (p, value): the word at p = value

// (p, src) -> p: reads the word at src and calls StoreWord (p, that word), a word copy
// from src to p. r4 holds the word for the call, as the original leaves it. Time: 7
// before the call, 7 after.
static void copy_word_return_p(void) {
    g_charge(7);
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, p);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(4, g_read32(G_ARG(1)));
    g_call(STORE_WORD_801875A4);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(p);
}

// (p, value) -> p: calls StoreWord (p, value) with the registers as they came. Time: 6
// before the call, 7 after.
static void store_word_return_p(void) {
    g_charge(6);
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, p);
    g_set_gpr(1, sp - 0x10);
    g_call(STORE_WORD_801875A4);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(p);
}

// 80192738. Callers: 80192710, 80192848, 80192D1C, 80192D90, 8019302C, 801931E8,
// 80193234, 80193248, 80193334, 801936F8, 801945A8.
void CopyWordReturnP_80192738(void) { copy_word_return_p(); }

// 801929C4. Callers: 8019283C, 8019298C, 80192B3C, 80192CCC, 80192DDC.
void StoreWordReturnP_801929C4(void) { store_word_return_p(); }

// 80195A1C. Callers: 801959F4, 80195B2C, 801960D0, 801962B4, 8019633C, 80196350,
// 801965CC.
void CopyWordReturnP_80195A1C(void) { copy_word_return_p(); }

// 80195CA8. Callers: 80195B20, 80195C70, 80195E20, 80196304.
void StoreWordReturnP_80195CA8(void) { store_word_return_p(); }
