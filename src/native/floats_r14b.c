// Round 14 batch b: functions of 80036458-8003EB38 that call other game functions and
// use float registers.
//
// Float rules (docs/NATIVE.md, "Getting a function exact"): each fsubs/fmuls result
// through g_single, the fused fnmsubs through g_fnmsubs; singles moved through memory
// as bits; every float register the original sets before a call set as the original
// leaves it then (lfs and single arithmetic: both halves; lfd and fmr: the first half
// only); after the last call each register is as that callee leaves it. An unsigned
// word w is made a single the usual way: the double with the words 43300000, w (2^52 +
// w) built in the stack frame, less 2^52, rounded to single; a signed one with the
// word's top bit flipped, less 2^52 + 2^31.
//
// Time and stack frames: as in calls_r14b.c (each function's own blocks, the block
// with a call charged before it; the original's frame built around the calls, with the
// words it writes into it; r3 left as the original leaves it, all declared INT).
// `mulli` counts 3, `mtlr` 2.
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CVT_FP2UNSIGNED_8001E44C = 0x8001E44C,  // __cvt_fp2unsigned (f1) -> r3
    SET_UP_TWO_SLOTS_8003E54C = 0x8003E54C, // SetUpTwoSlotsVia8003ECEC_8003E54C (native)
    CALL_8005E9D0 = 0x8005E9D0,
    CALL_8004AC4C = 0x8004AC4C,             // (word) -> address or 0: not native
    CALL_80058588 = 0x80058588,             // (object, f1) -> address of 3 words or 0
    CALL_800589E4 = 0x800589E4,             // (object, f1) -> word: not native
    CALL_8007FC24 = 0x8007FC24,             // (address, word): not native
    CALL_8013CAA4 = 0x8013CAA4,             // (short, block, address): not native
    CALL_80030788 = 0x80030788,             // (0): not native
    CALL_800308B8 = 0x800308B8,             // eight arguments: not native
    CALL_8013D0FC = 0x8013D0FC,             // (short, short, address): not native
    COPY_TABLE_SLOT_8013CC18 = 0x8013CC18,  // (short, short, block) (native)
    COPY_WORDS21_8013DD18 = 0x8013DD18,     // CopyWords21From4 (from, to) (native)
    CALL_80075648 = 0x80075648,             // (matrix): not native
    CALL_800792E4 = 0x800792E4,             // (matrix, f1 angle): not native
    CALL_800793C0 = 0x800793C0,             // (matrix, f1 angle): not native
    CALL_80075F08 = 0x80075F08,             // (to, a, b): not native
    CALL_80078AC8 = 0x80078AC8,             // (matrix): not native
    CALL_8013DD44 = 0x8013DD44,             // (to, from): not native

    STATE_803E7C0C = 0x803E7C0C,            // a large block of game state
    WORD_805D7048 = 0x805D7048,             // r13 - 0x7F38
    BYTE_805D7058 = 0x805D7058,             // r13 - 0x7F28
    WORD_805D8548 = 0x805D8548,             // r13 - 0x6A38
    SLOT_805D854C = 0x805D854C,             // r13 - 0x6A34: two words
    SLOT_805D8554 = 0x805D8554,             // r13 - 0x6A2C: two words
    K0_1_805DA050 = 0x805DA050,             // the single 0.1 (r2 - 0x7990)
    MAGIC_805DA058 = 0x805DA058,            // the double 2^52 (r2 - 0x7988)
    MAGIC_805DA060 = 0x805DA060,            // the double 2^52 + 2^31 (r2 - 0x7980)
    ZERO_805DA0E8 = 0x805DA0E8,             // the single 0.0 (r2 - 0x78F8)
    K5_805DA0FC = 0x805DA0FC,               // the single 5.0
    ONE_805DA100 = 0x805DA100,              // the single 1.0
    HALF_PI_805DA104 = 0x805DA104,          // the single pi / 2
    PI_805DA108 = 0x805DA108,               // the single pi
};

#define R8 g_read8
#define R16 g_read16
#define R32 g_read32
#define W32 g_write32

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

