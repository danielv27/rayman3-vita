// Round 10 batch d: functions of 8006B5B0-80077990 that read, compute or pass floats, all
// of them calling other game functions: a pass-through that keeps f1 across a call, the
// start of a walk over records behind the cursor at 805D8A04, and the inverse of a
// transform.
// What the objects are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; the `mtlr` counts 2, `fdivs` 17. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers). Each
// function builds the original's stack frame around its calls (back chain, return
// address, saved registers in their slots, the callee-saved registers holding during each
// call what the original has in them; docs/NATIVE.md, "The stack frame"); each comment
// says which frame. Float registers are left as the original leaves
// them: those set before a call are set as the original has them at the call, and the
// callee leaves the rest; each function's comment says which.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    RECORD_STACK_TOP_800937D0 = 0x800937D0,
    CALL_8006B224 = 0x8006B224,                    // not native yet
    RECORD_TEST_80071CC4 = 0x80071CC4,             // not native yet
    ROWS3_SCALE_VEC3_W1_80077B1C = 0x80077B1C,
    VEC4_NEG_VEC3_W1_80077DF4 = 0x80077DF4,
    VEC3_TIMES_MATRIX3X3_W1_SAFE_80077BE8 = 0x80077BE8,

    WORD_805D8A08 = 0x805D8A08,   // .sbss, r13 - 0x6578
    CURSOR_805D8A04 = 0x805D8A04, // .sbss, r13 - 0x657C (cursor_step_test.c)
    ZERO_805DA728 = 0x805DA728,   // 0.0
    ONE_805DA778 = 0x805DA778,    // 1.0
    ZERO_805DA77C = 0x805DA77C,   // 0.0
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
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

static double load_single(uint32_t addr) { return widen_single(g_read32(addr)); }

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp, which the epilogue puts back
// in r1.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz rN back from it.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// stfd fN to its slot (8 bytes) / lfd fN back from it (the first half only, as lfd).
static void save_fpr(int n, uint32_t slot) {
    double d = g_fpr(n);
    uint64_t bits;
    memcpy(&bits, &d, sizeof bits);
    g_write32(slot, (uint32_t)(bits >> 32));
    g_write32(slot + 4, (uint32_t)bits);
}
static void load_fpr(int n, uint32_t slot) {
    uint64_t bits = ((uint64_t)g_read32(slot) << 32) | g_read32(slot + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    g_set_fpr(n, d);
}

// stfs of a single-precision result: its bits.
static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// 8006B5B0 (a, b, c, d; f1 = x) -> r3 as 8006B224 leaves it (its callers read it).
// RecordStackTop_800937D0 is called with the registers as they came, then 8006B224 (a, b,
// that result, c, d; f1 = x). The original keeps x in f31 across the first call and
// puts it back in f1 with `fmr`, which sets the first half only: f1's second half is
// what 800937D0 left in it. Float registers afterwards: as 8006B224 leaves them, f31 put
// back. Frame: 0x20 bytes, f31 at +0x18 (8 bytes), r31 at +0x14, r30 at +0x10, r29 at
// +0xC, r28 at +8; during both calls f31 = x (its first half, as fmr), r28 = a, r29 = b,
// r30 = c and r31 = d. Callers: 800941EC, 800943A4 (in 80093EE4), 80094B98 (in
// 80094AB0). Time: 14, call, 7, call, 10.
void CallWithRecordStackTop_8006B5B0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    g_charge(14);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_fpr(31, frame + 0x18);
    double x = g_fpr(1);
    g_set_fpr(31, x);
    save_reg(31, frame + 0x14);
    g_set_gpr(31, d);
    save_reg(30, frame + 0x10);
    g_set_gpr(30, c);
    save_reg(29, frame + 0xC);
    g_set_gpr(29, b);
    save_reg(28, frame + 8);
    g_set_gpr(28, a);
    g_call(RECORD_STACK_TOP_800937D0);
    g_charge(7);
    g_set_fpr(1, g_fpr(31));
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(6, c);
    g_set_gpr(7, d);
    g_call(CALL_8006B224);
    g_charge(10);
    load_fpr(31, frame + 0x18);
    load_reg(31, frame + 0x14);
    load_reg(30, frame + 0x10);
    load_reg(29, frame + 0xC);
    load_reg(28, frame + 8);
    g_set_gpr(1, sp);
}

