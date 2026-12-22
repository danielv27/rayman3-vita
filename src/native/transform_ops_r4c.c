// Helpers for the 84-byte transform records and the 4x4 float matrices of
// 80075600-8007E200: applying, comparing and moving transforms, and a few matrix and
// vector operations. They belong with matrix_helpers_r3b.c, vec4_float_ops.c and
// float_matrix_vector.c.
//
// A transform record (84 bytes, the size Record84_Copy moves; Transform_Init_80075648
// sets one up): a type word at +0, a 4x4 matrix at +4 (16 floats, four to a 16-byte row;
// its fourth row, at +0x34, is what 80076780 and 8007D8B0 treat as the translation),
// and four floats at +0x44 (set to 1.0 by Transform_Init; used as a per-axis scale by
// 8007579C). The code below shows how the types are told apart: 1 needs no comparison
// (two type-1 transforms are always equal) and becomes 2 when a translation is set; 2
// compares the translation only; 3 and 4 the scale and the translation; 5 to 8 the
// whole matrix; below 1 and from 9 up, nothing is done. Reading 1 as identity, 2 as
// translation only, 3-4 as scaled and 5-8 as general is a guess from those paths.
//
// Time: each function charges its own blocks as the generated code does
// (gen/dolrecomp/generated/chunks/); the block with a `bl` is charged before the call,
// and the callee passes its own time.
//
// Arithmetic follows the reference: fmuls/fadds/fdivs round once to single (C float
// arithmetic on singles); fmadds is one rounding (fmaf); fnmadds is its negation. Every
// second factor of a multiply here is a single, so its 25-bit rounding changes nothing.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ONE_BITS = 0x3F800000,
    ZERO_BITS = 0x00000000,
    VEC3_TIMES_MATRIX3X3_SAFE = 0x800778A8,  // (out, matrix, v), safe for v == out
    COPY_FOUR_WORDS = 0x80077B94,            // (dst, src)
    VEC4_SCALE_VEC3_W1 = 0x80077BB8,         // (out, v, f1): out = f1 * v[0..2], 1.0
    VEC4_TIMES_MATRIX4X4 = 0x80077E84,       // (out, matrix, v)
    VEC4_FROM_VEC3_W1 = 0x800782CC,          // (out, v): out = v[0..2], 1.0
    MATRIX4X4_EQUAL = 0x80078498,            // (a, b) -> 1 if all 16 floats equal
};

// The original's stack frame (docs/NATIVE.md, "The stack frame"), written on every path
// as its prologue is: the back chain at sp - size, the return address at sp + 4, the
// registers first..31 saved at frame + at upwards. r1 is lowered to the frame only
// around the calls (lower_frame), and r1 and the saved registers are put back by
// close_frame.
typedef struct {
    uint32_t sp;        // the caller's r1
    uint32_t frame;     // sp - size
    int first;          // first saved register (r14-r31), 32 when none
    uint32_t saved[18]; // their values on entry
} Frame;

static void open_frame(Frame *f, uint32_t size, int first, uint32_t at) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->first = first;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int r = first; r < 32; r++) {
        f->saved[r - first] = g_gpr(r);
        g_write32(f->frame + at + 4 * (uint32_t)(r - first), f->saved[r - first]);
    }
}

static void lower_frame(const Frame *f) { g_set_gpr(1, f->frame); }

static void close_frame(const Frame *f) {
    for (int r = f->first; r < 32; r++) g_set_gpr(r, f->saved[r - f->first]);
    g_set_gpr(1, f->sp);
}

static float load_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

