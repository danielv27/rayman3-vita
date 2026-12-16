// Round 10 batch k: functions of 80195374-801A59FC that call no other function. Word
// and byte copies, getters, setters of globals, a string upper-caser and a parser of a
// "XXXXXXXX-XXXX-XXXX" hexadecimal string. What the records are is not known unless a
// comment says so; the names say what is read and written.
//
// Time: each block as the generated code charges it (tools/blocks.py). Callers named
// are every direct `bl` site in the binary (tools/blocks.py --callers); two functions
// have none and are reached through a pointer (seen called once, in frame 4: start-up).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CHAR_CLASS_801F5798 = 0x801F5798,  // a word per character (signed index): 0 ends a
                                       // number, 1 a digit, 2 a capital, 3 a small letter
    WORD_805D6F58 = 0x805D6F58,        // the word at 805D6F1C + 0x3C
    BASE_805D6F1C = 0x805D6F1C,
    PAIR_805D9730 = 0x805D9730,        // .sbss (r13 - 0x5850): two words
    VEC_803B59B0 = 0x803B59B0,         // three singles
    HUNDRED_805DBF78 = 0x805DBF78,     // the single 100.0 (.sdata2, r2 - 0x5A68)
    TEN_805DBF7C = 0x805DBF7C,         // the single 10.0 (r2 - 0x5A64)
    MINUS_HUNDRED_805DBF80 = 0x805DBF80,  // the single -100.0 (r2 - 0x5A60)
    TABLE_802376E0 = 0x802376E0,       // an address in .data (a table of the record's
                                       // functions, by the look of it, not checked)
    GUARD_805D97A8 = 0x805D97A8,       // .sbss (r13 - 0x57D8): a byte, 0 until first use
    STATIC_805D97AC = 0x805D97AC,      // .sbss (r13 - 0x57D4): what the byte guards
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

// (dst, src, flag): the word at dst = the word at src, then the byte at dst + 4 = the
// byte at flag. r3 is left as it came.
static void copy_word_and_byte(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1), flag = G_ARG(2);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(flag));
}

// (dst, src): the word at dst = the word at src, then the byte at dst + 4 = the byte at
// src + 4. r3 is left as it came.
static void copy_word_and_byte4(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(src + 4));
}

// (p) -> the word at p, plus add.
static void read_word_plus(uint32_t add, uint32_t charge) {
    g_charge(charge);
    G_RETURN(g_read32(G_ARG(0)) + add);
}

// 80195374 (s) -> the address of the terminating 0 of s: every byte of the 0-terminated
// string s that, as a signed byte, lies in 'a'..'z' has 0x20 taken off (the byte is read
// again before the store); others are left unwritten. An ASCII upper-caser. The result
// is r3 as the original leaves it, the pointer it walked along. Caller: 80188084 (in
// 80188044). Time: 5, plus per byte 7 below 'a', 9 above 'z', 12 for a small letter.
void UppercaseAsciiInPlace_80195374(void) {
    uint32_t s = G_ARG(0);
    uint32_t charge = 1 + 3;
    for (;;) {
        int32_t c = (int8_t)g_read8(s);
        if (c == 0)
            break;
        charge += 3;
        if (c >= 0x61) {
            charge += 2;
            if (c <= 0x7A) {
                charge += 3;
                g_write8(s, (uint8_t)(g_read8(s) - 0x20));
            }
        }
        charge += 1 + 3;
        s++;
    }
    g_charge(charge + 1);
    G_RETURN(s);
}

// 8019758C () -> 805D6F1C: the word at 805D6F58 (805D6F1C + 0x3C) = -1. r3 is left
// holding 805D6F1C, as the original leaves it. Caller: 801975C0 (in 801975A0). Time: 5.
void SetWord805D6F58MinusOne_8019758C(void) {
    g_charge(5);
    g_write32(WORD_805D6F58, 0xFFFFFFFFu);
    G_RETURN(BASE_805D6F1C);
}

