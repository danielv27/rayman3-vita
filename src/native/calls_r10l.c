// Functions of 801AAFCC-801DC32C that call one other game function: a reader and a
// writer of a flag kept in one of two kinds of place, a field of a field, and a lock and
// an unlock of a mutex whose pointer may be null.
//
// Each makes a stack frame of 0x10 that holds only the back chain and the saved link
// register, on every path; the native builds it as the original does (docs/NATIVE.md,
// "The stack frame"), r1 lowered during the call. Arguments the original leaves in r4 and up reach the callee unchanged, as in the
// original. Time: the function's own blocks as the generated code charges them, the block
// with the `bl` before the call; the callee passes its own.
#include "guest/guest.h"
#include "native.h"

enum {
    FLAG_OBJECT_GET_8019ED4C = 0x8019ED4C,       // (obj) -> obj + 0x1C, after calling 801A2EEC(obj)
    FLAG_OBJECT_SET_8019ED7C = 0x8019ED7C,       // (obj, v): byte at obj + 0x1C = v, then 801A2FB8(obj)
    GET_FIELD10_801D932C = 0x801D932C,           // native: GetField10_801D932C (p) -> word at p + 0x10
    LOCK_80196AB4 = 0x80196AB4,                  // (mutex): calls OSLockMutex
    UNLOCK_80196B00 = 0x80196B00,                // (mutex): calls OSUnlockMutex
};

// The 0x10-byte frame every function here makes: stwu r1, -0x10(r1), the return address
// at sp + 4; returns the caller's r1, which goes back into r1 before each return.
static uint32_t enter_frame(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    return sp;
}

// 801AAFCC (ref) -> a flag, by the kind in the word at ref (signed): kind 1, the word at
// (the word at ref + 4) is read and the result is 1 if it is non-zero, else 0; kind 2,
// 8019ED4C is called with the word at ref + 4 and the result is the byte at the address
// it returns (its +0x1C); any other kind, 0. What the two kinds are is not known (a
// plain word and an object that is refreshed first, by the look of it). Callers: 27 `bl`
// sites in 80191244-801BC0A8. Time: 20 for kind 1, 15 for kind 2, 13 above 2, 16 below 1.
// Frame: 0x10 bytes, no saved register. 8019ED4C calls through a pointer, so a thread
// switch cannot be ruled out (tools/g_call_check.py).
void GetFlagByKind_801AAFCC(void) {
    uint32_t ref = G_ARG(0);
    uint32_t sp = enter_frame();
    g_charge(6);
    int32_t kind = (int32_t)g_read32(ref);
    uint32_t result;
    if (kind == 2) {
        g_charge(2);
        g_set_gpr(3, g_read32(ref + 4));
        g_call(FLAG_OBJECT_GET_8019ED4C);
        g_charge(2);
        result = g_read8(g_gpr(3));
    } else if (kind > 2) {
        g_charge(1 + 1);
        result = 0;
    } else if (kind >= 1) {
        g_charge(1 + 2 + 6);
        uint32_t word = g_read32(g_read32(ref + 4));
        result = word != 0;
    } else {
        g_charge(1 + 2 + 1 + 1);
        result = 0;
    }
    g_set_gpr(1, sp);
    g_charge(5);
    G_RETURN(result);
}

// 801AB030 (ref, v): sets the flag 801AAFCC reads. Kind 1 (the word at ref, signed): the
// word at (the word at ref + 4) = v sign-extended from its low byte, and r3 is left as
// the word at ref + 4. Kind 2: 8019ED7C is called with the word at ref + 4 and v (still
// in r4), and r3 is left as it returns. Any other kind: nothing, r3 stays ref. INT so
// that r3 is exactly as the original leaves it. Callers: 801BC1B4, 801BC4FC, 801BC594,
// 801BC5A4, 801BC5C0, 801BC6C8, 801BC6E0, 801BC6F0 (in 801BC0A8), 801C014C (in
// 801C0130), 801C0750 (in 801C0748), 801C0778 (in 801C0758), 801C1C1C (in 801C1AB0).
// Time: 18 for kind 1, 13 for kind 2, 12 above 2, 15 below 1.
// Frame: 0x10 bytes, no saved register. 8019ED7C calls through a pointer, so a thread
// switch cannot be ruled out (tools/g_call_check.py).
void SetFlagByKind_801AB030(void) {
    uint32_t ref = G_ARG(0), v = G_ARG(1);
    uint32_t sp = enter_frame();
    g_charge(6);
    int32_t kind = (int32_t)g_read32(ref);
    if (kind == 2) {
        g_charge(2);
        g_set_gpr(3, g_read32(ref + 4));
        g_call(FLAG_OBJECT_SET_8019ED7C);
        g_set_gpr(1, sp);
        g_charge(5);
        return;
    }
    g_set_gpr(1, sp);
    if (kind > 2) {
        g_charge(1 + 5);
        return;
    }
    if (kind >= 1) {
        g_charge(1 + 2 + 4 + 5);
        uint32_t at = g_read32(ref + 4);
        g_write32(at, (uint32_t)(int32_t)(int8_t)(uint8_t)v);
        G_RETURN(at);
        return;
    }
    g_charge(1 + 2 + 1 + 5);
}

// 801D1F80 (p) -> GetField10_801D932C (the word at p + 0x1C), that is, the word at
// (the word at p + 0x1C) + 0x10. Caller: 801C5F40 (in 801C56A4). Time: 5 before the call
// and 5 after. Frame: 0x10 bytes, no saved register.
void Field1CField10_801D1F80(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame();
    g_charge(5);
    g_set_gpr(3, g_read32(p + 0x1C));
    g_call(GET_FIELD10_801D932C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 801DC300 (pm): unlocks the mutex whose address is the word at pm (80196B00, which calls
// OSUnlockMutex), unless that word is null. r3 is left as the callee returns, or 0 when
// nothing is called. Callers: 47 `bl` sites in 801A9E40-801D9938. Time: 11 with a null
// word, 12 with the call.
// Frame: 0x10 bytes, no saved register. 80196B00 can switch threads (tools/g_call_check.py).
void UnlockMutexIfSet_801DC300(void) {
    uint32_t pm = G_ARG(0);
    uint32_t sp = enter_frame();
    g_charge(6);
    uint32_t mutex = g_read32(pm);
    if (mutex == 0) {
        g_set_gpr(1, sp);
        g_charge(5);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_set_gpr(3, mutex);
    g_call(UNLOCK_80196B00);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 801DC32C (pm): locks the mutex whose address is the word at pm (80196AB4, which calls
// OSLockMutex), unless that word is null. r3 is left as the callee returns, or 0 when
// nothing is called. Callers: 33 `bl` sites in 801A9E40-801D9938. Time: 11 with a null
// word, 12 with the call.
// Frame: 0x10 bytes, no saved register. 80196AB4 can switch threads (tools/g_call_check.py).
void LockMutexIfSet_801DC32C(void) {
    uint32_t pm = G_ARG(0);
    uint32_t sp = enter_frame();
    g_charge(6);
    uint32_t mutex = g_read32(pm);
    if (mutex == 0) {
        g_set_gpr(1, sp);
        g_charge(5);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_set_gpr(3, mutex);
    g_call(LOCK_80196AB4);
    g_set_gpr(1, sp);
    g_charge(5);
}
