// Round 14 batch e: functions of 80078018-8007D8F8 on matrices and transform records.
// A transform record, as these functions and the native ones they call use it: a kind
// word at +0 (1 to 8 seen in the switches here), a 4x4 matrix of singles from +4 (rows of
// four; the fourth row a translation), more singles at +0x34 and a scale at +0x44 (by
// 8007D8B0 and 80077380, both native). That the kinds mean identity, translation only,
// rotation, a general matrix and so on is a guess from the names of the native callees.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `fdivs` 17, `lmw`/`stmw`
// 11. Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Stack frames: every function builds its original's frame around its calls, on every
// path (the prologue runs on every path, also on one that makes no call): the back chain
// at sp - size, the return address g_lr() at sp + 4, each register the original saves
// written to its slot (f31 with stfd: 8 bytes, high word first), r1 at the frame during
// the calls, each callee-saved register holding during a call what the original has in
// it there, temporaries whose address goes to a callee at the original's address; at
// the end the saved registers are loaded back from their slots and r1 is put back.
// Functions whose r3 is whatever the last callee leaves are declared INT and leave it so.
//
// Floats: every fadds/fsubs/fmuls/fdivs result through g_single, the fused ones with
// g_fmadds; values loaded from memory are widened bit-exactly (single_from_bits).
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_80030788 = 0x80030788,
    CALL_800308B8 = 0x800308B8,
    CALL_80003100 = 0x80003100,     // (to, byte, size): fills memory, by its arguments
    TRANSFORM_INIT_80075648 = 0x80075648,  // Transform_Init_80075648 (native)
    SET_THREE_AND_ONE_80077380 = 0x80077380,  // SetThreeFloatsAndOne (native)
    VEC3_TIMES_MATRIX_80077BE8 = 0x80077BE8,  // Vec3TimesMatrix3x3W1_Safe_80077BE8 (native)
    TRANSPOSED_80077CCC = 0x80077CCC,  // Matrix4x4_Transposed3x3_80077CCC (native)
    NEG_VEC3_80077DF4 = 0x80077DF4,    // Vec4_NegVec3W1 (native)
    NOTHING_8007861C = 0x8007861C,     // Nothing_8007861C (native)
    IDENTITY_ROWS_80078770 = 0x80078770,  // Matrix4x4_SetIdentity3Rows_80078770 (native)
    RECORD84_COPY_800787DC = 0x800787DC,  // Record84_Copy (native)
    CALL_80079EB0 = 0x80079EB0,
    CALL_8007AAB8 = 0x8007AAB8,
    CALL_8007BD00 = 0x8007BD00,
    CALL_8007C5F8 = 0x8007C5F8,
    CALL_8007D2FC = 0x8007D2FC,
    STEP_8007D65C = 0x8007D65C,        // in this batch
    SET_STATE2_8007D8B0 = 0x8007D8B0,  // SetState2AndVec4_8007D8B0 (native)
    GET_FIELD24_8007D8E8 = 0x8007D8E8,  // GetField24_8007D8E8 (native)
    GET_FIELD20_8007D8F0 = 0x8007D8F0,  // GetField20_8007D8F0 (native)
    CLEAR_WORD0_8007DF98 = 0x8007DF98,  // ClearWord0_8007DF98 (native)
    CLEAR_16C_8007E634 = 0x8007E634,    // Clear16CBytes_8007E634 (native)

    ONE_BITS = 0x3F800000,
    SCRATCH_804310CC = 0x804310CC,     // 0x274 bytes cleared before and after 8007D8F8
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

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int r = first; r < 32; r++) g_write32(slot + 4 * (uint32_t)(r - first), g_gpr(r));
}

static void load_regs_from(int first, uint32_t slot) {
    for (int r = first; r < 32; r++) g_set_gpr(r, g_read32(slot + 4 * (uint32_t)(r - first)));
}

