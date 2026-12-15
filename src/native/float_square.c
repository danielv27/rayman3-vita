// 800291C4: returns x * x in single precision.
//
// (f1 = x): one single-precision multiply of f1 by itself; the result goes back in f1.
// Called from 80078310/8007831C/80078328 (three in a row, likely the three parts of a
// vector) and from 80113224/80113238; what the values are is not established.
//
// As on the CPU (and in the reference, DolRecomp's force_25_bit), the second factor of
// a single-precision multiply is first rounded to 25 significant bits; the product is
// then rounded to single. When x is a single already (the usual case) the first step
// changes nothing. The FPSCR non-IEEE mode is not modelled here: the game is not known
// to set it.
//
// Original: 2 instructions; it calls nothing.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

// Rounds the significand of a double to 25 bits (ties away from zero, by adding the
// first dropped bit), as the multiplier's second input is on this CPU. Denormal doubles
// keep 25 significant bits counted from their leading one.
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

void SquareSingle(void) {
    g_charge(2);
    double x = g_fpr(1);
    double product = x * round_to_25_bits(x);  // the reference multiplies in double
    g_set_fpr_single(1, (double)(float)product);       // then rounds once to single
}