// 80071C7C (p) -> 0 or r3 as 80071CC4 leaves it. The word at 805D8A08 = p, the single at
// p + 0x2C = 0.0 (the word at 805DA728, copied), and the cursor at 805D8A04 = the word at
// p + 0x1C, in that order; when that word is not 0, 80071CC4 (it) is called and its
// result returned, else 0. So p heads a chain of records walked with the cursor (as
// 80071D48 and 80071DB0), +0x2C a float it resets and +0x1C its first record; a guess.
// Float registers: f0 = 0.0 (both halves) is set before the call; afterwards as the
// callee leaves them, or f0 = 0.0 without the call. Caller: 800712B8 (in 8007122C, the
// only direct one). Frame (on both paths): 0x10 bytes, no saved register. Time: 11 + 6
// for a first record of 0; 11 + 1, call, 1 + 6. 80071CC4 calls through a pointer, so a
// thread switch cannot be ruled out (tools/g_call_check.py).
void CursorStart_80071C7C(void) {
    uint32_t p = G_ARG(0);
    g_charge(11);
    uint32_t sp = enter_frame(0x10);
    uint32_t zero = g_read32(ZERO_805DA728);
    g_set_fpr_single(0, widen_single(zero));
    g_write32(WORD_805D8A08, p);
    g_write32(p + 0x2C, zero);
    uint32_t first = g_read32(p + 0x1C);
    g_write32(CURSOR_805D8A04, first);
    if (first == 0) {
        g_charge(6);
        g_set_gpr(1, sp);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_set_gpr(3, first);
    g_call(RECORD_TEST_80071CC4);
    g_set_gpr(1, sp);
    g_charge(1 + 6);
}

// 80077990 (out, m) -> r3 as Vec3TimesMatrix3x3W1_Safe_80077BE8 leaves it. m is a
// transform: a 3x3 matrix in rows of four singles (+0, +0x10, +0x20; the fourth word of
// each row not read) and a point at +0x30. out becomes its inverse: the nine cofactors
// (each a product less a fused product, as m[A]*m[B] - m[C]*m[D]) are stored transposed
// in out's rows, the determinant is formed from the first column of them and m's first
// row (read back from out, one fused step at a time), and Rows3_ScaleVec3W1_80077B1C
// (out, out; f1 = 1 / determinant) scales them; then the fourth words of out's rows are
// set to 0.0 (+0x2C, +0x1C, +0xC, in that order), Vec4_NegVec3W1_80077DF4 (out + 0x30,
// m + 0x30) negates the point, and Vec3TimesMatrix3x3W1_Safe_80077BE8 (out + 0x30, out,
// out + 0x30) puts it through the new matrix. Reads and writes are made in the
// original's order (out and m could be one object). A determinant of 0 gives an
// infinity, as in the original.
// Float registers at the first call, as the original leaves them (both halves each): f0
// = the last cofactor (out + 0x28), f1 = 1 / determinant, f2 = m + 0x14, f3 = m + 0, f4 =
// m + 4, f5 = m + 4, f6 = the determinant; f0 = 0.0 at the second call; afterwards as the
// callees leave them. Callers: 80075C04 (in 80075BF4), 80075EBC (in 80075EAC), each with
// out and m at +4 of two objects. Frame: 0x10 bytes, r31 at +0xC and r30 at +8; r31 =
// m and r30 = out during the calls. Time: 98, call, 7, call, 4, call, 7.
void Transform_Inverse_80077990(void) {
    uint32_t out = G_ARG(0), m = G_ARG(1);
    g_charge(98);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, m);
    save_reg(30, frame + 8);
    g_set_gpr(30, out);
    double r1, r2, r3, r4, r5, r0;
    float t, c, det;

    // out + 0: m14 * m28 - m18 * m24.
    r1 = load_single(m + 0x18);
    r0 = load_single(m + 0x24);
    r3 = load_single(m + 0x14);
    t = g_single(r1 * r0);
    r2 = load_single(m + 0x28);
    double one = load_single(ONE_805DA778);
    c = g_fmsubs((float)r3, (float)r2, t);
    store_float(out + 0, c);

    // out + 0x10: m18 * m20 - m10 * m28; the determinant starts as m0 * out[0].
    r2 = load_single(m + 0x10);
    r1 = load_single(m + 0x28);
    r3 = load_single(m + 0x18);
    t = g_single(r2 * r1);
    r2 = load_single(m + 0x20);
    r5 = load_single(m + 0);
    r4 = load_single(out + 0);
    c = g_fmsubs((float)r3, (float)r2, t);
    det = g_single(r5 * r4);
    store_float(out + 0x10, c);

    // out + 0x20: m10 * m24 - m14 * m20; determinant + m4 * out[0x10].
    r2 = load_single(m + 0x14);
    r1 = load_single(m + 0x20);
    r3 = load_single(m + 0x10);
    t = g_single(r2 * r1);
    r2 = load_single(m + 0x24);
    r5 = load_single(m + 4);
    r4 = load_single(out + 0x10);
    c = g_fmsubs((float)r3, (float)r2, t);
    det = g_fmadds((float)r5, (float)r4, det);
    store_float(out + 0x20, c);

    // out + 4: m8 * m24 - m4 * m28; determinant + m8 * out[0x20].
    r2 = load_single(m + 4);
    r1 = load_single(m + 0x28);
    r4 = load_single(m + 8);
    t = g_single(r2 * r1);
    r2 = load_single(m + 0x24);
    r3 = load_single(out + 0x20);
    c = g_fmsubs((float)r4, (float)r2, t);
    det = g_fmadds((float)r4, (float)r3, det);
    store_float(out + 4, c);
    float inverse = g_single(one / (double)det);

    // out + 8: m4 * m18 - m8 * m14.
    r2 = load_single(m + 8);
    r0 = load_single(m + 0x14);
    r4 = load_single(m + 4);
    r3 = load_single(m + 0x18);
    t = g_single(r2 * r0);
    store_float(out + 8, g_fmsubs((float)r4, (float)r3, t));

    // out + 0x14: m0 * m28 - m8 * m20.
    r2 = load_single(m + 8);
    r0 = load_single(m + 0x20);
    r3 = load_single(m + 0);
    t = g_single(r2 * r0);
    r2 = load_single(m + 0x28);
    store_float(out + 0x14, g_fmsubs((float)r3, (float)r2, t));

    // out + 0x18: m8 * m10 - m0 * m18.
    r2 = load_single(m + 0);
    r0 = load_single(m + 0x18);
    r3 = load_single(m + 8);
    t = g_single(r2 * r0);
    r2 = load_single(m + 0x10);
    store_float(out + 0x18, g_fmsubs((float)r3, (float)r2, t));

    // out + 0x24: m4 * m20 - m0 * m24.
    r2 = load_single(m + 0);
    r0 = load_single(m + 0x24);
    r3 = load_single(m + 4);
    t = g_single(r2 * r0);
    r2 = load_single(m + 0x20);
    store_float(out + 0x24, g_fmsubs((float)r3, (float)r2, t));

    // out + 0x28: m0 * m14 - m4 * m10.
    r2 = load_single(m + 4);
    r0 = load_single(m + 0x10);
    r3 = load_single(m + 0);
    t = g_single(r2 * r0);
    r2 = load_single(m + 0x14);
    float last = g_fmsubs((float)r3, (float)r2, t);
    store_float(out + 0x28, last);

    g_set_fpr_single(0, last);
    g_set_fpr_single(1, inverse);
    g_set_fpr_single(2, r2);
    g_set_fpr_single(3, r3);
    g_set_fpr_single(4, r4);
    g_set_fpr_single(5, r5);
    g_set_fpr_single(6, det);
    g_set_gpr(3, out);
    g_set_gpr(4, out);
    g_call(ROWS3_SCALE_VEC3_W1_80077B1C);

    g_charge(7);
    uint32_t zero = g_read32(ZERO_805DA77C);
    g_set_fpr_single(0, widen_single(zero));
    g_write32(out + 0x2C, zero);
    g_write32(out + 0x1C, zero);
    g_write32(out + 0x0C, zero);
    g_set_gpr(3, out + 0x30);
    g_set_gpr(4, m + 0x30);
    g_call(VEC4_NEG_VEC3_W1_80077DF4);

    g_charge(4);
    g_set_gpr(3, out + 0x30);
    g_set_gpr(4, out);
    g_set_gpr(5, out + 0x30);
    g_call(VEC3_TIMES_MATRIX3X3_W1_SAFE_80077BE8);
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}
