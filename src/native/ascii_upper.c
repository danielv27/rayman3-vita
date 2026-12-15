// 800270B4: turns the lower-case ASCII letters of a NUL-terminated string into upper
// case, in place.
//
// (s): s is the guest address of the string. Each byte from 'a' to 'z' gets 0x20
// subtracted; every other byte (including those from 0x80 up, which the original
// compares as negative) is left alone and not written. Returns nothing. The original
// ignores r4. The one caller seen in the scripted run (801424A0) passes strings in a
// buffer around 80EF0900; what they are is not established.
//
// Original: 15 instructions, a loop; it calls nothing.
#include "guest/guest.h"
#include "native.h"

void AsciiToUpperInPlace(void) {
    uint32_t s = G_ARG(0);
    unsigned charge = 2 + 4;  // entry, and the test of the final NUL with the return
    for (;; s++) {
        int8_t c = (int8_t)g_read8(s);
        if (c == 0)
            break;
        if (c < 'a')
            charge += 7;
        else if (c > 'z')
            charge += 9;
        else {
            charge += 12;
            g_write8(s, (uint8_t)(c - 0x20));
        }
    }
    g_charge(charge);
}
