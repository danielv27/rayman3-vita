// Functions of round 10 batch h, 8015A618-8017B7B0, that use float registers: a call
// made with a set of flags and globals around it (one integer made a float), a record
// of seven values with one product made a byte, four colours and four floats reset, a
// flag bit and a float stored, and a list each of whose entries a callee gets with one
// float. What the records and flags are is not known unless a comment says so. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Float registers (brief, round 7 and 9): each function leaves every float register it
// touches as the original does; one set by lfs or by single-precision arithmetic both
// halves (g_set_fpr_single), one set by lfd or fmr only the first (g_set_fpr). Where a
// call follows, they are set before it, as the original has them then; what the
// callee leaves is then the end state, as in the original.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, and the callee passes its own time; the `mtlr` counts 2.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CVT_FP2UNSIGNED_8001E44C = 0x8001E44C,   // __cvt_fp2unsigned (f1) -> r3
    CALL_801552FC = 0x801552FC,
    CALL_80179F14 = 0x80179F14,

    RECORD_8056D640 = 0x8056D640,  // seven words, set by 8015CD0C
    COLOURS_805D2B04 = 0x805D2B04, // four words, set to 0xFF by 8016BD48
    FLOATS_805D2B14 = 0x805D2B14,  // four floats, set to 0.0 by 8016BD48
    FLOAT_805D7B54 = 0x805D7B54,   // .sdata, r13 - 0x742C
    BYTE_805D9308 = 0x805D9308,    // .sbss, r13 - 0x5C78: the result of 8015A618
    BYTE_805D9309 = 0x805D9309,    // r13 - 0x5C77: 1 during 8015A618's call
    BYTE_805D930A = 0x805D930A,    // r13 - 0x5C76: 1 during 8015A618's call
    FLOAT_805D9314 = 0x805D9314,   // r13 - 0x5C6C
    BIG_805D9328 = 0x805D9328,     // r13 - 0x5C58: the address of a big record
    WORD_805D9464 = 0x805D9464,    // r13 - 0x5B1C
    FLAGS_805D9530 = 0x805D9530,   // r13 - 0x5A50
    LIST_805D95B8 = 0x805D95B8,    // r13 - 0x59C8: first entry of a list linked at +4
    TWO_TO_52_805DBA40 = 0x805DBA40,  // the double 2^52 (.sdata2, r2 - 0x5FA0)
    F255_805DBA54 = 0x805DBA54,    // the single 255.0 (r2 - 0x5F8C)
    F4_805DBA94 = 0x805DBA94,      // the single 4.0 (r2 - 0x5F4C)
    ZERO_805DBC9C = 0x805DBC9C,    // the single 0.0 (r2 - 0x5D44)
};