// One run of hex digits from s: each byte, sign-extended, picks a word of the class table
// at 801F5798 (a negative byte reads before it). Class 0 ends the run; 1 adds the byte
// less 0x30, 2 the byte less 0x37, 3 the byte less 0x57, each to 16 times the value so
// far (32-bit, wrapping); any other class (negative, or 4 and up; signed compares) skips
// the byte. *charge gets the loop's time: 9 for the ending byte; 16, 12, 15 for classes
// 1, 2, 3; 13 for a negative class, 11 for 4 and up.
static uint32_t parse_hex_run(uint32_t s, uint32_t *charge) {
    uint32_t value = 0;
    for (;; s++) {
        int32_t c = (int8_t)g_read8(s);
        int32_t cls = (int32_t)g_read32(CHAR_CLASS_801F5798 + ((uint32_t)c << 2));
        *charge += 6;
        if (cls == 2) {
            *charge += 4 + 2;
            value = (uint32_t)c + (value << 4) - 0x37;
        } else if (cls > 2) {
            *charge += 1 + 2;
            if (cls >= 4) {
                *charge += 2;
            } else {
                *charge += 1 + 3 + 2;
                value = (uint32_t)c + (value << 4) - 0x57;
            }
        } else {
            *charge += 1 + 2;
            if (cls == 0)
                return value;
            *charge += 1;
            if (cls > 0) {
                *charge += 4 + 2;
                value = (uint32_t)c + (value << 4) - 0x30;
            } else {
                *charge += 1 + 2;
            }
        }
    }
}

// 80198D48 (out, s) -> 1 or 0: s must have '-' at s[8] and s[13] and its end (a 0 byte)
// at s[18], or the result is 0 and nothing is written. Otherwise the hex digits from
// s[0] up to the first byte of class 0 (see parse_hex_run) make the word at out, which
// is stored before the next run is read; the runs from s[9] and s[14] make the high and
// low halves of the word at out + 4 (the first shifted left 16, the second added, not
// masked); the result is 1. A parser of a "XXXXXXXX-XXXX-XXXX" identifier, by the look
// of it. Caller: 8018AC14 (in 8018AC00).
// Time: 5, 8 or 11 when the shape is wrong; else 27 plus the three runs' loop time.
void ParseHex8_4_4_80198D48(void) {
    uint32_t out = G_ARG(0), s = G_ARG(1);
    uint32_t charge = 3;
    if (g_read8(s + 8) != 0x2D) {
        g_charge(charge + 2);
        G_RETURN(0);
        return;
    }
    charge += 3;
    if (g_read8(s + 13) != 0x2D) {
        g_charge(charge + 2);
        G_RETURN(0);
        return;
    }
    charge += 3;
    if ((int8_t)g_read8(s + 18) != 0) {
        g_charge(charge + 2);
        G_RETURN(0);
        return;
    }
    charge += 4;
    uint32_t first = parse_hex_run(s, &charge);
    charge += 5;
    g_write32(out, first);
    uint32_t high = parse_hex_run(s + 9, &charge);
    charge += 4;
    uint32_t low = parse_hex_run(s + 14, &charge);
    charge += 5;
    g_write32(out + 4, (high << 16) + low);
    g_charge(charge);
    G_RETURN(1);
}

// 8019907C () -> 805D9730: the two words at 805D9730 and 805D9734 = 0, in that order.
// r3 is left holding 805D9730. No direct caller (reached through a pointer; seen once,
// in frame 4). Time: 5.
void ClearPair805D9730_8019907C(void) {
    g_charge(5);
    g_write32(PAIR_805D9730, 0);
    g_write32(PAIR_805D9730 + 4, 0);
    G_RETURN(PAIR_805D9730);
}

// 8019A470 (p) -> the word at p, plus 8. Callers: 8019A444 (in 8019A224), 8019B4EC (in
// 8019B3C4). Time: 3.
void ReadWordPlus8_8019A470(void) { read_word_plus(8, 3); }

// 8019A47C (p) -> the word at p. Callers: 8019A420, 8019A438 (in 8019A224), 8019B1B8 (in
// 8019B164), 8019B4C8, 8019B4E0 (in 8019B3C4). Time: 2.
void ReadWord_8019A47C(void) { read_word_plus(0, 2); }

// 8019A484 (p) -> the word at p. Callers: 8019A42C (in 8019A224), 8019B4D4 (in
// 8019B3C4). Time: 2.
void ReadWord_8019A484(void) { read_word_plus(0, 2); }

