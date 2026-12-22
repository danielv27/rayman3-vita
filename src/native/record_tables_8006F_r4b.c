// Two functions of 8006F500-8006FD00 around a table of 12-byte records at 8042F5C8
// (.bss) and a table of words at 802593E8 (.data), both indexed by a signed 16-bit
// number. What the records and the words are is not known; the names say what is read
// and written. Time as the generated code charges it (gen/dolrecomp/generated/chunks/).
#include "guest/guest.h"
#include "native.h"

enum {
    RECORDS = 0x8042F5C8,  // 12 bytes each
    WORDS = 0x802593E8,
    KIND10_WORD_TABLE_IS_ZERO = 0x8006FF90,  // native, Kind10_WordTableIsZero_8006FF90
};

// 8006F524 (n) -> by the signed byte at +0xA of record n (n taken as a signed 16-bit
// number):
//   -1:          word n of WORDS = 1, returns 0     (18)
//    0:          word n of WORDS = 0, returns 1     (21)
//   -3 or -2:    returns -1                         (16)
//   below -3:    returns -1                         (17)
//    1 and up:   returns -1                         (16)
// The -1 and 0 states map to the opposite flag and result; what they mean is not known.
void RecordStateToWordFlag_8006F524(void) {
    int32_t n = (int16_t)G_ARG(0);
    int32_t state = (int8_t)g_read8(RECORDS + 12 * (uint32_t)n + 0xA);
    uint32_t word = WORDS + 4 * (uint32_t)n;
    if (state == -1) {
        g_charge(18);
        g_write32(word, 1);
        G_RETURN(0);
    } else if (state == 0) {
        g_charge(21);
        g_write32(word, 0);
        G_RETURN(1);
    } else if (state >= 1) {
        g_charge(16);
        G_RETURN(-1);
    } else if (state >= -3) {
        g_charge(16);
        G_RETURN(-1);
    } else {
        g_charge(17);
        G_RETURN(-1);
    }
}

// 8006FC44 (p): when the halfword at p is 0x10, calls Kind10_WordTableIsZero(p)
// (8006FF90) and takes its result as a signed halfword; otherwise the result is -1. If
// that is 1, bit 0 of the byte at (word at p + 8) is set, else cleared (the byte is
// read and written back either way). The halfword looks like a kind tag (a guess).
// Caller: 8006FDAC (in a loop), which does not read r3 afterwards; the original leaves
// the result in r3, the native code does not.
// Time: kind 0x10 9 before the call, then 4; otherwise 13; then 11 when the bit is set,
// 10 when it is cleared. Frame 0x10, on both paths: the back chain at sp - 0x10, the
// return address at sp + 4, r31 saved at sp - 4 and holding p during the call.
void Kind10SetFlagBit_8006FC44(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    int32_t result;
    if (g_read16(p) == 0x10) {
        g_charge(9);
        g_set_gpr(1, sp - 0x10);
        g_set_gpr(31, p);
        g_call(KIND10_WORD_TABLE_IS_ZERO);
        g_set_gpr(31, saved31);
        g_set_gpr(1, sp);
        g_charge(4);
        result = (int16_t)g_gpr(3);
    } else {
        g_charge(13);
        result = -1;
    }
    uint32_t flags = g_read32(p + 8);
    if (result == 1) {
        g_charge(11);
        g_write8(flags, g_read8(flags) | 1);
    } else {
        g_charge(10);
        g_write8(flags, g_read8(flags) & 0xFE);
    }
}
