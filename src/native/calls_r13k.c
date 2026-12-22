// Round 13 batch k: functions of 8018C2B8-8018F70C, short ones that call other game
// functions. Most are wrappers of a few lines: they pass their arguments on (often to an
// allocator-like callee, 80196798 / 801967E0 / 801968E4 / 80196878, whose meaning is not
// read here), build a small record in a temporary of their own frame, or set up a
// static object once behind a guard byte and register it with 8001DF18
// (__register_global_object, by its symbol). What the records and objects are is not
// known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block that ends
// in a call is charged before the call, the callee passes its own time. Callers named
// are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Stack frames: every function builds its original's frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there,
// temporaries in the frame at the original's address; at the end the saved registers
// are loaded back from their slots, as the original's epilogue does, and r1 is put back.
// Each callee gets the argument registers as the original leaves them; registers the
// original does not set before a call are left alone. Functions whose r3 is what the
// last callee leaves are declared INT and leave it so.
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    SPRINTF_80014FEC = 0x80014FEC,          // sprintf, by its symbol
    OS_SET_SOUND_MODE_800C40A0 = 0x800C40A0,  // OSSetSoundMode, by its symbol
    CALL_801863FC = 0x801863FC,
    CALL_80186564 = 0x80186564,
    CALL_801865F0 = 0x801865F0,
    CALL_801866E8 = 0x801866E8,
    CALL_80187690 = 0x80187690,
    CALL_80187698 = 0x80187698,
    CALL_8018BD5C = 0x8018BD5C,
    CALL_8018BFC8 = 0x8018BFC8,
    CALL_8018BFFC = 0x8018BFFC,
    CALL_8018C124 = 0x8018C124,
    CALL_8018C190 = 0x8018C190,
    CALL_8018C1D0 = 0x8018C1D0,
    CALL_8018C30C = 0x8018C30C,             // in this batch
    CALL_8018C3E4 = 0x8018C3E4,
    CALL_8018C9C4 = 0x8018C9C4,             // in this batch
    CALL_8018CC38 = 0x8018CC38,
    CALL_8018CC7C = 0x8018CC7C,
    CALL_8018D154 = 0x8018D154,             // in this batch
    CALL_8018D2A8 = 0x8018D2A8,
    CALL_8018D2B0 = 0x8018D2B0,             // in this batch
    CALL_8018D2D8 = 0x8018D2D8,
    CALL_8018D434 = 0x8018D434,
    CALL_8018D458 = 0x8018D458,
    CALL_8018D500 = 0x8018D500,
    CALL_8018D54C = 0x8018D54C,
    CALL_8018D580 = 0x8018D580,             // in this batch
    CALL_8018D618 = 0x8018D618,
    CALL_8018D620 = 0x8018D620,
    CALL_8018D754 = 0x8018D754,             // in this batch
    CALL_8018D7B8 = 0x8018D7B8,             // in this batch
    CALL_8018D83C = 0x8018D83C,             // in this batch
    CALL_8018DAFC = 0x8018DAFC,
    CALL_8018DED0 = 0x8018DED0,             // in this batch
    CALL_8018DEF4 = 0x8018DEF4,             // in this batch
    CALL_8018DF18 = 0x8018DF18,             // in this batch
    CALL_8018E078 = 0x8018E078,
    CALL_8018E0BC = 0x8018E0BC,
    CALL_8018E464 = 0x8018E464,             // in this batch
    CALL_8018E52C = 0x8018E52C,
    CALL_8018E584 = 0x8018E584,             // in this batch
    CALL_8018E5A4 = 0x8018E5A4,
    CALL_8018E848 = 0x8018E848,
    CALL_8018EAB8 = 0x8018EAB8,             // in this batch
    CALL_8018EB30 = 0x8018EB30,             // in this batch
    CALL_801915DC = 0x801915DC,
    CALL_80196798 = 0x80196798,
    CALL_801967E0 = 0x801967E0,
    CALL_80196878 = 0x80196878,
    CALL_80196808 = 0x80196808,
    CALL_801968E4 = 0x801968E4,
    CALL_80196A20 = 0x80196A20,
    CALL_80196AB4 = 0x80196AB4,
    CALL_80196AD4 = 0x80196AD4,
    CALL_801A2EEC = 0x801A2EEC,
    CALL_801A2FB8 = 0x801A2FB8,
    CALL_801D8D7C = 0x801D8D7C,
    CALL_801DB7E4 = 0x801DB7E4,

    TREE_END_80238FC8 = 0x80238FC8,         // an end node (as in calls_r11k.c)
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
// One call in a 0x10-byte frame with no saved register

