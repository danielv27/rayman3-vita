// Functions of 80069E10-80087B20 that use float registers: two setters of globals from
// constants, the scale per axis of a transform by its kind, three four-float rows
// scaled by one factor, and a scaled vector added to a field.
//
// Floats move through memory as bits; a single loaded and stored again is a 32-bit
// copy. fadds rounds once to single, in the float unit's non-IEEE mode (g_single on the
// value worked out in double).
//
// Every float register a function touches is left as the original leaves it, on every
// path (the differential test compares f1 only, and only for a FLOAT function; code
// that runs later may read the others). Each function's comment says which.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers). Time: each block as the generated code charges it (tools/blocks.py); the
// block with a `bl` is charged before the call, and the callee passes its own time.
// The functions that call others build the original's stack frame around their calls
// (since round 12; docs/NATIVE.md, "The stack frame"): the back chain, the return
// address, the saved registers in their slots and holding the original's values during
// the calls, r1 lowered to the frame.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    VEC4_SCALE_VEC3_W1_80077BB8 = 0x80077BB8,     // native: Vec4_ScaleVec3W1 (out, v, f1)
    OBJECT_SCALED_VEC17C_8008AD10 = 0x8008AD10,  // native: Object_ScaledVec17C_8008AD10 (out, obj, flag, f1)
    FIELD_ADDRESS34_8002CB28 = 0x8002CB28,       // native: FieldAddress34 (p) -> p + 0x34
    FIVE_805DA40C = 0x805DA40C,                  // the single 5.0 (.sdata2, r2 - 0x75D4)
    FIFTY_805DA478 = 0x805DA478,                 // the single 50.0 (.sdata2, r2 - 0x7568)
    SIX_805DA494 = 0x805DA494,                   // the single 6.0 (.sdata2, r2 - 0x754C)
    ONE_805DA7A0 = 0x805DA7A0,                   // the single 1.0 (.sdata2, r2 - 0x7240)
    WORD_805D8848 = 0x805D8848,                  // .sbss, r13 - 0x6738
    WORD_805D8968 = 0x805D8968,                  // .sbss, r13 - 0x6618
    FLOAT_805D7340 = 0x805D7340,                 // .sdata, r13 - 0x7C40
    FLOAT_805D7348 = 0x805D7348,                 // .sdata, r13 - 0x7C38
    FLOAT_805D734C = 0x805D734C,                 // .sdata, r13 - 0x7C34
    FLOAT_805D7350 = 0x805D7350,                 // .sdata, r13 - 0x7C30
};

