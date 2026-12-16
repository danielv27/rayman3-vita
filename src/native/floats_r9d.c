// Functions of round 9 batch d, 80131DA4-80167ABC, with float instructions: an append
// to a table of 0x554-byte records, setters of float fields and globals, and the
// setter of four globals that end in a packed colour. None calls another function.
// What the records and globals are is not known unless a comment says so.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py
// --callers). Time: each block as the generated code charges it (tools/blocks.py).
// Every float register an original leaves changed is set as it leaves it, both halves
// (lfs and single-precision arithmetic write both; fctiwz the first only).
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    TABLE_80502578 = 0x80502578,   // records of 0x554 bytes (.bss)
    ZERO_805DB67C = 0x805DB67C,    // the single 0.0 (.sdata2, r2 - 0x6364)
    ZERO_805DBA30 = 0x805DBA30,    // the single 0.0 (.sdata2, r2 - 0x5FB0)
    MINUS_ONE_805DBA34 = 0x805DBA34,  // the single -1.0 (.sdata2, r2 - 0x5FAC)
    ONE_805DBA38 = 0x805DBA38,     // the single 1.0 (.sdata2, r2 - 0x5FA8)
    F255_805DBA54 = 0x805DBA54,    // the single 255.0 (.sdata2, r2 - 0x5F8C)
    HALF_805DBB78 = 0x805DBB78,    // the single 0.5 (.sdata2, r2 - 0x5E68)
    FLOAT_805D9040 = 0x805D9040,   // .sbss, r13 - 0x5F40
    FLOAT_805D9470 = 0x805D9470,   // .sbss, r13 - 0x5B10
    FLOAT_805D9474 = 0x805D9474,   // .sbss, r13 - 0x5B0C
    FLOAT_805D9478 = 0x805D9478,   // .sbss, r13 - 0x5B08
    FLOAT_805D947C = 0x805D947C,   // .sbss, r13 - 0x5B04
    WORD_805D9480 = 0x805D9480,    // .sbss, r13 - 0x5B00
    FLOAT_805D9500 = 0x805D9500,   // .sbss, r13 - 0x5A80
    TABLE_805C93B8 = 0x805C93B8,   // singles (.bss), indexed by a byte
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

// stfs of a register that may hold a double: picks bits, does not round. As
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

static uint32_t float_bits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

// The second factor of fmuls as the CPU takes it: rounded to 25 bits. Changes nothing
// when the factor is a single already. As round_to_25_bits in floats_r8d.c, after the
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

