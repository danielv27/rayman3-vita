// Round 11 batch f: functions of 800F30CC-80134448 that call other game functions.
// What the records and their fields are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block with a
// call is charged before it, the callee passes its own time; `mtlr` and `mulli` count 2
// more than one instruction each, `lmw`/`stmw` 11. Callers named are every direct `bl`
// site in the binary (tools/blocks.py --callers); "no direct caller" means the function
// is reached through a pointer.
//
// Stack frames (since round 11): each function builds the original's frame around its
// calls: the back chain at sp - size, the return address (g_lr()) at sp + 4, every
// register the original saves in its slot, r1 at the frame during the calls, and r14-r31
// holding during each call what the original has in them; r1 and those registers are put
// back before returning. Temporaries whose address goes to a callee are at the
// original's addresses in the frame. Each function's comment gives its frame.
//
// r3: every function here is declared INT and leaves r3 as the original leaves it (a
// callee's result where nothing after the call sets it).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    MEMSET_80003100 = 0x80003100,       // (to, byte, size): a fill, not native
    MEMCPY_800031EC = 0x800031EC,       // (to, from, size): a copy, not native
    CALL_8002C568 = 0x8002C568,         // (p, 0, 0, &half, &half), not native
    CALL_8002D968 = 0x8002D968,         // (p, &vec, index), not native
    FIRST_ROW_ENTRY_8002DAD4 = 0x8002DAD4,  // FirstRowEntry_GetVec3AndFloat (native)
    COPY_DEFAULTS_ONCE_80048C84 = 0x80048C84,  // CopyDefaultsOnce (native)
    CALL_80048D18 = 0x80048D18,         // (record), not native
    COPY_VECS_80048F10 = 0x80048F10,    // CopyVecs158_164_170 (native)
    CALL_8004967C = 0x8004967C,         // (word), not native
    GET_BYTE41_80049EFC = 0x80049EFC,   // GetByte41 (native)
    CLEAR_BYTE_8005E9B4 = 0x8005E9B4,   // ClearByte805D8779 (native)
    GET_BYTE_8005E9C8 = 0x8005E9C8,     // GetByte805D877A (native)
    GET_WORD4_8006C4CC = 0x8006C4CC,    // GetWord4 (native)
    CALL_80079644 = 0x80079644,         // (a, &vec, v, &vec), not native
    CALL_800799B8 = 0x800799B8,         // (a, out), not native
    CALL_8007B31C = 0x8007B31C,         // (a, b, c) -> f1, not native
    CALL_8007B4F8 = 0x8007B4F8,         // (a, b, c) -> f1, not native
    GET_FIELD24_8007D8E8 = 0x8007D8E8,  // GetField24 (native)
    CALL_800960CC = 0x800960CC,         // (a, &vec, b) -> a byte, not native
    FIELD20_GET_80097394 = 0x80097394,  // Field20_Get (native)
    GET_WORD94_800F05C8 = 0x800F05C8,   // GetWord94 (native)
    RECORD8C_FIRST_800F05D0 = 0x800F05D0,  // Record8C_FirstWord (native)
    CALL_800F3194 = 0x800F3194,         // (p, p + 0x2C) -> a byte, not native
    CALL_800F3424 = 0x800F3424,         // (p), not native
    CALL_800F383C = 0x800F383C,         // StepRecord_800F383C below
    CALL_800FFFCC = 0x800FFFCC,         // (a, b, c), not native
    CALL_801014D8 = 0x801014D8,         // (r3-r7, f1, f2), not native
    CALL_80102E60 = 0x80102E60,         // (p), not native
    READ_WORD4_801033C4 = 0x801033C4,   // ReadWord4 (native)
    READ_WORD0_801033CC = 0x801033CC,   // ReadWord0 (native)
    GET_WORD4_WORD0_801033D4 = 0x801033D4,  // GetWord4Word0 (native)
    GET_WORD10_801033F8 = 0x801033F8,   // GetWord10 (native)
    HANDLER_TABLE_B_80106B20 = 0x80106B20,  // HandlerTableB_Byte4 (native)
    TABLE_8022A248_80106B74 = 0x80106B74,   // Table8022A248_Byte4 (native)
    TABLE_WORD_80106BD0 = 0x80106BD0,   // TableWord (native)
    PENDING_SET_8011C90C = 0x8011C90C,  // Pending805D9258_Set (native)
    PENDING_TAKE_8011C920 = 0x8011C920, // Pending805D9258_Take (native)
    CALL_80133B20 = 0x80133B20,         // SetSlot_80133B20 below
    CALL_8013421C = 0x8013421C,         // (to, word, count), not native
    CALL_80134110 = 0x80134110,         // CopyEntries_80134110 below
    CALL_801343B4 = 0x801343B4,         // ReleasePair_801343B4 below
    CALL_80134958 = 0x80134958,         // (word, byte) -> a size, not native
    SET_BYTE_80135EC8 = 0x80135EC8,     // SetByte805D92A0 (native)
    CALL_801375B4 = 0x801375B4,         // (word), not native
    CALL_801375EC = 0x801375EC,         // (a, b, c) -> a byte, not native

    RECORD_804E7F48 = 0x804E7F48,       // a 0x7C-byte record (.bss)
    TABLE_803F2B40 = 0x803F2B40,        // floats and halfwords read by 801017D0, 80101980
    BYTE_805D7750 = 0x805D7750,         // r13 - 0x7830
    BYTE_805D91C9 = 0x805D91C9,         // r13 - 0x5DB7
    WORD_805D927C = 0x805D927C,         // r13 - 0x5D04
    BYTE_805D9290 = 0x805D9290,         // r13 - 0x5CF0
    BYTE_805D9291 = 0x805D9291,         // r13 - 0x5CEF
    ZERO_805DB328 = 0x805DB328,         // the single 0.0 (r2 - 0x66B8)
    HALF_805DB570 = 0x805DB570,         // the single 0.5 (r2 - 0x6470)
};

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

// stfs of a register: picks the single's bits out of the double, as the CPU does (no
// rounding). As store_single_bits in float_matrix_vector.c.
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

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

static double negate(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    bits ^= 0x8000000000000000ull;
    memcpy(&value, &bits, sizeof value);
    return value;
}

// The original's stack frame: back chain, return address, saved registers.
typedef struct {
    uint32_t sp, frame;
    int first;              // the first saved register (32: none)
    uint32_t saved[18];
} Frame;

// stwu r1, -size(r1); the return address at sp + 4; r[first]..r31 saved, in order, from
// frame + slot (stmw, or the stw of each). r1 is at the frame from here on.
static void frame_open(Frame *f, uint32_t size, int first, uint32_t slot) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->first = first;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int n = first; n <= 31; n++) {
        f->saved[n - first] = g_gpr(n);
        g_write32(f->frame + slot + 4 * (uint32_t)(n - first), f->saved[n - first]);
    }
    g_set_gpr(1, f->frame);
}

// The saved registers and r1 put back.
static void frame_close(const Frame *f) {
    for (int n = f->first; n <= 31; n++)
        g_set_gpr(n, f->saved[n - f->first]);
    g_set_gpr(1, f->sp);
}

