// 8006B218: () sets the float at 805D7368 (in .sbss, r13-0x7C18) to 1.0. Returns
// nothing. The 1.0 is the constant at r2-0x7350 (805DA690). In the scripted run it is
// called from 8008FD7C. What the global holds (a scale or a factor that this resets) is
// not known.
#include "guest/guest.h"
#include "native.h"

enum { GLOBAL = 0x805D7368, ONE_BITS = 0x3F800000 };

void SetFloat805D7368ToOne(void) {
    g_charge(3);
    g_write32(GLOBAL, ONE_BITS);
}
