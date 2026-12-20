// Round 11 batch g: functions of 801395DC-8013DFCC that call other game functions and
// use float registers.
//
// Float rules (docs/NATIVE.md, "Getting a function exact"): each fadds/fsubs/fmuls/
// fdivs/frsp result through g_single; the second factor of fmuls rounded to 25 bits as
// this CPU takes it (a factor that is an argument may not be a single); double fmul as
// the reference does it (a denormal result made a zero in the game's non-IEEE mode);
// singles moved through memory as bits; every float register the original touches set
// as it leaves it (lfs and single arithmetic: both halves; lfd, fmr, fabs and double
// arithmetic: the first half only). A register set before a call is left to the callee.
// An unsigned word w is made a single the usual way: the double with the words
// 43300000, w (2^52 + w) built in the stack frame, less 2^52, rounded to single.
//
// Time and stack frames: as in calls_r11g.c (each function's own blocks; the original's
// frame built around its calls). `divwu` counts 40, `fdivs` 17, `mulli` 3, `mtctr` and
// `mtlr` 2.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FILL_80003100 = 0x80003100,              // (to, byte, size), not native
    BYTE_805D8794_8005E9E8 = 0x8005E9E8,     // GetByte805D8794 (native)
    BYTE_805D877F_8005E9D8 = 0x8005E9D8,     // Global805D877F (native)
    COPY_TABLE_SLOT_8013CC18 = 0x8013CC18,   // (a, b, to) -> 0 or not (native)
    CALLEE_80157158 = 0x80157158,            // not native
    CVT_FP2UNSIGNED_8001E44C = 0x8001E44C,   // __cvt_fp2unsigned (f1) -> r3
    COPY_WORDS21_8013DD18 = 0x8013DD18,      // CopyWords21From4 (native)
    CALLEE_80075964 = 0x80075964,            // (to, from), not native
    VEC3_THROUGH_TRANSFORM_8007568C = 0x8007568C,  // (to, m, v) (native)

    COUNT_805D92B4 = 0x805D92B4,  // r13 - 0x5CCC
    LIMIT_805D92B8 = 0x805D92B8,  // r13 - 0x5CC8
    WORD_805D93B0 = 0x805D93B0,   // r13 - 0x5BD0
    ZERO_805DB758 = 0x805DB758,   // the single 0.0 (r2 - 0x6288)
    MAGIC_805DB760 = 0x805DB760,  // the double 2^52 (r2 - 0x6280)
    ONE_805DB7A8 = 0x805DB7A8,    // the single 1.0 (r2 - 0x6238)
    K1024_805DB818 = 0x805DB818,  // the double 1024.0 (r2 - 0x61C8)
    K1_5_805DB820 = 0x805DB820,   // the double 1.5 (r2 - 0x61C0)
    K3_805DB828 = 0x805DB828,     // the double 3.0 (r2 - 0x61B8)
    K640_805DB870 = 0x805DB870,   // the single 640.0 (r2 - 0x6170)
    K448_805DB874 = 0x805DB874,   // the single 448.0
    K0_1_805DB878 = 0x805DB878,   // the single 0.1
    ZERO_805DB87C = 0x805DB87C,   // the single 0.0
    K320_805DB880 = 0x805DB880,   // the single 320.0
    K224_805DB884 = 0x805DB884,   // the single 224.0
    MAGIC_805DB888 = 0x805DB888,  // the double 2^52
    ONE_805DB860 = 0x805DB860,    // the single 1.0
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

