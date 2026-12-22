// Helpers for the 4x4 float matrices and 4-float vectors of 80075600-8007D900: setting
// up, copying in and out of 3x3 and 4x4 layouts, comparing, and multiplying, most of them
// by calling the small helpers already native (float_matrix_vector.c, vec4.c,
// vec4_float_ops.c, float_ops_r2b.c, word_copy.c, field_accessors_8006.c). They belong
// with those files.
//
// The matrices are 16 floats, four to a 16-byte row. Whether rows or columns in the
// engine's own terms, and what the structures around them (80075648, 8007D8B0) are, is
// not established.
//
// Time: each function charges its own blocks as the generated code does
// (gen/dolrecomp/generated/chunks/); the block with a `bl` is charged before the call,
// and the callee passes its own time.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ONE_BITS = 0x3F800000,
    ZERO_BITS = 0x00000000,
    COPY_THREE_WORDS = 0x8006BC00,
    SET_THREE_FLOATS_AND_ONE = 0x80077380,
    SET_IDENTITY_4X4 = 0x80077398,
    VEC3_TIMES_MATRIX3X3 = 0x800778F4,
    VEC4_SET = 0x80077B80,
    COPY_FOUR_WORDS = 0x80077B94,
    VEC3_TIMES_MATRIX3X3_W1 = 0x80077C48,
    MATRIX4X4_COPY_TRANSPOSED3X3 = 0x80077D00,
    MATRIX3X4_TRANSPOSE3X3 = 0x80077D84,
    VEC4_FROM_VEC3_W1 = 0x800782CC,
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

// The original's stack frame (docs/NATIVE.md, "The stack frame"), as enter_frame,
// save_reg and load_reg in calls_r11d.c. The prologue's stwu and saved return address:
// the back chain at sp - size, g_lr() at sp + 4, r1 lowered to the frame. Returns the
// caller's sp.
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

// 80075648 (p): stores the word 1 at p, sets the 4x4 matrix at p + 4 to identity
// (SetIdentity4x4) and the four floats at p + 0x44 to 1.0 (SetThreeFloatsAndOne with
// f1 = 1.0). What the structure is (a transform with a flag, a matrix and a scale?) is a
// guess. Time: 9 before the first call, 3 before the second, 6 after.
// Frame 0x10 bytes: the back chain, the return address, r31 saved at +0xC; r31 = p
// during the calls.
void Transform_Init_80075648(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(9);
    g_write32(p, 1);
    g_set_gpr(3, p + 4);
    g_call(SET_IDENTITY_4X4);
    g_charge(3);
    g_set_fpr_single(1, 1.0);
    g_set_gpr(3, p + 0x44);
    g_call(SET_THREE_FLOATS_AND_ONE);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 800778A8 (out, matrix, v): Vec3TimesMatrix3x3(out, matrix, v), made safe for v == out:
// then v's three words are first copied to a temporary in this function's stack frame
// (r1 - 0x20 + 8, as the original has it) and the call reads that. Only the same address
// counts, not a partial overlap. Time: equal 13 before the call and 6 after; otherwise
// 6 and 5.
// Frame 0x20 bytes (on both paths): the back chain and the return address, no saved
// register; the temporary at +8..+0x10.
void Vec3TimesMatrix3x3_Safe_800778A8(void) {
    uint32_t out = G_ARG(0), v = G_ARG(2);
    if (v == out) {
        g_charge(13);
        uint32_t sp = g_gpr(1), frame = sp - 0x20, temp = frame + 8;
        g_write32(frame, sp);
        g_write32(sp + 4, g_lr());
        for (uint32_t i = 0; i < 3; i++)
            g_write32(temp + 4 * i, g_read32(v + 4 * i));
        g_set_gpr(5, temp);
        g_set_gpr(1, frame);  // the callee's own stack, if any, goes below the temporary
        g_call_from(VEC3_TIMES_MATRIX3X3, 0x800778D8u);
        g_set_gpr(1, sp);
        g_charge(6);
    } else {
        g_charge(6);
        uint32_t sp = enter_frame(0x20);
        g_call_from(VEC3_TIMES_MATRIX3X3, 0x800778E0u);
        g_set_gpr(1, sp);
        g_charge(5);
    }
}

// 80077BE8 (out, matrix, v): Vec3TimesMatrix3x3W1(out, matrix, v), made safe for
// v == out: then v's four words are first copied (CopyFourWords) to a temporary in this
// function's stack frame (r1 - 0x20 + 8) and the multiply reads that. Time: equal 12
// before the copy, 4 before the multiply, 8 after; otherwise 10 and 7.
// Frame 0x20 bytes (on both paths): the back chain, the return address, r31 saved at
// +0x1C and r30 at +0x18 (r31 = matrix, r30 = out during the calls); the temporary at
// +8.
void Vec3TimesMatrix3x3W1_Safe_80077BE8(void) {
    uint32_t out = G_ARG(0), matrix = G_ARG(1), v = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_write32(frame + 0x1C, saved31);
    g_set_gpr(31, matrix);
    g_write32(frame + 0x18, saved30);
    g_set_gpr(30, out);
    if (v == out) {
        g_charge(12);
        uint32_t temp = frame + 8;
        g_set_gpr(1, frame);
        g_set_gpr(4, v);
        g_set_gpr(3, temp);
        g_call(COPY_FOUR_WORDS);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, matrix);
        g_set_gpr(5, temp);
        g_call_from(VEC3_TIMES_MATRIX3X3_W1, 0x80077C24u);
        g_set_gpr(31, saved31);
        g_set_gpr(30, saved30);
        g_set_gpr(1, sp);
        g_charge(8);
    } else {
        g_charge(10);
        g_set_gpr(1, frame);
        g_call_from(VEC3_TIMES_MATRIX3X3_W1, 0x80077C2Cu);
        g_set_gpr(31, saved31);
        g_set_gpr(30, saved30);
        g_set_gpr(1, sp);
        g_charge(7);
    }
}