// ---------------------------------------------------------------------------------
// Floats

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double single_from_bits(uint32_t bits) {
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

static double load_single(uint32_t addr) { return single_from_bits(g_read32(addr)); }

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

static uint64_t double_bits(double d) {
    uint64_t bits;
    memcpy(&bits, &d, sizeof bits);
    return bits;
}

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// ---------------------------------------------------------------------------------

// One element of 80078018's product: b[i + 4] * c[j + 1] (fmuls), then fused b[i] * c[j]
// plus that, then fused b[i + 8] * c[j + 2] plus that (i, j word indices); read in the
// original's order. The loaded values are left in *f2..*f5 as the original's registers.
static float product_element(uint32_t b, uint32_t c, unsigned i, unsigned j, double *f2,
                             double *f3, double *f4, double *f5) {
    double b1 = load_single(b + 4 * (i + 4));
    double c1 = load_single(c + 4 * (j + 1));
    double b0 = load_single(b + 4 * i);
    float m = g_single(b1 * c1);
    double c0 = load_single(c + 4 * j);
    double b2 = load_single(b + 4 * (i + 8));
    double c2 = load_single(c + 4 * (j + 2));
    float s = g_fmadds((float)b0, (float)c0, m);
    s = g_fmadds((float)b2, (float)c2, s);
    *f2 = c0;
    *f3 = b0;
    *f4 = c2;
    *f5 = b2;
    return s;
}

// 80078018 (a, b, c): a = c x b for 4x4 matrices of singles whose last column is
// (0, 0, 0, 1): for each row r of c (r = 0..3), a's row r, column k = c[r][0] * b[0][k] +
// c[r][1] * b[1][k] + c[r][2] * b[2][k] (k = 0..2; the middle product rounded first, the
// others fused in), plus b[3][k] for the last row; a's fourth column 0, 0, 0, 1. Each
// element is written as soon as it is made, in the original's order (the caller,
// 80077F68, gives a separate output when a is b or c). 8007861C (b) and 8007861C (c)
// first. Float registers left: f0 = 1.0, f1 = a[3][2], f2 = that element before the
// add, f3 = b[0][2], f4 = c[3][2], f5 = b[2][2] (all both halves). r3 = c (as the second
// call leaves it). Frame 0x20: r31 at +0x1C (= c), r30 at +0x18 (= b), r29 at +0x14 (=
// a). Callers: 80077F90, 80077FA4 (in 80077F68). Time: 11, 2, 146.
void Matrix4x4_Multiply_80078018(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, c);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, b);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, a);
    g_charge(11);
    g_set_gpr(3, b);
    g_call_from(NOTHING_8007861C, 0x80078040);
    g_charge(2);
    g_set_gpr(3, c);
    g_call_from(NOTHING_8007861C, 0x80078048);
    g_charge(146);
    double f2 = 0, f3 = 0, f4 = 0, f5 = 0;
    float last = 0;
    for (unsigned r = 0; r < 4; r++) {
        for (unsigned k = 0; k < 3; k++) {
            last = product_element(b, c, k, 4 * r, &f2, &f3, &f4, &f5);
            g_write32(a + 4 * (4 * r + k), float_bits(last));
        }
        if (r < 3) g_write32(a + 4 * (4 * r + 3), 0);
    }
    for (unsigned k = 0; k < 3; k++) {
        f2 = load_single(a + 0x30 + 4 * k);
        last = g_single(f2 + load_single(b + 0x30 + 4 * k));
        g_write32(a + 0x30 + 4 * k, float_bits(last));
    }
    g_write32(a + 0x3C, ONE_BITS);
    g_set_fpr_single(0, 1.0);
    g_set_fpr_single(1, (double)last);
    g_set_fpr_single(2, f2);
    g_set_fpr_single(3, f3);
    g_set_fpr_single(4, f4);
    g_set_fpr_single(5, f5);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 80078C84 (a, b): makes transform a from transform b by b's kind (word +0, signed):
