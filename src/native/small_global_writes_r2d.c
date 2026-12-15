// Three writers of r13-relative globals. What the globals hold is not established; only
// how these functions write them.
//
// Originals: 80139470 (4 instructions), 80140520 (2), 80140C50 (2). None calls another
// function; none returns a value (r3 is left as it came).
#include "guest/guest.h"
#include "native.h"

enum {
    FLOAT_92A8 = 0x805D92A8,
    FLOAT_92AC = 0x805D92AC,
    BYTE_93C1 = 0x805D93C1,
    BYTE_93D0 = 0x805D93D0,
    ZERO_BITS = 0x00000000,  // the constant 0.0 at 805DB750 (r2-0x6290)
};

// 80139470: () -> nothing. Stores 0.0 in the floats at 805D92A8 and then 805D92AC
// (loaded and stored as a single: the 32 bits of 0.0). Called from 8003B0EC in the
// scripted run.
void ClearFloats805D92A8(void) {
    g_charge(4);
    g_write32(FLOAT_92A8, ZERO_BITS);
    g_write32(FLOAT_92AC, ZERO_BITS);
}

// 80140520: (value) -> nothing. Stores the low byte of value at 805D93C1. Called from
// 80094E1C and 80094EB0 in the scripted run, with 0.
void SetByte805D93C1(void) {
    g_charge(2);
    g_write8(BYTE_93C1, (uint8_t)G_ARG(0));
}

// 80140C50: (value) -> nothing. Stores the low byte of value at 805D93D0. Called from
// 80094638 (with 1) and 80094674 (with 0) in the scripted run.
void SetByte805D93D0(void) {
    g_charge(2);
    g_write8(BYTE_93D0, (uint8_t)G_ARG(0));
}