// Negates the three singles at v in place (lfs, fneg, stfs each: the sign bit turned
// over, also of a zero or a NaN); f0 is left with the last one negated in its first half
// and the last one as read in its second half.
static void negate_vec3_via_f0(uint32_t v) {
    double last = 0;
    for (uint32_t i = 0; i < 3; i++) {
        last = load_single(v + 4 * i);
        g_write32(v + 4 * i, g_read32(v + 4 * i) ^ 0x80000000u);
    }
    g_set_fpr_single(0, last);
    g_set_fpr(0, negate(last));
}

// 800F30CC (p): copies the 0xD0-byte record at p into a temporary in its frame, fills
// the 0x7C-byte record at 804E7F48 from another record (from the record at p + 0x18,
// with the two singles at +0x18 and +0x1C then taken from the one at p + 0xC, when bit 2
// of the byte at +0x75 of the record at p + 8 is set; from the one at p + 0xC wholesale
// otherwise), sets bit 0x40 of the halfword at 804E7F48 + 0x72, points the copy's +0xC
// at 804E7F48 and runs StepRecord_800F383C on the copy; then copies the copy's words at
// +0x2C..+0x34 back to p + 0x38..+0x40. All copies are 800031EC (to, from, size).
// r3 as 800F383C leaves it. Callers: 800F4914 (in 800F46EC), 800F5A5C (in 800F5974),
// 800F783C (in 800F7738), 80100E7C (in 80100E18). Float registers: on the bit-set path
// f0 = the single at +0x1C of the record at p + 0xC (both halves; the two singles are
// moved through f0); none otherwise. Frame 0xE0: back chain, r31 saved at +0xDC
// (r31 = p during the calls), the copy at +8..+0xD7. Time: 9, 4, then 5 and 8 (bit set)
// or 5 (clear), 8 before 800F383C, 12 after.
void CopyAndStepRecord_800F30CC(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(9);
    frame_open(&f, 0xE0, 31, 0xDC);
    uint32_t copy = f.frame + 8;
    g_set_gpr(31, p);
    g_set_gpr(3, copy);
    g_set_gpr(4, p);
    g_set_gpr(5, 0xD0);
    g_call(MEMCPY_800031EC);
    g_charge(4);
    uint32_t r8 = g_read32(p + 8);
    if (g_read8(r8 + 0x75) & 2) {
        g_charge(5);
        g_set_gpr(3, RECORD_804E7F48);
        g_set_gpr(4, g_read32(p + 0x18));
        g_set_gpr(5, 0x7C);
        g_call(MEMCPY_800031EC);
        g_charge(8);
        uint32_t src = g_read32(p + 0xC);
        g_write32(RECORD_804E7F48 + 0x18, g_read32(src + 0x18));
        double last = load_single(src + 0x1C);
        g_write32(RECORD_804E7F48 + 0x1C, g_read32(src + 0x1C));
        g_set_fpr_single(0, last);
    } else {
        g_charge(5);
        g_set_gpr(3, RECORD_804E7F48);
        g_set_gpr(4, g_read32(p + 0xC));
        g_set_gpr(5, 0x7C);
        g_call(MEMCPY_800031EC);
    }
    g_charge(8);
    uint16_t flags = g_read16(RECORD_804E7F48 + 0x72);
    g_write32(copy + 0xC, RECORD_804E7F48);
    g_write16(RECORD_804E7F48 + 0x72, (uint16_t)(flags | 0x40));
    g_set_gpr(3, copy);
    g_set_gpr(4, RECORD_804E7F48);
    g_call(CALL_800F383C);
    g_charge(12);
    g_write32(p + 0x38, g_read32(copy + 0x2C));
    g_write32(p + 0x3C, g_read32(copy + 0x30));
    g_write32(p + 0x40, g_read32(copy + 0x34));
    frame_close(&f);
}

