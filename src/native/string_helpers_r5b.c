// Four small C-library-like string and memory helpers that sit together at 800A0DD4-
// 800A0EEC: a decimal string to a number, a byte copy, a search for a character and a
// string length. All their direct callers are in 800A05B0-800A1750 (the same module),
// and none of them calls another function. Characters are compared as signed bytes, as
// the original sign-extends every one (only the test against 0 and against the wanted
// character depend on it).
//
// Time: each path's blocks as the generated code charges them
// (gen/dolrecomp/generated/chunks/); the loops are moved into `loop_XXXXXXXX` helpers
// there, and a pass through one is charged as `tools/blocks.py` prints.
#include "guest/guest.h"
#include "native.h"

// 800A0DD4 (s) -> the number written in decimal at s: for each byte up to the
// terminating 0, n = n * 10 + byte - '0', with 32-bit wrap and no check that the byte is
// a digit (a sign or any other character goes in as its code minus 0x30). 0 for an empty
// string. Time: 2 + 3 + 2, and 8 for each character. Its 13 direct callers are in
// 800A0684-800A12C0.
void DecimalToInt_800A0DD4(void) {
    uint32_t s = G_ARG(0);
    uint32_t n = 0;
    unsigned count = 0;
    for (;;) {
        int8_t c = (int8_t)g_read8(s);
        if (c == 0)
            break;
        n = (uint32_t)(int32_t)c + n * 10 - 0x30;
        s++;
        count++;
    }
    g_charge(7 + 8 * count);
    G_RETURN(n);
}

// 800A0E08 (dst, src, n) -> dst: copies n bytes from src to dst, one byte read and then
// written at a time, from the first to the last (so an overlap with dst after src
// repeats bytes, as the original does). The first n & ~7 bytes go in an unrolled loop of
// eight, the rest one by one; the order of reads and writes is the same either way.
// Time: n == 0, 5. Otherwise 3 + 4, then for n >= 8 19 per eight bytes and 2, then for
// a remainder of 1-7 bytes 2 + 5 per byte; then 2. Its 14 direct callers are in
// 800A0684-800A14F4.
void CopyBytes_800A0E08(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1), n = G_ARG(2);
    if (n == 0) {
        g_charge(5);
        G_RETURN(dst);
        return;
    }
    uint32_t blocks = n >> 3, rest = n & 7;
    unsigned charge = 3 + 4;
    if (blocks != 0)
        charge += 19 * blocks + 2;
    if (rest != 0)
        charge += 2 + 5 * rest;
    charge += 2;
    g_charge(charge);
    for (uint32_t i = 0; i < n; i++)
        g_write8(dst + i, g_read8(src + i));
    G_RETURN(dst);
}

// 800A0E94 (s, c) -> the address of the first byte of s equal to c (compared as signed
// bytes, c being the low byte of r4 sign-extended), or 0 when the terminating 0 comes
// first. Unlike the C library's strchr, c == 0 gives 0, not the terminator's address.
// Time: 2, then 7 for each byte that is neither 0 nor c; then 3 + 3 + 2 when c is
// found, or 3 + 2 + 2 when the terminator is. Its 28 direct callers are in
// 800A0684-800A13A4.
void FindChar_800A0E94(void) {
    uint32_t s = G_ARG(0);
    int8_t c = (int8_t)G_ARG(1);
    unsigned charge = 2;
    for (;;) {
        int8_t b = (int8_t)g_read8(s);
        if (b == 0) {
            g_charge(charge + 3 + 2 + 2);
            G_RETURN(0);
            return;
        }
        if (b == c) {
            g_charge(charge + 3 + 3 + 2);
            G_RETURN(s);
            return;
        }
        charge += 7;
        s++;
    }
}

// 800A0EC8 (s) -> the number of bytes before the terminating 0 at s. Time: 2 + 4 + 2,
// and 1 for each byte before the 0 (the loop is moved into a helper in the generated
// code, which charges a pass 1 although it is five instructions). Its 16 direct callers are in 800A05B0-800A14F4.
void StringLength_800A0EC8(void) {
    uint32_t s = G_ARG(0);
    uint32_t n = 0;
    while (g_read8(s + n) != 0)
        n++;
    g_charge(8 + n);
    G_RETURN(n);
}