// What lfs leaves in a register for these 32 bits: the single widened to double
// exactly; a NaN keeps its payload. As load_single in float_fields_r2e.c, from the bits.
static double widen_single(uint32_t bits) {
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

// 80069E10 (): the word at 805D8848 = 5 and the single at 805D7340 = 5.0 (the bits of
// 805DA40C, read first). Caller: 80069F88 (in 80069F14). Float registers: f0 = 5.0
// (both halves), nothing else. Time: 5.
void SetWord805D8848AndFloat5_80069E10(void) {
    g_charge(5);
    uint32_t five = g_read32(FIVE_805DA40C);
    g_write32(WORD_805D8848, 5);
    g_write32(FLOAT_805D7340, five);
    g_set_fpr_single(0, widen_single(five));
}

// 80069EF4 (): the word at 805D8968 = 0, the singles at 805D7348 and 805D734C = 50.0
// and the one at 805D7350 = 6.0 (the bits of 805DA478 and 805DA494, both read first).
// Caller: 800652B0 (in 80065180). Float registers: f1 = 50.0 and f0 = 6.0 (both halves
// each), nothing else. r3 is left as it came; declared FLOAT so that the test compares
// the f1 it leaves. Time: 8.
void InitFloats805D7348_80069EF4(void) {
    g_charge(8);
    uint32_t fifty = g_read32(FIFTY_805DA478);
    uint32_t six = g_read32(SIX_805DA494);
    g_write32(WORD_805D8968, 0);
    g_write32(FLOAT_805D7348, fifty);
    g_write32(FLOAT_805D734C, fifty);
    g_write32(FLOAT_805D7350, six);
    g_set_fpr_single(1, widen_single(fifty));
    g_set_fpr_single(0, widen_single(six));
}

// 80077B1C (out, in, f1 = s): Vec4_ScaleVec3W1 (out + 16 * k, in + 16 * k, s) for
// k = 0, 1, 2: three rows of four floats, each the row of in scaled by s with a fourth
// of 1.0. The first call gets r3, r4 and f1 as they come; f1 is set to s (all of the
// register the original's fmr copies, the first half) before the other two. Float
// registers: f1 as the last call leaves it; f31 is saved and restored by the original,
// so unchanged; nothing else. r3 is left as the last call leaves it; the only caller,
// 80077AD4 (in 80077990), sets r3 anew straight after. A 3x4 matrix scaled, by the
// look of it (a guess). Time: 10 before the first call, 4 before each of the others,
// 8 after.
// Frame 0x20 bytes: f31 saved with stfd at +0x18 (8 bytes), r31 at +0x14, r30 at +0x10;
// during the calls f31 = s (the first half, as fmr sets it), r31 = in, r30 = out.
void Rows3_ScaleVec3W1_80077B1C(void) {
    uint32_t out = G_ARG(0), in = G_ARG(1);
    double s = g_fpr(1);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    g_charge(10);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    double f31 = g_fpr(31);
    uint64_t f31_bits;
    memcpy(&f31_bits, &f31, sizeof f31_bits);
    g_write32(frame + 0x18, (uint32_t)(f31_bits >> 32));
    g_write32(frame + 0x1C, (uint32_t)f31_bits);
    g_set_fpr(31, s);
    g_write32(frame + 0x14, saved31);
    g_set_gpr(31, in);
    g_write32(frame + 0x10, saved30);
    g_set_gpr(30, out);
    g_set_gpr(1, frame);
    g_call(VEC4_SCALE_VEC3_W1_80077BB8);
    for (uint32_t k = 1; k < 3; k++) {
        g_charge(4);
        g_set_fpr(1, s);
        g_set_gpr(3, out + 16 * k);
        g_set_gpr(4, in + 16 * k);
        g_call(VEC4_SCALE_VEC3_W1_80077BB8);
    }
    g_set_fpr(31, f31);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 8007AC80 (t, out): out = the scale per axis of transform t, by its kind (its first
// word, signed): for kinds 1, 2, 5 and 8 the three singles at out = 1.0 (the bits of
// 805DA7A0, read once); for 3, 4, 6 and 7 the three words at t + 0x44 are copied to out,
// each read just before it is written; below 1 and above 8 nothing. +0x44 is the
// triple Vec3_ThroughTransformByKind_8007568C multiplies by for kinds 3 and 4; that it
// is a scale, and that the other kinds have none of their own, is by what is done (and
// a guess). r3 is left as it came. Callers: 8007EC08 (in 8007E9D8), 8010E7B4 (in
// 8010E52C), 80112E88 (in 80112DAC). Float registers: f0 = 1.0 (both halves) for the
// kinds that store 1.0, none for the others.
// Time: 8 for kind 5, 11 for 8, 13 for 1 and 2, 13 for 3 and 4, 15 for 6 and 7, 9 below
// 1, 7 above 8.
void Transform_GetScale_8007AC80(void) {
    uint32_t t = G_ARG(0), out = G_ARG(1);
    int32_t kind = (int32_t)g_read32(t);
    bool ones = false, copy = false;
    if (kind == 5) {
        g_charge(8);
        ones = true;
    } else if (kind > 5) {
        if (kind == 8) {
            g_charge(11);
            ones = true;
        } else if (kind > 8) {
            g_charge(7);
        } else {
            g_charge(15);
            copy = true;
        }
    } else if (kind >= 3) {
        g_charge(13);
        copy = true;
    } else if (kind >= 1) {
        g_charge(13);
        ones = true;
    } else {
        g_charge(9);
    }
    if (ones) {
        uint32_t one = g_read32(ONE_805DA7A0);
        g_write32(out + 0, one);
        g_write32(out + 4, one);
        g_write32(out + 8, one);
        g_set_fpr_single(0, widen_single(one));
    } else if (copy) {
        for (uint32_t k = 0; k < 3; k++)
            g_write32(out + 4 * k, g_read32(t + 0x44 + 4 * k));
    }
}

// 80087B20 (obj, flag, f1 = x) -> obj + 0x100: Object_ScaledVec17C_8008AD10 (temp, obj,
// flag, x as it comes) fills three singles in a temporary of this function's frame;
// then FieldAddress34 (obj + 0xCC) gives target = obj + 0x100, and each of the three
// singles at target gets the temporary's one added (fadds), each read (target first),
// added and stored before the next. The original's frame is built (0x20 bytes: the back
// chain, the return address, r31 saved at +0x1C and = obj during the calls), r1 is at
// it for both calls, and the temporary is at its offset 8, where the original has it.
// r3 is left at target, as the original leaves it. Float registers: f1 = the single
// at target + 8 as read, f0 = the sum stored there (both halves each); the others as
// the first call leaves them. A velocity added to a position, by the look of it (a
// guess). Callers: 8007F090, 8007F1D0 (in 8007E9D8).
// Time: 9 before the first call, 2 before the second, 18 after.
void AddScaledVec17CToField100_80087B20(void) {
    uint32_t obj = G_ARG(0), flag = G_ARG(1);
    uint32_t sp = g_gpr(1);
    uint32_t frame = sp - 0x20, temp = frame + 8;
    uint32_t saved31 = g_gpr(31);
    g_charge(9);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x1C, saved31);
    g_set_gpr(31, obj);
    g_set_gpr(5, flag);
    g_set_gpr(4, obj);
    g_set_gpr(3, temp);
    g_set_gpr(1, frame);
    g_call(OBJECT_SCALED_VEC17C_8008AD10);
    g_charge(2);
    g_set_gpr(3, obj + 0xCC);
    g_call(FIELD_ADDRESS34_8002CB28);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(18);
    uint32_t target = g_gpr(3);
    double value = 0;
    float sum = 0;
    for (uint32_t k = 0; k < 3; k++) {
        value = widen_single(g_read32(target + 4 * k));
        double add = widen_single(g_read32(temp + 4 * k));
        sum = g_single(value + add);
        g_write32(target + 4 * k, float_bits(sum));
    }
    g_set_fpr_single(1, value);
    g_set_fpr_single(0, (double)sum);
}
