// Functions of 8007880C-8007FD54 that move floats between memory, float registers and
// the vector and matrix helpers they call: two that fill a record of 0x54 bytes or more
// (a kind word at +0, a 4x4 or 3x3 transform from +4, a vector at +0x44), and one that
// sets the transforms of an object and clears its speeds (a guess from the zeroed
// triples). What the records are is not known unless a comment says so. Callers named
// are all the direct callers (tools/blocks.py --callers).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each callee gets the argument
// registers the original sets and the others as they stand. A float register the
// original loads (lfs) gets the single in both halves (g_set_fpr_single), at the point
// where the original loads it; no float register is set after the last call except f0
// in 8007FD54. Each builds the original's stack frame around its calls (back chain,
// return address, saved registers in their slots and holding during each call what the
// original has in them).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ZERO_805DA788 = 0x805DA788,  // the single 0.0 (.sdata2, r2 - 0x7258)
    ONE_805DA78C = 0x805DA78C,   // the single 1.0 (r2 - 0x7254)
    ZERO_805DA81C = 0x805DA81C,  // the single 0.0 (r2 - 0x71C4)
    SET_THREE_FLOATS_AND_ONE_80077380 = 0x80077380,
    VEC4_SET_80077B80 = 0x80077B80,
    VEC3_MUL_COMPONENTS_W1_80077DB8 = 0x80077DB8,
    VEC4_FROM_VEC3_W1_800782CC = 0x800782CC,
    VEC4_SET_ZERO_W1_80078428 = 0x80078428,
    RECORD84_COPY_800787DC = 0x800787DC,
    MATRIX3X3_TIMES_TRANSPOSED_80078944 = 0x80078944,
    CALLEE_8007B0BC = 0x8007B0BC,  // (out, f1..f4): a matrix from four floats; not native yet
    CALLEE_8007B248 = 0x8007B248,  // (out, f1..f4); not native yet
    SET_STATE2_AND_VEC4_8007D8B0 = 0x8007D8B0,
    GET_FIELD24_8007D8E8 = 0x8007D8E8,
    CALLEE_80096A54 = 0x80096A54,  // not native yet
};

// stwu r1, -size(r1) and the return address at sp + 4; returns the caller's r1.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz rN from it, as the epilogue does.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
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

// f1 to f4 = the four singles at q, as four lfs.
static void load_f1_to_f4(uint32_t q) {
    g_set_fpr_single(1, load_single(q + 0x0));
    g_set_fpr_single(2, load_single(q + 0x4));
    g_set_fpr_single(3, load_single(q + 0x8));
    g_set_fpr_single(4, load_single(q + 0xC));
}