// 8018C9A0 (_, a): 801967E0 (a), its r3 returned. Caller: 8018BD40 (in 8018BD2C).
// Time: 5, the call, 5.
void Call801967E0WithArg2_8018C9A0(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, G_ARG(1));
    g_call(CALL_801967E0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018C9C4 (_, a): 80196798 (a), its r3 returned. Caller: 8018C2DC (in 8018C2B8).
// Time: 5, the call, 5.
void Call80196798WithArg2_8018C9C4(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, G_ARG(1));
    g_call(CALL_80196798);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018DED0 (_, a): 801967E0 (a), its r3 returned; the same code as 8018C9A0. Caller:
// 8018D2C4 (in 8018D2B0). Time: 5, the call, 5.
void Call801967E0WithArg2_8018DED0(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, G_ARG(1));
    g_call(CALL_801967E0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018DEF4 (_, a): 80196798 (a), its r3 returned; the same code as 8018C9C4. Caller:
// 8018D860 (in 8018D83C). Time: 5, the call, 5.
void Call80196798WithArg2_8018DEF4(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, G_ARG(1));
    g_call(CALL_80196798);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018CA20 (p): 8018C30C (p), its r3 returned. Caller: 8018B9A8 (in 8018B920).
// Time: 4, the call, 5.
void Call8018C30C_8018CA20(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_8018C30C);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018CB88 (...): 801968E4 with the registers as they come, its r3 returned. Caller:
// 8018B9C4 (in 8018B920). Time: 4, the call, 5.
void Call801968E4_8018CB88(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_801968E4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018CBA8 (...): 801968E4 with the registers as they come, its r3 returned; the same
// code as 8018CB88. Callers: 8018B970 (in 8018B920), 8018BC44 (in 8018BBD4).
// Time: 4, the call, 5.
void Call801968E4_8018CBA8(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_801968E4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018CBD8 (...): 80196878 with the registers as they come, its r3 returned. Caller:
// 8018BA48 (in 8018B9E4). Time: 4, the call, 5.
void Call80196878_8018CBD8(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80196878);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018D2B0 (p, a): 8018DED0 (p + 0xC, a, 1), its r3 returned. Callers: 8018D264 (in
// 8018D208), 8018D4D0 (in 8018D478), 8018D5E8 (in 8018D580). Time: 6, the call, 5.
void Call8018DED0At0C_8018D2B0(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(5, 1);
    g_set_gpr(3, p + 0xC);
    g_call(CALL_8018DED0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Pass-through with the first argument kept and returned

// (p, a, b) -> p: callee (p, a, 0, b), r31 = p during the call (saved at frame + 0xC);
// frame 0x10. Time: 8, the call, 7.
static void call_with_zero_third(uint32_t callee) {
    uint32_t p = G_ARG(0), b = G_ARG(2);
    g_charge(8);
    g_set_gpr(6, b);
    g_set_gpr(5, 0);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, p);
    g_call(callee);
    g_charge(7);
    G_RETURN(p);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// 8018C9E8 (p, a, b) -> p: 8018C1D0 (p, a, 0, b). Caller: 8018B8A0 (in 8018B868).
void Call8018C1D0ZeroThird_8018C9E8(void) { call_with_zero_third(CALL_8018C1D0); }

// 8018DF18 (p, a, b) -> p: 8018D754 (p, a, 0, b). Caller: 8018D178 (in 8018D154).
void Call8018D754ZeroThird_8018DF18(void) { call_with_zero_third(CALL_8018D754); }

// ---------------------------------------------------------------------------------
// Allocate a node and fill it

// (p, a, b) -> q: q = alloc (p + 0xC, 0x18) (the allocator-like callee in this batch,
// which passes 0x18 on to 80196798), the word q + 4 = a, then 80187690 (q, b); returns q.
// By the shape a node of 0x18 bytes taken from a pool at p + 0xC whose value is set by
// 80187690, a guess. Frame 0x10: r31 at frame + 0xC (= b during the first call, q
// during the second), r30 at frame + 8 (= a during both). Time: 10, the call, 4, the
// call, 8.
static void new_node(uint32_t alloc) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(10);
    g_set_gpr(3, p + 0xC);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, b);
    save_reg(30, f + 8);
    g_set_gpr(30, a);
    g_set_gpr(4, 0x18);
    g_call(alloc);
    g_charge(4);
    uint32_t q = g_gpr(3);
    g_write32(q + 4, a);
    g_set_gpr(4, b);
    g_set_gpr(31, q);
    g_call(CALL_80187690);
    g_charge(8);
    G_RETURN(q);
    load_reg(31, f + 0xC);
    load_reg(30, f + 8);
    g_set_gpr(1, sp);
}

// 8018C2B8 (p, a, b) -> q: 8018C9C4 (p + 0xC, 0x18) gives q; q + 4 = a; 80187690 (q,
// b). Callers: 8018C258 (in 8018C234), 8018C604 (in 8018C5D4).
void NewNode_8018C2B8(void) { new_node(CALL_8018C9C4); }

// 8018D83C (p, a, b) -> q: 8018DEF4 (p + 0xC, 0x18) gives q; q + 4 = a; 80187690 (q,
// b). Callers: 8018D7DC (in 8018D7B8), 8018DD1C (in 8018DCEC).
void NewNode_8018D83C(void) { new_node(CALL_8018DEF4); }

// ---------------------------------------------------------------------------------
// Temporaries in the frame

// 8018C30C (p): 8018C124 (frame + 8, p), 8018C190 (frame + 0xC, p), then 8018BD5C
// (frame + 0x10, p, frame + 0xC, frame + 8): two values made from p, then a third from
// them; r3 as 8018BD5C leaves it. Frame 0x20, r31 at frame + 0x1C (= p during the
// calls). Caller: 8018CA2C (in 8018CA20). Time: 8, 3, 5 before the calls, 6 after.
void ThreeTemporaries_8018C30C(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, f + 8);
    g_set_gpr(4, p);
    g_call(CALL_8018C124);
    g_charge(3);
    g_set_gpr(4, p);
    g_set_gpr(3, f + 0xC);
    g_call(CALL_8018C190);
    g_charge(5);
    g_set_gpr(4, p);
    g_set_gpr(3, f + 0x10);
    g_set_gpr(5, f + 0xC);
    g_set_gpr(6, f + 8);
    g_call(CALL_8018BD5C);
    g_charge(6);
    load_reg(31, f + 0x1C);
    g_set_gpr(1, sp);
}

// (p): first (frame + 8), second (frame + 0x10, frame + 8), third (p, frame + 0x10,
// frame + 0x14); r3 as the third leaves it. Frame 0x20, r31 at frame + 0x1C (= p
// during the calls). Time: 7, 3, 4 before the calls, 6 after.
static void through_two_temporaries(uint32_t first, uint32_t second, uint32_t third) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, f + 8);
    g_call(first);
    g_charge(3);
    g_set_gpr(3, f + 0x10);
    g_set_gpr(4, f + 8);
    g_call(second);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, f + 0x10);
    g_set_gpr(5, f + 0x14);
    g_call(third);
    g_charge(6);
    load_reg(31, f + 0x1C);
    g_set_gpr(1, sp);
}

// 8018CA98 (p): 8018C3E4 (frame + 8), 8018CC7C (frame + 0x10, frame + 8), 8018CC38 (p,
// frame + 0x10, frame + 0x14). Caller: 8018BA8C (in 8018B9E4).
void TwoTemporaries_8018CA98(void) {
    through_two_temporaries(CALL_8018C3E4, CALL_8018CC7C, CALL_8018CC38);
}

// 8018E02C (p): 8018DAFC (frame + 8), 8018E0BC (frame + 0x10, frame + 8), 8018E078 (p,
// frame + 0x10, frame + 0x14). Caller: 8018CFEC (in 8018CF40).
void TwoTemporaries_8018E02C(void) {
    through_two_temporaries(CALL_8018DAFC, CALL_8018E0BC, CALL_8018E078);
}

// (p, a, b): first (frame + 8, b) gives t, then second (p, a, t); r3 as the second
// leaves it. Frame 0x20: r31 at frame + 0x1C (= a during both calls), r30 at frame +
// 0x18 (= p). Time: 10, the call, 4, the call, 7.
static void through_one_temporary(uint32_t first, uint32_t second) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(10);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    g_set_gpr(31, a);
    g_set_gpr(4, b);
    save_reg(30, f + 0x18);
    g_set_gpr(30, p);
    g_set_gpr(3, f + 8);
    g_call(first);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, p);
    g_set_gpr(4, a);
    g_call(second);
    g_charge(7);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    g_set_gpr(1, sp);
}

