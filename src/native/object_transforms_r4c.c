// Functions of 80074800-80089E00 that set or move the 84-byte transform records
// (transform_ops_r4c.c describes them) of an object, and two accessors of a table of
// 252-byte records. They belong with transform_ops_r4c.c and state_stacks.c.
//
// Time: each function charges its own blocks as the generated code does
// (gen/dolrecomp/generated/chunks/); the block with a `bl` is charged before the call,
// and the callee passes its own time.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    RECORD252_TABLE = 0x8042F620,         // 252-byte (0xFC) records, indexed by a byte
    RECORD252_SIZE = 0xFC,
    FIELD_ADDRESS34 = 0x8002CB28,         // FieldAddress34: (p) -> p + 0x34
    SET_STATE2_AND_VEC4 = 0x8007D8B0,     // (t, v): type 1 -> 2; translation = v, 1.0
    RECORD84_COPY = 0x800787DC,           // Record84_Copy: (to, from), 84 bytes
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

// stfs of a register: picks the single's bits out of the double, without rounding. As
// store_single_bits in float_matrix_vector.c.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

static uint32_t record252(uint32_t index) { return RECORD252_TABLE + (index & 0xFF) * RECORD252_SIZE; }

// 800748E8 (index, words, h1, h2, w, f1, f2, f3): fills fields of the 252-byte record
// number index (its low byte) of the table at 8042F620: +0x2D8..+0x2E0 the three words
// at words (two read before the first write, the third after the second), +0x2E4 and
// +0x2E6 the low halves of h1 and h2, +0x2E8..+0x2F0 f1-f3 stored as singles, +0x2F4 w.
// What the record and the fields are is not known; the three words may be a 3-float
// vector. Its one direct caller (8012BBB4) does not read r3 afterwards. No call; 20.
void Record252_SetFields_800748E8(void) {
    g_charge(20);
    uint32_t rec = record252(G_ARG(0)), words = G_ARG(1);
    uint32_t w0 = g_read32(words), w1 = g_read32(words + 4);
    g_write32(rec + 0x2D8, w0);
    g_write32(rec + 0x2DC, w1);
    g_write32(rec + 0x2E0, g_read32(words + 8));
    g_write16(rec + 0x2E4, (uint16_t)G_ARG(2));
    g_write16(rec + 0x2E6, (uint16_t)G_ARG(3));
    g_write32(rec + 0x2E8, store_single_bits(g_fpr(1)));
    g_write32(rec + 0x2EC, store_single_bits(g_fpr(2)));
    g_write32(rec + 0x2F0, store_single_bits(g_fpr(3)));
    g_write32(rec + 0x2F4, G_ARG(4));
}

// 80074A1C (index) -> f1: the single at +0x2E8 of the 252-byte record number index (its
// low byte) of the table at 8042F620 (the first float 800748E8 sets). No call; 9.
void Record252_GetFloat2E8_80074A1C(void) {
    g_charge(9);
    g_set_fpr_single(1, load_single(record252(G_ARG(0)) + 0x2E8));
}

// Sets transform t's translation to a op b through SetState2AndVec4 (8007D8B0), the
// three floats computed into a temporary in this function's stack frame (r1 - 0x20 + 8,
// as the original has it), whose address the callee gets in r4. 17 before the call, 5
// after. Frame 0x20: the back chain at sp - 0x20, the return address at sp + 4, the
// temporary at frame + 8.
static void set_translation(bool subtract) {
    uint32_t a = G_ARG(1), b = G_ARG(2);
    g_charge(17);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, temp = frame + 8;
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    for (uint32_t i = 0; i < 3; i++) {
        float x = load_float(a + 4 * i), y = load_float(b + 4 * i);
        store_float(temp + 4 * i, g_single(subtract ? (double)x - y : (double)x + y));
    }
    g_set_gpr(4, temp);
    g_set_gpr(1, frame);
    g_call(SET_STATE2_AND_VEC4);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800854A4 (t, a, b): transform t's translation = a - b (3 floats); a type-1 t becomes
// type 2 (SetState2AndVec4).
void Transform_SetTranslationDiff_800854A4(void) { set_translation(true); }

// 800854F8 (t, a, b): transform t's translation = a + b (3 floats); a type-1 t becomes
// type 2 (SetState2AndVec4).
void Transform_SetTranslationSum_800854F8(void) { set_translation(false); }

// 80087BBC (p): adds the three floats at p + 0x6C to the translation of the transform
// record at p + 0xCC, whose address (p + 0x100) it gets from FieldAddress34(p + 0xCC);
// that address is left in r3, as the original leaves it. What p is (an object; the
// floats at +0x6C a speed?) is a guess. Direct callers: 8007F190, 8007F1A4. Time: 7
// before the call, 18 after. Frame 0x10: the back chain at sp - 0x10, the return
// address at sp + 4, r31 saved at sp - 4 and holding p during the call.
void Object_AddVec6CToTranslation_80087BBC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(7);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    g_set_gpr(3, p + 0xCC);
    g_call(FIELD_ADDRESS34);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(18);
    uint32_t q = g_gpr(3);
    for (uint32_t i = 0; i < 3; i++)
        store_float(q + 4 * i, g_single((double)load_float(q + 4 * i) + load_float(p + 0x6C + 4 * i)));
}

// 80089DF8 (p): when bit 0x4 of the word at p + 0xC is set, first keeps copies of the
// two transform records at p + 0x78 and p + 0xCC in p + 0x2D4 and p + 0x280
// (Record84_Copy); then, always, copies the record at p + 0xCC over the one at p + 0x78.
// Reading p + 0x78 as the previous and p + 0xCC as the current transform of an object
// is a guess. Time: 12, then 3 before each call, 8 after the last.
// Frame 0x20: the back chain at sp - 0x20, the return address at sp + 4, r31, r30, r29
// saved at frame + 0x1C, + 0x18, + 0x14 and holding p + 0xCC, p + 0x78 and p during the
// calls. The three calls of Record84_Copy are named by their sites (g_call_from).
void Object_CopyTransforms_80089DF8(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_charge(12);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x1C, saved31);
    g_write32(frame + 0x18, saved30);
    g_write32(frame + 0x14, saved29);
    g_set_gpr(1, frame);
    g_set_gpr(29, p);
    g_set_gpr(31, p + 0xCC);
    g_set_gpr(30, p + 0x78);
    if (g_read32(p + 0xC) & 4) {
        g_charge(3);
        g_set_gpr(4, p + 0x78);
        g_set_gpr(3, p + 0x2D4);
        g_call_from(RECORD84_COPY, 0x80089E30);
        g_charge(3);
        g_set_gpr(4, p + 0xCC);
        g_set_gpr(3, p + 0x280);
        g_call_from(RECORD84_COPY, 0x80089E3C);
    }
    g_charge(3);
    g_set_gpr(3, p + 0x78);
    g_set_gpr(4, p + 0xCC);
    g_call_from(RECORD84_COPY, 0x80089E48);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    g_charge(8);
}
