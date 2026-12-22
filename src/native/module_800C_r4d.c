// Two functions of 800C7000-800C9000: a three-float copy out of an object reached
// through other functions, and a counter read and converted to a float.
//
// Time: each path charges what the generated code charges for its blocks
// (gen/dolrecomp/generated/chunks/); the block with a `bl` is charged before the call,
// and the callee passes its own time.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD_803E8210 = 0x8003CE2C,  // () -> the word at 803E8210 (native)
    GET_FIELD_04 = 0x8003CE24,       // (p) -> the word at p + 4 (native)
    MILLI_BITS_ADDR = 0x805DABBC,    // the single 0.001 (.sdata2, r2-relative)
    MODE = 0x805D8A80,
    PENDING = 0x805D9058,
    LAST_FLOAT = 0x805D90BC,
    PREVIOUS = 0x805D90CC,
    CURRENT = 0x805D90D0,
    COUNTER = 0x803E7C78,  // 803E7C0C + 0x6C
};

static float float_from_bits(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static uint32_t bits_from_float(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

// 800C7FEC (out): calls GetWord803E8210 (8003CE2C; r3 still holds out, as the original
// leaves it) and GetField04 (8003CE24) on its result, then follows the word at +0x24 of
// what that returns and copies its three floats at +0x34, +0x38, +0x3C to out[0..2]
// (each read and stored as 32 bits, one after the other). Leaves that object's address
// in r3; its callers (800C93C8, 800C9418, 800E8734, all direct ones) overwrite r3, so it
// is declared VOID. What the objects are (a current camera or actor and its position?)
// is a guess. Time: 6 before the first call, 1 before the second, 13 after.
// Frame 0x10: the back chain at sp - 0x10, the return address at sp + 4, r31 saved at
// sp - 4 and holding out during the calls.
void CopyVec3From24Of803E8210_800C7FEC(void) {
    uint32_t out = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(6);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, out);
    g_call(GET_WORD_803E8210);
    g_charge(1);
    g_call(GET_FIELD_04);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(13);
    uint32_t object = g_read32(g_gpr(3) + 0x24);
    g_write32(out + 0, g_read32(object + 0x34));
    g_write32(out + 4, g_read32(object + 0x38));
    g_write32(out + 8, g_read32(object + 0x3C));
    g_set_gpr(3, object);
}

// 800C80C0 () -> f1. Reads the counter word at 803E7C78 and returns it, as an unsigned
// integer rounded to single, times 0.001 (one single-precision multiply); the previous
// counter value (805D90D0) moves to 805D90CC and the new one is stored at 805D90D0.
// Three paths, by the word at 805D8A80 and the flag at 805D9058:
//   805D8A80 == 1: as above, and also stores 1 at 805D9058 and the rounded counter as a
//     single at 805D90BC (writes: 805D9058, 805D90CC, 805D90D0, 805D90BC). Time 24.
//   otherwise, 805D9058 == 1: no counter read; clears 805D9058 and returns the single at
//     805D90BC times 0.001. Time 15.
//   otherwise: as the first path without the writes to 805D9058 and 805D90BC. Time 23.
// The conversion goes through a temporary in the original's stack frame (below the
// caller's stack pointer, not reproduced). Called directly from 800C834C, 800C9478,
// 800CD544, 800CD7E8, 800CDA98, 800CE484, 800CFDF8, 800D0000, 800D0588, 800D07B4,
// 800D0C38, 800D3C4C. That the counter is in milliseconds and the result in seconds,
// and what the mode and the flag mean, are guesses.
void CounterTimesMilli_800C80C0(void) {
    float milli = float_from_bits(g_read32(MILLI_BITS_ADDR));
    uint32_t mode = g_read32(MODE);
    if (mode != 1 && g_read32(PENDING) == 1) {
        g_charge(15);
        float last = float_from_bits(g_read32(LAST_FLOAT));
        g_write32(PENDING, 0);
        g_set_fpr_single(1, g_single((double)milli * last));
        return;
    }
    uint32_t previous = g_read32(CURRENT);
    uint32_t counter = g_read32(COUNTER);
    float value = (float)counter;  // the exact double rounded once to single
    if (mode == 1) {
        g_charge(24);
        g_write32(PENDING, 1);
        g_write32(PREVIOUS, previous);
        g_write32(CURRENT, counter);
        g_write32(LAST_FLOAT, bits_from_float(value));
    } else {
        g_charge(23);
        g_write32(PREVIOUS, previous);
        g_write32(CURRENT, counter);
    }
    g_set_fpr_single(1, g_single((double)milli * value));
}
