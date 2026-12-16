// Turning four signed 16-bit values into floats scaled by 1/32767.
//
// A value of 32767 becomes 1.0 and -32767 becomes -1.0 (-32768 a little below -1.0),
// so these look like packed normalised components (a quaternion or a direction, say);
// what they describe is not established.
//
// Original: 8005B2BC, 38 instructions. (out, in): out[i] = (float)in[i] * k for i = 0..3,
// where in holds four big-endian s16 and k is the single nearest 1/32767 (bits
// 0x38000100, read from the program's constant pool). The integer converts to float
// exactly; the product is rounded once, to single. Returns nothing. Its stack frame
// (used for the integer-to-float conversion) is below the caller's stack pointer and is
// not reproduced.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

void S16x4ToUnitFloats(void) {
    g_charge(38);
    uint32_t out = G_ARG(0), in = G_ARG(1);
    const uint32_t k_bits = 0x38000100;
    float k;
    memcpy(&k, &k_bits, sizeof k);
    for (uint32_t i = 0; i < 4; i++) {
        float value = g_single((double)(int16_t)g_read16(in + 2 * i) * k);
        uint32_t bits;
        memcpy(&bits, &value, sizeof bits);
        g_write32(out + 4 * i, bits);
    }
}