// lfd: the 64 bits at addr.
static double load_double(uint32_t addr) {
    uint64_t bits = ((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// stfs of a single result: its bits.
static void store_single(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// fabs: the sign bit cleared, nothing else changed (as the reference does it).
static double abs_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    bits &= 0x7FFFFFFFFFFFFFFFull;
    memcpy(&value, &bits, sizeof value);
    return value;
}

// A double result in the game's non-IEEE mode: a denormal becomes a zero of its sign
// (the reference's force_double).
static double double_result(double value) {
    if (fpclassify(value) == FP_SUBNORMAL)
        return copysign(0.0, value);
    return value;
}

// The second factor of fmuls as the CPU takes it: rounded to 25 bits. Changes nothing
// when the factor is a single already. As round_to_25_bits in floats_r10f.c, after the
// reference's force_25_bit.
static double round_to_25_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint64_t fraction = bits & 0x000FFFFFFFFFFFFFull;
    uint64_t keep = 0xFFFFFFFFF8000000ull, round = 0x0000000008000000ull;
    if ((bits & 0x7FF0000000000000ull) == 0 && fraction != 0) {
        unsigned shift = (unsigned)__builtin_clzll(fraction) - 11;
        if (shift < 28) {
            keep = ~((1ull << (27 - shift)) - 1);
            round >>= shift;
        } else {
            keep = ~0ull;
            round = 0;
        }
    }
    bits = (bits & keep) + (bits & round);
    memcpy(&value, &bits, sizeof value);
    return value;
}

// The back chain and the return address of a frame of `size` bytes; returns the
// caller's sp.
static uint32_t open_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    return sp;
}

// 801395DC () : a step of a fade, by the look of it. When GetByte805D8794 and
// Global805D877F both give a non-zero low byte, the count at 805D92B4 goes up by one and
// r3 is its old value. Otherwise, when the count is below the limit at 805D92B8
// (unsigned), it goes up by one, CopyTableSlot_8013CC18 (0, 0, t) fills a temporary t at
// the frame's +8, and 80157158 is called with r3 = the word at 805D93B0, r4 = (255 *
// (limit - count)) / limit (unsigned, 0 for a limit of 0, as the reference divides) in the
// top byte, r5 = 43300000, r6 = the limit (read again), f1 = f3 = 0.0, f2 and f4 = the
// words at t+0xC and t+8 as singles; r3 as it leaves it. When the count is not below,
// r3 is the count. Caller: 80035D04 (in 80035BD4). Frame 0x90 (no saved registers):
// the conversion's words at +0x78..+0x84. Float registers (only on the call's path, set
// before the call, then as the callee leaves them): f0 = the second conversion's double
// (first half), f1 = 0.0 (both halves), f2 and f4 the singles (both), f3 = 0.0 (first
// half, fmr). Time: 4, 2; 1, 2 (second test); 4 and 5 (both set); else 4, then 5 (not
// below) or 6, 63 (divwu 40, mulli 3) and 5.
void FadeStep_801395DC(void) {
    g_charge(4);
    uint32_t sp = open_frame(0x90), frame = sp - 0x90;
    g_set_gpr(1, frame);
    g_call(BYTE_805D8794_8005E9E8);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        g_call(BYTE_805D877F_8005E9D8);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(4);
            uint32_t count = g_read32(COUNT_805D92B4);
            g_write32(COUNT_805D92B4, count + 1);
            G_RETURN(count);
            g_set_gpr(1, sp);
            g_charge(5);
            return;
        }
    }
    g_charge(4);
    uint32_t count = g_read32(COUNT_805D92B4);
    uint32_t limit = g_read32(LIMIT_805D92B8);
    if (count >= limit) {
        G_RETURN(count);
        g_set_gpr(1, sp);
        g_charge(5);
        return;
    }
    g_charge(6);
    g_write32(COUNT_805D92B4, count + 1);
    g_set_gpr(3, 0);
    g_set_gpr(4, 0);
    g_set_gpr(5, frame + 8);
    g_call(COPY_TABLE_SLOT_8013CC18);
    g_charge(63);
    uint32_t r6 = g_read32(LIMIT_805D92B8);
    uint32_t now = g_read32(COUNT_805D92B4);
    uint32_t w14 = g_read32(frame + 0x14);
    uint32_t w10 = g_read32(frame + 0x10);
    uint32_t level = (r6 - now) * 0xFF;
    double zero = load_single(ZERO_805DB758);
    g_write32(frame + 0x7C, w14);
    double magic = load_double(MAGIC_805DB760);
    level = r6 == 0 ? 0 : level / r6;
    g_write32(frame + 0x78, 0x43300000u);
    uint32_t r3 = g_read32(WORD_805D93B0);
    float f2 = g_single(load_double(frame + 0x78) - magic);
    g_write32(frame + 0x84, w10);
    g_write32(frame + 0x80, 0x43300000u);
    double f0 = load_double(frame + 0x80);
    float f4 = g_single(f0 - magic);
    g_set_gpr(3, r3);
    g_set_gpr(4, level << 24);
    g_set_gpr(5, 0x43300000u);
    g_set_gpr(6, r6);
    g_set_gpr(0, level);
    g_set_fpr(0, f0);
    g_set_fpr_single(1, zero);
    g_set_fpr_single(2, f2);
    g_set_fpr(3, zero);
    g_set_fpr_single(4, f4);
    g_call(CALLEE_80157158);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8013A2A0 (p) -> 4: the 0x120 bytes at p+0x68 zeroed (80003100), then in each of the
