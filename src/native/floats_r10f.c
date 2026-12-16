// 8009FE80: three floats made into a packed colour word.
//
// Float rules (docs/NATIVE.md, "Getting a function exact"): each fmuls through
// g_single, with its second factor rounded to 25 bits as this CPU takes it; fctiwz as
// the reference does it; every float register the original touches is left as it
// leaves it.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    K255_805DAA64 = 0x805DAA64,  // the single 255.0
    COLOUR_805D8C30 = 0x805D8C30,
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

// The second factor of fmuls as the CPU takes it: rounded to 25 bits. Changes nothing
// when the factor is a single already. As round_to_25_bits in floats_r9d.c, after the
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
// 0 from a negative value. As fctiwz_bits in floats_r9d.c.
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

// 8009FE80 (f1 = r, f2 = g, f3 = b) -> r3: each of the three is multiplied by 255.0
// (the single at 805DAA64; fmuls, 255.0 first) and truncated to an integer (fctiwz):
// R, G, B. The word at 805D8C30 is written three times, as the original builds it
// there: R << 16, then that | G << 8, then that | B. Nothing is
// masked: an integer outside 0..255 spills into the neighbouring bits. So 805D8C30 ends
// as a 0x00RRGGBB colour for inputs in 0..1 (that it is a colour is a guess, from the
// 255 and the packing; 800A1C34 copies that word into a record it passes on). r3 is
// left at (R << 16) | (G << 8), as the original leaves it (INT).
//
// The original passes the three integers through 8-byte temporaries in its own frame
// (r1 - 0x20 + 8, + 0x10, + 0x18: what fctiwz left, high word 0xFFF80000..); that is
// below the caller's stack pointer and not written here. Float registers left: f0 =
// fctiwz of B's product in its first half and the product (B * 255 as a single) in its
// second; f1 the same for G; f2 = fctiwz of R's product in its first half, its second
// half as it came (fctiwz writes only the first); f4 = R's product, both halves (fmuls
// sets both). f3 is not changed. Callers: 800A1FF8 (in 800A1FD4), 80124048 (in
// 80123F78). Time: 23.
void ColourWordFromFloats_8009FE80(void) {
    double r = g_fpr(1), g = g_fpr(2), b = g_fpr(3);
    g_charge(23);
    double k = load_single(K255_805DAA64);
    double pr = (double)g_single(k * round_to_25_bits(r));
    double pg = (double)g_single(k * round_to_25_bits(g));
    double pb = (double)g_single(k * round_to_25_bits(b));
    uint64_t ir = fctiwz_bits(pr), ig = fctiwz_bits(pg), ib = fctiwz_bits(pb);
    uint32_t w = (uint32_t)ir << 16;
    g_write32(COLOUR_805D8C30, w);
    w |= (uint32_t)ig << 8;
    g_write32(COLOUR_805D8C30, w);
    g_write32(COLOUR_805D8C30, w | (uint32_t)ib);
    g_set_fpr_single(4, pr);
    g_set_fpr_single(1, pg);
    g_set_fpr(1, double_from_bits(ig));
    g_set_fpr_single(0, pb);
    g_set_fpr(0, double_from_bits(ib));
    g_set_fpr(2, double_from_bits(ir));
    G_RETURN(w);
}
