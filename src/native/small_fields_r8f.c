// Small functions of 80139480-80167ACC that set or read one or two fields or globals,
// and a copy of 21 words. None calls another function. What the records and globals
// are is not known unless a comment says so; the names say what is read and written.
//
// Time: each block as the generated code charges it (tools/blocks.py).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FLOAT_805D92A8 = 0x805D92A8,  // .sbss, r13 - 0x5CD8 (read by GetFloat805D92A8_80139490)
    FLOAT_805D92AC = 0x805D92AC,  // .sbss, r13 - 0x5CD4 (read by GetFloat805D92AC_80139498)
    BYTE_805D939C = 0x805D939C,   // .sbss, r13 - 0x5BE4
    WORD_805D9460 = 0x805D9460,   // .sbss, r13 - 0x5B20
    WORD_805D7B48 = 0x805D7B48,   // .sdata, r13 - 0x7438
    ZERO_805DB798 = 0x805DB798,   // the single 0.0 (.sdata2, r2 - 0x6248)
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

// 80139480 (f1): the single at 805D92A8 = f1. Caller: 8012E9F0 (the only direct one).
// No float register is changed. Time: 2.
void SetFloat805D92A8_80139480(void) {
    g_charge(2);
    g_write32(FLOAT_805D92A8, store_single_bits(g_fpr(1)));
}

// 80139488 (f1): the single at 805D92AC = f1. Caller: 8012EA0C (the only direct one).
// No float register is changed. Time: 2.
void SetFloat805D92AC_80139488(void) {
    g_charge(2);
    g_write32(FLOAT_805D92AC, store_single_bits(g_fpr(1)));
}

// 801394D8 (p) -> f1 = the single at p + 0xC. 10 direct callers, the first 800F7B28.
// f1 is the only float register changed. Time: 2.
void GetFloat0C_801394D8(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    g_set_fpr_single(1, load_single(p + 0xC));
}

// 80139E80 (p, unused, enable; f1, f2): nothing when enable is 0. Otherwise the singles
// at p + 0x94 and p + 0x98 = f1 and f2, and when either is not 0.0 (a NaN counts as not
// 0.0) bit 0x10 of the byte at p + 0x6F is set. The 0.0 compared with is read from
// 805DB798. r3 is left as it came. Float registers: f0 = that 0.0 when enable is not
// 0, nothing else changed. Callers (all direct): 800E22F0, 800E24F4, 8012E084.
// Time: 2 for enable 0; else 11 when f1 is not 0.0, 13 when only f2 is not, 9 when
// both are 0.0.
void SetFloats94And98_80139E80(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    if ((int32_t)G_ARG(2) == 0)
        return;
    g_charge(5);
    double zero = load_single(ZERO_805DB798);
    double a = g_fpr(1), b = g_fpr(2);
    g_write32(p + 0x94, store_single_bits(a));
    g_write32(p + 0x98, store_single_bits(b));
    g_set_fpr_single(0, zero);
    if (!(a != zero)) {
        g_charge(2);
        if (b == zero)
            return;
    }
    g_charge(4);
    g_write8(p + 0x6F, (uint8_t)(g_read8(p + 0x6F) | 0x10));
}

// 8013A070 (p): clears bit 0 of the halfword at p + 0x5A (the one
// GetHalf5A_8013A0A8 reads). Callers (all direct): 8011FFA8, 80139BB8; neither reads
// r3 afterwards, and it is left as it came. Time: 4.
void ClearHalf5ABit0_8013A070(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    g_write16(p + 0x5A, (uint16_t)(g_read16(p + 0x5A) & 0xFFFE));
}

// 8013A080 (p, on): sets bit 1 (mask 2) of the halfword at p + 0x5A when on is not 0,
// clears it when on is 0. Caller: 80139BC4 (the only direct one), which passes 1. r3 is
// left as it came. Time: 6 either way.
void SetHalf5ABit1_8013A080(void) {
    uint32_t p = G_ARG(0), on = G_ARG(1);
    g_charge(6);
    uint16_t half = g_read16(p + 0x5A);
    if (on != 0)
        g_write16(p + 0x5A, (uint16_t)(half | 2));
    else
        g_write16(p + 0x5A, (uint16_t)(half & 0xFFFD));
}

// 8013DD18 (src, dst) -> src + 0x50: copies the 21 words from src + 4 to dst, two at a
// time (both read, then both written) for the first twenty, then the last. r3 is left
// at src + 0x50, as the original's stepping leaves it; none of the four direct callers
// (8003EB50, 800909C0, 800E8714, 8013E108) reads it. 84 bytes is the size of what
// Transform_Init_80075648 sets up (a word, a 4x4 matrix, four floats), and two of the
// callers pass the copy on to 80075964, in the range of the matrix helpers: that the
// 84 bytes at src + 4 are such a transform is a guess. Time: 4, 5 for each of the ten
// pairs, 3.
void CopyWords21From4_8013DD18(void) {
    uint32_t src = G_ARG(0), dst = G_ARG(1);
    g_charge(4);
    for (uint32_t i = 0; i < 10; i++) {
        g_charge(5);
        uint32_t first = g_read32(src + 4 + 8 * i);
        uint32_t second = g_read32(src + 8 + 8 * i);
        g_write32(dst + 8 * i, first);
        g_write32(dst + 4 + 8 * i, second);
    }
    g_charge(3);
    g_write32(dst + 0x50, g_read32(src + 0x54));
    G_RETURN(src + 0x50);
}

// 8013EFE0 (value): the byte at 805D939C = the low byte of value. Caller: 800946F8
// (the only direct one). Time: 2.
void SetByte805D939C_8013EFE0(void) {
    g_charge(2);
    g_write8(BYTE_805D939C, (uint8_t)G_ARG(0));
}

// 80154D44 (): the word at 805D9460 = 1. Callers (all direct): 800C9944, 800DE530.
// Time: 3.
void SetWord805D9460To1_80154D44(void) {
    g_charge(3);
    g_write32(WORD_805D9460, 1);
}

// 80154D50 (): the word at 805D9460 = 0. Callers (all direct): 800C994C, 800DE57C.
// Time: 3.
void SetWord805D9460To0_80154D50(void) {
    g_charge(3);
    g_write32(WORD_805D9460, 0);
}

// 80167ACC () -> 1 if the word at 805D7B48 is 0, else 0. Caller: 8006F41C (the only
// direct one). Time: 4.
void Word805D7B48IsZero_80167ACC(void) {
    g_charge(4);
    G_RETURN(g_read32(WORD_805D7B48) == 0 ? 1 : 0);
}