// four 0x48-byte records there, the byte at +4 = 0xFF and the singles at +0x40, +0x3C,
// +0x34, +0x24, +0x1C = 1.0 (in that order). The count is worked out as the original
// does it, (0x120 + 0x47) / 0x48, and is left in r3. Caller: 80139BCC (in 80139B04).
// Frame 0x10: r31 at sp - 4 (= p) during the call. Float register: f0 = 1.0 (both
// halves). Time: 9 before the call, 49 (divwu 40), 4; with fewer than 8 records (always)
// 2 and 8 per record; 6 at the end. The original also has a pass of eight records
// (50, then 2), and a skip when the area's end wraps past 2^32: written out, never run.
void ResetRecords48_8013A2A0(void) {
    uint32_t p = G_ARG(0);
    uint32_t s31 = g_gpr(31);
    g_charge(9);
    uint32_t sp = open_frame(0x10);
    g_write32(sp - 4, s31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    g_set_gpr(3, p + 0x68);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x120);
    g_call(FILL_80003100);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(49);
    uint32_t one = g_read32(ONE_805DB7A8);
    double one_value = load_single(ONE_805DB7A8);
    uint32_t at = p + 0x68, end = at + 0x120;
    uint32_t n = (end + 0x47 - at) / 0x48;
    if (at < end) {
        g_charge(4);
        uint32_t passes = n >> 3;
        bool rest = true;
        if (passes != 0) {
            for (uint32_t k = 0; k < passes * 8; k++, at += 0x48) {
                if (k % 8 == 0)
                    g_charge(50);
                g_write8(at + 4, 0xFF);
                g_write32(at + 0x40, one);
                g_write32(at + 0x3C, one);
                g_write32(at + 0x34, one);
                g_write32(at + 0x24, one);
                g_write32(at + 0x1C, one);
            }
            g_charge(2);
            n &= 7;
            rest = n != 0;
        }
        if (rest) {
            g_charge(2);
            for (uint32_t k = 0; k < n; k++, at += 0x48) {
                g_charge(8);
                g_write8(at + 4, 0xFF);
                g_write32(at + 0x40, one);
                g_write32(at + 0x3C, one);
                g_write32(at + 0x34, one);
                g_write32(at + 0x24, one);
                g_write32(at + 0x1C, one);
            }
        }
    }
    g_set_fpr_single(0, one_value);
    g_charge(6);
    G_RETURN(n);
}

// 8013D368 (f1 a, f2 b) -> __cvt_fp2unsigned (1024 (1.5 |a| + 3 |b|) rounded to single)
// & 0x7FF: 3 |b| a double product, 1.5 |a| added in one fused step, times 1024 (double),
// then frsp. Caller: 8013D54C (in 8013D4E0). Frame 0x10 (no saved registers) around the
// call. Float registers, set before the call: f0 = the fused sum, f2 = 1024.0, f3 = |b|,
// f4 = |a| (first halves); f1 = the single (both halves); then as the callee leaves
// them. Time: 13 before the call, 6 after.
void ScaledAbsSumTo11Bits_8013D368(void) {
    double a = g_fpr(1), b = g_fpr(2);
    g_charge(13);
    uint32_t sp = open_frame(0x10);
    double f3 = abs_bits(b);
    double three = load_double(K3_805DB828);
    double f4 = abs_bits(a);
    double half3 = load_double(K1_5_805DB820);
    double k1024 = load_double(K1024_805DB818);
    double f0 = double_result(three * f3);
    f0 = fma(half3, f4, f0);
    double f1 = double_result(k1024 * f0);
    float single = g_single(f1);
    g_set_fpr(0, f0);
    g_set_fpr_single(1, single);
    g_set_fpr(2, k1024);
    g_set_fpr(3, f3);
    g_set_fpr(4, f4);
    g_set_gpr(1, sp - 0x10);
    g_call(CVT_FP2UNSIGNED_8001E44C);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) & 0x7FF);
}

