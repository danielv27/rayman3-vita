// Three functions on the two transform records of an object (p + 0x78 and p + 0xCC; the
// layout is described in transform_ops_r4c.c, the translation at +0x34 of a record),
// each called once, from 8007E9D8. Reading p + 0x78 as the previous and p + 0xCC as the
// current transform is the guess of object_transforms_r4c.c, where these belong; it is
// not shown here.
//
// Time: each function's own blocks, as the generated code charges them; the block with a
// call is charged before it and the callee passes its own time. `lmw` counts 11. Each
// builds the original's stack frame (docs/NATIVE.md, "The stack frame"), described at
// the function, with r1 at the frame during the calls and r1 and the saved registers
// back before the return. The callers do not read r3 after calling 80089EB0 or 80089F9C, which leave
// a callee's scratch r3, so both are VOID.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FIELD_ADDRESS34 = 0x8002CB28,                // (p) -> p + 0x34
    TRANSFORM_ADD_TRANSLATION = 0x80076780,      // (t, v)
    TRANSFORM_EQUAL = 0x800770CC,                // (a, b) -> 1 if equal (a byte)
    TRANSFORM_SET_TRANSLATION_DIFF = 0x800854A4, // (t, a, b): translation = a - b
};

static float load_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// fctiwz: toward zero to a signed word, saturating; a NaN gives 0x80000000.
static int32_t to_int_toward_zero(double x) {
    if (isnan(x) || x <= -2147483649.0)
        return INT32_MIN;
    if (x >= 2147483648.0)
        return INT32_MAX;
    return (int32_t)x;
}

// What fctiwz leaves in the whole float register, as stfd stores it: the word of
// to_int_toward_zero under 0xFFF80000, and bit 32 set for a result of 0 from a negative
// value (as fctiwz_bits in floats_r10f.c).
static uint64_t fctiwz_bits(double x) {
    uint32_t result = (uint32_t)to_int_toward_zero(x);
    return 0xFFF8000000000000ull | result | ((result == 0 && signbit(x)) ? 0x100000000ull : 0);
}

// stfd: the 8 bytes of a float register, high word first.
static void store_double_bits(uint32_t addr, uint64_t bits) {
    g_write32(addr, (uint32_t)(bits >> 32));
    g_write32(addr + 4, (uint32_t)bits);
}

// 80088B6C (p) -> 1 if the transforms at p + 0xCC and p + 0x78 differ, else 0:
// Transform_Equal(p + 0xCC, p + 0x78), its low byte tested for 0. Caller: 8007F2C8.
// Time: 7 before the call, 8 after. Frame 0x10: the back chain and the return address.
void Object_TransformsDiffer_80088B6C(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, p + 0xCC);
    g_set_gpr(4, p + 0x78);
    g_call(TRANSFORM_EQUAL);
    g_set_gpr(1, sp);
    g_charge(8);
    G_RETURN((g_gpr(3) & 0xFF) == 0);
}

// 80089EB0 (p, out): takes the whole part of the translation of the transform at p + 0x78
// off both transforms' translations. The addresses of the two translations come from
// FieldAddress34(p + 0xCC) and FieldAddress34(p + 0x78), in that order; then each of the
// three floats of the second is truncated toward zero to a signed word (fctiwz,
// saturating) and back to a float (exact for |x| below 2^24, rounded to nearest above),
// and the three go to out (out[0], out[1], out[2], all three read before any is
// written). Then Transform_SetTranslationDiff(p + 0xCC, its translation, out) and
// Transform_SetTranslationDiff(p + 0x78, its translation, out). One path. Caller:
// 8007EFF4. Time: 19 before the first call, 4 before the second, 37 before the third, 4
// before the fourth, 16 after.
// Frame 0x50: the back chain, the return address, r27-r31 saved at frame + 0x3C (stmw);
// r31 = p + 0xCC, r30 = p + 0x78 and r27 = out during all four calls, r29 = the first
// translation's address from the second call on, r28 = the second's for the last two.
// Between the second and third calls the conversions' words, in the original's order:
// 0x43300000 at frame + 0x20, the three fctiwz results (8 bytes each) at + 0x18, + 8,
// + 0x10, then the integers with the sign bit flipped at + 0x24, + 0x2C, 0x43300000 at
// + 0x28, the third integer at + 0x34 and 0x43300000 at + 0x30.
void Object_SplitWholeTranslation_80089EB0(void) {
    uint32_t p = G_ARG(0), out = G_ARG(1);
    uint32_t current = p + 0xCC, previous = p + 0x78;
    g_charge(19);
    uint32_t sp = g_gpr(1), frame = sp - 0x50;
    uint32_t saved[5];
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    for (int r = 27; r <= 31; r++) {
        saved[r - 27] = g_gpr(r);
        g_write32(frame + 0x3C + 4 * (uint32_t)(r - 27), saved[r - 27]);
    }
    g_set_gpr(1, frame);
    g_set_gpr(31, current);
    g_set_gpr(30, previous);
    g_set_gpr(27, out);
    g_set_gpr(3, current);
    g_call_from(FIELD_ADDRESS34, 0x80089ED0);
    uint32_t current_translation = g_gpr(3);
    g_charge(4);
    g_set_gpr(29, current_translation);
    g_set_gpr(3, previous);
    g_call_from(FIELD_ADDRESS34, 0x80089EE0);
    uint32_t previous_translation = g_gpr(3);
    g_set_gpr(28, previous_translation);
    float whole[3];
    uint64_t bits[3];
    for (uint32_t i = 0; i < 3; i++) {
        double x = (double)load_float(previous_translation + 4 * i);
        whole[i] = (float)to_int_toward_zero(x);
        bits[i] = fctiwz_bits(x);
    }
    g_write32(frame + 0x20, 0x43300000u);
    store_double_bits(frame + 0x18, bits[0]);
    store_double_bits(frame + 8, bits[1]);
    store_double_bits(frame + 0x10, bits[2]);
    g_write32(frame + 0x24, (uint32_t)bits[0] ^ 0x80000000u);
    g_write32(frame + 0x2C, (uint32_t)bits[1] ^ 0x80000000u);
    g_write32(frame + 0x28, 0x43300000u);
    g_write32(frame + 0x34, (uint32_t)bits[2] ^ 0x80000000u);
    g_write32(frame + 0x30, 0x43300000u);
    for (uint32_t i = 0; i < 3; i++)
        store_float(out + 4 * i, whole[i]);
    g_charge(37);
    g_set_gpr(3, current);
    g_set_gpr(4, current_translation);
    g_set_gpr(5, out);
    g_call_from(TRANSFORM_SET_TRANSLATION_DIFF, 0x80089F74);
    g_charge(4);
    g_set_gpr(3, previous);
    g_set_gpr(4, previous_translation);
    g_set_gpr(5, out);
    g_call_from(TRANSFORM_SET_TRANSLATION_DIFF, 0x80089F84);
    for (int r = 27; r <= 31; r++)
        g_set_gpr(r, saved[r - 27]);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 80089F9C (p, v): Transform_AddTranslation(p + 0xCC, v): adds the 3-float vector v to
// the translation of the transform at p + 0xCC. Caller: 8007F29C. Time: 5 before the
// call, 5 after. Frame 0x10: the back chain and the return address.
void Object_AddTranslation_80089F9C(void) {
    g_charge(5);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, G_ARG(0) + 0xCC);
    g_call(TRANSFORM_ADD_TRANSLATION);
    g_set_gpr(1, sp);
    g_charge(5);
}