// 8019A658 (p) -> the word at p, plus 4. Callers: 8019A3EC (in 8019A224), 8019B494 (in
// 8019B3C4). Time: 3.
void ReadWordPlus4_8019A658(void) { read_word_plus(4, 3); }

// 8019E6C4 () -> 803B59B0: the singles at 803B59B0, 803B59B4 and 803B59B8 = 100.0, 10.0
// and -100.0, in that order, copied as bits from 805DBF78, 805DBF7C and 805DBF80. r3 is
// left holding 803B59B0. Float registers: f2 = 100.0, f1 = 10.0, f0 = -100.0 (each a
// loaded single, both halves), nothing else changed. No direct caller (reached through a
// pointer; seen once, in frame 4). Time: 8.
void SetVec803B59B0_8019E6C4(void) {
    g_charge(8);
    double hundred = load_single(HUNDRED_805DBF78);
    uint32_t hundred_bits = g_read32(HUNDRED_805DBF78);
    double ten = load_single(TEN_805DBF7C);
    uint32_t ten_bits = g_read32(TEN_805DBF7C);
    g_write32(VEC_803B59B0, hundred_bits);
    double minus = load_single(MINUS_HUNDRED_805DBF80);
    uint32_t minus_bits = g_read32(MINUS_HUNDRED_805DBF80);
    g_write32(VEC_803B59B0 + 4, ten_bits);
    g_write32(VEC_803B59B0 + 8, minus_bits);
    g_set_fpr_single(2, hundred);
    g_set_fpr_single(1, ten);
    g_set_fpr_single(0, minus);
    G_RETURN(VEC_803B59B0);
}

// 801A0DEC (p) -> the word at p + 0xC. Caller: 801A0FC4 (in 801A0ED0). Time: 2.
void GetField0C_801A0DEC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0xC));
}

// 801A1018 (dst, src, flag): see copy_word_and_byte. Caller: 801A0FF8 (in 801A0ED0).
// Time: 5.
void CopyWordAndByte_801A1018(void) { copy_word_and_byte(); }

// 801A102C (dst, src): see copy_word_and_byte4. Caller: 801A0FE8 (in 801A0ED0). Time: 5.
void CopyWordAndByte4_801A102C(void) { copy_word_and_byte4(); }

// 801A1484 (p) -> the word at p. Callers: 801A0EF4 (in 801A0ED0), 801A182C, 801A1844 (in
// 801A1728). Time: 2.
void ReadWord_801A1484(void) { read_word_plus(0, 2); }

// 801A148C (p) -> the word at p, plus 4. Caller: 801A0EE8 (in 801A0ED0). Time: 3.
void ReadWordPlus4_801A148C(void) { read_word_plus(4, 3); }

// 801A3724 (p, value): the words at p and p + 4 = 802376E0 and value, in that order. r3
// is left as it came. Callers: 8019ECD8, 8019F184, 8019F60C, 801A08D0, 801A0AE0,
// 801A2154, 801CCC88 (each in a function that starts 0x14 before it). Time: 5.
void SetTableAndWord4_801A3724(void) {
    uint32_t p = G_ARG(0), value = G_ARG(1);
    g_charge(5);
    g_write32(p, TABLE_802376E0);
    g_write32(p + 4, value);
}

// 801A39B4 () -> 805D97AC: when the byte at 805D97A8 is 0 it is set to 1; the result is
// the address of the word after it. A guarded static's first-use flag and the static, by
// the look of it (nothing else is done on first use). Caller: 801A5138 (in 801A4F98).
// Time: 7 the first time, 5 after.
void StaticAt805D97AC_801A39B4(void) {
    g_charge(3);
    if ((int8_t)g_read8(GUARD_805D97A8) == 0) {
        g_charge(2);
        g_write8(GUARD_805D97A8, 1);
    }
    g_charge(2);
    G_RETURN(STATIC_805D97AC);
}

// 801A59E8 (dst, src, flag): see copy_word_and_byte. Caller: 801A599C (in 801A58C8).
// Time: 5.
void CopyWordAndByte_801A59E8(void) { copy_word_and_byte(); }

// 801A59FC (dst, src): see copy_word_and_byte4. Caller: 801A598C (in 801A58C8). Time: 5.
void CopyWordAndByte4_801A59FC(void) { copy_word_and_byte4(); }