// 8018CB38 (p, a, b): 8018BFC8 (frame + 8, b) gives t, then 8018BFFC (p, a, t).
// Caller: 8018BC60 (in 8018BBD4).
void OneTemporary_8018CB38(void) { through_one_temporary(CALL_8018BFC8, CALL_8018BFFC); }

// 8018DFA8 (p, a, b): 8018D54C (frame + 8, b) gives t, then 8018D580 (p, a, t).
// Callers: 8018CE60 (in 8018CE00), 8018D130 (in 8018D0A0).
void OneTemporary_8018DFA8(void) { through_one_temporary(CALL_8018D54C, CALL_8018D580); }

// ---------------------------------------------------------------------------------
// Static object behind a guard byte

// 8018CCE8 () -> 803B45FC: on the first call (the byte at 805D9669, tested signed
// against 0, is the guard) 8018D154 (803B45FC) builds the object, 8001DF18 (803B45FC,
// 8018CD40, 803B45F0) registers it, and the guard is set to 1. Frame 0x10 on every path,
// no saved register. Callers: 8 (8018EF80, 8018EFD8, 8018F050, 8018F270, 8018F288,
// 8018F640, 80190344, 80193940). Time: 6 + 7 when built already; 6, 3, the call, 5, the
// call, 2 + 7 the first time.
void StaticObject803B45FC_8018CCE8(void) {
    enum { GUARD = 0x805D9669, OBJECT = 0x803B45FC };
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(3);
        g_set_gpr(3, OBJECT);
        g_call(CALL_8018D154);
        g_charge(5);
        g_set_gpr(4, 0x8018CD40);
        g_set_gpr(5, 0x803B45F0);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    g_charge(7);
    G_RETURN(OBJECT);
    g_set_gpr(1, sp);
}