// 800F383C (p): runs 800F3424 (p); then, unless bit 2 of the byte at +0x74 of the record
// at p + 8 is set, or the word at +0x68 of the record at p + 0xC is 0, or the byte at
// 805D91C9 is not 0: 800F3194 (p, p + 0x2C), and when that returns a nonzero byte,
// 800F3424 (p) again. r3 as the original leaves it: the word at p + 8 or p + 0xC where it
// stops at a test, else the last callee's result. Callers: 800F3164 (in 800F30CC),
// 800F4204 (in 800F4188), 800F5A64 (in 800F5974), 800F7844 (in 800F7738), 80100E84 (in
// 80100E18), 801021A4, 801023D8, 8010243C, 801024A4 (in 80101FEC), 80103284 (in
// 80103230). Frame 0x10: back chain, r31 saved at +0xC (r31 = p during the calls).
// Time: 6 before the first call; 4 to the first test, 4 to the second, 3 to the third,
// 3 before 800F3194, 2 after it, 2 before 800F3424 again; 6 at the end.
void StepRecord_800F383C(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    frame_open(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(CALL_800F3424);
    g_charge(4);
    uint32_t r = g_read32(p + 8);
    g_set_gpr(3, r);
    if ((g_read8(r + 0x74) & 2) == 0) {
        g_charge(4);
        r = g_read32(p + 0xC);
        g_set_gpr(3, r);
        if (g_read32(r + 0x68) != 0) {
            g_charge(3);
            if ((int8_t)g_read8(BYTE_805D91C9) == 0) {
                g_charge(3);
                g_set_gpr(3, p);
                g_set_gpr(4, p + 0x2C);
                g_call(CALL_800F3194);
                g_charge(2);
                if ((int8_t)g_gpr(3) != 0) {
                    g_charge(2);
                    g_set_gpr(3, p);
                    g_call(CALL_800F3424);
                }
            }
        }
    }
    g_charge(6);
    frame_close(&f);
}

// 800F61C8 (r3 = record, r4 = a, r5 = out, r6 = c, r7 = d, r8 = mode, r9 = kind,
// r10 = add): when mode is 1, first CopyDefaultsOnce_80048C84 with the registers as they
// came, and out becomes d. Then a three-single vector v: kind 0: d + add (bit 0 of the
// byte at record + 0x74 set) or out + add (clear), three fadds; kind -1: the three words
// at a; kind 1: the three words at add; any other kind: 0.0 three times. v is written to
// out, and unless mode is 1 also to c and to d. r3 is left with v's second word. Callers:
// 800F6410 (in 800F632C), 800F90A8 (in 800F9030). Float registers: f0 = 0.0 (both
// halves, loaded first, before the call); on the two adding paths f0, f2, f4 = the
// sums of the third, second and first elements, f1 and f3 = the third and second
// elements of the first operand as read (all both halves). Frame 0x40: back chain,
// r25-r31 saved at +0x24 (stmw); during the call r25 = record, r26 = a, r27 = c, r28 = d,
// r29 = mode, r30 = kind, r31 = add; v at +8..+0x13 (written 0.0 first, then the
// result). Time: 27 (stmw 11), 1 + 1 with the call, 2; kind 0: 3 + 13; kind > 0: 1 + 2,
// then 1 + 6 for kind 1; kind < 0: 1 + 2, then 7 for kind -1 or 1 otherwise; 8 at the
// join, 6 more unless mode is 1, 16 at the end (lmw 11).
void BuildVector_800F61C8(void) {
    uint32_t record = G_ARG(0), a = G_ARG(1), out = G_ARG(2), c = G_ARG(3), d = G_ARG(4);
    int32_t mode = (int32_t)G_ARG(5), kind = (int32_t)G_ARG(6);
    uint32_t add = G_ARG(7);
    Frame f;
    g_charge(27);
    double zero = load_single(ZERO_805DB328);
    frame_open(&f, 0x40, 25, 0x24);
    uint32_t v = f.frame + 8;
    g_set_fpr_single(0, zero);
    uint32_t zero_bits = g_read32(ZERO_805DB328);
    g_set_gpr(29, (uint32_t)mode);
    g_set_gpr(25, record);
    g_write32(v, zero_bits);
    g_set_gpr(26, a);
    g_set_gpr(27, c);
    g_set_gpr(28, d);
    g_write32(v + 4, zero_bits);
    g_set_gpr(30, (uint32_t)kind);
    g_set_gpr(31, add);
    g_write32(v + 8, zero_bits);
    if (mode == 1) {
        g_charge(1);
        g_call(COPY_DEFAULTS_ONCE_80048C84);
        g_charge(1);
        out = d;
    }
    g_charge(2);
    if (kind == 0) {
        g_charge(3);
        uint32_t first = (g_read8(record + 0x74) & 1) ? d : out;
        g_charge(13);
        double a0 = load_single(first), b0 = load_single(add);
        double a1 = load_single(first + 4), b1 = load_single(add + 4);
        float s0 = g_single(a0 + b0);
        double a2 = load_single(first + 8), b2 = load_single(add + 8);
        float s1 = g_single(a1 + b1);
        g_write32(v, float_bits(s0));
        float s2 = g_single(a2 + b2);
        g_write32(v + 4, float_bits(s1));
        g_write32(v + 8, float_bits(s2));
        g_set_fpr_single(0, s2);
        g_set_fpr_single(1, a2);
        g_set_fpr_single(2, s1);
        g_set_fpr_single(3, a1);
        g_set_fpr_single(4, s0);
    } else if (kind > 0) {
        g_charge(1);
        g_charge(2);
        if (kind < 2) {
            g_charge(1);
            g_charge(6);
            uint32_t w0 = g_read32(add), w1 = g_read32(add + 4), w2 = g_read32(add + 8);
            g_write32(v, w0);
            g_write32(v + 4, w1);
            g_write32(v + 8, w2);
        }
    } else {
        g_charge(1);
        g_charge(2);
        if (kind >= -1) {
            g_charge(7);
            uint32_t w0 = g_read32(a), w1 = g_read32(a + 4), w2 = g_read32(a + 8);
            g_write32(v, w0);
            g_write32(v + 4, w1);
            g_write32(v + 8, w2);
        } else {
            g_charge(1);
        }
    }
    g_charge(8);
    uint32_t w0 = g_read32(v), w1 = g_read32(v + 4), w2 = g_read32(v + 8);
    g_write32(out, w0);
    g_write32(out + 4, w1);
    g_write32(out + 8, w2);
    if (mode != 1) {
        g_charge(6);
        g_write32(c, w0);
        g_write32(c + 4, w1);
        g_write32(c + 8, w2);
        g_write32(d, w0);
        g_write32(d + 4, w1);
        g_write32(d + 8, w2);
    }
    g_charge(16);
    frame_close(&f);
    G_RETURN(w1);
}

// 800F78B0 (a, b): Table8022A248_Byte4 (the word at b - 0xC), then
// Pending805D9258_Take (that, a, &t) with t a word in its frame, GetWord4_8006C4CC (t);
// with q the word at +0x10 of the record that returns: when bit 2 of the byte at
// q + 0x75 is set, 80048D18 (q); then clears bit 3 of that byte (read again) and the word
// at q + 0x60. Returns b. No direct caller. Frame 0x20: back chain, r30 = b and r31 = a
// saved at +0x18 and +0x1C (r31 = q for 80048D18), t at +8. Time: 9, 3, 2, 4, 2 with
// 80048D18, 13 at the end.
void ClearRecordFlag_800F78B0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    Frame f;
    g_charge(9);
    frame_open(&f, 0x20, 30, 0x18);
    uint32_t t = f.frame + 8;
    g_set_gpr(31, a);
    g_set_gpr(30, b);
    g_set_gpr(3, g_read32(b - 0xC));
    g_call(TABLE_8022A248_80106B74);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, t);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(t));
    g_call(GET_WORD4_8006C4CC);
    g_charge(4);
    uint32_t q = g_read32(g_gpr(3) + 0x10);
    g_set_gpr(31, q);
    if (g_read8(q + 0x75) & 2) {
        g_charge(2);
        g_set_gpr(3, q);
        g_call(CALL_80048D18);
    }
    g_charge(13);
    uint8_t flags = g_read8(q + 0x75);
    g_write8(q + 0x75, (uint8_t)(flags & ~8u));
    g_write32(q + 0x60, 0);
    frame_close(&f);
    G_RETURN(b);
}

// 80100068 (r3 = a, r4 = b, r5 = c, r6 = out1, r7 = out2, r8 = e): out1 = 8007B31C (b, c,
// e) and out2 = 8007B4F8 (b, c, e), each f1 result stored as a single; then 800FFFCC (a,
// out1, out2), whose r3 is left. r6-r8 go to the first callee as they came. Callers:
// 800F2EC8 (in 800F2E94), 80102EFC (in 80102E60). Float registers: only what the callees
// leave. Frame 0x20: back chain, r26-r31 saved at +8 (stmw); during the calls r26 = a,
// r27 = b, r28 = c, r29 = out1, r30 = out2, r31 = e. Time: 24 (stmw 11), 5, 5, 16 (lmw 11).
void TwoFloatsThenCall_80100068(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), out1 = G_ARG(3), out2 = G_ARG(4);
    uint32_t e = G_ARG(5);
    Frame f;
    g_charge(24);
    frame_open(&f, 0x20, 26, 8);
    g_set_gpr(27, b);
    g_set_gpr(28, c);
    g_set_gpr(31, e);
    g_set_gpr(26, a);
    g_set_gpr(29, out1);
    g_set_gpr(30, out2);
    g_set_gpr(3, b);
    g_set_gpr(4, c);
    g_set_gpr(5, e);
    g_call(CALL_8007B31C);
    g_charge(5);
    g_write32(out1, store_single_bits(g_fpr(1)));
    g_set_gpr(3, b);
    g_set_gpr(4, c);
    g_set_gpr(5, e);
    g_call(CALL_8007B4F8);
    g_charge(5);
    g_write32(out2, store_single_bits(g_fpr(1)));
    g_set_gpr(3, a);
    g_set_gpr(4, out1);
    g_set_gpr(5, out2);
    g_call(CALL_800FFFCC);
    g_charge(16);
    frame_close(&f);
}