// fctiwz as the reference does it (DolRecomp's ppc_fctiw): toward zero; a NaN and
// values below the range give 0x80000000, values of 2^31 and above 0x7FFFFFFF. What the
// register holds afterwards: that word under 0xFFF80000, and bit 32 set for a result of
// 0 from a negative value.
static uint64_t fctiwz_bits(double value) {
    uint32_t result;
    double t = trunc(value);
    if (isnan(value))
        result = 0x80000000u;
    else if (t >= 2147483648.0)
        result = 0x7FFFFFFFu;
    else if (t < -2147483648.0)
        result = 0x80000000u;
    else
        result = (uint32_t)(int32_t)t;
    return 0xFFF8000000000000ull | result | ((result == 0 && signbit(value)) ? 0x100000000ull : 0);
}

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// 80131DA4 (index, point) -> r: r = 80502578 + 0x554 * index, a record of a table. With
// n = the word at r + 0x504 and cap = the word at r + 0x508: nothing is written when
// n >= cap (unsigned). Otherwise the 32-byte entry at r + 32 * n gets the three singles
// at point at +4, +8 and +0xC (32-bit copies), the single 0.0 (read from 805DB67C) at
// +0x10, +0x14 and +0x18, the byte 1 at +0x20 and the word 0 at +0x1C, in that order,
// and n + 1 is stored at r + 0x504. n is read from the record again before each of
// those stores and before the last, as in the original, so the stores land where it
// says at that moment. That the three singles are a position is a guess; what the
// entries are is not known (0x500 bytes hold 40 of them). r3 is left at r as the
// original leaves it (INT). Callers: 800520C8 (in 80051FE4), 80132748 (in 801326F0).
// Float registers: when an entry is written, f0 = 0.0 and f1 = the single at point + 8,
// both halves; none when the record is full. Time: 10 when full, else 52.
void Table80502578_AppendEntry_80131DA4(void) {
    uint32_t index = G_ARG(0), point = G_ARG(1);
    uint32_t r = TABLE_80502578 + index * 0x554;
    uint32_t n = g_read32(r + 0x504);
    uint32_t cap = g_read32(r + 0x508);
    if (n >= cap) {
        g_charge(10);
        G_RETURN(r);
        return;
    }
    g_charge(10 + 1 + 41);
    uint32_t x = g_read32(point + 0);
    uint32_t zero = g_read32(ZERO_805DB67C);
    g_write32(r + (n << 5) + 4, x);
    n = g_read32(r + 0x504);
    uint32_t y = g_read32(point + 4);
    g_write32(r + (n << 5) + 8, y);
    n = g_read32(r + 0x504);
    uint32_t z = g_read32(point + 8);
    g_write32(r + (n << 5) + 0xC, z);
    n = g_read32(r + 0x504);
    g_write32(r + (n << 5) + 0x10, zero);
    n = g_read32(r + 0x504);
    g_write32(r + (n << 5) + 0x14, zero);
    n = g_read32(r + 0x504);
    g_write32(r + (n << 5) + 0x18, zero);
    n = g_read32(r + 0x504);
    g_write8(r + (n << 5) + 0x20, 1);
    n = g_read32(r + 0x504);
    g_write32(r + (n << 5) + 0x1C, 0);
    n = g_read32(r + 0x504);
    g_write32(r + 0x504, n + 1);
    g_set_fpr_single(0, load_single(ZERO_805DB67C));
    g_set_fpr_single(1, load_single(point + 8));
    G_RETURN(r);
}

// 8013DD70 (p, f1 = a, f2 = b): the single at p + 0x58 = a, at p + 0xCC = b, and at
// p + 0x5C = a * b (fmuls), stored in that order. r3 is left as it came. Callers:
// 8003C2B8 (in 8003C160), 8003EAEC (in 8003EAA8), 80043E64 (in 80043DF4), 800440A0
// (in 80043F74). Float registers: f0 = a * b, both halves; f1 and f2 as they came.
// Time: 5.
void SetFloats58CC5C_8013DD70(void) {
    uint32_t p = G_ARG(0);
    g_charge(5);
    double a = g_fpr(1), b = g_fpr(2);
    g_write32(p + 0x58, store_single_bits(a));
    float product = g_single(a * round_to_25_bits(b));
    g_write32(p + 0xCC, store_single_bits(b));
    g_write32(p + 0x5C, float_bits(product));
    g_set_fpr_single(0, (double)product);
}