// 8018D154 (p) -> p: 8018DF18 (p, frame + 0xC, frame + 8), the byte at frame + 8 first
// set to the byte at 805D9668 (what that byte is, is not known). Frame 0x20, r31 at frame
// + 0x1C (= p during the call). Caller: 8018CD08 (in 8018CCE8). Time: 10, the call, 7.
void BuildWithByte805D9668_8018D154(void) {
    uint32_t p = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    g_set_gpr(5, f + 8);
    g_set_gpr(4, f + 0xC);
    save_reg(31, f + 0x1C);
    g_set_gpr(31, p);
    uint8_t byte = g_read8(0x805D9668);
    g_write8(f + 8, byte);
    g_call(CALL_8018DF18);
    g_charge(7);
    G_RETURN(p);
    load_reg(31, f + 0x1C);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Container set-up and insertion

// 8018D580 (p, a, b): 8018D620 (frame + 8, b, 0), 8018D618 (frame + 8) gives k,
// 801DB7E4 (a, k) gives n, 8018D500 (a, n + 0x10), 8018D2B0 (a, n), 8018D54C (p, b);
// r3 as the last leaves it. By the shape an insertion into a container at a (a node n
// made for a key, its value at n + 0x10), a guess. Frame 0x20: r31 at frame + 0x1C
// (= n from the fourth call on), r30 at + 0x18 (= b), r29 at + 0x14 (= a), r28 at
// + 0x10 (= p). Callers: 8018D37C (in 8018D2E0), 8018DFDC (in 8018DFA8). Time: 14, 2,
// 4, 4, 3, 3 before the calls, 9 after.
void Insert_8018D580(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(14);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    g_set_gpr(30, b);
    g_set_gpr(5, 0);
    save_reg(29, f + 0x14);
    g_set_gpr(29, a);
    g_set_gpr(4, b);
    save_reg(28, f + 0x10);
    g_set_gpr(28, p);
    g_set_gpr(3, f + 8);
    g_call(CALL_8018D620);
    g_charge(2);
    g_set_gpr(3, f + 8);
    g_call(CALL_8018D618);
    g_charge(4);
    uint32_t k = g_gpr(3);
    g_set_gpr(3, a);
    g_set_gpr(4, k);
    g_call(CALL_801DB7E4);
    g_charge(4);
    uint32_t n = g_gpr(3);
    g_set_gpr(31, n);
    g_set_gpr(3, a);
    g_set_gpr(4, n + 0x10);
    g_call(CALL_8018D500);
    g_charge(3);
    g_set_gpr(3, a);
    g_set_gpr(4, n);
    g_call(CALL_8018D2B0);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, b);
    g_call(CALL_8018D54C);
    g_charge(9);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    load_reg(28, f + 0x10);
    g_set_gpr(1, sp);
}

// 8018D754 (p, a, b, c) -> p: 80187698 (p, b), then the byte p + 0xC = the byte at c and
// p + 0xD = the byte at a (read and written in that order), then 8018D7B8 (p). Frame
// 0x20: r31 at frame + 0x1C (= c), r30 at + 0x18 (= a), r29 at + 0x14 (= p). Caller:
// 8018DF34 (in 8018DF18). Time: 11, the call, 6, the call, 9.
void InitWithTwoBytes_8018D754(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    g_charge(11);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    g_set_gpr(31, c);
    save_reg(30, f + 0x18);
    g_set_gpr(30, a);
    g_set_gpr(4, b);
    save_reg(29, f + 0x14);
    g_set_gpr(29, p);
    g_call(CALL_80187698);
    g_charge(6);
    uint8_t byte_c = g_read8(c);
    g_set_gpr(3, p);
    g_write8(p + 0xC, byte_c);
    uint8_t byte_a = g_read8(a);
    g_write8(p + 0xD, byte_a);
    g_call(CALL_8018D7B8);
    g_charge(9);
    G_RETURN(p);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    g_set_gpr(1, sp);
}

