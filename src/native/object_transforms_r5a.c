// Three functions on the two transform records of an object (p + 0x78 and p + 0xCC; the
// layout is described in transform_ops_r4c.c, the translation at +0x34 of a record),
// each called once, from 8007E9D8. Reading p + 0x78 as the previous and p + 0xCC as the
// current transform is the guess of object_transforms_r4c.c, where these belong; it is
// not shown here.
//
// Time: each function's own blocks, as the generated code charges them; the block with a
// call is charged before it and the callee passes its own time. `lmw` counts 11. The
// stack frames are not reproduced, including the four doubles 80089EB0 builds there to
// convert integers to floats (below the caller's stack pointer; nothing reads them after
// the return). The callers do not read r3 after calling 80089EB0 or 80089F9C, which leave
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

// 80088B6C (p) -> 1 if the transforms at p + 0xCC and p + 0x78 differ, else 0:
// Transform_Equal(p + 0xCC, p + 0x78), its low byte tested for 0. Caller: 8007F2C8.
// Time: 7 before the call, 8 after.
void Object_TransformsDiffer_80088B6C(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    g_set_gpr(3, p + 0xCC);
    g_set_gpr(4, p + 0x78);
    g_call(TRANSFORM_EQUAL);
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
void Object_SplitWholeTranslation_80089EB0(void) {
    uint32_t p = G_ARG(0), out = G_ARG(1);
    uint32_t current = p + 0xCC, previous = p + 0x78;
    g_charge(19);
    g_set_gpr(3, current);
    g_call(FIELD_ADDRESS34);
    uint32_t current_translation = g_gpr(3);
    g_charge(4);
    g_set_gpr(3, previous);
    g_call(FIELD_ADDRESS34);
    uint32_t previous_translation = g_gpr(3);
    float whole[3];
    for (uint32_t i = 0; i < 3; i++)
        whole[i] = (float)to_int_toward_zero((double)load_float(previous_translation + 4 * i));
    for (uint32_t i = 0; i < 3; i++)
        store_float(out + 4 * i, whole[i]);
    g_charge(37);
    g_set_gpr(3, current);
    g_set_gpr(4, current_translation);
    g_set_gpr(5, out);
    g_call(TRANSFORM_SET_TRANSLATION_DIFF);
    g_charge(4);
    g_set_gpr(3, previous);
    g_set_gpr(4, previous_translation);
    g_set_gpr(5, out);
    g_call(TRANSFORM_SET_TRANSLATION_DIFF);
    g_charge(16);
}

// 80089F9C (p, v): Transform_AddTranslation(p + 0xCC, v): adds the 3-float vector v to
// the translation of the transform at p + 0xCC. Caller: 8007F29C. Time: 5 before the
// call, 5 after.
void Object_AddTranslation_80089F9C(void) {
    g_charge(5);
    g_set_gpr(3, G_ARG(0) + 0xCC);
    g_call(TRANSFORM_ADD_TRANSLATION);
    g_charge(5);
}
