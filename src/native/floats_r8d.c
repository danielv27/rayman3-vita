// Float functions of round 8 batch d: three reads of a float field, a value cut down
// to a whole multiple of a step, a scaled vector of an object, the step between an
// object's two transforms made n times as long, and the two table-driven random
// numbers in a range that stand beside Random_InRange_8008E9EC (call_wrappers_r7b.c).
//
// Floats: every fadds/fsubs/fmuls/fdivs result is rounded once through g_single, which
// also applies the game's non-IEEE mode; the one fused operation (fmadds in 8008EA74)
// is not treated so, as in the reference. Float bits move through memory with memcpy.
// Each function leaves every float register its original writes as the original leaves
// it (the comment of each says which, and with what): code that runs later may read
// one. A register set by lfs or by single arithmetic gets both halves
// (g_set_fpr_single); one set by lfd, fneg or fmr only the first (g_set_fpr), as on
// this CPU and in the reference.
//
// Time: each function's own blocks, as the generated code charges them (fdivs counts
// 17, mulhwu 5, mulli 3, divwu 40, mtspr 2); the block with a call is charged before
// it and the callee passes its own time. Callers named are all direct callers
// (tools/blocks.py --callers).
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FIELD_ADDRESS34_8002CB28 = 0x8002CB28,                 // (p) -> p + 0x34
    TRANSFORM_SET_TRANSLATION_DIFF_800854A4 = 0x800854A4,  // (t, a, b): translation = a - b
    RANDOM_STATE_80436924 = 0x80436924,                    // see Random_InRange_8008E964
    TICK_805D8A60 = 0x805D8A60,                            // .sbss (r13 - 0x6520): a word
    ZERO_805DA8D8 = 0x805DA8D8,                            // the single 0.0 (.sdata2)
    SIGNED_MAGIC_805DA8F0 = 0x805DA8F0,                    // the double 2^52 + 2^31 (.sdata2)
    UNSIGNED_MAGIC_805DA950 = 0x805DA950,                  // the double 2^52 (.sdata2)
};

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// float_fields_r2e.c.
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