// 8018D7B8 (p): 8018D83C (p, 80238FC8, 0) makes a node h, 8018D2A8 (p, h); the word
// p + 8 = 0; then twice a word w = 8018D2D8 (p) stored where 8018D458 (p), and then
// 8018D434 (p), point. By the shape the set-up of an empty tree with its header node
// (header's links pointing at itself), a guess. r3 is left as 8018D434 leaves it.
// Frame 0x10: r31 at frame + 0xC (= w from the fourth call on), r30 at + 8 (= p).
// Caller: 8018D794 (in 8018D754). Time: 10, 3, 4, 3, 3, 3 before the calls, 8 after.
void InitTree_8018D7B8(void) {
    uint32_t p = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    g_set_gpr(4, TREE_END_80238FC8);
    g_set_gpr(5, 0);
    save_reg(31, f + 0xC);
    save_reg(30, f + 8);
    g_set_gpr(30, p);
    g_call(CALL_8018D83C);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(CALL_8018D2A8);
    g_charge(4);
    g_set_gpr(3, p);
    g_write32(p + 8, 0);
    g_call_from(CALL_8018D2D8, 0x8018D7F8);
    g_charge(3);
    uint32_t w = g_gpr(3);
    g_set_gpr(31, w);
    g_set_gpr(3, p);
    g_call(CALL_8018D458);
    g_charge(3);
    g_write32(g_gpr(3), w);
    g_set_gpr(3, p);
    g_call_from(CALL_8018D2D8, 0x8018D810);
    g_charge(3);
    w = g_gpr(3);
    g_set_gpr(31, w);
    g_set_gpr(3, p);
    g_call(CALL_8018D434);
    g_charge(8);
    g_write32(g_gpr(3), w);
    load_reg(31, f + 0xC);
    load_reg(30, f + 8);
    g_set_gpr(1, sp);
}

// 8018E128 (...): 80196878 with the registers as they come, its r3 returned; the same
// code as 8018CBD8. Caller: 8018CFAC (in 8018CF40). Time: 4, the call, 5.
void Call80196878_8018E128(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80196878);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018E584 (size): 80196808 with the registers as they come, its r3 returned (called
// with 0x20 by 8018E464, which takes a null result as a failure: an allocation, by the
// look of it, a guess). Callers: 8018E4C4 (in 8018E464), 80194A58 (in 80194A24).
// Time: 4, the call, 5.
void Call80196808_8018E584(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80196808);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// 801866E8 and what follows it

// 8018E148 (...): 801866E8 with the registers as they come, then 801863FC with what it
// leaves; r3 as 801863FC leaves it. Caller: 8004B8DC (in 8004B8A4). Time: 4, the call,
// 1, the call, 5.
void Call801866E8Then801863FC_8018E148(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_801866E8);
    g_charge(1);
    g_call(CALL_801863FC);
    g_charge(5);
    g_set_gpr(1, sp);
}

// (p): 801866E8 (p) gives r, then second (r, p); r3 as the second leaves it. Frame
// 0x10, r31 at frame + 0xC (= p during both calls). Time: 6, the call, 2, the call, 6.
static void with_801866E8(uint32_t second) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, p);
    g_call(CALL_801866E8);
    g_charge(2);
    g_set_gpr(4, p);
    g_call(second);
    g_charge(6);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// 8018E16C (p): 80186564 (801866E8 (p), p). Callers: 8004BA2C (in 8004B9D8), 8004BB10
// (in 8004BAD0).
void Call80186564_8018E16C(void) { with_801866E8(CALL_80186564); }

// 8018E1A0 (p): 801865F0 (801866E8 (p), p). Caller: 8004BCD0 (in 8004BBE0).
void Call801865F0_8018E1A0(void) { with_801866E8(CALL_801865F0); }

// ---------------------------------------------------------------------------------
// A list of 0x20-byte records (805D9670 the newest, 805D9674 a free list, 805D9678 the
// first)