// In the big record (the word at 805D9328).
enum { BIG_WORD_C = 0xC, BIG_FLAGS_1C = 0x1C, BIG_OBJECT = 0x5A64C, BIG_WORD_5A654 = 0x5A654,
       BIG_WORD_5A6C0 = 0x5A6C0 };

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double single_bits_to_double(uint32_t bits) {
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

static double load_single(uint32_t addr) { return single_bits_to_double(g_read32(addr)); }

// stwu r1, -size(r1) and the return address at sp + 4; returns the caller's r1.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// lfd: the eight bytes at addr as a double.
static double load_double(uint32_t addr) {
    uint64_t bits = ((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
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

// stfs of a single-precision result: its bits.
static uint32_t float_bits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

// The second factor of a single-precision multiply as the CPU takes it: its
// significand rounded to 25 bits (by adding the first dropped bit). Changes nothing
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

// 8015A618 (a, object, c, n) -> the byte at 805D9308. Sets up and makes one call:
// the bytes at 805D9309 and 805D930A = 1, the float at 805D9314 = n (unsigned, made a
// single), 805D9308 = 0, the big record's current object (+0x5A64C) = object, its word
// at +0xC = 0xFFFFFBF7 (its old value kept), its word at +0x5A6C0 = 1; then
// Call_801552FC (a, c, c), the same call whichever way bit 0x8000 of its word at +0x1C
// is; then its word at +0x5A654 = 0, its word at +0xC = the old value back, 805D9309 =
// 0, the result is read and 805D930A = 0. The big record's address is read again before
// each step, as the original does. Who sets 805D9308 during the call is not known (the
// callee, perhaps). Callers: 800CAED4 (in 800C9BEC), 800D49A4 (in 800D4930), 800D59D8
// (in 800D59A4), 800DDA34 (in 800DD9FC), 800DDDF4 (in 800DDD8C), 800E1FA0 (in
// 800E1F48), 800E2114 (in 800E20C8), 800E3CD4 (in 800E3C80), 8017C294 (in 8017C22C).
//
// The callee also gets r6 = big + 0x60000, r7 = 0, r8 = 1, r9 = big, as the original
// leaves them, and f0 = n as a single (both halves) and f3 = 2^52 (the first half, from
// lfd): the original makes n a float by the double 2^52 + n less 2^52, in its stack
// frame. Frame: 0x20 bytes, that double at + 8 (0x43300000, n), r31 at + 0x1C (the old
// word at +0xC during the call). Time: 30, then 2 before the call; after it, 1 more when
// bit 0x8000 is set (the branch past the other call is a block of its own), then 15.
// 801552FC can switch threads (tools/g_call_check.py); its second bl, for the bit clear,
// is named with g_call_from.
void CallWithCurrentObject_8015A618(void) {
    uint32_t object = G_ARG(1), c = G_ARG(2), n = G_ARG(3);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    g_write32(frame + 8, 0x43300000u);
    g_write32(frame + 0xC, n);
    g_write32(frame + 0x1C, g_gpr(31));
    g_charge(30);
    double two_to_52 = load_double(TWO_TO_52_805DBA40);
    uint64_t wide_bits = 0x4330000000000000ull | n;  // the double 2^52 + n, as in the frame
    double wide;
    memcpy(&wide, &wide_bits, sizeof wide);
    uint32_t big = g_read32(BIG_805D9328);
    float value = g_single(wide - two_to_52);
    uint32_t old_c = g_read32(big + BIG_WORD_C);
    g_set_gpr(31, old_c);
    g_write8(BYTE_805D9309, 1);
    g_write8(BYTE_805D930A, 1);
    g_write32(FLOAT_805D9314, float_bits(value));
    g_write8(BYTE_805D9308, 0);
    g_write32(big + BIG_OBJECT, object);
    g_write32(g_read32(BIG_805D9328) + BIG_WORD_C, 0xFFFFFBF7u);
    g_write32(g_read32(BIG_805D9328) + BIG_WORD_5A6C0, 1);
    uint32_t flags = g_read32(g_read32(BIG_805D9328) + BIG_FLAGS_1C);
    g_charge(2);
    g_set_fpr(3, two_to_52);
    g_set_fpr_single(0, (double)value);
    g_set_gpr(4, c);
    g_set_gpr(6, big + 0x60000);
    g_set_gpr(7, 0);
    g_set_gpr(8, 1);
    g_set_gpr(9, big);
    if (flags & 0x8000u) {
        g_call(CALL_801552FC);
        g_charge(1);
    } else {
        g_call_from(CALL_801552FC, 0x8015A6A0);
    }
    g_set_gpr(31, g_read32(frame + 0x1C));
    g_set_gpr(1, sp);
    g_charge(15);
    g_write32(g_read32(BIG_805D9328) + BIG_WORD_5A654, 0);
    g_write32(g_read32(BIG_805D9328) + BIG_WORD_C, old_c);
    g_write8(BYTE_805D9309, 0);
    uint32_t result = g_read8(BYTE_805D9308);
    g_write8(BYTE_805D930A, 0);
    G_RETURN(result);
}

// 8015CD0C (word, f1 .. f7) -> r3: the seven words at 8056D640 = f1, f2, f3 (as
// singles), 4 * f4, 4 * f5, f6, word; then the word at 805D9464 =
// __cvt_fp2unsigned (255 * f7) << 24. So f7 is perhaps an alpha from 0 to 1 made the
// top byte of a colour; a guess. r3 as the conversion leaves it. Caller: 800D3E04 (in
// 800D1538). Float registers before the call: f9 = 4.0 and f0 = 255.0 (lfs, both
// halves), f8 = 4 * f4, f4 = 4 * f5, f1 = 255 * f7 (single results, both halves); the
// conversion may change them after. r4 = 8056D640. Time: 17, call, 7. Frame: 0x10
// bytes, no saved register.
void SetRecord8056D640_8015CD0C(void) {
    uint32_t word = G_ARG(0);
    uint32_t sp = enter_frame(0x10);
    g_charge(17);
    double f1 = g_fpr(1), f2 = g_fpr(2), f3 = g_fpr(3), f4 = g_fpr(4), f5 = g_fpr(5),
           f6 = g_fpr(6), f7 = g_fpr(7);
    double four = load_single(F4_805DBA94);
    float four_f4 = g_single(four * round_to_25_bits(f4));
    double f255 = load_single(F255_805DBA54);
    g_write32(RECORD_8056D640, store_single_bits(f1));
    float four_f5 = g_single(four * round_to_25_bits(f5));
    float alpha = g_single(f255 * round_to_25_bits(f7));
    g_write32(RECORD_8056D640 + 4, store_single_bits(f2));
    g_write32(RECORD_8056D640 + 8, store_single_bits(f3));
    g_write32(RECORD_8056D640 + 0xC, float_bits(four_f4));
    g_write32(RECORD_8056D640 + 0x10, float_bits(four_f5));
    g_write32(RECORD_8056D640 + 0x14, store_single_bits(f6));
    g_write32(RECORD_8056D640 + 0x18, word);
    g_set_fpr_single(9, four);
    g_set_fpr_single(8, (double)four_f4);
    g_set_fpr_single(0, f255);
    g_set_fpr_single(4, (double)four_f5);
    g_set_fpr_single(1, (double)alpha);
    g_set_gpr(4, RECORD_8056D640);
    g_call(CVT_FP2UNSIGNED_8001E44C);
    g_set_gpr(1, sp);
    g_charge(7);
    g_write32(WORD_805D9464, g_gpr(3) << 24);
}

// 8016BD48 () -> 805D2B14: the four words at 805D2B04 = 0xFF and the four floats at
// 805D2B14 = 0.0 (the single at 805DBC9C), interleaved word, float, word, float. So
// perhaps four colour components and four values; a guess. Leaves f0 = 0.0 (lfs, both
// halves); r3 = 805D2B14 as the original's store-with-update leaves it. Caller: 8016D3C8
// (in 8016D3B4). Time: 13.
void ResetFour805D2B04_8016BD48(void) {
    g_charge(13);
    uint32_t zero = g_read32(ZERO_805DBC9C);
    for (uint32_t i = 0; i < 4; i++) {
        g_write32(COLOURS_805D2B04 + 4 * i, 0xFF);
        g_write32(FLOATS_805D2B14 + 4 * i, zero);
    }
    g_set_fpr_single(0, single_bits_to_double(zero));
    G_RETURN(FLOATS_805D2B14);
}

// 8016D4EC (on, f1) -> the new flags: the lowest bit (value 1) of the word at 805D9530 set when on is not 0
// and cleared when it is, and the float at 805D7B54 = f1 (as a single). Touches no float
// register. Caller: 800D40A8 (in 800D1538). Time: 4, 1 more when on, 3.
void SetFlagAndFloat_8016D4EC(void) {
    uint32_t on = G_ARG(0);
    g_charge(4);
    uint32_t flags = g_read32(FLAGS_805D9530);
    uint32_t result = flags & ~1u;
    if (on != 0) {
        g_charge(1);
        result = flags | 1;
    }
    g_charge(3);
    g_write32(FLAGS_805D9530, result);
    g_write32(FLOAT_805D7B54, store_single_bits(g_fpr(1)));
    G_RETURN(result);
}

// 8017B7B0 (key, f1): for each entry of the list at 805D95B8 (linked through the word
// at +4, read after each call), Call_80179F14 (the entry's word at +0, key) with f1 =
// the f1 this function got (its first half, set before every call as the original's
// fmr from its saved copy does). r3 and f1 are left as the last call leaves them, or
// as they came for an empty list. Frame: 0x20 bytes, f31 at + 0x18 (stfd, 8 bytes; f31
// holds the copy of f1, first half, during the calls, as the original's fmr leaves it,
// and is loaded back by lfd at the end), r31 at + 0x14 (the entry during its call), r30
// at + 0x10 (key). Caller: 800D3F2C (in 800D1538). Time: 10; per entry 2 for the test,
// 4, call, 1; 2 for the last test and 8.
void ForEachEntryWithFloat_8017B7B0(void) {
    uint32_t key = G_ARG(0);
    double value = g_fpr(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    double saved31 = g_fpr(31);
    uint64_t bits31;
    memcpy(&bits31, &saved31, sizeof bits31);
    g_write32(frame + 0x18, (uint32_t)(bits31 >> 32));
    g_write32(frame + 0x1C, (uint32_t)bits31);
    g_set_fpr(31, value);
    g_write32(frame + 0x14, g_gpr(31));
    g_write32(frame + 0x10, g_gpr(30));
    g_set_gpr(30, key);
    g_charge(10);
    uint32_t entry = g_read32(LIST_805D95B8);
    for (;;) {
        g_charge(2);
        if (entry == 0)
            break;
        g_charge(4);
        g_set_fpr(1, value);
        g_set_gpr(3, g_read32(entry));
        g_set_gpr(4, key);
        g_set_gpr(31, entry);
        g_call(CALL_80179F14);
        g_charge(1);
        entry = g_read32(entry + 4);
    }
    g_set_fpr(31, load_double(frame + 0x18));
    g_set_gpr(31, g_read32(frame + 0x14));
    g_set_gpr(30, g_read32(frame + 0x10));
    g_set_gpr(1, sp);
    g_charge(8);
}