// 80100140 (p, v, out): CopyVecs158_164_170 (the word at p + 8, v, &x, &y), x and y
// temporaries in its frame; with r30 the word at +0x68 of the record at p + 0xC and k the
// byte at +0x78 of that record: unless k is 0xFF, r30 = Record8C_FirstWord (GetWord94 (the
// word at GetWord4 (r30)), k). Then 80079644 (GetField24 (r30), &u, v, &w), u and w
// temporaries; when out is not null the three words of w are copied to out; finally the
// three singles at v are negated in place. r3 as 80079644 leaves it. Caller: 800F2840
// (in 800F256C). Float registers: f0 = the third single of v negated (first half) and as
// read (second half). Frame 0x50: back chain, r28-r31 saved at +0x40 (r28 = v, r29 =
// out, r30 as above, r31 = p for the first call and k after it); w at +8, u at +0x14, y
// at +0x20, x at +0x2C. Time: 16, 4, then 2 + 2 + 2 + 1 unless k is 0xFF, 2, 4, 2, 6 when
// out is not null, 18.
void NegatedVecFromRecord_80100140(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1), out = G_ARG(2);
    Frame f;
    g_charge(16);
    frame_open(&f, 0x50, 28, 0x40);
    uint32_t w = f.frame + 8, u = f.frame + 0x14, y = f.frame + 0x20, x = f.frame + 0x2C;
    g_set_gpr(31, p);
    g_set_gpr(29, out);
    g_set_gpr(5, x);
    g_set_gpr(28, v);
    uint32_t rec = g_read32(p + 0xC);
    g_set_gpr(6, rec);
    g_set_gpr(3, g_read32(p + 8));
    uint32_t r30 = g_read32(rec + 0x68);
    g_set_gpr(30, r30);
    g_set_gpr(6, y);
    g_call(COPY_VECS_80048F10);
    g_charge(4);
    rec = g_read32(p + 0xC);
    g_set_gpr(3, rec);
    uint32_t k = g_read8(rec + 0x78);
    g_set_gpr(31, k);
    if (k != 0xFF) {
        g_charge(2);
        g_set_gpr(3, r30);
        g_call(GET_WORD4_8006C4CC);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3)));
        g_call(GET_WORD94_800F05C8);
        g_charge(2);
        g_set_gpr(4, k & 0xFF);
        g_call(RECORD8C_FIRST_800F05D0);
        g_charge(1);
        r30 = g_gpr(3);
        g_set_gpr(30, r30);
    }
    g_charge(2);
    g_set_gpr(3, r30);
    g_call(GET_FIELD24_8007D8E8);
    g_charge(4);
    g_set_gpr(5, v);
    g_set_gpr(4, u);
    g_set_gpr(6, w);
    g_call(CALL_80079644);
    g_charge(2);
    if (out != 0) {
        g_charge(6);
        g_write32(out, g_read32(w));
        g_write32(out + 4, g_read32(w + 4));
        g_write32(out + 8, g_read32(w + 8));
    }
    g_charge(18);
    negate_vec3_via_f0(v);
    frame_close(&f);
}

// 80100F48 (a, b, c, d) -> 0 or 1: with m = GetByte41 (the word at +0x14 of GetWord4
// (d)) and the vector b - a (three fsubs, kept in its frame), walks the list that
// GetWord4Word0 (c) starts (ReadWord4 gives the next) and returns 1 at the first node n
// for which, with e = ReadWord0 (n), g the word at +0x14 and h the word at +4 of
// GetWord4 (e) (called twice): (g is not 0 and GetByte41 (g) equals m as bytes, or h is
// not 0 and Field20_Get (h) has bit 0x02000000 set) and GetWord10 (e) is not 0 and
// 800960CC (a, &(b - a), e) returns a nonzero byte; 0 when the list ends. Callers:
// 801012E0, 80101344, 801013D4, 80101494 (all in 8010106C). Float registers: f0 = the
// third difference, f1 = the third single of b as read (both halves), set before the
// list walk (callees may change them after). Frame 0x30: back chain, r26-r31 saved at
// +0x18 (stmw); during the calls r26 = a, r27 = c then h, r28 = b then g, r29 = e,
// r30 = the node, r31 = m; the vector at +8..+0x13. Time: 19 (stmw 11), 2, 15, 2; per
// node 2 + 2 + 3 + 3, then 2 + 4 when g is not 0, 2 (+ 2 + 2 when h is not 0) when the
// bytes differ or g is 0, 2 + 2 (+ 4 + 2, then 2 when it returns 1), 2 + 1 to the next;
// 2 at each test of the node, 1 for the 0, 16 at the end (lmw 11).
void FindMatchingNode_80100F48(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    Frame f;
    g_charge(19);
    frame_open(&f, 0x30, 26, 0x18);
    uint32_t vec = f.frame + 8;
    g_set_gpr(26, a);
    g_set_gpr(28, b);
    g_set_gpr(27, c);
    g_set_gpr(3, d);
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0x14));
    g_call(GET_BYTE41_80049EFC);
    g_charge(15);
    double b0 = load_single(b);
    uint32_t m = g_gpr(3);
    g_set_gpr(31, m);
    double a0 = load_single(a);
    g_set_gpr(3, c);
    float d0 = g_single(b0 - a0);
    g_write32(vec, float_bits(d0));
    double b1 = load_single(b + 4), a1 = load_single(a + 4);
    float d1 = g_single(b1 - a1);
    g_write32(vec + 4, float_bits(d1));
    double b2 = load_single(b + 8), a2 = load_single(a + 8);
    float d2 = g_single(b2 - a2);
    g_write32(vec + 8, float_bits(d2));
    g_set_fpr_single(0, d2);
    g_set_fpr_single(1, b2);
    g_call(GET_WORD4_WORD0_801033D4);
    g_charge(2);
    uint32_t node = g_gpr(3);
    g_set_gpr(30, node);
    uint32_t result = 0;
    for (;;) {
        g_charge(2);
        if (node == 0) {
            g_charge(1);
            result = 0;
            break;
        }
        g_charge(2);
        g_set_gpr(3, node);
        g_call(READ_WORD0_801033CC);
        g_charge(2);
        uint32_t e = g_gpr(3);
        g_set_gpr(29, e);
        g_call(GET_WORD4_8006C4CC);
        g_charge(3);
        uint32_t g = g_read32(g_gpr(3) + 0x14);
        g_set_gpr(28, g);
        g_set_gpr(3, e);
        g_call(GET_WORD4_8006C4CC);
        g_charge(3);
        uint32_t h = g_read32(g_gpr(3) + 4);
        g_set_gpr(27, h);
        bool matched = false;
        if (g != 0) {
            g_charge(2);
            g_set_gpr(3, g);
            g_call(GET_BYTE41_80049EFC);
            g_charge(4);
            matched = (g_gpr(3) & 0xFF) == (m & 0xFF);
        }
        if (!matched) {
            g_charge(2);
            if (h != 0) {
                g_charge(2);
                g_set_gpr(3, h);
                g_call(FIELD20_GET_80097394);
                g_charge(2);
                matched = (g_gpr(3) & 0x02000000u) != 0;
            }
        }
        if (matched) {
            g_charge(2);
            g_set_gpr(3, e);
            g_call(GET_WORD10_801033F8);
            g_charge(2);
            if (g_gpr(3) != 0) {
                g_charge(4);
                g_set_gpr(3, a);
                g_set_gpr(5, e);
                g_set_gpr(4, vec);
                g_call(CALL_800960CC);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) != 0) {
                    g_charge(2);
                    result = 1;
                    break;
                }
            }
        }
        g_charge(2);
        g_set_gpr(3, node);
        g_call(READ_WORD4_801033C4);
        g_charge(1);
        node = g_gpr(3);
        g_set_gpr(30, node);
    }
    g_charge(16);
    frame_close(&f);
    G_RETURN(result);
}

