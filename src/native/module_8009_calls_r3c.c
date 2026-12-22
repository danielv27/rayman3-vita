// Four small functions of the module around 80090000-80097000 that call one native
// function each: two reads through a pointer's word at +4, the record-stack top, and
// the first push onto the record stack (see state_stacks.c).
//
// Originals: 8009269C (9 instructions), 800937D0 (8), 800951A0 (26), 8009681C (16).
// Time: each charges its own blocks as the generated code does; the callee passes its own.
// Each builds the original's 0x10-byte stack frame around its call (docs/NATIVE.md, "The
// stack frame"): the back chain and the return address, and r31 at +0xC in 8009681C.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD4 = 0x8006C4CC,      // GetWord4_8006C4CC: (p) -> word at p + 4
    RECORD_STACK_TOP = 0x800952C8,
    RECORD84_COPY = 0x800787DC,  // Record84_Copy: (to, from), 84 bytes
    IS_NON_ZERO = 0x80096138,    // IsNonZero: (x) -> x != 0

    RECORD_STACK = 0x80437E38,   // 84-byte records
    RECORD_DEPTH = 0x805D8AC4,   // r13 - 0x64BC
    RECORD_TOP = 0x805D8AB8,     // r13 - 0x64C8
    RECORD_SIZE = 0x54,
};

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame (enter_frame in calls_r11d.c). Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// 8009269C: (p) -> the word at +0x38 of what GetWord4_8006C4CC(p) returns, i.e.
// p->[+4]->[+0x38]. What the structures are is not known.
void GetWord4Field38_8009269C(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(GET_WORD4);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_read32(g_gpr(3) + 0x38));
}

// 800937D0: () -> RecordStack_Top() (the word at 805D8AB8, the address of the record on
// top of the record stack). A wrapper that adds a stack frame and nothing else.
void RecordStackTop_800937D0(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(RECORD_STACK_TOP);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800951A0: (obj) -> 1. Empties the record stack and pushes one record: sets the depth
// (805D8AC4) to 0, copies 84 bytes from (word at obj + 0x68)->[+0] + 4 into the first
// slot (80437E38) with Record84_Copy, then reads the depth again, stores depth + 1 and
// sets the top pointer (805D8AB8) to the slot of the old depth (base + depth * 0x54,
// wrapping at 32 bits). What obj and its +0x68 field are is not known; that the source
// is a record of the same kind is what the copy's size suggests.
void RecordStack_ResetToOne_800951A0(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(12);
    g_write32(RECORD_DEPTH, 0);
    uint32_t from = g_read32(g_read32(G_ARG(0) + 0x68)) + 4;
    g_set_gpr(3, RECORD_STACK);
    g_set_gpr(4, from);
    g_call(RECORD84_COPY);
    g_set_gpr(1, sp);
    g_charge(17);
    uint32_t depth = g_read32(RECORD_DEPTH) + 1;
    g_write32(RECORD_DEPTH, depth);
    g_write32(RECORD_TOP, RECORD_STACK + (depth - 1) * RECORD_SIZE);
    G_RETURN(1);
}

// 8009681C: (p) -> p's word at +0x14 if IsNonZero(p) says p is not 0, else p (so 0).
// A null-safe field read; what the field is is not known.
void Field14OrNull_8009681C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), saved31 = g_gpr(31);
    g_write32(sp - 4, saved31);
    g_set_gpr(31, p);
    g_charge(6);
    g_call(IS_NON_ZERO);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2 + 2 + 6);
        G_RETURN(g_read32(p + 0x14));
    } else {
        g_charge(2 + 1 + 6);
        G_RETURN(p);
    }
}