// lfd: the 64 bits at addr.
static double load_double(uint32_t addr) {
    uint64_t bits = ((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// stfd: the 64 bits, high word first.
static void store_double(uint32_t addr, double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, (uint32_t)(bits >> 32));
    g_write32(addr + 4, (uint32_t)bits);
}

static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    W32(sp - size, sp);
    W32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}
static void save_reg(int n, uint32_t slot) { W32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, R32(slot)); }
static void set_r3(uint32_t v) { g_set_gpr(3, v); }

// 80036458 (): nothing when the word at 805D8548 (k, signed) is 0. Else the word at
// 805D8558 (u) becomes __cvt_fp2unsigned (u - 0.1 * (the word at 803E7C0C + 0xB4) * k,
// as singles, the product and difference fused: fnmsubs), then at least the word at
// 805D7048 (m) and at most 100 (unsigned); the word at 805D8550 becomes (100 - u) / 2,
// then at most (100 - m) / 2 (unsigned, halves rounded down); SetUpTwoSlotsVia8003ECEC
// (0, 805D8554, 805D854C); and when k is -1 and u is 100, k = 0. By the numbers a level
// in percent moved by k per step and the other slot its complement; a guess. Caller:
// 80036188 (in 80036174). Frame 0x30: r31 at +0x2C (= 805D8554 during the calls); the
// three conversions' words at +8/+0xC (43300000, the word at +0xB4), +0x10/+0x14 (k
// with its top bit flipped), +0x18/+0x1C (u), written in the order 0xC, 8, 0x14, 0x10,
// 0x1C, 0x18. Float registers set before the call: f0 = u as a single, f1 = the
// result, f2 = 0.1 times the +0xB4 word, f4 = 0.1 (both halves), f3 = 2^52 (first
// half); after it, as the callees leave them. r3 as the original leaves it. Time: 7,
// 25, 5, 1 when below m, 3, 2 when above 100, 10, 1 when above, 4, 3, 3, 2; 6.
void StepPercentLevel_80036458(void) {
    g_charge(7);
    uint32_t sp = enter_frame(0x30);
    uint32_t f = sp - 0x30;
    save_reg(31, f + 0x2C);
    uint32_t k = R32(WORD_805D8548);
    if (k != 0) {
        g_charge(25);
        set_r3(STATE_803E7C0C);
        g_set_gpr(4, 0x43300000);
        g_set_gpr(31, SLOT_805D8554);
        uint32_t b4 = R32(STATE_803E7C0C + 0xB4);
        uint32_t kx = k ^ 0x80000000u;
        uint32_t u = R32(SLOT_805D8554 + 4);
        W32(f + 0xC, b4);
        double magic = load_double(MAGIC_805DA058);
        W32(f + 8, 0x43300000);
        double tenth = load_single(K0_1_805DA050);
        double d0 = load_double(f + 8);
        W32(f + 0x14, kx);
        float x = g_single(d0 - magic);
        double magic2 = load_double(MAGIC_805DA060);
        W32(f + 0x10, 0x43300000);
        double d1 = load_double(f + 0x10);
        float f2 = g_single(tenth * (double)x);
        W32(f + 0x1C, u);
        float kf = g_single(d1 - magic2);
        W32(f + 0x18, 0x43300000);
        double d2 = load_double(f + 0x18);
        float uf = g_single(d2 - magic);
        float result = g_fnmsubs(f2, kf, uf);
        g_set_fpr(3, magic);
        g_set_fpr_single(4, tenth);
        g_set_fpr_single(0, uf);
        g_set_fpr_single(2, f2);
        g_set_fpr_single(1, result);
        set_r3(kx);
        g_set_gpr(5, b4);
        g_call(CVT_FP2UNSIGNED_8001E44C);
        g_charge(5);
        W32(SLOT_805D8554 + 4, g_gpr(3));
        uint32_t v = R32(SLOT_805D8554 + 4);
        uint32_t m = R32(WORD_805D7048);
        if (v < m) {
            g_charge(1);
            W32(SLOT_805D8554 + 4, m);
        }
        g_charge(3);
        if (R32(SLOT_805D8554 + 4) > 100) {
            g_charge(2);
            W32(SLOT_805D8554 + 4, 100);
        }
        g_charge(10);
        v = R32(SLOT_805D8554 + 4);
        W32(SLOT_805D854C + 4, (100u - v) >> 1);
        uint32_t cap = (100u - m) >> 1;
        if (R32(SLOT_805D854C + 4) > cap) {
            g_charge(1);
            W32(SLOT_805D854C + 4, cap);
        }
        g_charge(4);
        set_r3(0);
        g_set_gpr(4, SLOT_805D8554);
        g_set_gpr(5, SLOT_805D854C);
        g_call(SET_UP_TWO_SLOTS_8003E54C);
        g_charge(3);
        if (R32(WORD_805D8548) == 0xFFFFFFFFu) {
            g_charge(3);
            if (R32(SLOT_805D8554 + 4) == 100) {
                g_charge(2);
                W32(WORD_805D8548, 0);
            }
        }
    }
    g_charge(6);
    load_reg(31, f + 0x2C);
    g_set_gpr(1, sp);
}