// 801017D0 (r3, r4, r5): 801014D8 with r6 = the halfword at 803F2B80 sign-extended,
// r7 = 0, f1 and f2 = the singles at 803F2B40 and 803F2B44; r3-r5 as they came, r3 as
// the callee leaves it. Caller: 80101B04 (in 801019FC). Float registers: f1 and f2 as
// loaded (both halves) for the call; what the callee leaves after. Frame 0x10: back
// chain only. Time: 9, 5.
void CallWithTableA_801017D0(void) {
    Frame f;
    g_charge(9);
    frame_open(&f, 0x10, 32, 0);
    g_set_gpr(6, TABLE_803F2B40);
    g_set_gpr(7, 0);
    double f1 = load_single(TABLE_803F2B40);
    double f2 = load_single(TABLE_803F2B40 + 4);
    g_set_gpr(6, (uint32_t)(int32_t)(int16_t)g_read16(TABLE_803F2B40 + 0x40));
    g_set_fpr_single(1, f1);
    g_set_fpr_single(2, f2);
    g_call(CALL_801014D8);
    g_charge(5);
    frame_close(&f);
}

// 80101980 (a, b, c): when the byte at 805D7750 is not 0, 8004967C (the word at a + 8);
// then 801014D8 (a, b, c, the halfword at 803F2B82 sign-extended, the word at a + 8 read
// again) with f1 and f2 = the singles at 803F2B48 and 803F2B4C; r3 as that leaves it.
// Caller: 80102C38 (in 80102990). Float registers: f1 and f2 as loaded for the call.
// Frame 0x20: back chain, r29 = a, r30 = b, r31 = c saved at +0x14..+0x1C. Time: 12,
// 2 with 8004967C, 10, 8.
void CallWithTableB_80101980(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    Frame f;
    g_charge(12);
    frame_open(&f, 0x20, 29, 0x14);
    g_set_gpr(31, c);
    g_set_gpr(30, b);
    g_set_gpr(29, a);
    if ((int8_t)g_read8(BYTE_805D7750) != 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(a + 8));
        g_call(CALL_8004967C);
    }
    g_charge(10);
    g_set_gpr(3, TABLE_803F2B40 & 0xFFFF0000u);
    g_set_gpr(7, g_read32(a + 8));
    g_set_gpr(6, TABLE_803F2B40);
    g_set_gpr(3, a);
    double f1 = load_single(TABLE_803F2B40 + 8);
    g_set_gpr(4, b);
    double f2 = load_single(TABLE_803F2B40 + 0xC);
    g_set_gpr(5, c);
    g_set_gpr(6, (uint32_t)(int32_t)(int16_t)g_read16(TABLE_803F2B40 + 0x42));
    g_set_fpr_single(1, f1);
    g_set_fpr_single(2, f2);
    g_call(CALL_801014D8);
    g_charge(8);
    frame_close(&f);
}

// 80102F48 (p): runs 80102E60 (p) with the word at p + 0xC replaced by the word at
// p + 0x10, and puts the old word back after; r3 as the callee leaves it. Callers:
// 800F4144 (in 800F3F04), 80102FC4 (in 80102F8C). Frame 0x10: back chain, r30 = p and
// r31 = the old word saved at +8 and +0xC. Time: 10, 8.
void CallWithWordCSwapped_80102F48(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(10);
    frame_open(&f, 0x10, 30, 8);
    g_set_gpr(30, p);
    uint32_t old = g_read32(p + 0xC);
    g_set_gpr(31, old);
    g_write32(p + 0xC, g_read32(p + 0x10));
    g_call(CALL_80102E60);
    g_charge(8);
    g_write32(p + 0xC, old);
    frame_close(&f);
}

// 80106938 (a, b, out) -> b: the word at out = GetByte805D877A () as a byte (r3 = a for
// it). No direct caller. Frame 0x10: back chain, r30 = b and r31 = out saved at +8 and
// +0xC. Time: 8, 10.
void StoreByte805D877A_80106938(void) {
    uint32_t b = G_ARG(1), out = G_ARG(2);
    Frame f;
    g_charge(8);
    frame_open(&f, 0x10, 30, 8);
    g_set_gpr(31, out);
    g_set_gpr(30, b);
    g_call(GET_BYTE_8005E9C8);
    g_charge(10);
    g_write32(out, g_gpr(3) & 0xFF);
    frame_close(&f);
    G_RETURN(b);
}

// 8010E498 (a, b, out) -> b: HandlerTableB_Byte4 (the word at b - 0xC), then
// Pending805D9258_Take (that, a, &t) with t a word in its frame, 800799B8 (GetField24
// (t), out); then the three singles at out are negated in place and the word at
// out + 0xC set to 0x15. No direct caller. Float registers: f0 = the third single of out
// negated (first half) and as read (second half). Frame 0x20: back chain, r29 = a,
// r30 = b, r31 = out saved at +0x14..+0x1C, t at +8. Time: 11, 3, 2, 2, 20.
void NegatedVecFromPending_8010E498(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    Frame f;
    g_charge(11);
    frame_open(&f, 0x20, 29, 0x14);
    uint32_t t = f.frame + 8;
    g_set_gpr(31, out);
    g_set_gpr(30, b);
    g_set_gpr(29, a);
    g_set_gpr(3, g_read32(b - 0xC));
    g_call(HANDLER_TABLE_B_80106B20);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, t);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(t));
    g_call(GET_FIELD24_8007D8E8);
    g_charge(2);
    g_set_gpr(4, out);
    g_call(CALL_800799B8);
    g_charge(20);
    negate_vec3_via_f0(out);
    g_write32(out + 0xC, 0x15);
    frame_close(&f);
    G_RETURN(b);
}

// 80112CA8 (p, out) -> 1 or 0: by the signed halfword at the record at p + 0xC: 7:
// FirstRowEntry_GetVec3AndFloat_8002DAD4 (out, &t, p), returns 1; 8: 8002C568 (p, 0, 0,
// &i, &j) gives two halfwords, 8002D968 (p, &u, i) and (p, &w, j) two vectors, and out =
// (u + w) * 0.5 (three fadds stored, then each read back and multiplied), returns 1;
// anything else returns 0. Callers: 80112E34, 80112FA4 (both in 80112DAC). Float
// registers: on the 8 path f0 = the third result, f1 = 0.5, f2 = u's third single (all
// both halves). Frame 0x30: back chain, r30 = p and r31 = out saved at +0x28 and +0x2C;
// j at +8, i at +0xA, t at +0xC, w at +0x10, u at +0x1C. Time: 11, then 4 + 2 for 7;
// 5, 4, 4, 24 for 8; 1 + 2 + 1 + 1 (below 7) or 1 + 1 (above 8) for 0; 7 at the end.
void MidpointOrRowEntry_80112CA8(void) {
    uint32_t p = G_ARG(0), out = G_ARG(1);
    Frame f;
    g_charge(11);
    frame_open(&f, 0x30, 30, 0x28);
    uint32_t j = f.frame + 8, i = f.frame + 0xA, t = f.frame + 0xC;
    uint32_t w = f.frame + 0x10, u = f.frame + 0x1C;
    g_set_gpr(31, out);
    g_set_gpr(30, p);
    uint32_t rec = g_read32(p + 0xC);
    g_set_gpr(4, rec);
    int32_t kind = (int16_t)g_read16(rec);
    uint32_t result;
    if (kind == 8) {
        g_charge(5);
        g_set_gpr(6, i);
        g_set_gpr(7, j);
        g_set_gpr(4, 0);
        g_set_gpr(5, 0);
        g_call(CALL_8002C568);
        g_charge(4);
        g_set_gpr(5, (uint32_t)(int32_t)(int16_t)g_read16(i));
        g_set_gpr(3, p);
        g_set_gpr(4, u);
        g_call(CALL_8002D968);
        g_charge(4);
        g_set_gpr(5, (uint32_t)(int32_t)(int16_t)g_read16(j));
        g_set_gpr(3, p);
        g_set_gpr(4, w);
        g_call(CALL_8002D968);
        g_charge(24);
        double half = 0, last = 0;
        float s = 0;
        for (uint32_t k = 0; k < 3; k++) {
            last = load_single(u + 4 * k);
            double other = load_single(w + 4 * k);
            if (k == 0)
                half = load_single(HALF_805DB570);
            s = g_single(last + other);
            g_write32(out + 4 * k, float_bits(s));
        }
        for (uint32_t k = 0; k < 3; k++) {
            s = g_single(half * load_single(out + 4 * k));
            g_write32(out + 4 * k, float_bits(s));
        }
        g_set_fpr_single(2, last);
        g_set_fpr_single(1, half);
        g_set_fpr_single(0, s);
        result = 1;
    } else if (kind < 8 && kind >= 7) {
        g_charge(1);
        g_charge(2);
        g_charge(4);
        g_set_gpr(3, out);
        g_set_gpr(5, p);
        g_set_gpr(4, t);
        g_call(FIRST_ROW_ENTRY_8002DAD4);
        g_charge(2);
        result = 1;
    } else {
        g_charge(1);
        if (kind < 8)
            g_charge(2 + 1);
        g_charge(1);
        result = 0;
    }
    g_charge(7);
    frame_close(&f);
    G_RETURN(result);
}

