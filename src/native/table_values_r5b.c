// Values read from fixed tables: two float results worked out from the array of
// 0x12E4-byte records at 80483E4C (.bss), and two word lookups in tables in .data.
//
// The 0x12E4-byte records (indexed by a byte): what is known from the code below is
// that each holds 14-byte entries (indexed by a second byte, at + i * 0xE) with
// halfwords at +0x36 and +0x38, a signed halfword at +0x3C and a flag byte at +0x3F.
// (8009FEDC, not native yet, also reads 6-byte entries at +0xE32 counted by a halfword
// at +0x12E2.) What the records are is not known.
//
// Integers become floats as the original converts them (a double built from 0x43300000
// and the integer, minus 2^52, then rounded once to single): the same as a C conversion
// to float. The single-precision arithmetic rounds once per operation as C float
// arithmetic does; where the first factor of a multiply is the argument f1, a double,
// the product is formed in double and then rounded to single, as the reference does
// (the second factor is a single, so its 25-bit rounding changes nothing). Results are
// singles and go back in both halves of f1.
//
// None of these calls another function. The two float functions build a stack frame
// for their conversions: it is below the caller's stack pointer, not reproduced.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    RECORDS = 0x80483E4C,
    RECORD_SIZE = 0x12E4,
    CURRENT_805D896C = 0x805D896C,  // a pointer (.sbss) to a structure read at +8 and +0xC
    SCALE_805D74E0 = 0x805D74E0,    // a float (.sdata)
    SCALE_805D74E4 = 0x805D74E4,    // a float (.sdata)
    SIXTEEN_BITS = 0x41800000,       // 16.0, constant at 805DAA6C
    K_3ACCCCCD = 0x3ACCCCCD,         // about 0.0015625 (1/640), constant at 805DAA70
    K_3B0887F9 = 0x3B0887F9,         // about 0.0020833 (1/480), constant at 805DAA74
    SIXTY_SIX_BITS = 0x42840000,     // 66.0, constant at 805DAA9C
};

static float float_of_bits(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static float load_float(uint32_t addr) { return float_of_bits(g_read32(addr)); }

// 800A0EEC (a, b, f1) -> f1: for the 14-byte entry a of record b (low bytes of r3 and
// r4): when its flag byte at +0x3F is 0, 16.0; otherwise
// f1 * (s * (h * (k * w))), with k = 1/640 (as a single), w the word at +0xC of the
// structure 805D896C points to (unsigned), h the entry's halfword at +0x38 and s the
// float at 805D74E4. Each product rounded to single in that order. Time: 16 + 2 + 2 when
// the flag is 0, 16 + 19 + 2 otherwise. Its direct callers: 800A143C, 800A1450, 800A1464
// (all in 800A1428).
void EntryScaledValue_800A0EEC(void) {
    uint32_t e = RECORDS + (G_ARG(1) & 0xFF) * RECORD_SIZE + (G_ARG(0) & 0xFF) * 0xE;
    if (g_read8(e + 0x3F) == 0) {
        g_charge(20);
        g_set_fpr_single(1, float_of_bits(SIXTEEN_BITS));
        return;
    }
    g_charge(37);
    uint32_t current = g_read32(CURRENT_805D896C);
    uint32_t h = g_read16(e + 0x38);
    uint32_t w = g_read32(current + 0xC);
    float s = load_float(SCALE_805D74E4);
    float t = g_single((double)float_of_bits(K_3ACCCCCD) * (float)w);
    t = g_single((double)h * t);
    t = g_single((double)s * t);
    g_set_fpr_single(1, g_single(g_fpr(1) * (double)t));
}

// 800A0F78 (a, b, f1) -> f1: for the 14-byte entry a of record b (low bytes of r3 and
// r4): when its flag byte at +0x3F is 0, 66.0; otherwise f1 * (u + s * t), with
// u = s * (h * (k * w)) and t = k * (w * v), each product rounded to single in that
// order and u + s * t fused (one rounding).
// k = 0.0020833 (about 1/480, as a single), w the word at +8 of the structure 805D896C
// points to (unsigned), h the entry's halfword at +0x36, v its signed halfword at
// +0x3C, s the float at 805D74E0. Time: 16 + 2 + 2 when the flag is 0, 16 + 33 + 2
// otherwise. Its only direct caller: 800A1478 (in 800A1428).
void EntryScaledSum_800A0F78(void) {
    uint32_t e = RECORDS + (G_ARG(1) & 0xFF) * RECORD_SIZE + (G_ARG(0) & 0xFF) * 0xE;
    if (g_read8(e + 0x3F) == 0) {
        g_charge(20);
        g_set_fpr_single(1, float_of_bits(SIXTY_SIX_BITS));
        return;
    }
    g_charge(51);
    uint32_t current = g_read32(CURRENT_805D896C);
    int32_t v = (int16_t)g_read16(e + 0x3C);
    uint32_t w = g_read32(current + 8);
    uint32_t h = g_read16(e + 0x36);
    float k = float_of_bits(K_3B0887F9);
    float wf = (float)w;
    float kw = g_single((double)k * wf);
    float s = load_float(SCALE_805D74E0);
    float u = g_single((double)h * kw);
    u = g_single((double)s * u);
    float t = g_single((double)wf * (float)v);
    t = g_single((double)k * t);
    u = g_fmadds(s, t, u);
    g_set_fpr_single(1, g_single(g_fpr(1) * (double)u));
}

// 80106A68 (i) -> the word at 80228A58 + i * 0x14 + 4: the second word of entry i of a
// table of 20-byte entries in .data. No call; 8. Its only direct caller: 80136004.
void TableWord_80106A68(void) {
    g_charge(8);
    G_RETURN(g_read32(0x80228A58 + G_ARG(0) * 0x14 + 4));
}

// 80106BD0 (i) -> the word at 8022BE00 + i * 12: the first word of entry i of a table
// of 12-byte entries in .data. No call; 7. Its direct callers: 80134084, 80134190,
// 80134314.
void TableWord_80106BD0(void) {
    g_charge(7);
    G_RETURN(g_read32(0x8022BE00 + G_ARG(0) * 0xC));
}
