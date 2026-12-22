// Small functions of 80096120-80111F84: field and global reads, global set-ups, a
// clamped table lookup, two object set-ups and an empty function. What the records,
// globals and tables are is not known unless a comment says so; the names say what is
// read and written.
//
// Time: each block as the generated code charges it (tools/blocks.py); a callee passes
// its own time.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    HALF_805D8AB0 = 0x805D8AB0,      // r13 - 0x64D0: the count of the table below
    TABLE_80436B34 = 0x80436B34,     // words, indexed by 800961B0
    WORD_805D8B80 = 0x805D8B80,      // r13 - 0x6400
    WORD_805D8B3C = 0x805D8B3C,      // r13 - 0x6444
    WORD_805D8B40 = 0x805D8B40,      // r13 - 0x6440
    WORD_805D7430 = 0x805D7430,      // r13 - 0x7B50
    WORD_805D74A0 = 0x805D74A0,      // r13 - 0x7AE0
    WORD_805D749C = 0x805D749C,      // r13 - 0x7AE4
    BYTE_805D85B5 = 0x805D85B5,      // r13 - 0x69CB
    TABLE_80227DC0 = 0x80227DC0,     // ten words, indexed by 800EB24C
    ADDRESS_80227E3C = 0x80227E3C,   // stored by 800E85FC
    ADDRESS_80227FF4 = 0x80227FF4,   // stored by 800EB55C
    PI_OVER_6_805DB20C = 0x805DB20C, // the single 0.5235988 (pi / 6; .sdata2, r2 - 0x67D4)
    STORE_TABLE_80228058_800EB93C = 0x800EB93C,
};

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// small_fields_r8f.c.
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

// 80096120 (p) -> bit 0 of the word at p + 0x30. Callers (all direct): 800953AC (in
// 8009536C), 80095C98 (in 80095C3C). Time: 3.
void Word30Bit0_80096120(void) {
    uint32_t p = G_ARG(0);
    g_charge(3);
    G_RETURN(g_read32(p + 0x30) & 1);
}

// 800961B0 (i) -> word i of the table at 80436B34 when i, the low 16 bits of r3 read
// signed, is below the signed halfword at 805D8AB0 (the table's count, by the look of
// it); else 0. A negative i passes the test and reads before the table, as in the
// original. Caller: 80038418 (in 80038300; the only direct one). Time: 9 for a word, 6
// for 0.
void Table80436B34_Get_800961B0(void) {
    int32_t count = (int16_t)g_read16(HALF_805D8AB0);
    int32_t i = (int16_t)(uint16_t)G_ARG(0);
    g_charge(4);
    if (i >= count) {
        g_charge(2);
        G_RETURN(0);
        return;
    }
    g_charge(5);
    G_RETURN(g_read32(TABLE_80436B34 + (uint32_t)i * 4));
}

// 800997B4 () -> the word at 805D8B80. Callers (all direct): 800640C4 and 800642B8 (in
// 80063BBC). Time: 2.
void GetWord805D8B80_800997B4(void) {
    g_charge(2);
    G_RETURN(g_read32(WORD_805D8B80));
}

// 8009D464 () -> 0: the words at 805D8B3C and 805D8B40 = 0, then the word at 805D7430 =
// -1. r3 is left 0, as the original leaves it (declared INT). 10 direct callers, the
// first 80097E10 (in 80097DC8), the last 8009CFB8 (in 8009CF48). Time: 6.
void ResetWords8B3C8B40_7430_8009D464(void) {
    g_charge(6);
    g_write32(WORD_805D8B3C, 0);
    g_write32(WORD_805D8B40, 0);
    g_write32(WORD_805D7430, 0xFFFFFFFFu);
    G_RETURN(0);
}