// 8018E1D4 (a, b, c, d) -> 1 or a result: when the count at 805D967C is below (unsigned)
// the word at 805D7C30, 801915DC (d, a, b, c) and its result is returned; otherwise
// 8018E464 (a, b, c, d) with r7 = the count, r8 = c, r9 = b, r10 = a, and 1 is
// returned. The count is then increased by 1 on both paths. Frame 0x10, r31 at frame +
// 0xC (= 1 during both calls). Caller: 8018F308 (in 8018F17C). Time: 12, then 5, the
// call, 2 below the limit, or 1, the call at or above it; 10 at the end.
void CountedCall_8018E1D4(void) {
    enum { COUNT = 0x805D967C, LIMIT = 0x805D7C30 };
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    g_charge(12);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    g_set_gpr(10, a);
    g_set_gpr(9, b);
    g_set_gpr(8, c);
    save_reg(31, f + 0xC);
    g_set_gpr(31, 1);
    uint32_t count = g_read32(COUNT);
    g_set_gpr(7, count);
    uint32_t limit = g_read32(LIMIT);
    uint32_t result = 1;
    if (count < limit) {
        g_charge(5);
        g_set_gpr(3, d);
        g_set_gpr(4, a);
        g_set_gpr(5, b);
        g_set_gpr(6, c);
        g_call(CALL_801915DC);
        g_charge(2);
        result = g_gpr(3);
        g_set_gpr(31, result);
    } else {
        g_charge(1);
        g_call(CALL_8018E464);
    }
    g_charge(10);
    uint32_t now = g_read32(COUNT);
    g_set_gpr(4, now);
    g_write32(COUNT, now + 1);
    G_RETURN(result);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// 8018E464 (a, b, c, d) -> the previous newest record: takes a record r from the free
// list at 805D9674 (its word +0 the next free one) and fills it with 8018E5A4 (r, a, b,
// c, d, newest, 0), or, when the free list is empty, allocates 0x20 bytes with 8018E584
// and, unless that gives 0, fills them with 8018E52C (r, a, b, c, d, newest, 0). Then
// (also when the allocation gave 0, writing at 0x1C) r + 0x1C = the byte at 805D91C0,
// the previous newest's word +4 = r when there is one, 805D9670 = r, and 805D9678 = r
// when it was 0. r3 is left as the previous newest (805D9670 read again). Frame 0x20,
// r27-r31 saved at frame + 0xC (stmw): r27 = a, r28 = b, r29 = c, r30 = d, r31 = r
// from the free list during the first call, the old r31 during 8018E584 and r after.
// Caller: 8018E220 (in 8018E1D4). Time: 21; from the free list 11, the call, 1; else
// 2, the call, 2, and 7, the call when it gave a record; then 5, 1 when there is a
// newest, 4, 1 when 805D9678 was 0, 16.
void TakeOrAllocateRecord_8018E464(void) {
    enum { NEWEST = 0x805D9670, FREE = 0x805D9674, FIRST = 0x805D9678, BYTE = 0x805D91C0 };
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    g_charge(21);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    for (int n = 27; n <= 31; n++) save_reg(n, f + 0xC + 4 * (uint32_t)(n - 27));
    g_set_gpr(27, a);
    g_set_gpr(28, b);
    g_set_gpr(29, c);
    g_set_gpr(30, d);
    uint32_t r = g_read32(FREE);
    g_set_gpr(7, r);
    if (r != 0) {
        g_charge(11);
        uint32_t next = g_read32(r);
        g_set_gpr(31, r);
        uint32_t newest = g_read32(NEWEST);
        g_set_gpr(8, newest);
        g_set_gpr(3, r);
        g_write32(FREE, next);
        g_set_gpr(4, a);
        g_set_gpr(5, b);
        g_set_gpr(6, c);
        g_set_gpr(7, d);
        g_set_gpr(9, 0);
        g_call(CALL_8018E5A4);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, 0x20);
        g_call(CALL_8018E584);
        g_charge(2);
        r = g_gpr(3);
        g_set_gpr(31, r);
        if (r != 0) {
            g_charge(7);
            uint32_t newest = g_read32(NEWEST);
            g_set_gpr(8, newest);
            g_set_gpr(4, a);
            g_set_gpr(5, b);
            g_set_gpr(6, c);
            g_set_gpr(7, d);
            g_set_gpr(9, 0);
            g_call(CALL_8018E52C);
        }
    }
    g_charge(5);
    g_write32(r + 0x1C, g_read8(BYTE));
    uint32_t newest = g_read32(NEWEST);
    G_RETURN(newest);
    if (newest != 0) {
        g_charge(1);
        g_write32(newest + 4, r);
    }
    g_charge(4);
    uint32_t first = g_read32(FIRST);
    g_write32(NEWEST, r);
    if (first == 0) {
        g_charge(1);
        g_write32(FIRST, r);
    }
    g_charge(16);
    for (int n = 27; n <= 31; n++) load_reg(n, f + 0xC + 4 * (uint32_t)(n - 27));
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Names made with sprintf

// lfs: a single widened to double exactly (a NaN keeps its payload). As load_single in
// small_fields_r8f.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float v;
        memcpy(&v, &bits, sizeof v);
        return (double)v;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double v;
    memcpy(&v, &wide, sizeof v);
    return v;
}

// stfs of a register: the bits are picked out, not rounded. As store_single_bits in
// float_matrix_vector.c.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// 8018E654 () -> an index or -1: on the first call (guard byte 805D9684, tested signed)
// the counter at 805D9680 is set to 0. Then 8018EAB8 (counter, frame + 8, 0x100) writes
// a name made from the counter into the 0x100-byte buffer at frame + 8; when it gives a
// nonzero low byte, 8018E848 (frame + 8, f1 = 0.0 from 805DBED8), and when that too
// gives a nonzero low byte the counter is returned and increased by 1; otherwise -1.
// What the name is for is not known (8018E848 is not read here). Frame 0x110, r31 at
// frame + 0x10C (= -1 during both calls). f1 = 0.0 (both halves, as lfs leaves it) from
// the second call on; the other float registers as the callees leave them. Callers:
// 8003DCF0, 8003DD14, 8003DD38, 8003DD5C, 8003DD80 (in 8003DB00), 8018816C (in
// 80188044). Time: 7, 4 the first time, 5, the call, 2, then 3, the call, 2 when the
// first gave nonzero, 4 when the second did too; 7 at the end.
void NextNamedIndex_8018E654(void) {
    enum { GUARD = 0x805D9684, COUNTER = 0x805D9680, ZERO_805DBED8 = 0x805DBED8 };
    g_charge(7);
    uint32_t sp = enter_frame(0x110);
    uint32_t f = sp - 0x110;
    save_reg(31, f + 0x10C);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(4);
        g_write32(COUNTER, 0);
        g_write8(GUARD, 1);
    }
    g_charge(5);
    g_set_gpr(3, g_read32(COUNTER));
    g_set_gpr(4, f + 8);
    g_set_gpr(31, 0xFFFFFFFFu);
    g_set_gpr(5, 0x100);
    g_call(CALL_8018EAB8);
    g_charge(2);
    uint32_t result = 0xFFFFFFFFu;
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(3);
        g_set_fpr_single(1, load_single(ZERO_805DBED8));
        g_set_gpr(3, f + 8);
        g_call(CALL_8018E848);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(4);
            result = g_read32(COUNTER);
            g_write32(COUNTER, result + 1);
        }
    }
    g_charge(7);
    G_RETURN(result);
    load_reg(31, f + 0x10C);
    g_set_gpr(1, sp);
}