// 8003AFA4 (object, f1 x): with t = 8004AC4C (the word at (the word at object + 4) +
// 8), when that word and t are not 0: v = 80058588 (object, x) and n = 800589E4
// (object, x); when v is not 0 the three words at v go to t + 0x54, + 0x58, + 0x5C;
// when n is not 0, 8007FC24 (t, n). By the shape a position (three singles) and
// something else taken at time x into t; a guess. Callers: 80055AC8 (in 800559B8),
// 80056954 (in 80055D88). Frame 0x20: f31 saved by stfd at +0x18 (and = x, first half,
// during the calls), r31 at +0x14 (= v), r30 at +0x10 (= t), r29 at +0xC (= object);
// f31 is loaded back from its slot at the end (first half). f1 = x (first half) before
// both calls taking it. r3 as the original leaves it. Time: 13, 1, 2, 3, 4, 3, 6 when
// v is not 0, 2, 2; 9 at the end.
void TakeAtTime_8003AFA4(void) {
    uint32_t obj = G_ARG(0);
    double x = g_fpr(1);
    g_charge(13);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    store_double(f + 0x18, g_fpr(31));
    g_set_fpr(31, x);
    save_reg(31, f + 0x14);
    save_reg(30, f + 0x10);
    save_reg(29, f + 0xC);
    g_set_gpr(29, obj);
    uint32_t w = R32(R32(obj + 4) + 8);
    set_r3(w);
    if (w != 0) {
        g_charge(1);
        g_call(CALL_8004AC4C);
        g_charge(2);
        uint32_t t = g_gpr(3);
        g_set_gpr(30, t);
        if (t != 0) {
            g_charge(3);
            g_set_fpr(1, x);
            set_r3(obj);
            g_call(CALL_80058588);
            g_charge(4);
            g_set_fpr(1, x);
            uint32_t v = g_gpr(3);
            g_set_gpr(31, v);
            set_r3(obj);
            g_call(CALL_800589E4);
            g_charge(3);
            uint32_t n = g_gpr(3);
            g_set_gpr(4, n);
            if (v != 0) {
                g_charge(6);
                W32(t + 0x54, R32(v));
                W32(t + 0x58, R32(v + 4));
                W32(t + 0x5C, R32(v + 8));
            }
            g_charge(2);
            if (n != 0) {
                g_charge(2);
                set_r3(t);
                g_call(CALL_8007FC24);
            }
        }
    }
    g_charge(9);
    g_set_fpr(31, load_double(f + 0x18));
    load_reg(31, f + 0x14);
    load_reg(30, f + 0x10);
    load_reg(29, f + 0xC);
    g_set_gpr(1, sp);
}

