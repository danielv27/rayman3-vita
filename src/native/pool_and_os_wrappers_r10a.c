// Functions of 8000F9F4-80010E80: a wrapper of a native byte test, a swap of the word at
// 805D6F80, a pool of 12-byte slots (set up and taken from), a counter whose last release
// signals a semaphore, two tests of which thread is running, and a signal of one fixed
// semaphore. What the pool's slots and the two threads are for is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged before
// it, and the callee passes its own time. A function that calls another builds the
// original's stack frame (0x10 bytes: back chain and return address; written on every
// path, as the prologue runs on every path), r1 lowered to it during the call. A call of
// OSSignalSemaphore can switch threads, and the switch saves r1 in the thread's record
// (803D0DB8 + 4 in the recorded runs), so it must be the original's.
// Callers named are every direct `bl` site (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

enum {
    BIG_STRUCT_BYTE0_IS2_800358EC = 0x800358EC,  // native: () -> 0/1
    OS_SIGNAL_SEMAPHORE_800C43FC = 0x800C43FC,   // (semaphore)
    OS_GET_CURRENT_THREAD_800C464C = 0x800C464C, // () -> the word at 800000E4
    SWAP_WORD_805D6F80 = 0x805D6F80,             // .sdata, r13 - 0x8000
    POOL_BASE_805D8450 = 0x805D8450,             // .sbss, r13 - 0x6B30
    POOL_COUNT_805D8454 = 0x805D8454,            // .sbss, r13 - 0x6B2C
    POOL_END_805D8458 = 0x805D8458,              // .sbss, r13 - 0x6B28
    POOL_LIMIT_805D845C = 0x805D845C,            // .sbss, r13 - 0x6B24
    THREAD_803D0DB8 = 0x803D0DB8,
    THREAD_803D10D0 = 0x803D10D0,
    SEMAPHORE_803D140C = 0x803D140C,
};

// stwu r1, -0x10(r1) and the return address at sp + 4; returns the caller's r1.
static uint32_t enter_frame16(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    return sp;
}

