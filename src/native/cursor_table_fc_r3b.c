// Two functions that index a table of 0xFC-byte records at 8042F620 (in .bss); what the
// records are is not known.
//
// 800724CC (77 instructions) steps the same global cursor as Cursor805D8A04_StepAndTest
// (cursor_step_test.c) and belongs next to it. 800749AC (7 instructions) reads one
// halfword of a record. Neither calls another function.
//
// Time, from the generated code: 800749AC is one block of 9 (`mulli` counts 3).
// 800724CC is charged by block; see the function.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CURSOR = 0x805D8A04,        // .sbss, r13-relative
    CURSOR_TARGET = 0x805D8A08, // .sbss, r13-relative: a pointer; +0x2C receives the value
    TABLE_FC = 0x8042F620,
    HUNDRED_BITS = 0x42C80000,  // 100.0f, the constant at 805DA72C in .sdata2
};

static float load_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

// fctiwz as the reference does it: truncate; NaN and values below the int range give
// 0x80000000, values at or above 2^31 give 0x7FFFFFFF.
static int32_t to_int_toward_zero(double value) {
    if (isnan(value))
        return INT32_MIN;
    double t = trunc(value);
    if (t >= 2147483648.0)
        return INT32_MAX;
    if (t < -2147483648.0)
        return INT32_MIN;
    return (int32_t)t;
}

// 800724CC (records) -> 0 or 1.
//
// `records` points at a run of 0x18-byte records; the function looks at the next four,
// each by its signed halfword at +0xC, and leaves the cursor at 805D8A04 one record past
// them. In order: the cursor is set to records + 0x18, + 0x30, + 0x48 and + 0x60, each
// before that record's halfword is read. The first halfword is an index into the
// 0xFC-byte table; the second picks one of six floats (4..9 -> +0x8..+0x1C) reached
// through two pointers from the table (the word at +0x200, then that object's word at
// +8); the third and fourth are a lower and an upper bound.
//
// (Offsets from 8042F620 with a stride of 0xFC: 0x1FC, 0x200 and 0x2E4 lie two records
// on, so the table more likely starts at 8042F818 with fields +4, +8 and +0xEC.)
// If the table's byte (index * 0xFC + 0x1FC) is not 2, the result is 0. Otherwise the
// picked float (0.0 for a selector outside 4..9) is multiplied by 100 (one rounding to
// single) and truncated to an integer; if lower <= it <= upper (signed), the product is
// stored as a float at +0x2C of the structure 805D8A08 points to and the result is 1.
// Last, the cursor is read again and advanced by 0x18 (to records + 0x78).
//
// What the records, the table and the six floats are is not known. That the value is a
// fraction turned into a percentage is a guess from the factor 100.
void Cursor805D8A04_FloatPercentInRange(void) {
    uint32_t records = G_ARG(0);
    g_charge(25);
    g_write32(CURSOR, records + 0x18);
    int32_t index = (int16_t)g_read16(records + 0x18 + 0xC);
    g_write32(CURSOR, records + 0x30);
    uint32_t entry = TABLE_FC + (uint32_t)index * 0xFC;
    int32_t selector = (int16_t)g_read16(records + 0x30 + 0xC);
    g_write32(CURSOR, records + 0x48);
    uint8_t state = g_read8(entry + 0x1FC);
    int32_t lower = (int16_t)g_read16(records + 0x48 + 0xC);
    uint32_t object = g_read32(entry + 0x200);
    g_write32(CURSOR, records + 0x60);
    int32_t upper = (int16_t)g_read16(records + 0x60 + 0xC);

    uint32_t result = 0;
    if (state == 2) {
        // The compare chain of the original, block by block.
        float value = 0.0f;
        uint32_t offset = 0;
        g_charge(2);  // == 7?
        if (selector == 7) {
            g_charge(3), offset = 0x14;
        } else {
            g_charge(1);  // > 7?
            if (selector > 7) {
                g_charge(2);  // == 9?
                if (selector == 9) {
                    g_charge(2), offset = 0x1C;
                } else {
                    g_charge(1);  // > 9: none
                    if (selector < 9)
                        g_charge(1 + 3), offset = 0x18;
                }
            } else {
                g_charge(2);  // == 5?
                if (selector == 5) {
                    g_charge(3), offset = 0xC;
                } else {
                    g_charge(1);  // > 5 (6)?
                    if (selector > 5) {
                        g_charge(3), offset = 0x10;
                    } else {
                        g_charge(2);  // >= 4 (4)?
                        if (selector >= 4)
                            g_charge(3), offset = 0x8;
                        else
                            g_charge(1);  // none
                    }
                }
            }
        }
        if (offset)
            value = load_float(g_read32(object + 8) + offset);

        float hundred;
        uint32_t hundred_bits = HUNDRED_BITS;
        memcpy(&hundred, &hundred_bits, sizeof hundred);
        float product = g_single((double)hundred * value);
        int32_t percent = to_int_toward_zero(product);
        g_charge(8);
        bool inside = false;
        if (percent >= lower) {
            g_charge(2);
            if (percent <= upper)
                g_charge(1), inside = true;
        }
        g_charge(6);
        if (inside) {
            g_charge(2);
            uint32_t bits;
            memcpy(&bits, &product, sizeof bits);
            g_write32(g_read32(CURSOR_TARGET) + 0x2C, bits);
            result = 1;
        }
    }
    g_charge(5);
    g_write32(CURSOR, g_read32(CURSOR) + 0x18);
    G_RETURN(result);
}

// 800749AC (index) -> the signed halfword at +0x2E4 of the 0xFC-byte table record
// `index` (only the low byte of the argument is used), sign-extended.
void TableFC_GetHalf2E4_800749AC(void) {
    g_charge(9);
    uint32_t index = G_ARG(0) & 0xFF;
    G_RETURN((int32_t)(int16_t)g_read16(TABLE_FC + index * 0xFC + 0x2E4));
}
