// 801954A4: (c) -> the value of the hexadecimal digit c, or 0 when c is not one.
//
// c is taken as its low byte (unsigned): '0'-'9' give 0-9, 'A'-'F' and 'a'-'f' give
// 10-15, anything else 0 (so "0" and "not a digit" give the same result). All its direct
// callers are in 801953DC, eight calls in a row, which looks like reading a 32-bit value
// from eight hex digits; that is a guess from the call count, not established.
//
// Time, block by block as the generated code charges them: 3 to test c < '0', 2 to test
// c > '9', 3 to return a decimal digit; 2 and 2 for 'A' and 'F', 3 to return; 2 and 2 for
// 'a' and 'f', 3 to return; 2 to return 0. A block that does not branch away falls
// through to the next test.
#include "guest/guest.h"
#include "native.h"

void HexDigitValue_801954A4(void) {
    int32_t c = (int32_t)(G_ARG(0) & 0xFF);
    unsigned charge = 3;
    if (c >= 0x30) {
        charge += 2;
        if (c <= 0x39) {
            g_charge(charge + 3);
            G_RETURN((c - 0x30) & 0xFF);
            return;
        }
    }
    charge += 2;
    if (c >= 0x41) {
        charge += 2;
        if (c <= 0x46) {
            g_charge(charge + 3);
            G_RETURN((c - 0x37) & 0xFF);
            return;
        }
    }
    charge += 2;
    if (c >= 0x61) {
        charge += 2;
        if (c <= 0x66) {
            g_charge(charge + 3);
            G_RETURN((c - 0x57) & 0xFF);
            return;
        }
    }
    g_charge(charge + 2);
    G_RETURN(0);
}