// lfs: the single at addr widened to double exactly, a NaN keeping its payload (as
// load_single in float_fields_r2e.c).
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF)
        return (double)load_float(addr);
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// 8007579C (out, t, v): applies transform t to the 3-float vector v without its
// translation, into out. By t's type: 1-2, out = v (three words copied, nothing done
// when out == v); 3-4, out[i] = v[i] * scale[i] (t + 0x44); 5-8, the 3x3 part of t's
// matrix through Vec3TimesMatrix3x3_Safe(out, t + 4, v); any other type, nothing.
// Time: type below 1, 16; 1-2, 17 when out == v and 24 otherwise; 3-4, 26; 9 and up,
// 13; 5-8, 11 before the call and 5 after. Frame 0x10 on every path (the back chain and
// the return address), r1 at it during the call.
void Transform_LinearTimesVec3_8007579C(void) {
    uint32_t out = G_ARG(0), t = G_ARG(1), v = G_ARG(2);
    Frame f;
    open_frame(&f, 0x10, 32, 0);
    int32_t type = (int32_t)g_read32(t);
    if (type >= 5) {
        if (type >= 9) {
            g_charge(13);
            close_frame(&f);
            return;
        }
        g_charge(11);
        g_set_gpr(4, t + 4);
        lower_frame(&f);
        g_call(VEC3_TIMES_MATRIX3X3_SAFE);
        close_frame(&f);
        g_charge(5);
    } else if (type >= 3) {
        g_charge(26);
        for (uint32_t i = 0; i < 3; i++)
            store_float(out + 4 * i, g_single((double)load_float(v + 4 * i) * load_float(t + 0x44 + 4 * i)));
    } else if (type >= 1) {
        if (out == v) {
            g_charge(17);
            close_frame(&f);
            return;
        }
        g_charge(24);
        for (uint32_t i = 0; i < 3; i++)
            g_write32(out + 4 * i, g_read32(v + 4 * i));
    } else {
        g_charge(16);
    }
    close_frame(&f);
}

// 80076780 (t, v): adds the 3-float vector v to t's translation (t + 0x34). A type-1
// transform becomes type 2 and its translation is set to v with Vec4_FromVec3W1
// (t + 0x34, v) instead (which also writes 1.0 at t + 0x40). Types below 1 and from 9
// up are left alone. Time: type 1, 11 before the call and 6 after; 2-8, 28; below 1,
// 13; 9 and up, 15. Frame 0x10 on every path (the back chain and the return address),
// r1 at it during the call.
void Transform_AddTranslation_80076780(void) {
    uint32_t t = G_ARG(0), v = G_ARG(1);
    Frame f;
    open_frame(&f, 0x10, 32, 0);
    int32_t type = (int32_t)g_read32(t);
    if (type == 1) {
        g_charge(11);
        g_set_gpr(5, t);  // the original keeps t in r5 across the call
        g_set_gpr(3, t + 0x34);
        g_write32(t, 2);
        lower_frame(&f);
        g_call(VEC4_FROM_VEC3_W1);
        close_frame(&f);
        g_charge(6);
    } else if (type < 1) {
        g_charge(13);
    } else if (type >= 9) {
        g_charge(15);
    } else {
        g_charge(28);
        for (uint32_t i = 0; i < 3; i++) {
            uint32_t at = t + 0x34 + 4 * i;
            store_float(at, g_single((double)load_float(at) + load_float(v + 4 * i)));
        }
    }
}

// Compares three floats at a + offset and b + offset (as floats: -0.0 equals 0.0, a NaN
// equals nothing) and returns how many compared equal before the first difference
// (3 if none).
static unsigned equal_floats(uint32_t a, uint32_t b, uint32_t offset) {
    unsigned k = 0;
    while (k < 3 && load_float(a + offset + 4 * k) == load_float(b + offset + 4 * k))
        k++;
    return k;
}

// Time of a three-float comparison block: 5 for the first pair, 4 for each further one,
// 1 more when all three are equal.
static unsigned equal_floats_time(unsigned k) { return k == 3 ? 14 : 5 + 4 * k; }

// 800770CC (a, b) -> 1 if transforms a and b are equal, else 0 (a byte). Different
// types are unequal. Of one type: 1, equal; 2, the translations (+0x34) compare equal
// as floats; 3-4, the scales (+0x44) and then the translations; 5-8, the matrices
// (Matrix4x4_Equal(a + 4, b + 4)); below 1 or from 9 up, unequal. Time: types differ,
// 14; type 1 or below 1, 19; 9 and up, 18; type 2, 9 + c + 7 where c is the time of the
// translation comparison (5, 9, 13 for a difference at the first, second, third float,
// 14 when all equal); 3-4, 15 + c + 2, then 7 when the scales differ and c' + 7 when
// they do not (c' for the translations); 5-8, 17 before the call and 7 after.
// Frame 0x10 on every path (the back chain and the return address), r1 at it during the
// call.
void Transform_Equal_800770CC(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    Frame f;
    open_frame(&f, 0x10, 32, 0);
    int32_t type = (int32_t)g_read32(a);
    if (type != (int32_t)g_read32(b)) {
        g_charge(14);
        G_RETURN(0);
        return;
    }
    if (type >= 5 && type < 9) {
        g_charge(17);
        g_set_gpr(3, a + 4);
        g_set_gpr(4, b + 4);
        lower_frame(&f);
        g_call(MATRIX4X4_EQUAL);
        close_frame(&f);
        g_charge(7);
        G_RETURN(g_gpr(3) & 0xFF);
        return;
    }
    if (type == 1 || type < 1 || type >= 9) {
        g_charge(type >= 9 ? 18 : 19);
        G_RETURN(type == 1);
        return;
    }
    unsigned charge = 9;
    if (type != 2) {  // 3 or 4: the scales first
        unsigned k = equal_floats(a, b, 0x44);
        charge = 15 + equal_floats_time(k) + 2;
        if (k != 3) {
            g_charge(charge + 7);
            G_RETURN(0);
            return;
        }
    }
    unsigned k = equal_floats(a, b, 0x34);
    g_charge(charge + equal_floats_time(k) + 7);
    G_RETURN(k == 3);
}