// 1: a copy of b when a is not b (80075648 (a, b)); 2 with a = b: 80077DF4 (a + 0x34,
// b + 0x34); 2 with a not b, 3 and 4: a's kind = 2, 80078770 (a + 4), 80077380 (a +
// 0x44, f1 = 1.0), 80077DF4 (a + 0x34, b + 0x34); 6 and 7: 8007AAB8 (a, b) first and then
// as 5 from a itself; 5: a's kind = 5, 80077CCC (a + 4, b + 4), 80077DF4 (a + 0x34, b +
// 0x34), 80077BE8 (a + 0x34, a + 4, a + 0x34), 80077380 (a + 0x44, 1.0); 8: an error
// report (800308B8 (4, the byte at 805D73D8, 0, 5, -1, 0xFF, 0xFF, 0), 80030788 (0)) and
// then as 1 (with r4 as 80030788 leaves it, not b). Other kinds: nothing. By the
// callees' names an inverse (a guess). Float registers: f1 = 1.0 (both halves) before
// each call of 80077380, then as the callees leave them. r3 = a on the paths with no
// call, else as the last callee leaves it.
// Frame 0x20: r31 at +0x1C, r30 at +0x18, r29 at +0x14, r28 at +0x10 (r28 = a, r29 = b
// (a after 8007AAB8), r30 = a + 4 and r31 = a + 0x34 on the kind 5 path). Callers: 11
// (8004402C to 8016A998).
// Time: 12, then the switch (1: 1 + 2 + 1 + 2; 2: 1 + 2; 3, 4: 1 + 2 + 1; 6, 7: 1 + 2 +
// 1 + 1 + 1; 8: 1 + 2; above 8: 1 + 2 + 1; below 1: 1 + 2 + 1 + 2 + 1) and each path's blocks
// as in the code; 9 at the end.
void Transform_Invert_80078C84(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, b);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, a);
    g_charge(12);
    int32_t kind = (int32_t)g_read32(b);
    enum { NONE, COPY, NEG_ONLY, TRANSLATE, GENERAL, ERROR } path = NONE;
    if (kind == 5) {
        path = GENERAL;
    } else if (kind > 5) {
        g_charge(1 + 2);
        if (kind == 8) {
            path = ERROR;
        } else if (kind > 8) {
            g_charge(1);
        } else {
            g_charge(1 + 1 + 1);
            g_call(CALL_8007AAB8);
            g_charge(1);
            b = a;
            g_set_gpr(29, a);
            path = GENERAL;
        }
    } else {
        g_charge(1 + 2);
        if (kind == 2) {
            g_charge(2);
            path = a == b ? NEG_ONLY : TRANSLATE;
            if (path == NEG_ONLY) g_charge(3);
        } else if (kind > 2) {
            g_charge(1);
            path = TRANSLATE;
        } else {
            g_charge(1 + 2);
            if (kind >= 1) {
                path = COPY;
            } else {
                g_charge(1);
            }
        }
    }
    switch (path) {
    case NONE:
        break;
    case COPY:
        g_charge(2);
        if (a != b) {
            g_charge(1);
            g_call_from(TRANSFORM_INIT_80075648, 0x80078CE8);
            g_charge(1);
        }
        break;
    case NEG_ONLY:
        g_set_gpr(3, a + 0x34);
        g_set_gpr(4, b + 0x34);
        g_call_from(NEG_VEC3_80077DF4, 0x80078D00);
        g_charge(1);
        break;
    case TRANSLATE:
        g_charge(4);
        g_set_gpr(3, a + 4);
        g_write32(a, 2);
        g_call(IDENTITY_ROWS_80078770);
        g_charge(3);
        g_set_fpr_single(1, 1.0);
        g_set_gpr(3, a + 0x44);
        g_call_from(SET_THREE_AND_ONE_80077380, 0x80078D20);
        g_charge(3);
        g_set_gpr(3, a + 0x34);
        g_set_gpr(4, b + 0x34);
        g_call_from(NEG_VEC3_80077DF4, 0x80078D2C);
        g_charge(1);
        break;
    case GENERAL: {
        g_charge(7);
        uint32_t rows = a + 4, move = a + 0x34;
        g_set_gpr(30, rows);
        g_write32(a, 5);
        g_set_gpr(3, rows);
        g_set_gpr(31, move);
        g_set_gpr(4, b + 4);
        g_call(TRANSPOSED_80077CCC);
        g_charge(3);
        g_set_gpr(3, move);
        g_set_gpr(4, b + 0x34);
        g_call_from(NEG_VEC3_80077DF4, 0x80078D60);
        g_charge(4);
        g_set_gpr(3, move);
        g_set_gpr(4, rows);
        g_set_gpr(5, move);
        g_call(VEC3_TIMES_MATRIX_80077BE8);
        g_charge(3);
        g_set_fpr_single(1, 1.0);
        g_set_gpr(3, a + 0x44);
        g_call_from(SET_THREE_AND_ONE_80077380, 0x80078D7C);
        g_charge(1);
        break;
    }
    case ERROR:
        g_charge(9);
        g_set_gpr(4, g_read8(0x805D73D8));
        g_set_gpr(3, 4);
        g_set_gpr(5, 0);
        g_set_gpr(6, 5);
        g_set_gpr(7, 0xFFFFFFFF);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call(CALL_800308B8);
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(CALL_80030788);
        g_charge(2);
        if (a != b) {
            g_charge(2);
            g_set_gpr(3, a);
            g_call_from(TRANSFORM_INIT_80075648, 0x80078DBC);
        }
        break;
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// The shared body of 800798AC and 80079B0C: out = a vector of transform t by its kind
// (signed word +0): 1 to 4: `unit` (x, y, z bits); 5: the three words at t + `at`
// copied; 6, 7: those three singles each times 1 / the single at t + `scale` (fdivs then
// fmuls, the quotient made again for each); 8: an error report (800308B8 (4, the byte at
// 805D73D8, 0, 5, -1, 0xFF, 0xFF, 0), 80030788 (0)) and then `unit`; other kinds:
// nothing. Float registers left: kinds 1-4 and 8: f1 and f0 as `f1`, `f0` (both halves);
// 6, 7: f2 = 1.0, f1 = the last quotient, f0 = the last product; others untouched. r3 = t
// except after the error report (as 80030788 leaves it). Frame 0x10: r31 at +0xC (= out).
// Time: 8, then 1-4: 1 + 2 + 6; 5: 7; 6, 7: 1 + 2 + 1 + 1 + 65; 8: 1 + 2 + 9, 2, 5;
// above 8: 1 + 2 + 1; below 1: 1 + 2 + 1; then 6.
static void vector_of_transform(uint32_t at, uint32_t scale, uint32_t x, uint32_t y,
                                uint32_t z, double f1, double f0) {
    uint32_t t = G_ARG(0), out = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    g_charge(8);
    int32_t kind = (int32_t)g_read32(t);
    bool unit = false;
    if (kind == 5) {
        g_charge(7);
        g_write32(out, g_read32(t + at));
        g_write32(out + 4, g_read32(t + at + 4));
        g_write32(out + 8, g_read32(t + at + 8));
    } else if (kind > 5) {
        g_charge(1 + 2);
        if (kind == 8) {
            g_charge(9);
            g_set_gpr(4, g_read8(0x805D73D8));
            g_set_gpr(3, 4);
            g_set_gpr(5, 0);
            g_set_gpr(6, 5);
            g_set_gpr(7, 0xFFFFFFFF);
            g_set_gpr(8, 0xFF);
            g_set_gpr(9, 0xFF);
            g_set_gpr(10, 0);
            g_call(CALL_800308B8);
            g_charge(2);
            g_set_gpr(3, 0);
            g_call(CALL_80030788);
            g_charge(5);
            unit = true;
        } else if (kind > 8) {
            g_charge(1);
        } else {
            g_charge(1 + 1 + 65);
            double one = 1.0;
            double q = 0, p = 0;
            for (uint32_t i = 0; i < 3; i++) {
                double s = load_single(t + scale);
                double v = load_single(t + at + 4 * i);
                q = g_single(one / s);
                p = g_single(q * v);
                g_write32(out + 4 * i, float_bits((float)p));
            }
            g_set_fpr_single(2, one);
            g_set_fpr_single(1, q);
            g_set_fpr_single(0, p);
        }
    } else {
        g_charge(1 + 2);
        if (kind >= 1) {
            g_charge(6);
            unit = true;
        } else {
            g_charge(1);
        }
    }
    if (unit) {
        g_set_fpr_single(1, f1);
        g_set_fpr_single(0, f0);
        g_write32(out, x);
        g_write32(out + 4, y);
        g_write32(out + 8, z);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 800798AC (t, out): the first row of t's matrix (t + 4), with t's scale (+0x44)
// divided out for kinds 6 and 7, or (1, 0, 0) (`vector_of_transform`). By the offsets
// the transform's x axis (a guess). Float registers left on the unit paths: f1 = 1.0,
// f0 = 0.0. Callers: 8008739C, 800EEBC0, 8010E754, 8010E774, 80130740, 80130CF8.
void Transform_AxisX_800798AC(void) {
    vector_of_transform(4, 0x44, ONE_BITS, 0, 0, 1.0, 0.0);
}

// 80079B0C (t, out): the third row of t's matrix (t + 0x24), with the single at t + 0x4C
// divided out for kinds 6 and 7, or (0, 0, 1) (`vector_of_transform`). By the offsets
// the transform's z axis (a guess). Float registers left on the unit paths: f1 = 0.0,
// f0 = 1.0. Callers: 10 (8007D43C to 80130D10).
void Transform_AxisZ_80079B0C(void) {
    vector_of_transform(0x24, 0x4C, 0, 0, ONE_BITS, 0.0, 1.0);
}

// 8007D65C (a, _, c, _, e, f) -> a: m = 8007D8F0 (c) (the word at c + 0x20, a
// transform); unless bit 0x80 of the half at a + 0x256 is set, the three words at a +
// 0x268 go to frame + 8, 8007D2FC (a, c, e, f, frame + 0x20, frame + 0x14, frame + 8)
// and 80079EB0 (m, frame + 0x20, frame + 0x14, frame + 8); then 8007D8B0 (m, e),
// 800787DC (8007D8E8 (c), m). What a, c and e are is not known (a large record, a record
// with transforms at +0x20 and +0x24, a vector). Frame 0x50: r27-r31 by stmw at +0x3C
// (r27 = a, r28 = c, r29 = e, r30 = f, r31 = m after the first call); the three words at
// frame + 8 and what the callees fill at frame + 0x14 and + 0x20. Caller: 8007D7D4 (in
// 8007D714). Time: 20, 4, [14, 5], 3, 2, 2, 17.
void PlaceStep_8007D65C(void) {
    uint32_t a = G_ARG(0), c = G_ARG(2), e = G_ARG(4), f = G_ARG(5);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_regs_from(27, frame + 0x3C);
    g_set_gpr(28, c);
    g_set_gpr(27, a);
    g_set_gpr(29, e);
    g_set_gpr(30, f);
    g_charge(20);
    g_set_gpr(3, c);
    g_call(GET_FIELD20_8007D8F0);
    g_charge(4);
    uint32_t m = g_gpr(3);
    g_set_gpr(31, m);
    if ((g_read16(a + 0x256) & 0x80) == 0) {
        g_charge(14);
        g_write32(frame + 8, g_read32(a + 0x268));
        g_write32(frame + 0xC, g_read32(a + 0x26C));
        g_write32(frame + 0x10, g_read32(a + 0x270));
        g_set_gpr(3, a);
        g_set_gpr(4, c);
        g_set_gpr(5, e);
        g_set_gpr(6, f);
        g_set_gpr(7, frame + 0x20);
        g_set_gpr(8, frame + 0x14);
        g_set_gpr(9, frame + 8);
        g_call(CALL_8007D2FC);
        g_charge(5);
        g_set_gpr(3, m);
        g_set_gpr(4, frame + 0x20);
        g_set_gpr(5, frame + 0x14);
        g_set_gpr(6, frame + 8);
        g_call(CALL_80079EB0);
    }
    g_charge(3);
    g_set_gpr(3, m);
    g_set_gpr(4, e);
    g_call(SET_STATE2_8007D8B0);
    g_charge(2);
    g_set_gpr(3, c);
    g_call(GET_FIELD24_8007D8E8);
    g_charge(2);
    g_set_gpr(4, m);
    g_call(RECORD84_COPY_800787DC);
    g_charge(17);
    G_RETURN(a);
    load_regs_from(27, frame + 0x3C);
    g_set_gpr(1, sp);
}

// 8007D714 (a, b, c, f1) -> a or 0: 8007BD00 (as called); the three words at c go to
// frame + 8; when 8007C5F8 (frame + 0x2C, a, c, b, frame + 8, frame + 0x20, f1) gives 0,
// 0. Else c's words +0..+8 = frame + 8's, the words at c + 0x10..0x18 go to frame + 0x14,
// and when 8007D65C (a, c, b, frame + 0x2C, frame + 0x20, frame + 0x14) gives 0, 0; else
// c + 0x10..0x18 = frame + 0x14's and a. What a, b and c are is not known (c a pair of
// vectors at +0 and +0x10, by the copies). Float registers: f31 = f1 during the calls
// (its first half: fmr), and f1's first half = that value again before 8007C5F8; f31's
// first half put back from its slot at the end. Frame 0xB0: f31 by stfd at +0xA8, r31 at
// +0xA4 (= c), r30 at +0xA0 (= b), r29 at +0x9C (= a). No direct caller (through a
// pointer). Time: 12, 14, 2, then 2, or 19, 2, then 2 or 7; 9.
void PlaceTry_8007D714(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    double f1 = g_fpr(1);
    uint32_t sp = enter_frame(0xB0), frame = sp - 0xB0;
    double f31 = g_fpr(31);
    uint64_t f31_bits = double_bits(f31);
    g_write32(frame + 0xA8, (uint32_t)(f31_bits >> 32));
    g_write32(frame + 0xAC, (uint32_t)f31_bits);
    g_set_fpr(31, f1);
    save_reg(31, frame + 0xA4);
    g_set_gpr(31, c);
    save_reg(30, frame + 0xA0);
    g_set_gpr(30, b);
    save_reg(29, frame + 0x9C);
    g_set_gpr(29, a);
    g_charge(12);
    g_call(CALL_8007BD00);
    g_charge(14);
    g_write32(frame + 8, g_read32(c));
    g_set_fpr(1, f1);
    g_set_gpr(4, a);
    g_set_gpr(5, c);
    g_set_gpr(6, b);
    g_set_gpr(3, frame + 0x2C);
    g_write32(frame + 0xC, g_read32(c + 4));
    g_set_gpr(7, frame + 8);
    g_set_gpr(8, frame + 0x20);
    g_write32(frame + 0x10, g_read32(c + 8));
    g_call(CALL_8007C5F8);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(2);
        G_RETURN(0);
    } else {
        g_charge(19);
        g_write32(c, g_read32(frame + 8));
        g_write32(c + 4, g_read32(frame + 0xC));
        g_write32(c + 8, g_read32(frame + 0x10));
        g_write32(frame + 0x14, g_read32(c + 0x10));
        g_write32(frame + 0x18, g_read32(c + 0x14));
        g_write32(frame + 0x1C, g_read32(c + 0x18));
        g_set_gpr(3, a);
        g_set_gpr(4, c);
        g_set_gpr(5, b);
        g_set_gpr(6, frame + 0x2C);
        g_set_gpr(7, frame + 0x20);
        g_set_gpr(8, frame + 0x14);
        g_call(STEP_8007D65C);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_charge(2);
            G_RETURN(0);
        } else {
            g_charge(7);
            g_write32(c + 0x10, g_read32(frame + 0x14));
            g_set_gpr(3, a);
            g_write32(c + 0x14, g_read32(frame + 0x18));
            g_write32(c + 0x18, g_read32(frame + 0x1C));
        }
    }
    g_charge(9);
    uint64_t back = ((uint64_t)g_read32(frame + 0xA8) << 32) | g_read32(frame + 0xAC);
    g_set_fpr(31, double_from_bits(back));
    load_reg(31, frame + 0xA4);
    load_reg(30, frame + 0xA0);
    load_reg(29, frame + 0x9C);
    g_set_gpr(1, sp);
}

// 8007D8F8 (p): resets record p: the 0x274 bytes at 804310CC cleared (80003100); +8 =
// 0; +0xC &= 0x4400F; with bit 0x4000 there, the pointer at +0x148 is kept and its 0x16C
// bytes cleared (8007E634); p is cleared, 0x328 bytes when bit 0x4 of +0xC is set, else
// 0x1D4 when bit 0x2 is, else 0x14C; +0xC = the masked flags again and +0x148 = the kept
// pointer (when not 0); +0xC |= 0x80 (stored twice), byte +0x144 = 1; +0x15C = 1.0 when
// bit 0x2 is set; 8007DF98 (p + 0x27C) when bit 0x4 is set; the 0x274 bytes at 804310CC
// cleared again. The three sizes as in 8007DED4 (calls_r11d.c). Float registers: f0 =
// 1.0 (both halves) when bit 0x2 is set. r3 as the last 80003100 leaves it. Frame 0x20:
// r31 at +0x1C (= p), r30 at +0x18 (= the masked flags after the first call), r29 at +0x14
// (= 0, or the kept pointer). Caller: 8007DA38 (in 8007DA2C).
// Time: 13, 10, [3], 3, then 4 + 1, or 2 and 4 + 1 or 4; 3, [1], 9, [2], 3, [2], 5, 8.
void Record_Reset_8007D8F8(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, 0);
    uint32_t kept = 0;
    g_charge(13);
    g_set_gpr(3, SCRATCH_804310CC);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x274);
    g_call_from(CALL_80003100, 0x8007D928);
    g_charge(10);
    g_write32(p + 8, 0);
    g_write32(p + 0xC, g_read32(p + 0xC) & 0x4400F);
    uint32_t flags = g_read32(p + 0xC);
    g_set_gpr(30, flags);
    if (flags & 0x4000) {
        g_charge(3);
        kept = g_read32(p + 0x148);
        g_set_gpr(29, kept);
        g_set_gpr(3, kept);
        g_call(CLEAR_16C_8007E634);
    }
    g_charge(3);
    uint32_t now = g_read32(p + 0xC);
    g_set_gpr(3, p);
    g_set_gpr(4, 0);
    if (now & 0x4) {
        g_charge(4);
        g_set_gpr(5, 0x328);
        g_call_from(CALL_80003100, 0x8007D978);
        g_charge(1);
    } else {
        g_charge(2);
        if (now & 0x2) {
            g_charge(4);
            g_set_gpr(5, 0x1D4);
            g_call_from(CALL_80003100, 0x8007D994);
            g_charge(1);
        } else {
            g_charge(4);
            g_set_gpr(5, 0x14C);
            g_call_from(CALL_80003100, 0x8007D9A8);
        }
    }
    g_charge(3);
    g_write32(p + 0xC, flags);
    if (kept != 0) {
        g_charge(1);
        g_write32(p + 0x148, kept);
    }
    g_charge(9);
    uint32_t marked = g_read32(p + 0xC) | 0x80;
    g_write32(p + 0xC, marked);
    g_write32(p + 0xC, marked);
    g_write8(p + 0x144, 1);
    if (g_read32(p + 0xC) & 0x2) {
        g_charge(2);
        g_set_fpr_single(0, 1.0);
        g_write32(p + 0x15C, ONE_BITS);
    }
    g_charge(3);
    if (g_read32(p + 0xC) & 0x4) {
        g_charge(2);
        g_set_gpr(3, p + 0x27C);
        g_call(CLEAR_WORD0_8007DF98);
    }
    g_charge(5);
    g_set_gpr(3, SCRATCH_804310CC);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x274);
    g_call_from(CALL_80003100, 0x8007DA0C);
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}
