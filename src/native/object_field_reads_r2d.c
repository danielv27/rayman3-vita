// Small readers of object fields, and a function that only returns 1.
//
// What the objects are is not established; only the offsets are. The objects passed to
// 80152C54, 80152DD8 and 80152DE0 are the renderer's tracked objects in the scripted run
// (the same caller, 8008F7B8-8008F7E4, calls all three on one object), whose four floats
// at +0x9C gli_tracked_fields.c saves and restores.
//
// Originals: 8013BC5C (2 instructions), 801527AC (2), 80152C54 (9), 80152DD8 (2),
// 80152DE0 (2). None calls another function.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

// The double that "load floating-point single" makes of 32 bits (PowerPC ISA, Book I):
// exact for every number; NaNs and infinities keep their bits, a signalling NaN is not
// quieted (a C conversion might quiet it). The same as in small_globals.c.
static double load_single(uint32_t bits) {
    if ((bits & 0x7F800000u) != 0x7F800000u) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t d = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                 ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double value;
    memcpy(&value, &d, sizeof value);
    return value;
}

// 8013BC5C: (p) -> the 16-bit value at p + 0x04, sign-extended. Called from 80096F3C in
// the scripted run.
void GetHalfSigned04_8013BC5C(void) {
    g_charge(2);
    G_RETURN((int32_t)(int16_t)g_read16(G_ARG(0) + 0x04));
}

// 801527AC: (anything) -> 1. Reads no argument and writes nothing. Called from 8009459C
// in the scripted run (with an object in r3).
void ReturnOne_801527AC(void) {
    g_charge(2);
    G_RETURN(1);
}

// 80152C54: (p, out) -> nothing. Copies the four words at p + 0x9C..0xA8 to out[0..3],
// two at a time: two reads, then two writes, twice (the order matters only if p and out
// overlap). The words are floats in gli_tracked_fields.c's reading; they are moved as
// plain words here, as in the original. r3 is left as it came. Called from 8008F7B8 in
// the scripted run.
void GetFourWords9C_80152C54(void) {
    g_charge(9);
    uint32_t p = G_ARG(0), out = G_ARG(1);
    uint32_t a = g_read32(p + 0x9C), b = g_read32(p + 0xA0);
    g_write32(out + 0x0, a);
    g_write32(out + 0x4, b);
    a = g_read32(p + 0xA4);
    b = g_read32(p + 0xA8);
    g_write32(out + 0x8, a);
    g_write32(out + 0xC, b);
}

// 80152DD8: (p) -> the float at p + 0x10, in f1. Called from 8008F7E4 in the scripted run.
void GetFloat10_80152DD8(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(g_read32(G_ARG(0) + 0x10)));
}

// 80152DE0: (p) -> the float at p + 0x0C, in f1. Called from 8008F7CC in the scripted run.
void GetFloat0C_80152DE0(void) {
    g_charge(2);
    g_set_fpr_single(1, load_single(g_read32(G_ARG(0) + 0x0C)));
}
