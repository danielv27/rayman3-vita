// 800A2078: () -> 1 if either of two byte flags is set, and then clears both; else 0.
//
// The flags are the bytes at 805D8C41 (tested as unsigned) and 805D89C0 (tested as a
// signed byte; for "is it zero" that is the same). The second is only read when the
// first is 0. When either is non-zero, 0 is stored to 805D8C41 and then to 805D89C0,
// even if one of them was 0 already. What sets them, and what they stand for, is not
// established; the function sits just before the SDK's VI library in the code, but is
// not part of it as far as the symbol list shows. In the scripted run it is called from
// 8000FA7C and 800A235C.
//
// Original: 13 instructions; every path runs 8 of them except the one where only the
// second flag is set (11). Calls nothing.
#include "guest/guest.h"
#include "native.h"

enum { FLAG_A = 0x805D8C41, FLAG_B = 0x805D89C0 };

void TakeFlags805D8C41_805D89C0(void) {
    bool set;
    if (g_read8(FLAG_A) != 0) {
        g_charge(8);
        set = true;
    } else {
        set = g_read8(FLAG_B) != 0;
        g_charge(set ? 11 : 8);
    }
    if (set) {
        g_write8(FLAG_A, 0);
        g_write8(FLAG_B, 0);
    }
    G_RETURN(set ? 1 : 0);
}
