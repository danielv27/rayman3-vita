// Two text helpers of 80194D6C-801954A4: the end of the current line of a text buffer,
// and an eight-digit hexadecimal number. They call String_FindChar_80026FD0 and
// HexDigitValue_801954A4, both native.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks, as the generated code charges them; the block with a call is charged before
// it, the callee passes its own time. Both build the original's stack frame
// (docs/NATIVE.md, "The stack frame"): 0x10 bytes, the back chain, the return address,
// r31 and r30 saved at sp - 4 and sp - 8 and holding during each call what the original
// has in them (said at each function); each call is named by its site, the callee being
// called from more than one. r1 and both registers are back on every return. Callers named are every direct `bl`
// site in the binary (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

enum {
    STRING_FIND_CHAR_80026FD0 = 0x80026FD0,  // (s, c) -> address of c in s (0: none)
    HEX_DIGIT_VALUE_801954A4 = 0x801954A4,   // (c) -> 0-15 for a hex digit, else 0
};

// 80194D6C (obj) -> an address in the text at obj + 0x83C (a pointer to the current
// place, a guess), or 0. a = FindChar (text, '\n'), b = FindChar (text, '\r'), the
// text pointer read again for each call and once more after them. If a or b is the
// text pointer itself (the text starts with a line break), 0. Otherwise the nearer of
// a and b that was found (unsigned compare; obj + 0x38 when neither was), but no
// further than the word at obj + 0x38 (unsigned: the end of the text, a guess).
// Caller: 80194E78.
//
// Time: 9 before the first call, 5 before the second, 4 after it; then 8 when a is the
// text; else 2, and 8 more when b is the text; else 2 and: neither found 4, only b
// found 5, only a found 6, both found 6 and 1 more when a < b; then 3, 1, 1 and 8.
// Frame: r30 = obj during both calls, r31 = a during the second.
void LineEnd_80194D6C(void) {
    uint32_t obj = G_ARG(0);
    g_charge(9);
    uint32_t sp = g_gpr(1), saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_write32(sp - 8, saved30);
    g_set_gpr(30, obj);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, g_read32(obj + 0x83C));
    g_set_gpr(4, 10);
    g_call_from(STRING_FIND_CHAR_80026FD0, 0x80194D8C);
    uint32_t a = g_gpr(3);
    g_charge(5);
    g_set_gpr(31, a);
    g_set_gpr(3, g_read32(obj + 0x83C));
    g_set_gpr(4, 13);
    g_call_from(STRING_FIND_CHAR_80026FD0, 0x80194DA0);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    uint32_t b = g_gpr(3);
    uint32_t text = g_read32(obj + 0x83C);
    unsigned charge = 4;
    if (a == text) {
        g_charge(charge + 8);
        G_RETURN(0);
        return;
    }
    charge += 2;
    if (b == text) {
        g_charge(charge + 8);
        G_RETURN(0);
        return;
    }
    charge += 2;
    uint32_t r;
    if (a == 0 && b == 0) {
        charge += 4;
        r = g_read32(obj + 0x38);
    } else if (a == 0) {
        charge += 5;
        r = b;
    } else if (b == 0) {
        charge += 6;
        r = a;
    } else {
        charge += 6;
        r = b;
        if (a < b) {
            charge += 1;
            r = a;
        }
    }
    uint32_t end = g_read32(obj + 0x38);
    if (r >= end)
        r = end;
    g_charge(charge + 3 + 1 + 1 + 8);
    G_RETURN(r);
}

static uint32_t rotl32(uint32_t x, unsigned n) { return (x << n) | (x >> (32 - n)); }

// 801953DC (s) -> the 32-bit value of the eight hexadecimal digits at s, most
// significant first (a character that is not a digit counts as 0). Each digit's value
// goes through HexDigitValue_801954A4; the characters are read in the order s[1], s[0],
// s[2], ..., s[7], each just before its call. The first two values are shifted in whole
// (by 24 and 28); the next five are rotated into their byte-wide places (masks
// 0FF00000, 00FF0000, ... 00000FF0) and the last is masked to its low byte, as the
// original does, so a value above 15 would spill into the next digit as there. Callers:
// 801955F0, 801955FC. Time: 8 before the first call, 4 before the second, 5 before each
// of the other six, 9 after the last.
// Frame: r31 = s during the first seven calls; r30 = the value so far from the second
// call on (as it was before the seventh digit during the last call), r31 = the value
// with the seventh digit during the last. The eight calls are at 801953F8, 80195408, and
// 0x14 apart from 8019541C to 80195480.
void ParseHex8_801953DC(void) {
    uint32_t s = G_ARG(0);
    g_charge(8);
    uint32_t sp = g_gpr(1), saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, s);
    g_write32(sp - 8, saved30);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, g_read8(s + 1));
    g_call_from(HEX_DIGIT_VALUE_801954A4, 0x801953F8);
    uint32_t v = g_gpr(3) << 24;
    g_charge(4);
    g_set_gpr(30, v);
    g_set_gpr(3, g_read8(s + 0));
    g_call_from(HEX_DIGIT_VALUE_801954A4, 0x80195408);
    v |= g_gpr(3) << 28;
    static const struct { unsigned rot; uint32_t mask; } place[5] = {
        {20, 0x0FF00000}, {16, 0x00FF0000}, {12, 0x000FF000}, {8, 0x0000FF00}, {4, 0x00000FF0},
    };
    uint32_t before = v;
    for (int i = 0; i < 5; i++) {
        g_charge(5);
        g_set_gpr(30, v);
        g_set_gpr(3, g_read8(s + 2 + i));
        g_call_from(HEX_DIGIT_VALUE_801954A4, 0x8019541C + 0x14 * (uint32_t)i);
        before = v;
        v |= rotl32(g_gpr(3), place[i].rot) & place[i].mask;
    }
    g_charge(5);
    g_set_gpr(30, before);
    g_set_gpr(31, v);
    g_set_gpr(3, g_read8(s + 7));
    g_call_from(HEX_DIGIT_VALUE_801954A4, 0x80195480);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    v |= g_gpr(3) & 0xFF;
    g_charge(9);
    G_RETURN(v);
}