// 80077CCC (out, matrix): out = matrix with its upper-left 3x3 transposed. When out and
// matrix are the same address it transposes in place (Matrix3x4_Transpose3x3);
// otherwise it copies (Matrix4x4_CopyTransposed3x3). Time: in place 7 before the call
// and 6 after; otherwise 6 and 5.
// Frame 0x10 bytes (on both paths): the back chain and the return address, no saved
// register.
void Matrix4x4_Transposed3x3_80077CCC(void) {
    uint32_t out = G_ARG(0), matrix = G_ARG(1);
    uint32_t sp = enter_frame(0x10);
    if (out == matrix) {
        g_charge(7);
        g_set_gpr(3, matrix);
        g_call(MATRIX3X4_TRANSPOSE3X3);
        g_set_gpr(1, sp);
        g_charge(6);
    } else {
        g_charge(6);
        g_call(MATRIX4X4_COPY_TRANSPOSED3X3);
        g_set_gpr(1, sp);
        g_charge(5);
    }
}

// 80077E84 (out, matrix, v): out[i] = (matrix[0][i] * v[0] + matrix[1][i] * v[1]) +
// (matrix[2][i] * v[2] + matrix[3][i] * v[3]) for i = 0..3, matrix[r] being the r-th
// 16-byte row. Each half is a product rounded to single and a fused multiply-add on it;
// the halves are added with one more rounding. Each out[i] is stored before the next is
// computed and v is read again for each, so out may overlap the inputs. No call; 57.
void Vec4TimesMatrix4x4_80077E84(void) {
    g_charge(57);
    uint32_t out = G_ARG(0), m = G_ARG(1), v = G_ARG(2);
    for (uint32_t i = 0; i < 4; i++) {
        float a = g_single((double)load_float(m + 0x10 + 4 * i) * load_float(v + 4));
        float b = g_single((double)load_float(m + 0x30 + 4 * i) * load_float(v + 0xC));
        a = fmaf(load_float(m + 4 * i), load_float(v + 0), a);
        b = fmaf(load_float(m + 0x20 + 4 * i), load_float(v + 8), b);
        store_float(out + 4 * i, g_single((double)a + b));
    }
}