// 8018EAB8 (value, buffer, size): copies the 0x1A bytes at 801F5710 (a format string,
// by the call that takes it; the copy goes six words and a halfword at a time) to frame +
// 8, then 8018EB30 (value, buffer, size, frame + 8, 0x1A); r3 as that leaves it. Frame
// 0x30: r31 at frame + 0x2C (= the first copied word during the call), r30 at frame +
// 0x28 (= 801F5710). Callers: 801882AC (in 8018823C), 8018E690 (in 8018E654), 8018E6FC
// (in 8018E6D8), 8018E75C (in 8018E738). Time: 24, the call, 7.
void FormatWithStaticPattern_8018EAB8(void) {
    enum { PATTERN = 0x801F5710 };
    g_charge(24);
    uint32_t sp = enter_frame(0x30);
    uint32_t f = sp - 0x30;
    g_set_gpr(6, f + 8);
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    g_set_gpr(30, PATTERN);
    g_set_gpr(7, 0x1A);
    uint32_t w0 = g_read32(PATTERN);
    uint32_t w1 = g_read32(PATTERN + 4);
    uint32_t w2 = g_read32(PATTERN + 8);
    uint32_t w3 = g_read32(PATTERN + 0xC);
    uint32_t w4 = g_read32(PATTERN + 0x10);
    uint32_t w5 = g_read32(PATTERN + 0x14);
    uint16_t h6 = g_read16(PATTERN + 0x18);
    g_set_gpr(31, w0);
    g_set_gpr(12, w1);
    g_set_gpr(11, w2);
    g_set_gpr(10, w3);
    g_set_gpr(9, w4);
    g_set_gpr(8, w5);
    g_set_gpr(0, h6);
    g_write32(f + 8, w0);
    g_write32(f + 0xC, w1);
    g_write32(f + 0x10, w2);
    g_write32(f + 0x14, w3);
    g_write32(f + 0x18, w4);
    g_write32(f + 0x1C, w5);
    g_write16(f + 0x20, h6);
    g_call(CALL_8018EB30);
    g_charge(7);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    g_set_gpr(1, sp);
}

