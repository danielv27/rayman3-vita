// Small functions with one call or a fixed four-byte marker, and a value that steps up
// and down between two limits. What the structures and globals are is not known beyond
// what is said of each.
//
// Time: each block as the generated code charges it; the block with a `bl` is charged
// before the call, and the callee passes its own time. 800546A8 and 8008ACEC build the
// original's stack frame around their call (docs/NATIVE.md, "The stack frame"); the
// others' frames are not reproduced (below the caller's stack pointer); 8008B258 and
// 8008B2FC keep their marker in theirs, but pass its address to no one.
#include "guest/guest.h"
#include "native.h"

enum {
    NOTHING_80147FCC = 0x80147FCC,                  // (obj): does nothing (native)
    TRANSFORM_ADD_TRANSLATION_80076780 = 0x80076780, // (transform, v), native
    // A word the code writes and compares a byte at a time: E1 23 45 6E.
    MARKER = 0xE123456Eu,
    ENABLED_805D72D0 = 0x805D72D0,
    STATE_805D8848 = 0x805D8848,
    RISING_805D72CC = 0x805D72CC,
    VALUE_805D72C8 = 0x805D72C8,
};

// 800546A8 (obj): obj+0x38 = word at 805D86B0, +0x40 = 805D86AC, +0x3C = 805D86A8,
// +0x44 = 805D86A4 (in that order), then Nothing_80147FCC (obj), whose r3 is returned as
// it comes (declared INT so the test compares it; neither caller seen reading it).
// Time: 12 before the call, 5 after. Callers (all direct): 80094E90, 800C8FA0.
// Frame 0x10: the back chain and the return address, written before the four stores.
void SetFields38To44_800546A8(void) {
    uint32_t obj = G_ARG(0);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_write32(obj + 0x38, g_read32(0x805D86B0));
    g_write32(obj + 0x40, g_read32(0x805D86AC));
    g_write32(obj + 0x3C, g_read32(0x805D86A8));
    g_write32(obj + 0x44, g_read32(0x805D86A4));
    g_charge(12);
    g_call(NOTHING_80147FCC);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8008ACEC (obj, v): Transform_AddTranslation_80076780 (obj + 0xCC, v), r4 as given; its
// r3 is returned as it comes (declared INT). So obj holds a transform record at +0xCC.
// Time: 5 before the call, 5 after. Callers (all direct): 8007ECEC, 8007F044.
// Frame 0x10: the back chain and the return address.
void AddTranslationAtCC_8008ACEC(void) {
    g_charge(5);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, G_ARG(0) + 0xCC);
    g_call(TRANSFORM_ADD_TRANSLATION_80076780);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8008B258 (p) -> p + 4: the four bytes E1 23 45 6E are stored at p .. p + 3, one byte at
// a time (the original copies them from its stack frame with its general byte-copy
// loop). r3 ends at p + 4, as the original leaves it; one caller (8008B558) returns
// straight after the call, so INT. When p + 4 wraps past 0xFFFFFFFF nothing is stored
// and p is returned, as in the original. Reading the bytes as a marker that tells a
// valid block (see 8008B2FC) is a guess. Time: 9 + 4 + 2 + 5 for each byte + 2 = 37;
// 9 + 2 when nothing is stored. Callers (all direct): 8008B558, 8008BA40.
void WriteMarker_8008B258(void) {
    uint32_t p = G_ARG(0);
    if (p >= p + 4) {
        g_charge(11);
        return;
    }
    for (int k = 0; k < 4; k++)
        g_write8(p + k, (uint8_t)(MARKER >> (24 - 8 * k)));
    g_charge(37);
    G_RETURN(p + 4);
}

// 8008B2FC (p) -> 1 when the four bytes at p are E1 23 45 6E, else 0 (compared in order,
// as signed bytes, stopping at the first that differs). Time: 12, then 6 for each byte
// compared and 3 for each that is equal, then 7 (all equal: 55; first difference at byte
// k: 25 + 9k); 12 + 7 when p + 4 wraps past 0xFFFFFFFF (then the result is 0: the
// original's result is whether the place reached is p + 4, and nothing was walked).
// Caller (only): 8008B954.
void CheckMarker_8008B2FC(void) {
    uint32_t p = G_ARG(0);
    unsigned charge = 12;
    uint32_t k = 0;
    if (p < p + 4) {
        for (; k < 4; k++) {
            charge += 6;
            if ((int8_t)g_read8(p + k) != (int8_t)(uint8_t)(MARKER >> (24 - 8 * k)))
                break;
            charge += 3;
        }
        g_charge(charge + 7);
        G_RETURN(k == 4);
        return;
    }
    g_charge(charge + 7);
    G_RETURN(0);
}

// 80064EDC (): unless the word at 805D72D0 is 0 or the one at 805D8848 is 7 or 8, the
// signed word at 805D72C8 is stepped by 5: up while the word at 805D72CC is not 0, until
// it passes 0x122 (then 805D72CC = 0), down while it is 0, until it falls below 0xD2
// (then 805D72CC = 1). The new value is stored even on the step that turns. On those two
// paths r3 is left holding the value before the step, as in the original (its caller,
// 8006A164, does not read it before setting it; declared INT so the test compares it).
// Reading this as a value swinging between 0xD2 and 0x122 (a pulse, perhaps of a colour
// or a size) is a guess. Time: 3 when 805D72D0 is 0; 6 when 805D8848 is 7; 9 when 8;
// otherwise 16, or 19 on the step that turns. Caller (only): 8006A1C8.
void SwingValue_80064EDC(void) {
    if (g_read32(ENABLED_805D72D0) == 0) {
        g_charge(3);
        return;
    }
    int32_t state = (int32_t)g_read32(STATE_805D8848);
    if (state == 7) {
        g_charge(6);
        return;
    }
    if (state == 8) {
        g_charge(9);
        return;
    }
    uint32_t before;
    if (g_read32(RISING_805D72CC) != 0) {
        before = g_read32(VALUE_805D72C8);
        int32_t value = (int32_t)(before + 5);
        g_write32(VALUE_805D72C8, (uint32_t)value);
        if (value <= 0x122) {
            g_charge(16);
        } else {
            g_write32(RISING_805D72CC, 0);
            g_charge(19);
        }
    } else {
        before = g_read32(VALUE_805D72C8);
        int32_t value = (int32_t)(before - 5);
        g_write32(VALUE_805D72C8, (uint32_t)value);
        if (value >= 0xD2) {
            g_charge(16);
        } else {
            g_write32(RISING_805D72CC, 1);
            g_charge(19);
        }
    }
    G_RETURN(before);
}