// 8007880C (rec, v, q): fills rec from a vector v (three singles) and four singles at q
// (a rotation, perhaps a quaternion; a guess from the callees' use). In the original's
// stack frame (0xB0 bytes below the caller's r1; r1 is lowered by it for every call, as
// in the original): s = Vec4_FromVec3W1 (frame + 8, v); m = Callee8007B0BC (frame +
// 0x58, f1..f4 = q[0..3]), three rows of 0x10 bytes; each row times s component-wise
// (Vec3_MulComponentsW1) into frame + 0x18, + 0x28, + 0x38, whose fourth singles are
// then set to 0.0 (the bits of 805DA788, in the order + 0x44, + 0x34, + 0x24; f0 is left
// at that 0.0); Matrix3x3_TimesTransposed (rec + 4, frame + 0x18, frame + 0x58);
// Vec4_SetZeroW1 (rec + 0x34); the word at rec = 8; Vec4_Set (rec + 0x44, f1..f4 = q[0..3]
// read again). So rec holds a kind (8) and a scaled rotation; what the kinds are is not
// known. Callers: 8005DFBC, 8005E180, 8005E41C (in 8005DD88). Time: 11, 6, 4, 4, 4, 8,
// 2 and 8 before the eight calls, 8 at the end. Frame: 0xB0 bytes, r31 at + 0xAC (rec +
// 4 during the calls), r30 at + 0xA8 (q), r29 at + 0xA4 (rec), the temporaries above.
void RecordFromScaleAndRotation_8007880C(void) {
    uint32_t rec = G_ARG(0), q = G_ARG(2);
    uint32_t sp = enter_frame(0xB0), frame = sp - 0xB0;
    save_reg(31, frame + 0xAC);
    save_reg(30, frame + 0xA8);
    save_reg(29, frame + 0xA4);
    g_set_gpr(31, rec + 4);
    g_set_gpr(30, q);
    g_set_gpr(29, rec);
    g_charge(11);
    g_set_gpr(3, frame + 8);
    g_call(VEC4_FROM_VEC3_W1_800782CC);
    g_charge(6);
    load_f1_to_f4(q);
    g_set_gpr(3, frame + 0x58);
    g_call(CALLEE_8007B0BC);
    for (uint32_t row = 0; row < 3; row++) {
        g_charge(4);
        g_set_gpr(3, frame + 0x18 + 0x10 * row);
        g_set_gpr(4, frame + 0x58 + 0x10 * row);
        g_set_gpr(5, frame + 8);
        g_call(VEC3_MUL_COMPONENTS_W1_80077DB8);
    }
    g_charge(8);
    g_set_fpr_single(0, load_single(ZERO_805DA788));
    uint32_t zero = g_read32(ZERO_805DA788);
    g_set_gpr(3, rec + 4);
    g_set_gpr(4, frame + 0x18);
    g_set_gpr(5, frame + 0x58);
    g_write32(frame + 0x44, zero);
    g_write32(frame + 0x34, zero);
    g_write32(frame + 0x24, zero);
    g_call(MATRIX3X3_TIMES_TRANSPOSED_80078944);
    g_charge(2);
    g_set_gpr(3, rec + 4 + 0x30);
    g_call(VEC4_SET_ZERO_W1_80078428);
    g_charge(8);
    g_set_gpr(3, rec + 0x44);
    g_write32(rec, 8);
    load_f1_to_f4(q);
    g_call(VEC4_SET_80077B80);
    load_reg(31, frame + 0xAC);
    load_reg(30, frame + 0xA8);
    load_reg(29, frame + 0xA4);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 800788E4 (rec, q): the word at rec = 5; SetThreeFloatsAndOne (rec + 0x44, f1 = 1.0,
// the single at 805DA78C, loaded before the word is written; r4 = q as it came); then
// Callee8007B248 (rec + 4, f1..f4 = the four singles at q). So kind 5 is a record with a
// rotation from four floats and a unit vector at + 0x44 (a guess, as for 8007880C).
// Callers: 8005DDC4, 8005DDE8, 8005DE10 (in 8005DD88). Time: 12 before the first call,
// 6 before the second, 7. Frame: 0x10 bytes, r31 at + 0xC (q during the calls), r30 at
// + 8 (rec).
void RecordKind5FromRotation_800788E4(void) {
    uint32_t rec = G_ARG(0), q = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(31, q);
    g_set_gpr(30, rec);
    g_charge(12);
    g_set_fpr_single(1, load_single(ONE_805DA78C));
    g_write32(rec, 5);
    g_set_gpr(3, rec + 0x44);
    g_call(SET_THREE_FLOATS_AND_ONE_80077380);
    g_charge(6);
    load_f1_to_f4(q);
    g_set_gpr(3, rec + 4);
    g_call(CALLEE_8007B248);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 8007FD54 (obj, a, b) -> r3 as Callee80096A54 leaves it. When bit 0x80 of the word at
// obj + 0xC is set: SetState2AndVec4_8007D8B0 (GetField24_8007D8E8 (a), b) (r4 = a as
// it came for the first call). Otherwise: t = GetField24 (a); SetState2AndVec4 (obj +
// 0xCC, b) and (obj + 0x78, b); Record84_Copy (t, obj + 0xCC); and when bit 4 of the
// word at obj + 0xC (read again) is set, SetState2AndVec4 (obj + 0x280, b) and (obj +
// 0x2D4, b). Then Callee80096A54 (a), and the singles at obj + 0x3C, 0x40, 0x44, 0x6C,
// 0x70, 0x74 are set to 0.0 (the bits of 805DA81C), and those at obj + 0x1AC, 0x1B0,
// 0x1B4 too when bit 2 of the word at obj + 0xC (read again) is set. f0 is left at that
// 0.0 (both halves). The zeroed triples are speeds, perhaps; a guess. Callers: 80032794
// (in 80032688), 801126F0 (in 80111FBC), 80125CD0 (in 80125BF0), 801276FC (in
// 8012764C), 8012E538, 8012E5F0 (in 8012E300). Time: 20; for bit 0x80 2 and 2 before
// the calls and 1; else 3, 4, 3 and 3 before the four calls, 3, and for bit 4 3 and 3
// before two more; then 2 before the last call, 10, 3 for bit 2, 16. Frame: 0x20
// bytes, r27-r31 at + 0xC (stmw): during the calls r27 = obj, r28 = a, r29 = b, and on
// the path without bit 0x80 r30 = obj + 0xCC and r31 = t from the second call on (the
// caller's r30 and r31 otherwise). Calls of a function the original calls from several
// places name their bl (g_call_from).
void SetTransformsAndClearSpeeds_8007FD54(void) {
    uint32_t obj = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    for (int n = 27; n <= 31; n++)
        save_reg(n, frame + 0xC + 4 * (uint32_t)(n - 27));
    g_set_gpr(27, obj);
    g_set_gpr(28, a);
    g_set_gpr(29, b);
    g_charge(20);
    if ((g_read32(obj + 0xC) & 0x80) != 0) {
        g_charge(2);
        g_set_gpr(3, a);
        g_call(GET_FIELD24_8007D8E8);
        g_charge(2);
        g_set_gpr(4, b);
        g_call(SET_STATE2_AND_VEC4_8007D8B0);
        g_charge(1);
    } else {
        g_charge(3);
        g_set_gpr(3, a);
        g_set_gpr(30, obj + 0xCC);
        g_call_from(GET_FIELD24_8007D8E8, 0x8007FD98);
        g_charge(4);
        uint32_t t = g_gpr(3);
        g_set_gpr(31, t);
        g_set_gpr(3, obj + 0xCC);
        g_set_gpr(4, b);
        g_call_from(SET_STATE2_AND_VEC4_8007D8B0, 0x8007FDA8);
        g_charge(3);
        g_set_gpr(4, b);
        g_set_gpr(3, obj + 0x78);
        g_call_from(SET_STATE2_AND_VEC4_8007D8B0, 0x8007FDB4);
        g_charge(3);
        g_set_gpr(3, t);
        g_set_gpr(4, obj + 0xCC);
        g_call(RECORD84_COPY_800787DC);
        g_charge(3);
        if ((g_read32(obj + 0xC) & 4) != 0) {
            g_charge(3);
            g_set_gpr(4, b);
            g_set_gpr(3, obj + 0x280);
            g_call_from(SET_STATE2_AND_VEC4_8007D8B0, 0x8007FDD8);
            g_charge(3);
            g_set_gpr(4, b);
            g_set_gpr(3, obj + 0x2D4);
            g_call_from(SET_STATE2_AND_VEC4_8007D8B0, 0x8007FDE4);
        }
    }
    g_charge(2);
    g_set_gpr(3, a);
    g_call(CALLEE_80096A54);
    for (int n = 27; n <= 31; n++)
        load_reg(n, frame + 0xC + 4 * (uint32_t)(n - 27));
    g_set_gpr(1, sp);
    g_charge(10);
    g_set_fpr_single(0, load_single(ZERO_805DA81C));
    uint32_t zero = g_read32(ZERO_805DA81C);
    static const uint16_t first[6] = {0x3C, 0x40, 0x44, 0x6C, 0x70, 0x74};
    for (int i = 0; i < 6; i++)
        g_write32(obj + first[i], zero);
    if ((g_read32(obj + 0xC) & 2) != 0) {
        g_charge(3);
        g_write32(obj + 0x1AC, zero);
        g_write32(obj + 0x1B0, zero);
        g_write32(obj + 0x1B4, zero);
    }
    g_charge(16);
}