// 8015EC10 (flag, colour, f1 = d) -> the last of four integers below. With flag not 0
// the single at 805D9478 = 0.0 and the one at 805D947C = 1.0 / d (fdivs); with flag 0
// they are 1.0 and -1.0 / d. Then the single at 805D9470 = the one at 805D9478 (read
// back), the single at 805D9474 = the one at 805D9040, and the word at 805D9480 =
// a << 24 | r << 16 | g << 8 | b, the low bytes of 255 * the single at 805D9478 and
// 255 * each of the three singles at colour, each made an integer toward zero
// (fctiwz). So colour holds red, green and blue from 0 to 1 and 805D9480 is a colour
// with alpha 255 or 0; a guess from the shape. What the two other pairs of globals are
// for is not known. The constants are read from 805DBA30-805DBA54. The original
// converts through its stack frame (below the caller's stack pointer; not reproduced)
// and leaves r3 = the integer made of 255 * the third single at colour, its low word
// (INT). Callers: 8003C344 (in 8003C160), 800D2AC0 (in 800D1538).
// Float registers: f4 = 255.0, f3 = 255 * the third colour single, both halves; f1, f2
// and f0 = the fctiwz results of 255 * the single at 805D9478, of 255 * the second
// colour single and of 255 * the third, in their first half; their second halves hold
// the products 255 * the single at 805D9478, 255 * the second and 255 * the first
// colour single. Time: 56 with flag not 0, 55 with flag 0.
void SetFloats805D9470AndColour_8015EC10(void) {
    uint32_t colour = G_ARG(1);
    double d = g_fpr(1);
    if ((int32_t)G_ARG(0) != 0) {
        g_charge(3 + 22 + 31);
        double one = load_single(ONE_805DBA38);
        double zero = load_single(ZERO_805DBA30);
        float inverse = g_single(one / d);
        g_write32(FLOAT_805D9478, store_single_bits(zero));
        g_write32(FLOAT_805D947C, float_bits(inverse));
    } else {
        g_charge(3 + 21 + 31);
        double minus_one = load_single(MINUS_ONE_805DBA34);
        double one = load_single(ONE_805DBA38);
        float inverse = g_single(minus_one / d);
        g_write32(FLOAT_805D9478, store_single_bits(one));
        g_write32(FLOAT_805D947C, float_bits(inverse));
    }
    uint32_t alpha_bits = g_read32(FLOAT_805D9478);
    double alpha = load_single(FLOAT_805D9478);
    uint32_t other_bits = g_read32(FLOAT_805D9040);
    g_write32(FLOAT_805D9470, alpha_bits);
    double scale = load_single(F255_805DBA54);
    g_write32(FLOAT_805D9474, other_bits);
    float alpha255 = g_single(scale * round_to_25_bits(alpha));
    double c0 = load_single(colour + 0);
    double c1 = load_single(colour + 4);
    float c0_255 = g_single(scale * round_to_25_bits(c0));
    double c2 = load_single(colour + 8);
    float c1_255 = g_single(scale * round_to_25_bits(c1));
    uint64_t alpha_int = fctiwz_bits((double)alpha255);
    uint64_t c0_int = fctiwz_bits((double)c0_255);
    uint64_t c1_int = fctiwz_bits((double)c1_255);
    float c2_255 = g_single(scale * round_to_25_bits(c2));
    uint64_t c2_int = fctiwz_bits((double)c2_255);
    uint32_t packed = ((uint32_t)alpha_int & 0xFF) << 24 | ((uint32_t)c0_int & 0xFF) << 16 |
                      ((uint32_t)c1_int & 0xFF) << 8 | ((uint32_t)c2_int & 0xFF);
    g_write32(WORD_805D9480, packed);
    g_set_fpr_single(4, scale);
    g_set_fpr_single(3, (double)c2_255);
    g_set_fpr_single(2, (double)c1_255);
    g_set_fpr(2, double_from_bits(c1_int));
    g_set_fpr_single(1, (double)alpha255);
    g_set_fpr(1, double_from_bits(alpha_int));
    g_set_fpr_single(0, (double)c0_255);
    g_set_fpr(0, double_from_bits(c2_int));
    G_RETURN((uint32_t)c2_int);
}

// 80163988 (p, f1 = x): the single at 805C93B8 + 4 * (the byte at p) = x * 0.5 (fmuls;
// the 0.5 read from 805DBB78). The original leaves r3 = 805C93B8, the table's address
// (INT); the 28 callers are all in 801639A8 (the first 80164838), which sets r3 anew
// for each. Float registers: f0 = x * 0.5, both halves; f1 as it came. Time: 8.
void SetHalfInTable805C93B8_80163988(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    double half = load_single(HALF_805DBB78);
    uint32_t index = g_read8(p);
    float value = g_single(g_fpr(1) * round_to_25_bits(half));
    g_write32(TABLE_805C93B8 + (index << 2), float_bits(value));
    g_set_fpr_single(0, (double)value);
    G_RETURN(TABLE_805C93B8);
}

// 80167ABC (f1 = x): the single at 805D9500 = x. r3 is left as it came. 7 direct
// callers, the first 800EC7F0. No float register is changed. Time: 2.
void SetFloat805D9500_80167ABC(void) {
    g_charge(2);
    g_write32(FLOAT_805D9500, store_single_bits(g_fpr(1)));
}