// 80077E24 (out, matrix, v): Vec4TimesMatrix4x4(out, matrix, v), made safe for
// v == out: then v's four words are first copied (CopyFourWords) to a temporary in this
// function's stack frame (r1 - 0x20 + 8, as the original has it) and the multiply reads
// that. Only the same address counts, not a partial overlap. Time: equal 12 before the
// copy, 4 before the multiply, 8 after; otherwise 10 and 7.
// Frame 0x20 on both paths: the back chain, the return address, r31 at frame + 0x1C and
// r30 at + 0x18 holding matrix and out during the calls; the temporary at frame + 8. The
// multiply is called from two sites, named (g_call_from).
void Vec4TimesMatrix4x4_Safe_80077E24(void) {
    uint32_t out = G_ARG(0), matrix = G_ARG(1), v = G_ARG(2);
    Frame f;
    open_frame(&f, 0x20, 30, 0x18);
    g_set_gpr(31, matrix);
    g_set_gpr(30, out);
    lower_frame(&f);
    if (v == out) {
        g_charge(12);
        uint32_t temp = f.frame + 8;
        g_set_gpr(4, v);
        g_set_gpr(3, temp);
        g_call(COPY_FOUR_WORDS);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(4, matrix);
        g_set_gpr(5, temp);
        g_call_from(VEC4_TIMES_MATRIX4X4, 0x80077E60);
        close_frame(&f);
        g_charge(8);
    } else {
        g_charge(10);
        g_call_from(VEC4_TIMES_MATRIX4X4, 0x80077E68);
        close_frame(&f);
        g_charge(7);
    }
}

// 80078428 (v): v = (0.0, 0.0, 0.0, 1.0), in address order. No call; 7.
void Vec4_SetZeroW1_80078428(void) {
    g_charge(7);
    uint32_t v = G_ARG(0);
    g_write32(v + 0x0, ZERO_BITS);
    g_write32(v + 0x4, ZERO_BITS);
    g_write32(v + 0x8, ZERO_BITS);
    g_write32(v + 0xC, ONE_BITS);
}

// 80078620 (out, s, m): out's first three 16-byte rows are m's rows scaled by s[0],
// s[1], s[2] (Vec4_ScaleVec3W1(out + 16r, m + 16r, s[r]), which writes 1.0 as fourth
// float), out's fourth row is m's (CopyFourWords), and then the fourth floats of rows 2,
// 1 and 0, in that order, are set to 0.0. s[r] is read just before its call. Time: 12,
// 4, 4 and 3 before the calls, 12 after.
// Frame 0x20: the back chain, the return address, r31, r30, r29 at frame + 0x1C, + 0x18,
// + 0x14 holding m, s and out during the calls. The three calls of Vec4_ScaleVec3W1 are
// named by their sites (g_call_from).
void Matrix4x4_ScaleRows3_80078620(void) {
    uint32_t out = G_ARG(0), s = G_ARG(1), m = G_ARG(2);
    static const uint32_t scale_site[3] = {0x8007864C, 0x8007865C, 0x8007866C};
    Frame f;
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, m);
    g_set_gpr(30, s);
    g_set_gpr(29, out);
    lower_frame(&f);
    for (uint32_t r = 0; r < 3; r++) {
        g_charge(r == 0 ? 12 : 4);
        g_set_fpr_single(1, load_single(s + 4 * r));
        g_set_gpr(3, out + 0x10 * r);
        g_set_gpr(4, m + 0x10 * r);
        g_call_from(VEC4_SCALE_VEC3_W1, scale_site[r]);
    }
    g_charge(3);
    g_set_gpr(3, out + 0x30);
    g_set_gpr(4, m + 0x30);
    g_call(COPY_FOUR_WORDS);
    close_frame(&f);
    g_charge(12);
    g_write32(out + 0x2C, ZERO_BITS);
    g_write32(out + 0x1C, ZERO_BITS);
    g_write32(out + 0x0C, ZERO_BITS);
}

