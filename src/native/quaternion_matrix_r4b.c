// 8005B354 (out, q): builds a 3x3 rotation matrix from four floats (x, y, z, w) at q,
// by the usual unit-quaternion formula, rows of three floats 12 bytes apart:
//   1 - (yy + zz)   xy - wz         xz + wy
//   xy + wz         1 - (xx + zz)   yz - wx
//   xz - wy         yz + wx         1 - (xx + yy)
// where xx = x * (x + x), xy = x * (y + y), wz = w * (z + z) and so on. That q is a
// quaternion is read from the formula; the code does not say whether it must be of
// unit length (it does not normalise).
//
// The nine products go first to globals at 805D8710-805D8730 (.sbss, scratch as far as
// this function shows) in the original's order, and the matrix is then built by reading
// them back, so the native code writes and reads them as the original does. q's floats
// are read again where the original reads them again. Every operation is single
// precision, rounded once; both factors of each product are singles already. The 1.0 is
// the constant at 805DA348 (.sdata2), read from there.
//
// Callers: 8005C19C, 8005C7F4, 8005C8B0, 8005CB94; none reads r3 or f1 afterwards.
// No call, one path: 72.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ONE = 0x805DA348,
};

// The products, by address: s_ab = a * (b + b).
enum {
    S_ZZ = 0x805D8710,
    S_YZ = 0x805D8714,
    S_YY = 0x805D8718,
    S_XZ = 0x805D871C,
    S_XY = 0x805D8720,
    S_XX = 0x805D8724,
    S_WZ = 0x805D8728,
    S_WY = 0x805D872C,
    S_WX = 0x805D8730,
};

static float load_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

void QuaternionToMatrix3x3_8005B354(void) {
    g_charge(72);
    uint32_t out = G_ARG(0), q = G_ARG(1);
    float x2 = load_float(q + 0);
    float y2 = load_float(q + 4);
    x2 = g_single((double)x2 + x2);
    float w = load_float(q + 0xC);
    float z2 = load_float(q + 8);
    y2 = g_single((double)y2 + y2);
    float one = load_float(ONE);
    z2 = g_single((double)z2 + z2);
    store_float(S_WX, g_single((double)w * x2));
    store_float(S_WY, g_single((double)load_float(q + 0xC) * y2));
    store_float(S_WZ, g_single((double)load_float(q + 0xC) * z2));
    store_float(S_XX, g_single((double)load_float(q + 0) * x2));
    store_float(S_XY, g_single((double)load_float(q + 0) * y2));
    store_float(S_XZ, g_single((double)load_float(q + 0) * z2));
    float yy = g_single((double)load_float(q + 4) * y2);
    store_float(S_YY, yy);
    store_float(S_YZ, g_single((double)load_float(q + 4) * z2));
    float zz = g_single((double)load_float(q + 8) * z2);
    float sum = g_single((double)yy + zz);
    store_float(S_ZZ, zz);
    store_float(out + 0x00, g_single((double)one - sum));
    store_float(out + 0x0C, g_single((double)load_float(S_XY) + load_float(S_WZ)));
    store_float(out + 0x18, g_single((double)load_float(S_XZ) - load_float(S_WY)));
    store_float(out + 0x04, g_single((double)load_float(S_XY) - load_float(S_WZ)));
    store_float(out + 0x10, g_single((double)one - g_single((double)load_float(S_XX) + load_float(S_ZZ))));
    store_float(out + 0x1C, g_single((double)load_float(S_YZ) + load_float(S_WX)));
    store_float(out + 0x08, g_single((double)load_float(S_XZ) + load_float(S_WY)));
    store_float(out + 0x14, g_single((double)load_float(S_YZ) - load_float(S_WX)));
    store_float(out + 0x20, g_single((double)one - g_single((double)load_float(S_XX) + load_float(S_YY))));
}