// 8007839C (out, m3): builds the 4x4 matrix out from the 3x3 matrix m3 (three rows of
// three floats, 12 bytes apart): row r of out is m3's row r with 1.0 as fourth float
// (Vec4_FromVec3W1, r = 0..2), and the fourth row is 0, 0, 0, 1. Time: 8, 3 and 3 before
// the calls, 13 after.
// Frame 0x10 bytes: the back chain, the return address, r31 saved at +0xC and r30 at +8
// (r31 = m3, r30 = out during the calls).
void Matrix4x4_From3x3_8007839C(void) {
    uint32_t out = G_ARG(0), m3 = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, m3);
    save_reg(30, frame + 8);
    g_set_gpr(30, out);
    g_charge(8);
    g_call_from(VEC4_FROM_VEC3_W1, 0x800783B8u);
    g_charge(3);
    g_set_gpr(3, out + 0x10);
    g_set_gpr(4, m3 + 0xC);
    g_call_from(VEC4_FROM_VEC3_W1, 0x800783C4u);
    g_charge(3);
    g_set_gpr(3, out + 0x20);
    g_set_gpr(4, m3 + 0x18);
    g_call_from(VEC4_FROM_VEC3_W1, 0x800783D0u);
    g_charge(13);
    g_write32(out + 0x30, ZERO_BITS);
    g_write32(out + 0x34, ZERO_BITS);
    g_write32(out + 0x38, ZERO_BITS);
    g_write32(out + 0x3C, ONE_BITS);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80078498 (a, b) -> 1 if the 16 floats at a and b all compare equal (as floats: -0.0
// equals 0.0, a NaN equals nothing), else 0. Stops at the first pair that differs.
// No call. Time: 5 for the first comparison, 4 for each further one, then 2 to return
// (and 1 more when all 16 are equal): 7 + 4k for a difference at pair k (0-based), 68.
void Matrix4x4_Equal_80078498(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    unsigned charge = 1;  // li r0, 0
    for (uint32_t i = 0; i < 16; i++) {
        charge += 4;
        if (load_float(a + 4 * i) != load_float(b + 4 * i)) {
            g_charge(charge + 2);
            G_RETURN(0);
            return;
        }
    }
    g_charge(charge + 1 + 2);
    G_RETURN(1);
}

// 800785CC (m3, m4): the reverse of 8007839C's first part: copies the first three
// floats of each of the first three 16-byte rows of the 4x4 matrix m4 into the 3x3
// matrix m3 (rows 12 bytes apart), with CopyThreeWords(m3 + 12r, m4 + 16r).
// Time: 8, 3 and 3 before the calls, 7 after.
// Frame 0x10 bytes: the back chain, the return address, r31 saved at +0xC and r30 at +8
// (r31 = m4, r30 = m3 during the calls).
void Matrix3x3_From4x4_800785CC(void) {
    uint32_t m3 = G_ARG(0), m4 = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, m4);
    save_reg(30, frame + 8);
    g_set_gpr(30, m3);
    g_charge(8);
    g_call_from(COPY_THREE_WORDS, 0x800785E8u);
    g_charge(3);
    g_set_gpr(3, m3 + 0xC);
    g_set_gpr(4, m4 + 0x10);
    g_call_from(COPY_THREE_WORDS, 0x800785F4u);
    g_charge(3);
    g_set_gpr(3, m3 + 0x18);
    g_set_gpr(4, m4 + 0x20);
    g_call_from(COPY_THREE_WORDS, 0x80078600u);
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80078770 (m): sets the first three 16-byte rows of m to (1,0,0,0), (0,1,0,0) and
// (0,0,1,0) with Vec4_Set; the fourth row is left alone. Time: 10, 6 and 6 before the
// calls, 6 after.
// Frame 0x10 bytes: the back chain, the return address, r31 saved at +0xC; r31 = m
// during the calls.
void Matrix4x4_SetIdentity3Rows_80078770(void) {
    static const uint32_t sites[3] = {0x80078794u, 0x800787ACu, 0x800787C4u};
    uint32_t m = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, m);
    for (uint32_t r = 0; r < 3; r++) {
        g_charge(r == 0 ? 10 : 6);
        for (int i = 0; i < 4; i++)
            g_set_fpr_single(1 + i, (uint32_t)i == r ? 1.0 : 0.0);
        g_set_gpr(3, m + 0x10 * r);
        g_call_from(VEC4_SET, sites[r]);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8007D8B0 (p, v): if the word at p is 1 it becomes 2; then Vec4_FromVec3W1(p + 0x34, v)
// (v is passed on in r4 as it came). What the states 1 and 2 mean is not known. Time:
// 10 before the call when the word was 1, 8 otherwise; 5 after.
// Frame 0x10 bytes: the back chain and the return address, no saved register.
void SetState2AndVec4_8007D8B0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10);
    if ((int32_t)g_read32(p) == 1) {
        g_charge(10);
        g_write32(p, 2);
    } else {
        g_charge(8);
    }
    g_set_gpr(3, p + 0x34);
    g_call(VEC4_FROM_VEC3_W1);
    g_set_gpr(1, sp);
    g_charge(5);
}