// 8009D47C () -> -1: as 8009D464 (the words at 805D8B3C and 805D8B40 = 0, the word at
// 805D7430 = -1), then the words at 805D74A0 and 805D749C = 0x20 and the byte at
// 805D85B5 = 0, in that order. r3 is left -1, as the original leaves it (declared INT).
// Callers (all direct): 8005FDF4 (in 8005FDE8), 8005FF40 (in 8005FF2C). Time: 10.
void ResetWords8B3C8B40_7430_749C_8009D47C(void) {
    g_charge(10);
    g_write32(WORD_805D8B3C, 0);
    g_write32(WORD_805D8B40, 0);
    g_write32(WORD_805D7430, 0xFFFFFFFFu);
    g_write32(WORD_805D74A0, 0x20);
    g_write32(WORD_805D749C, 0x20);
    g_write8(BYTE_805D85B5, 0);
    G_RETURN(0xFFFFFFFFu);
}

// 800E85FC (p) -> p: StoreTable80228058_800EB93C (p), then the word at p + 0x1C =
// 80227E3C (over the 80228058 the callee stored) and the single at p + 0x2C = pi / 6
// (the 32 bits at 805DB20C), in that order. The set-up of an object of a kind derived
// from 800EB93C's, which replaces the address of its table of functions and sets a
// field (an angle, 30 degrees, by the value): a guess. Float registers: f0 = that
// single (both halves), loaded after the call as in the original; no other. Caller:
// 800EAECC (in 800E9868; the only direct one). Time: 6 before the call, 12 after.
// Frame 0x10 bytes (since round 12): r31 saved at +0xC and = p during the call.
void Setup80227E3CAngle_800E85FC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10, saved31 = g_gpr(31);
    g_charge(6);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, p);
    g_set_gpr(1, frame);
    g_set_gpr(3, p);
    g_call(STORE_TABLE_80228058_800EB93C);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(12);
    g_write32(p + 0x1C, ADDRESS_80227E3C);
    g_write32(p + 0x2C, g_read32(PI_OVER_6_805DB20C));
    g_set_fpr_single(0, load_single(PI_OVER_6_805DB20C));
    G_RETURN(p);
}

// 800EB24C (n) -> word n of the ten at 80227DC0, or word 0 when n is above 9 (compared
// unsigned: the original masks n to 0 by a carry, so a negative n gives word 0 too).
// The carry bit that the original's subtraction sets is not reproduced (a scratch
// bit). Callers (all direct): 800EA898 and 800EA95C (in 800E9868). Time: 9.
void Table80227DC0_Get_800EB24C(void) {
    uint32_t n = G_ARG(0);
    g_charge(9);
    uint32_t i = n <= 9 ? n : 0;
    G_RETURN(g_read32(TABLE_80227DC0 + i * 4));
}

// 800EB55C (p) -> p: StoreTable80228058_800EB93C (p), then the word at p + 0x1C =
// 80227FF4 (over the 80228058 the callee stored). As 800E85FC, without the angle.
// Caller: 800E9BF4 (in 800E9868; the only direct one). Time: 6 before the call, 10
// after.
// Frame 0x10 bytes (since round 12): r31 saved at +0xC and = p during the call.
void Setup80227FF4_800EB55C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x10, saved31 = g_gpr(31);
    g_charge(6);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, p);
    g_set_gpr(1, frame);
    g_set_gpr(3, p);
    g_call(STORE_TABLE_80228058_800EB93C);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(10);
    g_write32(p + 0x1C, ADDRESS_80227FF4);
    G_RETURN(p);
}

// 800F45E0: a single return instruction (belongs with the others in
// empty_functions.c). Every register and all memory are left as they were. Caller:
// 800F46AC (in 800F45E4; the only direct one). Time: 1.
void Nothing_800F45E0(void) { g_charge(1); }

// 80105754 (p) -> bit 7 (0x80) of the byte at p + 0x29, as 0 or 1. Caller: 80106730 (in
// 801066B0; the only direct one). Time: 3.
void Byte29Bit7_80105754(void) {
    uint32_t p = G_ARG(0);
    g_charge(3);
    G_RETURN((g_read8(p + 0x29) >> 7) & 1);
}

// 80111F84 (p) -> the byte at p + 0x37, unsigned. Caller: 8011140C (in 8011139C; the
// only direct one). Time: 2.
void GetByte37_80111F84(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read8(p + 0x37));
}