// 80078944 (out, a, b): out[r][c] = b[r][0] * a[c][0] + b[r][1] * a[c][1] +
// b[r][2] * a[c][2] for r, c = 0..2, x[r] being the r-th 16-byte row: the 3x3 part of
// b times the transpose of a's. Each sum is the [1] product rounded to single, then a
// fused multiply-add of the [0] terms, then one of the [2] terms. Stored row by row as
// computed (inputs read again for each, so out may overlap them); then the fourth
// floats of rows 2, 1 and 0 are set to 0.0 and the last float (+0x3C) to 1.0. The first
// three floats of the fourth row are not written. No call; 97.
void Matrix3x3_TimesTransposed_80078944(void) {
    g_charge(97);
    uint32_t out = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    for (uint32_t r = 0; r < 3; r++) {
        for (uint32_t c = 0; c < 3; c++) {
            uint32_t ac = a + 0x10 * c, br = b + 0x10 * r;
            float sum = g_single((double)load_float(ac + 4) * load_float(br + 4));
            sum = fmaf(load_float(ac + 0), load_float(br + 0), sum);
            sum = fmaf(load_float(ac + 8), load_float(br + 8), sum);
            store_float(out + 0x10 * r + 4 * c, sum);
        }
    }
    g_write32(out + 0x2C, ZERO_BITS);
    g_write32(out + 0x1C, ZERO_BITS);
    g_write32(out + 0x0C, ZERO_BITS);
    g_write32(out + 0x3C, ONE_BITS);
}

// 8007E04C (out, p, n, d): moves the point p along the direction d onto the plane
// through the origin with normal n: out = p + d * (-(p . n) / (d . n)). When d and n are
// the same address, d . n is taken as 1.0 without computing it (a unit normal, assumed).
// When d . n is 0.0 (or -0.0), nothing is written. Otherwise p is first copied to out
// (three words, read again; skipped when out == p) and out[i] += k * d[i] with k the
// quotient above. The dot products are the [1] product, then fused multiply-adds of
// [0] and [2]; -(p . n) is a fused multiply-add negated after its rounding (fnmadds).
// d is read before anything is written. The original also keeps k * d in its stack frame (below the
// caller's stack pointer, read by nobody after the return; not reproduced). No call.
// Time: 3, then 1 when d == n or 10 otherwise, then 3; then 2 when d . n is zero, or
// 43, 6 more when out != p, 12 and 2.
void Vec3_ProjectOntoPlaneAlong_8007E04C(void) {
    uint32_t out = G_ARG(0), p = G_ARG(1), n = G_ARG(2), d = G_ARG(3);
    unsigned charge = 3;
    float den;
    if (d == n) {
        charge += 1;
        den = 1.0f;
    } else {
        charge += 10;
        den = g_single((double)load_float(d + 4) * load_float(n + 4));
        den = fmaf(load_float(d + 0), load_float(n + 0), den);
        den = fmaf(load_float(d + 8), load_float(n + 8), den);
    }
    charge += 3;
    if (den == 0.0f) {
        g_charge(charge + 2);
        return;
    }
    charge += 43;
    float num = g_single((double)load_float(p + 4) * load_float(n + 4));
    num = fmaf(load_float(p + 0), load_float(n + 0), num);
    // Negated after its rounding, as fnmadds does. Kept apart (volatile) because a
    // compiler turns -fmaf(a, b, c) into one fused (-a * b) - c, which differs in the
    // sign of an exact zero: p . n = +0.0 must give -0.0 here (seen in the scripted run).
    volatile float dot = fmaf(load_float(p + 8), load_float(n + 8), num);
    num = -dot;
    float k = g_single((double)num / den);
    float step[3];
    for (uint32_t i = 0; i < 3; i++)
        step[i] = g_single((double)k * load_float(d + 4 * i));
    if (out != p) {
        charge += 6;
        for (uint32_t i = 0; i < 3; i++)
            g_write32(out + 4 * i, g_read32(p + 4 * i));
    }
    g_charge(charge + 12 + 2);
    for (uint32_t i = 0; i < 3; i++)
        store_float(out + 4 * i, g_single((double)load_float(out + 4 * i) + step[i]));
}
