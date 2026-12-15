// 8013AA7C: a float from a large global structure, multiplied by 255.
//
// Takes no arguments. Reads the pointer at 805D9328 (r13-relative), then the float at
// that pointer + 0x5A6D0, and returns (in f1) the single-precision product of the
// constant at 805DB7B0 (.sdata2, 255.0f) and that float. What the structure is, and
// what the float at +0x5A6D0 holds (a 0..1 fraction scaled to a byte range would fit
// the 255, but that is a guess), is not known. Called from 80096E5C.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRUCT_POINTER = 0x805D9328,
    CONSTANT_255 = 0x805DB7B0,  // read from memory, as the original does
};

static float read_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

void Global5A6D0_Times255(void) {
    g_charge(6);
    float scale = read_float(CONSTANT_255);
    float value = read_float(g_read32(STRUCT_POINTER) + 0x5A6D0);
    float product = scale * value;  // fmuls: one rounding to single precision
    g_set_fpr_single(1, (double)product);
}
