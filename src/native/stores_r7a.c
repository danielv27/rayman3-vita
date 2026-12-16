// Functions that store into a structure or into globals: a byte set in one or all
// 0x8C-byte records of a table, a pair of globals reset, a counter clamp, a slot of a
// pointer table, and a rescale of a word when a byte divisor changes.
//
// Time: the original's blocks, as the generated code charges them, pass by pass.
// Stack frames are not reproduced (800471A0's temporaries are below the caller's stack
// pointer and go to no callee).
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STATE_805D8548 = 0x805D8548,     // a word (small data, r13 - 0x6A38); 1 and -1 seen
    PAIR0_805D854C = 0x805D854C,     // two words (r13 - 0x6A34)
    PAIR1_805D8554 = 0x805D8554,     // two words (r13 - 0x6A2C)
    WORD_803E7C78 = 0x803E7C78,      // a word (.data), +0x6C of 803E7C0C
    SCALE_805D7100 = 0x805D7100,     // a single (small data, r13 - 0x7E80)
};

// 8003323C (p, index, value) -> pointer: t is the word at (the word at p) + 0x94, a
// table of 0x8C-byte records, and n the word at (the word at p) + 0x98 its length.
// Stores the low byte of value at +0x89 of record index (the low halfword of index), or
// of every record when that is 0xFFFF; nothing when t is null. r3 is left as the
// original leaves it, which the test compares: 0 for a null t, else the address of the
// record written for one index, t + n * 0x8C for all records (n read before index is
// tested). Callers (all direct): 80046C6C, 8011E544, 8011E570, 8011E590, 8011E5B0.
// Time: 4 for a null t; else 4, then 6 for one record (`mulli` counting 3); for all: 2,
// and returned there when n is 0; else 4, 10 per group of 8 records and 2 after them
// when there was a group (returned when n is a multiple of 8), then 2 and 3 per record
// left, then 1.
void SetRecordByte89_8003323C(void) {
    uint32_t base = g_read32(G_ARG(0));
    uint32_t index = G_ARG(1) & 0xFFFF;
    uint8_t value = (uint8_t)G_ARG(2);
    uint32_t t = g_read32(base + 0x94);
    g_charge(4);
    if (t == 0) {
        G_RETURN(0);
        return;
    }
    uint32_t n = g_read32(base + 0x98);
    g_charge(4);
    if (index != 0xFFFF) {
        g_charge(6);
        uint32_t record = t + index * 0x8C;
        g_write8(record + 0x89, value);
        G_RETURN(record);
        return;
    }
    g_charge(2);
    if (n == 0) {
        G_RETURN(t);
        return;
    }
    g_charge(4);
    uint32_t groups = n >> 3, rest = n;
    if (groups != 0) {
        for (uint32_t g = 0; g < groups; g++) {
            g_charge(10);
            for (uint32_t k = 0; k < 8; k++)
                g_write8(t + k * 0x8C + 0x89, value);
            t += 8 * 0x8C;
        }
        g_charge(2);
        rest = n & 7;
        if (rest == 0) {
            G_RETURN(t);
            return;
        }
    }
    g_charge(2);
    for (uint32_t k = 0; k < rest; k++) {
        g_charge(3);
        g_write8(t + 0x89, value);
        t += 0x8C;
    }
    g_charge(1);
    G_RETURN(t);
}

// 800360DC (v) -> r3 as the original leaves it: with v not 0 and the word at 805D8548
// not 1, stores v there, 100 into both words at 805D8554 and 0 into both at 805D854C (in
// that order), and returns 805D854C; with v 0 and the word 1, stores -1 there and
// returns 0; otherwise stores nothing and returns v. What the words hold is not known.
// Callers (all direct): 8005221C, 80131BF0, 80131BFC. Time: 15 for the stores of v; 7
// for v not 0 with the word 1; for v 0, 7 with the word not 1 and 10 with the store of
// -1.
void SetStateResetPairs_800360DC(void) {
    uint32_t v = G_ARG(0);
    g_charge(2);
    if (v != 0) {
        g_charge(3);
        if (g_read32(STATE_805D8548) != 1) {
            g_charge(10);
            g_write32(STATE_805D8548, v);
            g_write32(PAIR1_805D8554, 100);
            g_write32(PAIR1_805D8554 + 4, 100);
            g_write32(PAIR0_805D854C, 0);
            g_write32(PAIR0_805D854C + 4, 0);
            G_RETURN(PAIR0_805D854C);
            return;
        }
    }
    g_charge(2);
    if (v != 0)
        return;
    g_charge(3);
    if (g_read32(STATE_805D8548) != 1)
        return;
    g_charge(3);
    g_write32(STATE_805D8548, 0xFFFFFFFFu);
}