// 8011EF04 (a, b, c): unless the word at a + 8 is b, 801375EC (a, b, c); when that
// returns a nonzero byte and c's low byte is 0, the word at 805D927C = 0 and
// SetByte805D92A0 (8). r3 as the original leaves it (a, or the callees'). Callers:
// 80034390, 800343C0 (in 80034050), 8003465C, 800346A4 (in 80034444), 8011F000 (in
// 8011EF5C), 8011F0B0 (in 8011F028), 8011F134 (in 8011F0D8), 8011F1AC (in 8011F158),
// 8011F240, 8011F250 (in 8011F1D0). Frame 0x10: back chain, r31 = c saved at +0xC.
// Time: 8, 1 with the call, 2, 2, 4 with the second, 6.
void MaybeReset_8011EF04(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    Frame f;
    g_charge(8);
    frame_open(&f, 0x10, 31, 0xC);
    g_set_gpr(31, c);
    if (g_read32(a + 8) != b) {
        g_charge(1);
        g_call(CALL_801375EC);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            if ((c & 0xFF) == 0) {
                g_charge(4);
                g_write32(WORD_805D927C, 0);
                g_set_gpr(3, 8);
                g_call(SET_BYTE_80135EC8);
            }
        }
    }
    g_charge(6);
    frame_close(&f);
}

// 80122858 (a, b) -> b: ClearByte805D8779 () with r3 = a. No direct caller. Frame 0x10:
// back chain, r31 = b saved at +0xC. Time: 6, 7.
void ClearByte805D8779ReturnB_80122858(void) {
    uint32_t b = G_ARG(1);
    Frame f;
    g_charge(6);
    frame_open(&f, 0x10, 31, 0xC);
    g_set_gpr(31, b);
    g_call(CLEAR_BYTE_8005E9B4);
    g_charge(7);
    frame_close(&f);
    G_RETURN(b);
}

// 80133B20 (p, index, b, w, c): in the 0x68-byte slot `index` (low byte) of the array
// that the word at the record at p + 0x10 points to: +0x66 = the byte at 805D9290, +0x67
// = the byte at 805D9291, +0x64 = c, the word at +0x60 = w, +0x65 = b (each store with the
// record and array pointer read again); then 80003100 (slot, 0, 0x60) fills the slot's
// first 0x60 bytes with zeros. r3 as the fill leaves it. Callers: 80133BF8 (in 80133BB4),
// 80133C60 (in 80133C20), 80133CEC (in 80133C88), 80133D9C (in 80133D28), 80133E38 (in
// 80133DE4). Frame 0x10: back chain only. Time: 35 (mulli 3), 5.
void SetSlot_80133B20(void) {
    uint32_t p = G_ARG(0), index = G_ARG(1) & 0xFF, b = G_ARG(2), w = G_ARG(3), c = G_ARG(4);
    Frame f;
    g_charge(35);
    frame_open(&f, 0x10, 32, 0);
    uint32_t off = index * 0x68;
    uint32_t slot = g_read32(g_read32(p + 0x10)) + off;
    g_write8(slot + 0x66, g_read8(BYTE_805D9290));
    uint8_t byte91 = g_read8(BYTE_805D9291);
    slot = g_read32(g_read32(p + 0x10)) + off;
    g_write8(slot + 0x67, byte91);
    uint32_t r8 = g_read32(g_read32(p + 0x10)) + off;
    g_write8(r8 + 0x64, (uint8_t)c);
    uint32_t r7 = g_read32(g_read32(p + 0x10)) + off;
    g_write32(r7 + 0x60, w);
    uint32_t r6 = g_read32(g_read32(p + 0x10)) + off;
    g_write8(r6 + 0x65, (uint8_t)b);
    uint32_t r3 = g_read32(g_read32(p + 0x10)) + off;
    g_set_gpr(10, off);
    g_set_gpr(9, byte91);
    g_set_gpr(8, r8);
    g_set_gpr(7, r7);
    g_set_gpr(6, r6);
    g_set_gpr(5, 0x60);
    g_set_gpr(4, 0);
    g_set_gpr(3, r3);
    g_call(MEMSET_80003100);
    g_charge(5);
    frame_close(&f);
}