// 8003E964 (i): with s = 803E7C0C, i its low byte and B = s + i * 0x70: B's words +0x124
// and +0x128 = 100, +0x13C = 0, +0x140 = 1000, +0x144 = 0, +0x148 = 1000, +0x14C = 0,
// +0x150 = 0; then 8013CAA4 (the half-word at s + 0xE8, B + 0xF4, s + 2i + 0xEA), and
// when it gives 0, 80030788 (0) and 800308B8 (0x30, the byte at 805D7058, 0, 0x28, -1,
// 0xFF, 0xFF, 0). Then the words at s + 8i + 0x5B0 = 0 and + 0x5B4 = 0.0; 8013D0FC (the
// half-word at s + 0xE8, the half-word at s + 2i + 0xEA, s + 8i + 0x5B0), with the same
// two calls when it gives 0; then CopyTableSlot_8013CC18 (the half-word at s + 0xE8,
// the half-word at s + 2i + 0xEA, B + 0xF4). Half-words signed. By the calls the setup
// of slot i's saved settings (the 80030788/800308B8 pair looks like an error message,
// 0x30 and 0x28 being positions); a guess. Caller: 8003E94C (in 8003E7EC). Frame 0x20:
// r31 at +0x1C (= s), r30 at +0x18 (= i), r29 at +0x14 (= 2i, then s + 2i + 0xEA from
// the second part), r28 at +0x10 (= B + 0xF4). f0 = 0.0 (both halves) from the second
// part on. r3 as CopyTableSlot leaves it. Time: 32 (mulli 3), 2, 2 and 9 when 0, 13, 2,
// 2 and 9 when 0, 4, 9.
void SetUpSlot_8003E964(void) {
    uint32_t arg = G_ARG(0);
    const uint32_t s = STATE_803E7C0C;
    g_charge(32);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    g_set_gpr(8, 100);
    g_set_gpr(6, 0);
    save_reg(31, f + 0x1C);
    g_set_gpr(31, s);
    save_reg(30, f + 0x18);
    uint32_t i = arg & 0xFF;
    g_set_gpr(30, i);
    save_reg(29, f + 0x14);
    uint32_t two_i = (arg << 1) & 0x1FE;
    g_set_gpr(29, two_i);
    save_reg(28, f + 0x10);
    uint32_t b = s + i * 0x70;
    g_set_gpr(7, b);
    W32(b + 0x124, 100);
    uint32_t slot = b + 0xF4;
    g_set_gpr(28, slot);
    g_set_gpr(5, s + two_i + 0xEA);
    W32(b + 0x128, 100);
    g_set_gpr(4, slot);
    W32(b + 0x13C, 0);
    W32(b + 0x140, 1000);
    W32(b + 0x144, 0);
    W32(b + 0x148, 1000);
    W32(b + 0x14C, 0);
    W32(b + 0x150, 0);
    set_r3((uint32_t)(int32_t)(int16_t)R16(s + 0xE8));
    g_call(CALL_8013CAA4);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(2);
        set_r3(0);
        g_call_from(CALL_80030788, 0x8003E9E8);
        g_charge(9);
        g_set_gpr(4, R8(BYTE_805D7058));
        set_r3(0x30);
        g_set_gpr(5, 0);
        g_set_gpr(6, 0x28);
        g_set_gpr(7, 0xFFFFFFFFu);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call_from(CALL_800308B8, 0x8003EA0C);
    }
    g_charge(13);
    uint32_t e = s + (i << 3);
    W32(e + 0x5B0, 0);
    uint32_t half = s + two_i + 0xEA;
    g_set_gpr(29, half);
    g_set_gpr(5, e + 0x5B0);
    uint32_t zero_bits = R32(ZERO_805DA0E8);
    g_set_fpr_single(0, load_single(ZERO_805DA0E8));
    W32(e + 0x5B4, zero_bits);
    g_set_gpr(4, (uint32_t)(int32_t)(int16_t)R16(half));
    set_r3((uint32_t)(int32_t)(int16_t)R16(s + 0xE8));
    g_call(CALL_8013D0FC);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(2);
        set_r3(0);
        g_call_from(CALL_80030788, 0x8003EA50);
        g_charge(9);
        g_set_gpr(4, R8(BYTE_805D7058));
        set_r3(0x30);
        g_set_gpr(5, 0);
        g_set_gpr(6, 0x28);
        g_set_gpr(7, 0xFFFFFFFFu);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call_from(CALL_800308B8, 0x8003EA74);
    }
    g_charge(4);
    set_r3((uint32_t)(int32_t)(int16_t)R16(s + 0xE8));
    g_set_gpr(5, slot);
    g_set_gpr(4, (uint32_t)(int32_t)(int16_t)R16(half));
    g_call(COPY_TABLE_SLOT_8013CC18);
    g_charge(9);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    load_reg(28, f + 0x10);
    g_set_gpr(1, sp);
}