// 8013DFCC (p, q, f1 x, f2 y, f3 z): a screen position (x, y in 0..1 of 640 x 448)
// through the camera of p into a vector at q, by the look of it. r = the word at the
// address at p+0x68 (a camera record?), its kind the word at r+0. Kinds 0x64-0x65 take
// d = 0.1; kinds 0x66-0x67 take d = (the single at r+0x68) * (the word at p+0xC as a
// single) / 640; any other kind zeroes the three singles at q (+8, +4, +0 in that order)
// and returns r. Otherwise, with m = (the word at p+0xC as a single) / 640: when z is
// 0.0, a vector at the frame's +8 = ((640 x - 320) / r[0x6C], (448 y - 224) / r[0x70],
// 0.0); else ((640 x - 320) / r[0x6C] / z, (448 y - 224) / r[0x70] / z, d (1 + z) / z /
// (m m)), the third written twice (first d (1 + z) / z). Then CopyWords21From4_8013DD18
// (r, s), 80075964 (u, s) and Vec3_ThroughTransformByKind_8007568C (q, u, v) with
// temporaries s at +0x68, u at +0x14 and v at +8; r3 as the last callee leaves it.
// Callers: 80112644, 80112698 (both in 80111FBC), 8012E508 (in 8012E300), 8012F030 (in
// 8012EF34). Frame 0xD0: r31 at sp - 4 (= q) during the calls; the conversion's words
// 43300000 and the word at p+0xC at +0xC0 and +0xC4 (written again for kinds 0x66-0x67).
// Float registers: before the branch f4 = 640.0, f6 = 640 x, f1 = the word as a single,
// f0 = 448.0, f7 = 448 y, f9 = m (both halves), f5 = 2^52 (first half); then per path as
// written below; on the paths with calls, all set before the first call and then as the
// callees leave them. Time: 38 (fdivs 17); 2, then 1 to the zeroing or 2 (0x64-0x65) on
// one side, 2, then 5 to the zeroing or 1 and 24 (0x66-0x67, fdivs) on the other; the
// zeroing 5 and 6; else 3, then 117 (z not 0, six fdivs) or 43 (z 0, two fdivs), and 2,
// 3, 4 before the calls and 6.
void ScreenToCameraVector_8013DFCC(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    double x = g_fpr(1), y = g_fpr(2), z = g_fpr(3);
    uint32_t s31 = g_gpr(31);
    g_charge(38);
    uint32_t sp = open_frame(0xD0), frame = sp - 0xD0;
    double k640 = load_single(K640_805DB870);
    double magic = load_double(MAGIC_805DB888);
    float f6 = g_single(k640 * round_to_25_bits(x));
    g_write32(sp - 4, s31);
    uint32_t w = g_read32(p + 0xC);
    uint32_t camera = g_read32(p + 0x68);
    g_write32(frame + 0xC4, w);
    uint32_t r = g_read32(camera);
    g_write32(frame + 0xC0, 0x43300000u);
    int32_t kind = (int32_t)g_read32(r);
    float f1 = g_single(load_double(frame + 0xC0) - magic);
    double k448 = load_single(K448_805DB874);
    float f7 = g_single(k448 * round_to_25_bits(y));
    float f9 = g_single((double)f1 / k640);
    g_set_fpr_single(4, k640);
    g_set_fpr(5, magic);
    g_set_fpr_single(6, f6);
    g_set_fpr_single(7, f7);
    g_set_fpr_single(9, f9);

    bool zeroing;
    double f8 = 0.0;
    if (kind >= 0x66) {
        g_charge(2);
        if (kind >= 0x68) {
            zeroing = true;
        } else {
            g_charge(1 + 24);
            g_write32(frame + 0xC4, w);
            double field68 = load_single(r + 0x68);
            g_write32(frame + 0xC0, 0x43300000u);
            float conv = g_single(load_double(frame + 0xC0) - magic);
            float prod = g_single(field68 * (double)conv);
            f8 = g_single((double)prod / k640);
            g_set_fpr_single(1, field68);
            g_set_fpr_single(0, prod);
            g_set_fpr_single(8, f8);
            zeroing = false;
        }
    } else {
        g_charge(2);
        if (kind >= 0x64) {
            g_charge(2);
            f8 = load_single(K0_1_805DB878);
            g_set_fpr_single(1, f1);
            g_set_fpr_single(0, k448);
            g_set_fpr_single(8, f8);
            zeroing = false;
        } else {
            g_charge(1);
            zeroing = true;
        }
    }
    if (zeroing) {
        g_charge(5);
        uint32_t zero_bits = g_read32(ZERO_805DB87C);
        g_set_fpr_single(0, load_single(ZERO_805DB87C));
        g_set_fpr_single(1, f1);
        g_write32(q + 8, zero_bits);
        g_write32(q + 4, zero_bits);
        g_write32(q + 0, zero_bits);
        G_RETURN(r);
        g_charge(6);
        return;
    }

    g_charge(3);
    double zero = load_single(ZERO_805DB87C);
    if (!(zero == z)) {
        g_charge(117);
        double k320 = load_single(K320_805DB880);
        float m2 = g_single((double)f9 * round_to_25_bits((double)f9));
        double one = load_single(ONE_805DB860);
        float dx = g_single((double)f6 - k320);
        double field6c = load_single(r + 0x6C);
        float zp1 = g_single(one + z);
        double k224 = load_single(K224_805DB884);
        float vx = g_single((double)dx / field6c);
        vx = g_single((double)vx / z);
        store_single(frame + 8, vx);
        float t = g_single((double)zp1 / z);
        double field70 = load_single(r + 0x70);
        float dy = g_single((double)f7 - k224);
        t = g_single(f8 * round_to_25_bits((double)t));
        float vy = g_single((double)dy / field70);
        store_single(frame + 0x10, t);
        vy = g_single((double)vy / z);
        float vz = g_single((double)t / (double)m2);
        store_single(frame + 0xC, vy);
        store_single(frame + 0x10, vz);
        g_set_fpr_single(0, vz);
        g_set_fpr_single(1, t);
        g_set_fpr_single(2, vy);
        g_set_fpr_single(4, dy);
        g_set_fpr_single(5, dx);
    } else {
        g_charge(43);
        double k320 = load_single(K320_805DB880);
        double k224 = load_single(K224_805DB884);
        float dx = g_single((double)f6 - k320);
        double field6c = load_single(r + 0x6C);
        float dy = g_single((double)f7 - k224);
        float vx = g_single((double)dx / field6c);
        store_single(frame + 8, vx);
        double field70 = load_single(r + 0x70);
        float vy = g_single((double)dy / field70);
        g_write32(frame + 0x10, g_read32(ZERO_805DB87C));
        store_single(frame + 0xC, vy);
        g_set_fpr_single(0, vy);
        g_set_fpr_single(1, dy);
        g_set_fpr_single(2, field6c);
        g_set_fpr_single(3, dx);
        g_set_fpr_single(4, zero);
    }

    g_charge(2);
    g_set_gpr(1, frame);
    g_set_gpr(31, q);
    g_set_gpr(3, r);
    g_set_gpr(4, frame + 0x68);
    g_set_gpr(5, 0x43300000u);
    g_set_gpr(6, w);
    g_call(COPY_WORDS21_8013DD18);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x68);
    g_call(CALLEE_80075964);
    g_charge(4);
    g_set_gpr(3, q);
    g_set_gpr(4, frame + 0x14);
    g_set_gpr(5, frame + 8);
    g_call(VEC3_THROUGH_TRANSFORM_8007568C);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(6);
}