// 80133BB4 (p, b, w): when the current slot (index = the byte at +6 of the record at
// p + 0x10) has byte +0x64 = 0, SetSlot_80133B20 (p, index, b, w, 1) and the record's
// count byte at +5 goes up by one. r3 as the original leaves it (p, or the old count).
// Callers: 801357F0 (in 8013567C), 801361DC (in 801360C4). Frame 0x10: back chain, r31 =
// p saved at +0xC. Time: 17 (mulli 3), then 3 and 4 with the call, 6.
void FillCurrentSlot_80133BB4(void) {
    uint32_t p = G_ARG(0), b = G_ARG(1), w = G_ARG(2);
    Frame f;
    g_charge(17);
    frame_open(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    uint32_t rec = g_read32(p + 0x10);
    uint32_t index = g_read8(rec + 6);
    uint32_t slot = g_read32(rec) + index * 0x68;
    if (g_read8(slot + 0x64) == 0) {
        g_charge(3);
        g_set_gpr(4, index);
        g_set_gpr(5, b);
        g_set_gpr(6, w);
        g_set_gpr(7, 1);
        g_set_gpr(8, b);
        g_call(CALL_80133B20);
        g_charge(4);
        rec = g_read32(p + 0x10);
        uint8_t count = g_read8(rec + 5);
        g_write8(rec + 5, (uint8_t)(count + 1));
        g_set_gpr(3, count);
    }
    g_charge(6);
    frame_close(&f);
}

// 80133C20 (p): when the current slot (as in 80133BB4) has byte +0x64 not 0,
// SetSlot_80133B20 (p, index, 0, 0, 0) and the record's count byte at +5 goes down by
// one. r3 as the original leaves it (p, or the old count). Callers: 801357E0 (in
// 8013567C), 801363A4 (in 80136318). Frame 0x10: back chain, r31 = p saved at +0xC.
// Time: 15 (mulli 3), then 4 and 4 with the call, 6.
void ClearCurrentSlot_80133C20(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(15);
    frame_open(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    uint32_t rec = g_read32(p + 0x10);
    uint32_t index = g_read8(rec + 6);
    uint32_t slot = g_read32(rec) + index * 0x68;
    if (g_read8(slot + 0x64) != 0) {
        g_charge(4);
        g_set_gpr(4, index);
        g_set_gpr(5, 0);
        g_set_gpr(6, 0);
        g_set_gpr(7, 0);
        g_call(CALL_80133B20);
        g_charge(4);
        rec = g_read32(p + 0x10);
        uint8_t count = g_read8(rec + 5);
        g_write8(rec + 5, (uint8_t)(count - 1));
        g_set_gpr(3, count);
    }
    g_charge(6);
    frame_close(&f);
}

// 80133C88 (p, n): when the record at p + 0x10 has a nonzero count byte (+5), each of its
// slots (as many as the byte at +4) whose byte +0x64 is not 0 and byte +0x65 is above n's
// low byte (unsigned) is cleared with SetSlot_80133B20 (p, i, 0, 0, 0) and the count goes
// down by one. r3 as the original leaves it (the word at p + 0x10, or the last old
// count). Callers: 801361A4 (in 801360C4), 801363BC (in 80136318). Frame 0x20: back
// chain, r27-r31 saved at +0xC (stmw); during the calls r27 = p, r28 = the slot, r29 = i,
// r30 = the slot count, r31 = n's low byte. Time: 20 (stmw 11), then 4; per slot 3, 3 when
// +0x64 is not 0, 6 + 4 with the call, 2; 3 at each test of i; 16 at the end (lmw 11).
void ClearSlotsAbove_80133C88(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    Frame f;
    g_charge(20);
    frame_open(&f, 0x20, 27, 0xC);
    g_set_gpr(27, p);
    uint32_t rec = g_read32(p + 0x10);
    g_set_gpr(3, rec);
    uint8_t count = g_read8(rec + 5);
    uint32_t slots = g_read8(rec + 4);
    g_set_gpr(30, slots);
    if (count != 0) {
        g_charge(4);
        uint32_t slot = g_read32(rec);
        uint32_t limit = n & 0xFF;
        uint32_t i = 0;
        g_set_gpr(28, slot);
        g_set_gpr(31, limit);
        g_set_gpr(29, i);
        for (;;) {
            g_charge(3);
            if ((i & 0xFF) >= slots)
                break;
            g_charge(3);
            if (g_read8(slot + 0x64) != 0) {
                g_charge(3);
                if (g_read8(slot + 0x65) > limit) {
                    g_charge(6);
                    g_set_gpr(3, p);
                    g_set_gpr(4, i);
                    g_set_gpr(5, 0);
                    g_set_gpr(6, 0);
                    g_set_gpr(7, 0);
                    g_call(CALL_80133B20);
                    g_charge(4);
                    uint32_t r = g_read32(p + 0x10);
                    uint8_t old = g_read8(r + 5);
                    g_write8(r + 5, (uint8_t)(old - 1));
                    g_set_gpr(3, old);
                }
            }
            g_charge(2);
            i++;
            slot += 0x68;
            g_set_gpr(29, i);
            g_set_gpr(28, slot);
        }
    }
    g_charge(16);
    frame_close(&f);
}

// 80133DE4 (p): sets the count (+5) and current index (+6) bytes of the record at p + 0x10
// to 0 (the record read again for each), then clears every slot (as many as the byte at
// +4) with SetSlot_80133B20 (p, i, 0, 0, 0). r3 as the original leaves it (the record's
// address when there are no slots, else the last call's). Callers: 8011D068 (in
// 8011CFC4), 80137614 (in 801375EC). Frame 0x20: back chain, r29 = p, r30 = the slot
// count, r31 = i saved at +0x14..+0x1C. Time: 16, per slot 6 + 1, 3 at each test, 8.
void ClearAllSlots_80133DE4(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(16);
    frame_open(&f, 0x20, 29, 0x14);
    uint32_t i = 0;
    g_set_gpr(31, i);
    g_set_gpr(29, p);
    g_write8(g_read32(p + 0x10) + 5, 0);
    g_write8(g_read32(p + 0x10) + 6, 0);
    uint32_t rec = g_read32(p + 0x10);
    g_set_gpr(3, rec);
    uint32_t slots = g_read8(rec + 4);
    g_set_gpr(30, slots);
    for (;;) {
        g_charge(3);
        if ((i & 0xFF) >= slots)
            break;
        g_charge(6);
        g_set_gpr(3, p);
        g_set_gpr(4, i);
        g_set_gpr(5, 0);
        g_set_gpr(6, 0);
        g_set_gpr(7, 0);
        g_call(CALL_80133B20);
        g_charge(1);
        i++;
        g_set_gpr(31, i);
    }
    g_charge(8);
    frame_close(&f);
}

// 80134110 (p): when p and the word at p + 0xC (q) are not null: copies, for each entry i
// (as many as the byte at +0xC of the record at +8 of the record at p), the 16-byte
// entry e at (the word at +4 of the record at **q) + i * 16: when e's word +0xC is not 0,
// 800031EC (dst + o, src + o, size) with o = e's word +0, dst = the word at q + 8, src =
// the word at q + 4 or, when that is 0, the first word of the record at +8 of the record
// at p; size = 80134958 (e's word +4, x), x = 0 unless TableWord_80106BD0 (e's word +4)
// is 0x2A, then a byte of the table the record at +8 of the record at p points to (at
// (e's word +0, read again through q) + 4). r3 as the original leaves it (0, or the record at
// +8 of the record at p after the last test). Caller: 80134430 (in 80134410). Frame 0x30:
// back chain, r25-r31 saved at +0x14 (stmw); during the calls r25 = e's word +4, r26 =
// i * 16, r27 = p, r28 = o, r29 = i, r30 = dst, r31 = src. Time: 16 (stmw 11), 3, 4,
// then 4 (src from the record) or 1, 2; per entry 10, then 3 + 2 and 12 + 1 (0x2A) or 3,
// 4 when e's word +0xC is not 0, 1; 6 at each test; 16 at the end (lmw 11).
void CopyEntries_80134110(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(16);
    frame_open(&f, 0x30, 25, 0x14);
    g_set_gpr(27, p);
    if (p != 0) {
        g_charge(3);
        uint32_t q = g_read32(p + 0xC);
        g_set_gpr(3, q);
        if (q != 0) {
            g_charge(4);
            uint32_t src = g_read32(q + 4);
            uint32_t dst = g_read32(q + 8);
            g_set_gpr(30, dst);
            if (src == 0) {
                g_charge(4);
                src = g_read32(g_read32(g_read32(p) + 8));
            } else {
                g_charge(1);
            }
            g_set_gpr(31, src);
            g_charge(2);
            uint32_t i = 0;
            g_set_gpr(29, i);
            for (;;) {
                g_charge(6);
                uint32_t r = g_read32(g_read32(p) + 8);
                g_set_gpr(3, r);
                if ((i & 0xFF) >= g_read8(r + 0xC))
                    break;
                g_charge(10);
                uint32_t off = (i << 4) & 0xFF0;
                g_set_gpr(26, off);
                uint32_t e = g_read32(g_read32(g_read32(g_read32(p + 0xC))) + 4) + off;
                uint32_t used = g_read32(e + 0xC);
                uint32_t word = g_read32(e + 4);
                g_set_gpr(25, word);
                if (used != 0) {
                    g_charge(3);
                    uint32_t o = g_read32(e);
                    g_set_gpr(28, o);
                    g_set_gpr(3, word);
                    g_call(TABLE_WORD_80106BD0);
                    g_charge(2);
                    if (g_gpr(3) == 0x2A) {
                        g_charge(12);
                        uint32_t r4 = g_read32(p + 0xC);
                        uint32_t r5 = g_read32(p);
                        r4 = g_read32(r4);
                        r5 = g_read32(r5 + 8);
                        r4 = g_read32(r4);
                        r5 = g_read32(r5);
                        r4 = g_read32(r4 + 4);
                        r4 = g_read32(r4 + off);
                        g_set_gpr(3, word);
                        g_set_gpr(5, r5);
                        g_set_gpr(4, g_read8(r5 + r4 + 4));
                        g_call(CALL_80134958);
                        g_charge(1);
                    } else {
                        g_charge(3);
                        g_set_gpr(3, word);
                        g_set_gpr(4, 0);
                        g_call(CALL_80134958);
                    }
                    g_charge(4);
                    g_set_gpr(5, g_gpr(3));
                    g_set_gpr(3, dst + o);
                    g_set_gpr(4, src + o);
                    g_call(MEMCPY_800031EC);
                }
                g_charge(1);
                i++;
                g_set_gpr(29, i);
            }
        } else {
            g_set_gpr(3, 0);
        }
    }
    g_charge(16);
    frame_close(&f);
}

// 801342A0 (p): when p, the word at p + 0xC (q) and the word at +8 of the record at p
// are not null: for each entry i (count as in CopyEntries_80134110), the 16-byte entry e
// at (the word at +4 of the record at **q) + i * 16 with a nonzero halfword n at +8:
// with t = (the word at q + 8) + e's word +0: when TableWord_80106BD0 (e's word +4) is
// 0x2A, for each k below the byte at t + 4, 8013421C (t + 8 + 4k (12k when the word at
// t is 8), the word at t as first read, n); else 8013421C (t, e's word +4, n). r3 as the
// original leaves it. Caller: 800481AC (in 80048080). Frame 0x20: back chain, r26-r31
// saved at +8 (stmw); during the calls r26 = the word at t, r27 = e's word +4 or k,
// r28 = t, r29 = n, r30 = p, r31 = i. Time: 16 (stmw 11), 3, 4, 2; per entry 9, then
// 6 + 2, and 3, per k 4 (+ 3 for the multiply) + 6 + 1 and 4 at each test, 1 at its end;
// or 4; then 1; 6 at each test of i; 16 at the end (lmw 11).
void ApplyEntries_801342A0(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(16);
    frame_open(&f, 0x20, 26, 8);
    g_set_gpr(30, p);
    if (p == 0)
        goto done;
    g_charge(3);
    if (g_read32(p + 0xC) == 0)
        goto done;
    g_charge(4);
    uint32_t r3 = g_read32(p);
    g_set_gpr(3, r3);
    if (g_read32(r3 + 8) == 0)
        goto done;
    g_charge(2);
    uint32_t i = 0;
    g_set_gpr(31, i);
    for (;;) {
        g_charge(6);
        uint32_t r = g_read32(g_read32(p) + 8);
        g_set_gpr(3, r);
        if ((i & 0xFF) >= g_read8(r + 0xC))
            break;
        g_charge(9);
        uint32_t q = g_read32(p + 0xC);
        uint32_t off = (i << 4) & 0xFF0;
        uint32_t e = g_read32(g_read32(g_read32(q)) + 4) + off;
        uint32_t n = g_read16(e + 8);
        g_set_gpr(29, n);
        if (n != 0) {
            g_charge(6);
            uint32_t word = g_read32(e + 4);
            g_set_gpr(27, word);
            uint32_t base = g_read32(q + 8);
            uint32_t t = base + g_read32(e);
            g_set_gpr(28, t);
            g_set_gpr(3, word);
            g_call(TABLE_WORD_80106BD0);
            g_charge(2);
            if (g_gpr(3) == 0x2A) {
                g_charge(3);
                uint32_t first = g_read32(t);
                g_set_gpr(26, first);
                uint32_t k = 0;
                g_set_gpr(27, k);
                for (;;) {
                    g_charge(4);
                    if ((k & 0xFF) >= g_read8(t + 4)) {
                        g_charge(1);
                        break;
                    }
                    g_charge(4);
                    uint32_t step = k & 0xFF;
                    if (g_read32(t) == 8) {
                        g_charge(3);
                        step *= 3;
                    }
                    g_charge(6);
                    g_set_gpr(4, first);
                    g_set_gpr(5, n);
                    g_set_gpr(3, t + (step << 2) + 8);
                    g_call(CALL_8013421C);
                    g_charge(1);
                    k++;
                    g_set_gpr(27, k);
                }
            } else {
                g_charge(4);
                g_set_gpr(3, t);
                g_set_gpr(4, word);
                g_set_gpr(5, n);
                g_call(CALL_8013421C);
            }
        }
        g_charge(1);
        i++;
        g_set_gpr(31, i);
    }
done:
    g_charge(16);
    frame_close(&f);
}

// 801343B4 (p): Pending805D9258_Set (0, 0); then, when p is not null, 801375B4 on the
// words at p + 4 and p + 8, each only when not 0. r3 as the original leaves it. Callers:
// 80134428 (in 80134410), 80134454 (in 80134448). Frame 0x10: back chain, r31 = p saved
// at +0xC. Time: 8, 2, then 3 (+ 1 with the call) and 3 (+ 1), 6.
void ReleasePair_801343B4(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(8);
    frame_open(&f, 0x10, 31, 0xC);
    g_set_gpr(4, 0);
    g_set_gpr(31, p);
    g_set_gpr(3, 0);
    g_call(PENDING_SET_8011C90C);
    g_charge(2);
    if (p != 0) {
        g_charge(3);
        uint32_t w = g_read32(p + 4);
        g_set_gpr(3, w);
        if (w != 0) {
            g_charge(1);
            g_call(CALL_801375B4);
        }
        g_charge(3);
        w = g_read32(p + 8);
        g_set_gpr(3, w);
        if (w != 0) {
            g_charge(1);
            g_call(CALL_801375B4);
        }
    }
    g_charge(6);
    frame_close(&f);
}

// 80134410 (p): when p is not null, ReleasePair_801343B4 (p) and CopyEntries_80134110
// (p). r3 as the original leaves it. Caller: 800481A0 (in 80048080). Frame 0x10: back
// chain, r31 = p saved at +0xC. Time: 6, 1 and 2 with the calls, 6.
void ReleaseAndCopy_80134410(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    frame_open(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(1);
        g_call(CALL_801343B4);
        g_charge(2);
        g_set_gpr(3, p);
        g_call(CALL_80134110);
    }
    g_charge(6);
    frame_close(&f);
}

// 80134448 (p): ReleasePair_801343B4 (p); r3 as that leaves it. Caller: 80134488 (in
// 80134468). Frame 0x10: back chain only. Time: 4, 5.
void Release_80134448(void) {
    Frame f;
    g_charge(4);
    frame_open(&f, 0x10, 32, 0);
    g_call(CALL_801343B4);
    g_charge(5);
    frame_close(&f);
}
