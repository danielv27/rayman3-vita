// Small functions that read or write a field of a structure passed in r3.
//
// Only the offsets are established; what the structures are, and so what the fields
// mean, is not. Where a comment names callers, they are the ones seen in the scripted run
// (frame 5200) unless it says otherwise.
//
// Originals: 80041FE8, 80048BEC, 80049884, 80049C54, 8004AC5C, 8004AC6C, 8004E07C,
// 800473B8 (2 instructions each), 80047E20 (7), 80049DD0 (9), 8004CB64 (14). None calls
// another function.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

// Storing a double register as a single, as the PowerPC "store floating-point single"
// instruction defines it (PowerPC ISA, Book I): no rounding. In the single's normal
// range (and for zero, infinity and NaN) the 32 bits are picked out of the double; in
// the single's denormal range the significand is shifted right. A copy of the helper in
// float_matrix_vector.c (writers of this batch add files only).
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

// 80041FE8: (p) -> the word at p + 0x7C. Caller: 8003AF90.
void GetField7C_80041FE8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x7C));
}

// 80048BEC: (p) -> the word at p + 0x68. Callers: 80036E38, 80036FF8, 80037154.
void GetField68_80048BEC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x68));
}

// 80049884: (p) -> the byte at p + 0x255, zero-extended. Callers: 80044058, 8012ACCC.
void GetByte255_80049884(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x255));
}

// 80049C54: (p) -> the byte at p + 0x6D, zero-extended. Callers: 80104B20, 801245C4.
void GetByte6D_80049C54(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x6D));
}

// 8004AC5C: (p) -> the word at p + 0x04. Caller: 8003B1A8.
void GetField4_8004AC5C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x04));
}

// 8004AC6C: (p, value): stores the word value at p + 0x08. Returns nothing (r3 is left
// as p, as in the original). Its only caller, found by scanning main.dol, is 8003B230.
void SetField8_8004AC6C(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x08, G_ARG(1));
}

// 8004E07C: (p) -> the word at p + 0x00. Callers: 8003665C, 80037DAC, 8003D6E8,
// 8003D744, 80100DC8, 80113C74, 80114CB4.
void GetField0_8004E07C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 800473B8: (p) -> 1, always; p is not read. Its only caller, found by scanning
// main.dol, is 800944A8.
void ReturnOne_800473B8(void) {
    g_charge(2);
    G_RETURN(1);
}

// 80047E20: (p) -> 1 if the signed word at +0x194 of the structure reached through
// p -> word at +0x04 -> word at +0x00 is greater than 0, else 0. The original computes
// this without a branch, as the sign bit of (-v & ~v). Caller: 80036870.
void IsField194Positive_80047E20(void) {
    uint32_t v = g_read32(g_read32(g_read32(G_ARG(0) + 0x04)) + 0x194);
    g_charge(7);
    G_RETURN(((0u - v) & ~v) >> 31);
}

// 80049DD0: (p, i, f1): if i (the low 16 bits of r4, signed) is 0 or 1, stores f1 as a
// single at p + 0x64 + 4 * i; otherwise does nothing. Returns nothing. Its only callers,
// found by scanning main.dol, are 8012469C and 80124790; both set r3 again before
// reading it. 80124790 stores 0.0 into both slots.
void SetFloat64Slot_80049DD0(void) {
    int32_t i = (int16_t)G_ARG(1);
    if (i < 0) {
        g_charge(2);
        return;
    }
    if (i >= 2) {
        g_charge(5);
        return;
    }
    g_charge(9);
    g_write32(G_ARG(0) + 0x64 + 4 * (uint32_t)i, store_single_bits(g_fpr(1)));
}

// 8004CB64: (p, out_a, out_b, out_f) -> the byte at p + 0x34. Before that it stores the
// byte at p + 0x35 into out_a, the byte at p + 0x36 into out_b, and the float at
// p + 0x38 divided by 100.0 (one single-precision divide) into out_f. A null p writes
// nothing and returns 0. Caller: 8004CBC0. That the float is a percentage turned into a
// fraction is our guess.
void Record34_Unpack_8004CB64(void) {
    uint32_t p = G_ARG(0);
    if (p == 0) {
        g_charge(4);
        G_RETURN(0);
        return;
    }
    g_charge(28);  // 11 instructions and the fdivs, which counts 17 in the reference
    g_write8(G_ARG(1), g_read8(p + 0x35));
    g_write8(G_ARG(2), g_read8(p + 0x36));
    uint32_t bits = g_read32(p + 0x38);
    float value;
    memcpy(&value, &bits, sizeof value);
    float quotient = g_single((double)value / 100.0);
    memcpy(&bits, &quotient, sizeof bits);
    g_write32(G_ARG(3), bits);
    G_RETURN(g_read8(p + 0x34));
}