// 8000F9F4 () -> BigStructByte0_Is2_800358EC () as it comes. Caller: 8000FA9C (in the
// main loop at 8000FA58). Time: 4 before the call, 5 after. Frame: 0x10 bytes.
void BigStructByte0Is2Wrapper_8000F9F4(void) {
    uint32_t sp = enter_frame16();
    g_charge(4);
    g_call(BIG_STRUCT_BYTE0_IS2_800358EC);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8001099C (value) -> the word at 805D6F80, which is then set to value. Callers:
// 8000FF78, 8001FED4, 8001FF74. Time: 8.
void SwapWord805D6F80_8001099C(void) {
    g_charge(8);
    uint32_t old = g_read32(SWAP_WORD_805D6F80);
    g_write32(SWAP_WORD_805D6F80, G_ARG(0));
    G_RETURN(old);
}

// 800109BC (base, limit, count) -> end: sets up a pool of count 12-byte slots at base.
// The base and count go to 805D8450 and 805D8454; each slot i gets -1 in its first word
// (free) and 0 in the words at +8 and +4, base and count being read again from the
// globals for every slot. Then 805D845C = limit rounded down to 32 bytes, 805D6F80 = -1,
// and 805D8458 = end, the end of the slots (base, read again, + count * 12) rounded up to
// 32 bytes, which is returned. The slots seem to describe blocks carved out of the memory
// between end and limit (see 80010A48); that is a reading of the two functions, not
// known. Callers: 8000FF54, 8001FEB4, 8001FF54. Time: 11, 3 for the first test, 11 for
// each slot (the loop's test is not charged again), 14.
void PoolInit_800109BC(void) {
    uint32_t base = G_ARG(0), limit = G_ARG(1), count = G_ARG(2);
    g_charge(11);
    uint32_t slots_size = count * 12;
    g_write32(POOL_BASE_805D8450, base);
    g_write32(POOL_COUNT_805D8454, count);
    g_charge(3);
    for (int32_t i = 0; i < (int32_t)g_read32(POOL_COUNT_805D8454); i++) {
        g_charge(11);
        uint32_t slot = g_read32(POOL_BASE_805D8450) + (uint32_t)i * 12;
        g_write32(slot, 0xFFFFFFFFu);
        g_write32(slot + 8, 0);
        g_write32(slot + 4, 0);
    }
    g_charge(14);
    uint32_t end = g_read32(POOL_BASE_805D8450) + slots_size;
    g_write32(POOL_LIMIT_805D845C, limit & ~0x1Fu);
    g_write32(SWAP_WORD_805D6F80, 0xFFFFFFFFu);
    end = (end + 0x1F) & ~0x1Fu;
    g_write32(POOL_END_805D8458, end);
    G_RETURN(end);
}

// 80010A48 (start, end) -> the index of the slot taken, or -1: start is rounded up and
// end down to 32 bytes; the first slot of the pool of 800109BC whose first word is
// negative (signed: free) gets end - start in its first word, start in its second and 0
// in its third, and the block at start gets 0, 0 and the slot's first word (read again)
// in its first three words. No free slot: -1, nothing written. The count is read again
// for every test. Callers: 8000FF74, 8001FED0, 8001FF70. Time: 9, 3 for the first test;
// for each slot looked at, 8, then for a used one 1 and 3 (the next test), for the free
// one 14; 1 when none is free; 5.
void PoolTakeSlot_80010A48(void) {
    uint32_t end = G_ARG(1) & ~0x1Fu;
    uint32_t start = (G_ARG(0) + 0x1F) & ~0x1Fu;
    g_charge(9);
    g_charge(3);
    for (int32_t i = 0; i < (int32_t)g_read32(POOL_COUNT_805D8454); i++) {
        g_charge(8);
        uint32_t slot = g_read32(POOL_BASE_805D8450) + (uint32_t)i * 12;
        if ((int32_t)g_read32(slot) < 0) {
            g_charge(14);
            g_write32(slot, end - start);
            g_write32(start, 0);
            g_write32(start + 4, 0);
            g_write32(start + 8, g_read32(slot));
            g_write32(slot + 4, start);
            g_write32(slot + 8, 0);
            g_charge(5);
            G_RETURN((uint32_t)i);
            return;
        }
        g_charge(1);
        g_charge(3);
    }
    g_charge(1);
    g_charge(5);
    G_RETURN(0xFFFFFFFFu);
}

// 80010BC0 (p): the word at p + 8 is decremented; when it was 0 before, the word at p + 4
// is set to 0 and OSSignalSemaphore (the word at p) is called, r1 being the original's
// frame for the call (above). r3 is left at p, or as the call leaves it. A count of
// holders with a semaphore to wake the next is a guess from the shape. Callers: 80010D64,
// 8006DEC8, 8008B680, 8008B698, 8008B6E8, 8008B878, 8008B8BC, 8008B930, 8008BA4C,
// 8008BBC4. Time: 8; then 4 before the call; 5. Frame: 0x10 bytes, on both paths.
// OSSignalSemaphore can switch threads (tools/g_call_check.py).
void CountDownSignal_80010BC0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame16();
    g_charge(8);
    uint32_t count = g_read32(p + 8);
    g_set_gpr(4, count);
    g_write32(p + 8, count - 1);
    if (count == 0) {
        g_charge(4);
        g_write32(p + 4, 0);
        g_set_gpr(3, g_read32(p));
        g_call(OS_SIGNAL_SEMAPHORE_800C43FC);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80010C98 () -> 1 when OSGetCurrentThread () is the thread at 803D10D0, else 0.
// Callers: 800713A8, 80196930. Time: 4 before the call, 10 after. Frame: 0x10 bytes.
void IsThread803D10D0_80010C98(void) {
    uint32_t sp = enter_frame16();
    g_charge(4);
    g_call(OS_GET_CURRENT_THREAD_800C464C);
    g_set_gpr(1, sp);
    g_charge(10);
    G_RETURN(g_gpr(3) == THREAD_803D10D0 ? 1 : 0);
}

// 80010CCC () -> 1 when OSGetCurrentThread () is the thread at 803D0DB8, else 0.
// Callers: 8006D75C, 8006D7A0, 8006D7EC, 8006D834, 8006DC1C, 8006DC60, 8006DDBC,
// 801968B0. Time: 4 before the call, 10 after. Frame: 0x10 bytes.
void IsThread803D0DB8_80010CCC(void) {
    uint32_t sp = enter_frame16();
    g_charge(4);
    g_call(OS_GET_CURRENT_THREAD_800C464C);
    g_set_gpr(1, sp);
    g_charge(10);
    G_RETURN(g_gpr(3) == THREAD_803D0DB8 ? 1 : 0);
}

// 80010E80 () -> OSSignalSemaphore (803D140C) as it comes, r1 being the original's frame
// for the call (above). Callers: 80035D58 and 80035E34, both in the frame function
// 80035BD4. Time: 6 before the call, 5 after. Frame: 0x10 bytes. OSSignalSemaphore can
// switch threads (tools/g_call_check.py).
void SignalSemaphore803D140C_80010E80(void) {
    uint32_t sp = enter_frame16();
    g_charge(6);
    g_set_gpr(3, SEMAPHORE_803D140C);
    g_call(OS_SIGNAL_SEMAPHORE_800C43FC);
    g_set_gpr(1, sp);
    g_charge(5);
}