// 8003EB38 (p): a matrix record M (0x44 bytes, in this function's frame at +0x68) is
// copied from p with CopyWords21From4 (p, M); a vector (0, 0, 5) is written at +8;
// 80075648 (M); M's first word, when 1, becomes 2; the vector is copied to M + 0x34
// (frame +0x9C) and 1.0 written after it (+0xA8); 800792E4 (M, pi / 2); a second
// record N at frame +0x14: 80075648 (N), 800793C0 (N, pi); 80075F08 (M, N, M);
// 80078AC8 (M); 8013DD44 (p, M). By the calls a camera or object matrix rebuilt from a
// position 5 units along an axis and two quarter / half turns; a guess (80075648 sets a
// matrix up, 800792E4 and 800793C0 by their float argument make rotations, 80075F08
// multiplies). Caller: 8003EB04 (in 8003EAA8). Frame 0xD0: r31 at +0xCC (= p). Float
// registers before the calls: f1 = 0.0 and f0 = 5.0 (both halves) for the first
// 80075648, f0 = 1.0 and f1 = pi / 2 for 800792E4, f1 = pi for 800793C0; then as the
// callees leave them. r3 as 8013DD44 leaves it. Time: 7, 7, 3, 2 when the word is 1,
// 11, 2, 3, 4, 2, 3, 6.
void RebuildMatrix_8003EB38(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0xD0);
    uint32_t f = sp - 0xD0;
    const uint32_t m = f + 0x68, n = f + 0x14;
    g_set_gpr(4, m);
    save_reg(31, f + 0xCC);
    g_set_gpr(31, p);
    g_call(COPY_WORDS21_8013DD18);
    g_charge(7);
    uint32_t zero = R32(ZERO_805DA0E8), five = R32(K5_805DA0FC);
    g_set_fpr_single(1, load_single(ZERO_805DA0E8));
    set_r3(m);
    g_set_fpr_single(0, load_single(K5_805DA0FC));
    W32(f + 8, zero);
    W32(f + 0xC, zero);
    W32(f + 0x10, five);
    g_call_from(CALL_80075648, 0x8003EB6C);
    g_charge(3);
    if ((int32_t)R32(m) == 1) {
        g_charge(2);
        W32(m, 2);
    }
    g_charge(11);
    uint32_t v0 = R32(f + 8);
    set_r3(m);
    uint32_t v1 = R32(f + 0xC);
    uint32_t v2 = R32(f + 0x10);
    uint32_t one = R32(ONE_805DA100);
    g_set_fpr_single(0, load_single(ONE_805DA100));
    W32(f + 0x9C, v0);
    g_set_fpr_single(1, load_single(HALF_PI_805DA104));
    W32(f + 0xA0, v1);
    W32(f + 0xA4, v2);
    W32(f + 0xA8, one);
    g_set_gpr(5, v0);
    g_set_gpr(4, v1);
    g_call(CALL_800792E4);
    g_charge(2);
    set_r3(n);
    g_call_from(CALL_80075648, 0x8003EBB4);
    g_charge(3);
    g_set_fpr_single(1, load_single(PI_805DA108));
    set_r3(n);
    g_call(CALL_800793C0);
    g_charge(4);
    set_r3(m);
    g_set_gpr(4, n);
    g_set_gpr(5, m);
    g_call(CALL_80075F08);
    g_charge(2);
    set_r3(m);
    g_call(CALL_80078AC8);
    g_charge(3);
    set_r3(p);
    g_set_gpr(4, m);
    g_call(CALL_8013DD44);
    g_charge(6);
    load_reg(31, f + 0xCC);
    g_set_gpr(1, sp);
}