static double load_double(uint32_t addr) {
    uint64_t bits = ((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// The double whose high word is 0x43300000 and whose low word is `low`: 2^52 + low, the
// compiler's way to make an integer a float (the constant it then subtracts is 2^52
// for an unsigned integer, 2^52 + 2^31 for a signed one with its top bit flipped).
static double two_to_52_plus(uint32_t low) {
    uint64_t bits = 0x4330000000000000ull | low;
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// fctiwz as the reference does it: toward zero; a NaN and values below the range give
// 0x80000000, values of 2^31 and above 0x7FFFFFFF. As in cursor_table_fc_r3b.c.
static uint32_t to_int_toward_zero(double value) {
    if (isnan(value))
        return 0x80000000u;
    double t = trunc(value);
    if (t >= 2147483648.0)
        return 0x7FFFFFFFu;
    if (t < -2147483648.0)
        return 0x80000000u;
    return (uint32_t)(int32_t)t;
}

// The second factor of a single-precision multiply as the CPU takes it: its
// significand rounded to 25 bits (by adding the first dropped bit). Changes nothing
// when the factor is a single already. As round_to_25_bits in float_square.c, after
// the reference's force_25_bit.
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

// fmadds (a * c + b, one rounding) with two single factors and an addend that comes in
// a register as a double. When the addend is a single, which every caller read passes,
// this is g_fmadds. When it is not, the reference's way (DolRecomp's ppc_fma, rounding
// to nearest): the fused result in double, moved one step when it lies exactly halfway
// between two singles and is not exact (so that the rounding to single that follows
// goes the way one rounding of the exact value would), then rounded to single. No
// call in the recorded runs takes that second way: it rests on reading.
static float fmadds_wide_addend(float a, float c, double b) {
    if ((double)(float)b == b)
        return g_fmadds(a, c, (float)b);
    double result = fma((double)a, (double)c, b);
    uint64_t bits;
    memcpy(&bits, &result, sizeof bits);
    if ((bits & 0x000000001FFFFFFFull) == 0x0000000010000000ull) {
        double rest = b - result;
        double back = result + rest;
        double error = fma((double)a, (double)c, rest) + (b - back);
        if (error != 0.0) {
            bits = (error > 0.0) == (result > 0.0) ? bits + 1 : bits - 1;
            memcpy(&result, &bits, sizeof result);
        }
    }
    return (float)result;
}

// 800856C0 (p) -> the float at p + 0x14, in f1. Callers: 80081CC0 (in 80081C74),
// 80083378 (in 800832FC). Leaves f1 only (the float, both halves). Time: 2.
void GetFloat14_800856C0(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(G_ARG(0) + 0x14));
}

// 800856EC (p) -> minus the float at p + 0x14, in f1 (the sign bit turned over, also
// of a zero or a NaN). Caller: 8008336C (in 800832FC). Leaves f0 = the float as read
// (both halves) and f1 = its negative (first half only: fneg leaves the second half
// of f1 as it was). Time: 3.
void GetFloat14Negated_800856EC(void) {
    g_charge(3);
    double value = load_single(G_ARG(0) + 0x14);
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    bits ^= 0x8000000000000000ull;
    double negated;
    memcpy(&negated, &bits, sizeof negated);
    g_set_fpr_single(0, value);
    g_set_fpr(1, negated);
}

// 80088BA4 (p, q) -> a float in f1: 0.0 (read from 805DA8D8) when q is null, or when
// bit 0x80 of the word at p + 8 is clear; otherwise the float at p + 0x1C. With q null
// p is not read. r3 is left as it came. Callers: 8007FA0C and 8007FA44 (in 8007E9D8),
// 80080D00 (in 8008053C), 8008383C and 80083DBC (in 800832FC), 80084D8C (in 80084998).
// Leaves f1 only (both halves). Time: 4 for a null q, 6 with the bit clear, 8 with it
// set.
void Float1CIfBit80_80088BA4(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    if (q == 0) {
        g_charge(4);
        g_set_fpr_single(1, load_single(ZERO_805DA8D8));
        return;
    }
    uint32_t flags = g_read32(p + 8);
    double zero = load_single(ZERO_805DA8D8);
    if ((flags & 0x80) == 0) {
        g_charge(6);
        g_set_fpr_single(1, zero);
    } else {
        g_charge(8);
        g_set_fpr_single(1, load_single(p + 0x1C));
    }
}

// 8008A170 (f1 = x, f2 = step) -> x cut down to a whole multiple of step, in f1: x /
// step rounded to single (fdivs), made an integer toward zero (fctiwz), that integer
// made a single again (through 2^52 + 2^31, read from 805DA8F0), times step (fmuls; a
// step that is not a single is first rounded to 25 bits, as the CPU does). A step of 0
// or a quotient outside the 32-bit range goes through the integer's limits as on the
// CPU. Callers: 8008A1D4, 8008A1E4, 8008A1F4 (in 8008A1AC: the three parts of a
// vector, each with the same step). The original keeps the integer in its stack frame
// (below the caller's stack pointer; not reproduced).
// Leaves f0 = the whole number of steps as a single, f1 = the result (both halves
// each); f2 is not written. Time: 31.
void FloorToStep_8008A170(void) {
    g_charge(31);
    double x = g_fpr(1), step = g_fpr(2);
    float quotient = g_single(x / step);
    double magic = load_double(SIGNED_MAGIC_805DA8F0);
    uint32_t whole = to_int_toward_zero((double)quotient);
    float steps = g_single(two_to_52_plus(whole ^ 0x80000000u) - magic);
    float result = g_single((double)steps * round_to_25_bits(step));
    g_set_fpr_single(0, (double)steps);
    g_set_fpr_single(1, (double)result);
}

// 8008AD10 (out, obj, flag, f1 = x): out[0..2] = (x * the float at obj + 0x15C) * the
// three floats at obj + 0x17C; then, when the low byte of flag is not 0, each of
// out[0..2] is read back and multiplied by the float at obj + 0x16C (read again for
// each). Reads and writes in the original's order: obj + 0x15C and + 0x17C, out[0]
// written, obj + 0x180, out[1] written, obj + 0x184, out[2] written. r3 is left as it
// came (out). What obj is and what the floats are is not known (a direction and two
// scales, by the look of it; a guess). Callers: 80087B40 (in 80087B20), 8008ADB0 (in
// 8008AD78).
// Leaves f0 = the last value stored at out + 8, f2 = the float at obj + 0x15C, and f1 =
// x * that float (flag byte 0) or the float at obj + 0x16C (otherwise); both halves
// each. Time: 13 with the flag byte 0, 26 otherwise.
void Object_ScaledVec17C_8008AD10(void) {
    uint32_t out = G_ARG(0), obj = G_ARG(1), flag = G_ARG(2);
    double x = g_fpr(1);
    double scale = load_single(obj + 0x15C);
    double part = load_single(obj + 0x17C);
    float factor = g_single(x * scale);
    float value = g_single((double)factor * part);
    store_float(out + 0, value);
    part = load_single(obj + 0x180);
    value = g_single((double)factor * part);
    store_float(out + 4, value);
    part = load_single(obj + 0x184);
    value = g_single((double)factor * part);
    store_float(out + 8, value);
    if ((flag & 0xFF) == 0) {
        g_charge(13);
        g_set_fpr_single(0, (double)value);
        g_set_fpr_single(1, (double)factor);
        g_set_fpr_single(2, scale);
        return;
    }
    g_charge(26);
    double second = 0.0;
    for (uint32_t i = 0; i < 3; i++) {
        second = load_single(obj + 0x16C);
        part = load_single(out + 4 * i);
        value = g_single(second * part);
        store_float(out + 4 * i, value);
    }
    g_set_fpr_single(0, (double)value);
    g_set_fpr_single(1, second);
    g_set_fpr_single(2, scale);
}

// 8008B064 (p, n) -> n with its top bit turned over (what the original leaves in r3;
// declared INT for that, though neither caller reads it): the object p has two
// transform records, at p + 0x78 and p + 0xCC (object_transforms_r4c.c; their
// translations are at +0x34, fetched with FieldAddress34). With d = translation of
// (p + 0xCC) - translation of (p + 0x78), three floats, and n a signed integer made a
// single: the translation of (p + 0x78) is set to translation of (p + 0xCC) - n * d
// (Transform_SetTranslationDiff_800854A4 (p + 0x78, that translation, n * d)), and
// then the three floats at p + 0x3C are each multiplied by n, in place. So the step
// from the one transform to the other becomes n times as long, and so does the vector
// at +0x3C. That p + 0x78 is the previous and p + 0xCC the current transform, and the
// vector a speed, is a guess. Callers: 8007E898 (in 8007E808), 8007E950 (in 8007E8C4).
//
// Frame 0x60, as the original's: back chain, return address, r31 at +0x5C, r30 +0x58,
// r29 +0x54, r28 +0x50 (r28 = p, r29 = n, r30 = p + 0x78, r31 = the first callee's
// result from the second call on); d at +8 to +0x13, then n * d over it, which is
// handed to the third callee; the three words-pairs it makes n a float from at +0x18 to
// +0x2F and, after the call, at +0x30 to +0x47; each written where and when the
// original writes it. r1 is the frame during the calls. The callee is called with f0 to
// f5 as the original has them.
// Leaves f0 = the last value stored at p + 0x44, f1 = n as a single, f2 = the value
// stored at p + 0x3C (both halves each), f3 = 2^52 + 2^31 (first half only), and f4 =
// d[2], f5 = d[1] (both halves) unless the callee changes them.
// Time: 12 before the first call, 3 before the second, 37 before the third, 33 after.
void Object_ScaleStep_8008B064(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x60, temp = frame + 8;
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x5C, g_gpr(31));
    g_write32(frame + 0x58, g_gpr(30));
    g_write32(frame + 0x54, g_gpr(29));
    g_set_gpr(29, n);
    g_write32(frame + 0x50, g_gpr(28));
    g_set_gpr(28, p);
    g_set_gpr(30, p + 0x78);
    g_set_gpr(1, frame);
    g_charge(12);
    g_set_gpr(3, p + 0x78);
    g_call(FIELD_ADDRESS34_8002CB28);
    uint32_t before = g_gpr(3);
    g_set_gpr(31, before);
    g_charge(3);
    g_set_gpr(3, p + 0xCC);
    g_call(FIELD_ADDRESS34_8002CB28);
    uint32_t now = g_gpr(3);
    g_charge(37);
    uint32_t flipped = n ^ 0x80000000u;
    double d[3];
    d[0] = load_single(now + 0);
    d[0] = (double)g_single(d[0] - load_single(before + 0));
    g_write32(frame + 0x1C, flipped);
    g_write32(frame + 0x18, 0x43300000u);
    store_float(temp + 0, (float)d[0]);
    double magic = load_double(SIGNED_MAGIC_805DA8F0);
    float count = g_single(two_to_52_plus(flipped) - magic);
    d[1] = load_single(now + 4);
    d[1] = (double)g_single(d[1] - load_single(before + 4));
    g_write32(frame + 0x24, flipped);
    g_write32(frame + 0x20, 0x43300000u);
    store_float(temp + 4, (float)d[1]);
    g_write32(frame + 0x2C, flipped);
    d[2] = load_single(now + 8);
    d[2] = (double)g_single(d[2] - load_single(before + 8));
    g_write32(frame + 0x28, 0x43300000u);
    float step[3];
    for (int i = 0; i < 3; i++)
        step[i] = g_single((double)count * d[i]);
    store_float(temp + 0, step[0]);
    store_float(temp + 8, (float)d[2]);
    store_float(temp + 4, step[1]);
    store_float(temp + 8, step[2]);
    g_set_fpr_single(0, (double)step[2]);
    g_set_fpr_single(1, (double)step[1]);
    g_set_fpr_single(2, (double)step[0]);
    g_set_fpr(3, magic);
    g_set_fpr_single(4, d[2]);
    g_set_fpr_single(5, d[1]);
    g_set_gpr(6, flipped);
    g_set_gpr(4, now);
    g_set_gpr(3, p + 0x78);
    g_set_gpr(5, temp);
    g_call(TRANSFORM_SET_TRANSLATION_DIFF_800854A4);
    g_charge(33);
    g_write32(frame + 0x34, flipped);
    g_write32(frame + 0x30, 0x43300000u);
    g_write32(frame + 0x3C, flipped);
    g_write32(frame + 0x38, 0x43300000u);
    g_write32(frame + 0x44, flipped);
    magic = load_double(SIGNED_MAGIC_805DA8F0);
    count = g_single(two_to_52_plus(flipped) - magic);
    float scaled[3];
    for (uint32_t i = 0; i < 3; i++) {
        scaled[i] = g_single((double)count * load_single(p + 0x3C + 4 * i));
        store_float(p + 0x3C + 4 * i, scaled[i]);
        if (i == 0) g_write32(frame + 0x40, 0x43300000u);
    }
    g_set_gpr(31, g_read32(frame + 0x5C));
    g_set_gpr(30, g_read32(frame + 0x58));
    g_set_gpr(29, g_read32(frame + 0x54));
    g_set_gpr(28, g_read32(frame + 0x50));
    g_set_gpr(1, sp);
    G_RETURN(flipped);
    g_set_fpr_single(0, (double)scaled[2]);
    g_set_fpr_single(1, (double)count);
    g_set_fpr_single(2, (double)scaled[0]);
    g_set_fpr(3, magic);
}

// 8008E964 (stream, low, high) -> a number from low to high. The same instructions,
// word for word, as Random_InRange_8008E9EC (call_wrappers_r7b.c, where this belongs):
// the structure at 80436924 holds a limit at +0, a position per stream at +4 + 4 *
// stream, a divisor less one at +0xD0 and a pointer to a table of words at +0xD8. The
// result is low + (high + 1 - low) * table[position] / (divisor + 1) (32-bit multiply,
// unsigned divide; a divisor of 0 gives 0 as in the reference). The position then goes
// up by one and, read again, by the word at 805D8A60 modulo 255; read again, it goes
// back to 0 when it is not below the limit (unsigned). A random number in a range by
// the look of it; that reading is a guess. Callers: 80058198 (in 800580D4), 80058270
// (in 80058224). Time: 80, 83 when the position wraps.
void Random_InRange_8008E964(void) {
    uint32_t stream = G_ARG(0), low = G_ARG(1), high = G_ARG(2);
    uint32_t base = RANDOM_STATE_80436924;
    uint32_t slot = base + (stream << 2) + 4;
    uint32_t table = g_read32(base + 0xD8);
    uint32_t position = g_read32(slot);
    uint32_t divisor = g_read32(base + 0xD0) + 1;
    uint32_t sample = g_read32(table + (position << 2));
    uint32_t tick = g_read32(TICK_805D8A60);
    uint32_t product = (high + 1 - low) * sample;
    g_write32(slot, position + 1);
    position = g_read32(slot);
    uint32_t result = low + (divisor == 0 ? 0 : product / divisor);
    g_write32(slot, position + tick % 255);
    uint32_t moved = g_read32(slot);
    if (moved < g_read32(base)) {
        g_charge(80);
    } else {
        g_charge(83);
        g_write32(slot, 0);
    }
    G_RETURN(result);
}

// 8008EA74 (stream, f1 = low, f2 = high) -> a float from low towards high, in f1: the
// float counterpart of the function above, on the same structure. With sample =
// table[position] as an unsigned integer made a single, and scale the float at +0xD4
// of the structure (one over the largest sample, by the look of it; a guess), the
// result is scale * ((high - low) * sample) + low: fsubs, fmuls, then one fused
// multiply-add. The position moves as above: up by one, then, read again, by the word
// at 805D8A60 modulo 255, and, read again, back to 0 when it is not below the limit at
// +0 (unsigned). Reads in the original's order: 805D8A60, the table pointer, the
// position, the scale, the sample. Callers: 80042948 and 80042974 (in 80042768),
// 800434C8 and 800434F0 (in 80043308), 8010942C (in 801093DC).
// Leaves f0 = (high - low) * sample, f1 = the result, f2 = high - low, f4 = scale (both
// halves each) and f3 = 2^52, read from 805DA950 (first half only). r3 is left as the
// position read last (not a result). Time: 43, 45 when the position wraps.
void Random_FloatInRange_8008EA74(void) {
    uint32_t stream = G_ARG(0);
    double low = g_fpr(1), high = g_fpr(2);
    uint32_t base = RANDOM_STATE_80436924;
    uint32_t tick = g_read32(TICK_805D8A60);
    uint32_t slot = base + (stream << 2) + 4;
    uint32_t table = g_read32(base + 0xD8);
    uint32_t position = g_read32(slot);
    double scale = load_single(base + 0xD4);
    double magic = load_double(UNSIGNED_MAGIC_805DA950);
    uint32_t sample = g_read32(table + (position << 2));
    g_write32(slot, position + 1);
    float span = g_single(high - low);
    position = g_read32(slot);
    g_write32(slot, position + tick % 255);
    uint32_t moved = g_read32(slot);
    float value = g_single(two_to_52_plus(sample) - magic);
    uint32_t limit = g_read32(base);
    float scaled = g_single((double)span * value);
    float result = fmadds_wide_addend((float)scale, scaled, low);
    if (moved < limit) {
        g_charge(43);
    } else {
        g_charge(45);
        g_write32(slot, 0);
    }
    g_set_gpr(3, moved);
    g_set_fpr_single(0, (double)scaled);
    g_set_fpr_single(1, (double)result);
    g_set_fpr_single(2, (double)span);
    g_set_fpr(3, magic);
    g_set_fpr_single(4, scale);
}