// 8018EB30 (value, buffer, size, format, length) -> 1 or 0: when size >= length + 0x14
// (signed, worked out as the original does with a carry), sprintf (buffer, format,
// value) (80014FEC, by its symbol) and 1; otherwise 0 and no call. The 0x14 is room for
// the number, by the look of it, a guess. Frame 0x10 on both paths, r31 at frame + 0xC
// (= the result during the call). cr1's eq bit is cleared before the call (no float
// arguments for the variadic callee), as the original does. Caller: 8018EB14 (in
// 8018EAB8). Time: 12, then
// 5, the call when it fits; 7 at the end.
void FormatIfRoom_8018EB30(void) {
    uint32_t value = G_ARG(0), buffer = G_ARG(1), size = G_ARG(2), format = G_ARG(3);
    uint32_t length = G_ARG(4);
    g_charge(12);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    uint32_t need = length + 0x14;
    uint32_t sign = (uint32_t)((int32_t)size >> 31);
    uint32_t need_sign = need >> 31;
    uint32_t carry = size >= need ? 1u : 0u;
    uint32_t fits = sign + need_sign + carry;
    g_set_gpr(9, value);
    g_set_gpr(8, sign);
    g_set_gpr(7, need_sign);
    save_reg(31, f + 0xC);
    g_set_gpr(31, fits);
    if ((fits & 0xFF) != 0) {
        g_charge(5);
        g_set_gpr(3, buffer);
        g_set_gpr(4, format);
        g_set_gpr(5, value);
        g_set_cr_bit(6, false);
        g_call(SPRINTF_80014FEC);
    }
    g_charge(7);
    G_RETURN(fits);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Records with a float at +0x1C

// 8018EB8C (p) -> p + 0x1C: 801A2EEC (p) first. Frame 0x10, r31 at frame + 0xC (= p
// during the call). Callers: 9 (8018E908, 8019F584, 801A96B0, 801A9D34, 801B0870,
// 801B0924, 801B09CC, 801B1EE4, 801B1FAC). Time: 6, the call, 7.
void Call801A2EEC_Plus1C_8018EB8C(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, p);
    g_call(CALL_801A2EEC);
    g_charge(7);
    G_RETURN(p + 0x1C);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// 8018EBBC (p, f1): the single at p + 0x1C = f1 (stfs: the bits picked out), then
// 801A2FB8 (p, f1); r3 as that leaves it. No float register is changed here. Frame 0x10,
// no saved register. Callers: 8 (8018E8A8, 8018E980, 801911F0, 801911FC, 80191208,
// 8019121C, 801923A8, 801B1BEC). Time: 5, the call, 5.
void SetSingle1CAndCall801A2FB8_8018EBBC(void) {
    uint32_t p = G_ARG(0);
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_write32(p + 0x1C, store_single_bits(g_fpr(1)));
    g_call(CALL_801A2FB8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// A handle made once (805D9694)

// 8018EE14 (flag) -> 0 or 1: on first use the word at 805D9694 is set to what 80196A20
// (flag) returns; then with the flag's low byte set, 80196AD4 (handle) and 1 when that
// gives 1, else 0; with it clear, 80196AB4 (handle) and 1. What the handle is, is not
// known. Frame 0x10: r31 at frame + 0xC (= 1 during the calls), r30 at + 8 (= flag).
// Callers: 8018F040 (in 8018F00C), 8018F110 (in 8018F0DC), 8018F1A8 (in 8018F17C),
// 8018F5F8 (in 8018F5E8). Time: 10, then 1, the call, 1 the first time; 2; then 2, the
// call, 4 with the flag, or 2, the call without; 8 at the end.
void HandleCall_8018EE14(void) {
    enum { HANDLE = 0x805D9694 };
    uint32_t flag = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, 1);
    save_reg(30, f + 8);
    g_set_gpr(30, flag);
    if (g_read32(HANDLE) == 0) {
        g_charge(1);
        g_call(CALL_80196A20);
        g_charge(1);
        g_write32(HANDLE, g_gpr(3));
    }
    g_charge(2);
    uint32_t result = 1;
    if ((flag & 0xFF) != 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(HANDLE));
        g_call(CALL_80196AD4);
        g_charge(4);
        result = g_gpr(3) == 1 ? 1u : 0u;
        g_set_gpr(31, result);
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(HANDLE));
        g_call(CALL_80196AB4);
    }
    g_charge(8);
    G_RETURN(result);
    load_reg(31, f + 0xC);
    load_reg(30, f + 8);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Sound output mode

// 8018F668 (stereo): the word at 805D7C40 = stereo; nonzero: 801D8D7C (0) and
// OSSetSoundMode (1) (800C40A0, by its symbol); zero: 801D8D7C (1) and OSSetSoundMode
// (0). That the argument picks stereo or mono follows from OSSetSoundMode's
// documented meaning (1 stereo, 0 mono); 801D8D7C's is not known. r3 as OSSetSoundMode
// leaves it. Frame 0x10, no saved register. Callers: 80053A10 (in 800538BC), 800F00A0
// (in 800F007C), 8018F7DC (in 8018F7CC). Time: 6, then 2, the call, 2, the call, 1, or
// 2, the call, 2, the call; 5 at the end.
void SetSoundMode_8018F668(void) {
    uint32_t stereo = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write32(0x805D7C40, stereo);
    if ((int32_t)stereo != 0) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call_from(CALL_801D8D7C, 0x8018F684);
        g_charge(2);
        g_set_gpr(3, 1);
        g_call_from(OS_SET_SOUND_MODE_800C40A0, 0x8018F68C);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, 1);
        g_call_from(CALL_801D8D7C, 0x8018F698);
        g_charge(2);
        g_set_gpr(3, 0);
        g_call_from(OS_SET_SOUND_MODE_800C40A0, 0x8018F6A0);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801D8D7C (first) then OSSetSoundMode (second); r3 as OSSetSoundMode leaves it. Frame
// 0x10, no saved register. Time: 5, the call, 2, the call, 5.
static void sound_mode_pair(uint32_t first, uint32_t second) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, first);
    g_call(CALL_801D8D7C);
    g_charge(2);
    g_set_gpr(3, second);
    g_call(OS_SET_SOUND_MODE_800C40A0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018F6B4 (): 801D8D7C (2), OSSetSoundMode (1). Callers: 8003ADE0 (in 8003ABB4),
// 80061C3C, 80061C84 (in 80061ADC).
void SoundMode2Stereo_8018F6B4(void) { sound_mode_pair(2, 1); }
