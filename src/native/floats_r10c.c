// A function of 80064B48 that uses float registers and calls another game function. It
// reads the object whose address is the word at 805D896C (perhaps the screen or
// viewport; its words at + 8 and + 0xC look like a height and a width, a guess from the
// function making coordinates into percentages of them).
//
// Time: the function's own blocks only, as the generated code charges them; the block
// with the call is charged before it, and the callee passes its own time. The stack frame
// and the saves of r30-r31 are not reproduced (no temporary's address goes to a callee).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    VIEW_805D896C = 0x805D896C,       // r13 - 0x6614: address of the object read
    HUNDRED_805DA3C8 = 0x805DA3C8,    // the single 100.0 (.sdata2, r2 - 0x7618)
    TWO_TO_52_805DA3D0 = 0x805DA3D0,  // the double 2^52 (r2 - 0x7610)
    CALL_800A0590 = 0x800A0590,       // (a, px, py): not native
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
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

// lfd: the double's bits as they are.
static double load_double(uint32_t addr) {
    uint64_t bits = (uint64_t)g_read32(addr) << 32 | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// The double whose high word is 0x43300000 and whose low word is `low`: 2^52 + low, the
// compiler's way to make an unsigned integer a float (as in floats_r8d.c).
static double two_to_52_plus(uint32_t low) {
    uint64_t bits = 0x4330000000000000ull | low;
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// stfs of a single-precision result: its bits.
static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// 80064B48 (a, px, py): 800A0590 (a, px, py), then the single at px = 100 * (the single
// at px / w) and the single at py = 100 * (the single at py / h), w and h the words at
// + 0xC and + 8 of the object at the word at 805D896C (read again for h), as unsigned
// integers made singles. Each of fsubs, fdivs and fmuls rounds to single. Reads in the
// original's order: the object, w, the single at px; then the object, the single at py,
// h. Frame: 0x20 bytes, r31 at + 0x1C (py during the call), r30 at + 0x18 (px), and,
// after the call, the two conversion doubles at + 8 (0x43300000, w) and + 0x10
// (0x43300000, h), written in the original's order. Leaves
// f0 = the result stored at py, f1 = the single read from py, f3 = 100.0 (both halves
// each) and f2 = 2^52, read from 805DA3D0 (first half only). r3 is left at the object.
// Callers (all direct): 80064E78 (in 80064DF4), 80064F80 (in 80064F4C), 80065964 (in
// 80065944), 80065AFC (in 80065ADC), 80065F44, 80065F78, 80065FE4, 80066018 (in
// 80065EE4), 800660B8, 800660D4, 800660F4, 8006614C, 80066188, 800661EC, 80066228 (in
// 8006606C), 80066A8C (in 800669E4), 800681E8 (in 80068114), 8006A4E0 (in 8006A3C0).
// Time: 8 before the call, 62 after (fdivs counts 17, mtlr 2).
void ToPercentOfViewSize_80064B48(void) {
    uint32_t px = G_ARG(1), py = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x1C, g_gpr(31));
    g_write32(frame + 0x18, g_gpr(30));
    g_set_gpr(31, py);
    g_set_gpr(30, px);
    g_set_gpr(1, frame);
    g_charge(8);
    g_call(CALL_800A0590);
    g_charge(62);
    uint32_t view = g_read32(VIEW_805D896C);
    g_write32(frame + 8, 0x43300000u);
    uint32_t width = g_read32(view + 0xC);
    g_write32(frame + 0xC, width);
    double big = load_double(TWO_TO_52_805DA3D0);
    double x = load_single(px);
    double hundred = load_single(HUNDRED_805DA3C8);
    float w = g_single(two_to_52_plus(width) - big);
    float xq = g_single(x / (double)w);
    float xr = g_single(hundred * (double)xq);
    g_write32(frame + 0x10, 0x43300000u);
    store_float(px, xr);
    view = g_read32(VIEW_805D896C);
    double y = load_single(py);
    uint32_t height = g_read32(view + 8);
    g_write32(frame + 0x14, height);
    float h = g_single(two_to_52_plus(height) - big);
    float yq = g_single(y / (double)h);
    float yr = g_single(hundred * (double)yq);
    store_float(py, yr);
    g_set_fpr_single(0, yr);
    g_set_fpr_single(1, y);
    g_set_fpr(2, big);
    g_set_fpr_single(3, hundred);
    g_set_gpr(31, g_read32(frame + 0x1C));
    g_set_gpr(30, g_read32(frame + 0x18));
    g_set_gpr(1, sp);
    G_RETURN(view);
}