// fctiwz: toward zero to a signed word, saturating; a NaN gives 0x80000000.
static int32_t to_int_toward_zero(double x) {
    if (isnan(x) || x <= -2147483649.0)
        return INT32_MIN;
    if (x >= 2147483648.0)
        return INT32_MAX;
    return (int32_t)x;
}

// 800471A0 (p, b): d = (the low byte of b) times the single at 805D7100 (single-precision
// multiply), truncated toward zero to a word (fctiwz). When the low byte of b is above 1,
// the word w at p + 0xC8 is rescaled against the word g at 803E7C78:
// w = g - (old byte at p + 0xF0) * (g - w) / (d's low byte), all 32-bit unsigned (a
// divisor 0 gives 0, as the reference has it). Then the low byte of d goes to p + 0xF0.
// So w looks like a time stamp kept relative to g with the byte as a rate; that is a
// guess. r3 is not changed. Callers (all direct): 80046CEC, 80054748, 80054798, 80056368,
// 80058318, 80058370, 80058498. Time: 15, then 54 for the rescale (`mullw` 5, `divwu`
// 40), then 3.
void RescaleByByteF0_800471A0(void) {
    uint32_t p = G_ARG(0);
    uint32_t b = G_ARG(1) & 0xFF;
    uint32_t bits = g_read32(SCALE_805D7100);
    float scale;
    memcpy(&scale, &bits, sizeof scale);
    float product = g_single((double)(float)b * (double)scale);
    uint32_t d = (uint32_t)to_int_toward_zero(product);
    g_charge(15);
    if (b > 1) {
        uint32_t w = g_read32(p + 0xC8);
        uint32_t old = g_read8(p + 0xF0);
        uint32_t g = g_read32(WORD_803E7C78);
        uint32_t divisor = d & 0xFF;
        uint32_t scaled = old * (g - w);
        uint32_t q = divisor == 0 ? 0 : scaled / divisor;
        g_charge(54);
        g_write32(p + 0xC8, g - q);
    }
    g_charge(3);
    g_write8(p + 0xF0, (uint8_t)d);
}

// 800472B4 (p, b): stores b's low byte at p + 0x156, then clears the byte at p + 0x157
// (stores 0) unless it, read signed, is below the byte at p + 0x156 (read unsigned). So
// +0x157 looks like a counter kept below a limit at +0x156; that is a guess. r3 is not
// changed. Callers (all direct): 80046890, 80046D88, 8012A584. Time: 6, then 3 for the
// clear.
void SetLimit156_800472B4(void) {
    uint32_t p = G_ARG(0);
    g_write8(p + 0x156, (uint8_t)G_ARG(1));
    int32_t counter = (int8_t)g_read8(p + 0x157);
    int32_t limit = g_read8(p + 0x156);
    g_charge(6);
    if (counter < limit)
        return;
    g_charge(3);
    g_write8(p + 0x157, 0);
}

// 8006C678 (p, i, v) -> slot: slot is word i (the low halfword of i, signed) of the
// table whose address is the word at p + 0x14; stores v into the word at slot and
// returns slot (the original leaves it in r3; caller 800928F4 calls on right after, so
// it is declared INT). Callers (all direct): 800927F0, 800928F4. Time: 6.
void SetTableSlotWord_8006C678(void) {
    uint32_t p = G_ARG(0), v = G_ARG(2);
    int32_t i = (int16_t)G_ARG(1);
    uint32_t table = g_read32(p + 0x14);
    uint32_t slot = g_read32(table + (uint32_t)i * 4);
    g_charge(6);
    g_write32(slot, v);
    G_RETURN(slot);
}
