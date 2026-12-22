// Functions of 80088BCC-80116BB4 that read, compare or store floats, or call functions
// that do. What the objects and their fields are is not known unless a comment says so;
// the names say what is read and written.
//
// Time: each block as the generated code charges it (tools/blocks.py).
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ZERO_805DA8D8 = 0x805DA8D8,       // the single 0.0 (.sdata2, r2 - 0x7108)
    ONE_805DA8DC = 0x805DA8DC,        // the single 1.0 (r2 - 0x7104)
    ZERO_805DAFF0 = 0x805DAFF0,       // the single 0.0 (r2 - 0x69F0)
    ONE_805DB560 = 0x805DB560,        // the single 1.0 (r2 - 0x6480)
    MINUS_ONE_805DB590 = 0x805DB590,  // the single -1.0 (r2 - 0x6450)
    WORD_805D88A8 = 0x805D88A8,       // r13 - 0x66D8
    WORD_805D88AC = 0x805D88AC,       // r13 - 0x66D4
    TABLE_804D32F8 = 0x804D32F8,      // three tables of 0x14-byte entries (800E588C)
    TABLE_804D33A8 = 0x804D33A8,
    TABLE_804D33D0 = 0x804D33D0,
    FIELD_ADDRESS_34_8002CB28 = 0x8002CB28,
    TRANSFORM_ADD_TRANSLATION_80076780 = 0x80076780,
    SET_STATE2_AND_VEC4_8007D8B0 = 0x8007D8B0,
    WORD_27C_NOT_ZERO_800803EC = 0x800803EC,
    OBJECT_SCALED_VEC_17C_8008AD10 = 0x8008AD10,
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

// stfs of a register that may hold a double: picks bits, does not round. As
// store_single_bits in float_matrix_vector.c.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// stfs of a single-precision result: its bits.
static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// 80088BCC (obj, enable) -> f1: 0.0 when enable is 0 (all 32 bits, compared unsigned)
// or when bit 0x80 of the word at obj + 8 is clear; otherwise the single at obj + 0x20.
// The 0.0 is read from 805DA8D8. f1 is the only float register changed; r3 is left as it
// came. Callers (all direct): 80080D10 (in 8008053C), 80084D9C (in 80084998).
// Time: 4 for enable 0, 6 for the bit clear, 8 otherwise.
void Float20IfWord8Bit80_80088BCC(void) {
    uint32_t obj = G_ARG(0);
    g_charge(2);
    if (G_ARG(1) == 0) {
        g_charge(2);
        g_set_fpr_single(1, load_single(ZERO_805DA8D8));
        return;
    }
    g_charge(4);
    uint32_t word = g_read32(obj + 8);
    double zero = load_single(ZERO_805DA8D8);
    if ((word & 0x80) == 0) {
        g_set_fpr_single(1, zero);
        return;
    }
    g_charge(2);
    g_set_fpr_single(1, load_single(obj + 0x20));
}

// 8008AD78 (obj; f1 = x) -> r3 as the callee leaves it: Object_ScaledVec17C_8008AD10
// (temp, obj, flag; f1 = x, passed on as it came) fills a temporary of three singles in
// this function's frame (0x20 bytes; the temporary at +8), with flag = 0 when the single
// at obj + 0x158 equals 1.0 (read from 805DA8DC), else 1 (a NaN gives 1). Then each
// component of the temporary plus the single at obj + 0x6C, + 0x70, + 0x74 (one rounding
// each) is stored back in the temporary, and the three words are copied to obj + 0x1AC,
// + 0x1B0, + 0x1B4. Reads and writes in the original's order: temp + 0, obj + 0x6C,
// temp + 4, temp + 8, temp + 0 written, obj + 0x70, temp + 0 read back, temp + 4
// written, obj + 0x74, temp + 8 written, obj + 0x1AC written, temp + 4 read, obj + 0x1B0
// written, temp + 8 read, obj + 0x1B4 written. The original's frame is built (the back
// chain, the return address, r31 saved at +0x1C and = obj during the call; since round
// 12), r1 is at it for the call, and the temporary is at its address.
// So the callee's scaled vector plus a vector at obj + 0x6C (a position, by the look of
// it: a guess) is kept at obj + 0x1AC.
// r3 is not set after the call: it is what the callee leaves (its first argument, the
// temporary's address, for the original and the native callee alike). Declared INT.
// Float registers: before the call f2 = 1.0 and f0 = the single at obj + 0x158, as in
// the original (the callee sets f0, f1 and f2 itself); afterwards f0 = the last sum
// (z), f1 = temp + 8 as read back, f2 = temp + 4 as read back, both halves each.
// Caller: 8007F214 (in 8007E9D8; the only direct one). Time: 15 before the call, 24
// after.
void Object_Vec1ACFromScaledVec_8008AD78(void) {
    uint32_t obj = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, temp = frame + 8;
    uint32_t saved31 = g_gpr(31);
    g_charge(15);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x1C, saved31);
    g_set_gpr(31, obj);
    double one = load_single(ONE_805DA8DC);
    double scale = load_single(obj + 0x158);
    g_set_fpr_single(2, one);
    g_set_fpr_single(0, scale);
    g_set_gpr(3, temp);
    g_set_gpr(4, obj);
    g_set_gpr(5, one == scale ? 0 : 1);
    g_set_gpr(1, frame);  // this function's frame: the callee's goes below it
    g_call(OBJECT_SCALED_VEC_17C_8008AD10);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(24);
    double tx = load_single(temp);
    double ax = load_single(obj + 0x6C);
    double ty = load_single(temp + 4);
    float sx = g_single(tx + ax);
    double tz = load_single(temp + 8);
    store_float(temp, sx);
    double ay = load_single(obj + 0x70);
    uint32_t wx = g_read32(temp);
    float sy = g_single(ty + ay);
    store_float(temp + 4, sy);
    double az = load_single(obj + 0x74);
    float sz = g_single(tz + az);
    store_float(temp + 8, sz);
    g_write32(obj + 0x1AC, wx);
    g_write32(obj + 0x1B0, g_read32(temp + 4));
    g_write32(obj + 0x1B4, g_read32(temp + 8));
    g_set_fpr_single(0, (double)sz);
    g_set_fpr_single(1, tz);
    g_set_fpr_single(2, ty);
}

// 8008AE44 (obj) -> 1 or 0. 0 when any of the singles at obj + 0x3C, + 0x40, + 0x44 is
// not 0.0 (read in that order up to the first that is not; -0.0 counts as 0.0, a NaN
// does not). Then, with w = the word at obj + 8, 0 when any of these bits of w is set,
// tested in this order: 4, 1, 0xE0000, 0x20000000, 0x700000. Then with v = the word at
// obj + 0xC: when v has bit 2 set, 0 also for w bits 0x400, 0x800, 0x3800000 (between
// the first two the original tests bit 0x20000000 of w again, known clear by then, so
// that exit is never taken). Last, when v has bit 4 set, Word27CNotZero_800803EC (obj)
// is called (with r4 = w, r5 = w & 0x20000000 and r6 = v, as the original leaves them),
// and its low byte not 0 gives 0. Otherwise 1. What the flags mean is not known.
// Float registers: f1 = the 0.0 read from 805DA8D8, f0 = the last of the three singles
// read; both halves each. Caller: 8007EAD8 (in 8007E9D8; the only direct one).
// Time: 14, 17, 20 when the first, second, third single is not 0.0; then 23, 25, 27,
// 30, 32 for the five bits of w; then 37, 41, 43 for the three bits tested when v has
// bit 2. Past those, with c = 28 (v without bit 2) or 36 (with): c + 8 when v has no
// bit 4; else c + 3 before the call and 8 after it for a low byte 0, 9 otherwise.
// Frame 0x10 bytes, no saved register: the back chain and the return address are written
// on every path (the original's prologue), r1 is lowered for the call only.
void FlagsAndVecClear_8008AE44(void) {
    uint32_t obj = G_ARG(0);
    uint32_t sp = g_gpr(1);
    g_charge(7);
    g_write32(sp - 0x10, sp);  // the original's 0x10-byte frame, on every path
    g_write32(sp + 4, g_lr());
    double zero = load_single(ZERO_805DA8D8);
    g_set_fpr_single(1, zero);
    double f = load_single(obj + 0x3C);
    g_set_fpr_single(0, f);
    if (!(zero == f)) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    f = load_single(obj + 0x40);
    g_set_fpr_single(0, f);
    if (!(zero == f)) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    f = load_single(obj + 0x44);
    g_set_fpr_single(0, f);
    if (!(zero == f)) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    uint32_t w = g_read32(obj + 8);
    if (w & 4) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    if (w & 1) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    if (w & 0x000E0000u) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    uint32_t w29 = w & 0x20000000u;
    if (w29) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    if (w & 0x00700000u) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    uint32_t v = g_read32(obj + 0xC);
    if (v & 2) {
        g_charge(2);
        if (w & 0x400) {
            g_charge(2 + 5);
            G_RETURN(0);
            return;
        }
        g_charge(2);
        if (w29 != 0) {  // never: tested above
            g_charge(2 + 5);
            G_RETURN(0);
            return;
        }
        g_charge(2);
        if (w & 0x800) {
            g_charge(2 + 5);
            G_RETURN(0);
            return;
        }
        g_charge(2);
        if (w & 0x03800000u) {
            g_charge(2 + 5);
            G_RETURN(0);
            return;
        }
    }
    g_charge(2);
    if ((v & 4) == 0) {
        g_charge(1 + 5);
        G_RETURN(1);
        return;
    }
    g_charge(1);
    g_set_gpr(3, obj);
    g_set_gpr(4, w);
    g_set_gpr(5, w29);
    g_set_gpr(6, v);
    g_set_gpr(1, sp - 0x10);
    g_call(WORD_27C_NOT_ZERO_800803EC);
    g_set_gpr(1, sp);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2 + 5);
        G_RETURN(0);
        return;
    }
    g_charge(1 + 5);
    G_RETURN(1);
}

// 8008B1B4 (obj): a = FieldAddress34 (obj + 0x78), b = FieldAddress34 (obj + 0xCC)
// (the translations of the transforms at obj + 0x78 and obj + 0xCC, by what the callees
// below do with them); d = b - a, three singles, one rounding each, kept in a temporary
// in this function's frame (0x30 bytes; the temporary at +8); then
// SetState2AndVec4_8007D8B0 (obj + 0x78, b), which makes the first transform's
// translation b, and Transform_AddTranslation_80076780 (obj + 0xCC, temp), which moves
// the second by d. Reads in the original's order: a + 0 before b + 0, then b before a
// for + 4 and + 8. The original's frame is built (since round 12): the back chain, the
// return address, r31 saved at +0x2C, r30 at +0x28, r29 at +0x24; during the calls
// r30 = obj + 0x78, r29 = obj + 0xCC, r31 as it came for the first and a from the
// second on; r1 is at the frame for the calls, and the temporary is at its address.
// Float registers: f0 = d.z and f1 = b + 8 as read (both halves) are set before the
// first of the last two calls, as the original has them; afterwards they are as the
// callees leave them. r3 is left as the last callee leaves it; both callers (8007E870 in
// 8007E808 and 8007E928 in 8007E8C4, all direct ones) set r3 right after. Time: 10
// before the first call, 3 before the second, 15 before the third, 3 before the fourth,
// 8 after.
void Transforms78CC_MoveSecondByGap_8008B1B4(void) {
    uint32_t obj = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x30, temp = frame + 8;
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0x2C, saved31);
    g_write32(frame + 0x28, saved30);
    g_set_gpr(30, obj + 0x78);
    g_write32(frame + 0x24, saved29);
    g_set_gpr(29, obj + 0xCC);
    g_set_gpr(1, frame);  // this function's frame: the callees' go below it
    g_charge(10);
    g_set_gpr(3, obj + 0x78);
    g_call(FIELD_ADDRESS_34_8002CB28);
    uint32_t a = g_gpr(3);
    g_set_gpr(31, a);
    g_charge(3);
    g_set_gpr(3, obj + 0xCC);
    g_call(FIELD_ADDRESS_34_8002CB28);
    uint32_t b = g_gpr(3);
    g_charge(15);
    double ax = load_single(a), bx = load_single(b);
    store_float(temp, g_single(bx - ax));
    double by = load_single(b + 4), ay = load_single(a + 4);
    store_float(temp + 4, g_single(by - ay));
    double bz = load_single(b + 8), az = load_single(a + 8);
    float dz = g_single(bz - az);
    store_float(temp + 8, dz);
    g_set_fpr_single(0, (double)dz);
    g_set_fpr_single(1, bz);
    g_set_gpr(3, obj + 0x78);
    g_set_gpr(4, b);
    g_call(SET_STATE2_AND_VEC4_8007D8B0);
    g_charge(3);
    g_set_gpr(3, obj + 0xCC);
    g_set_gpr(4, temp);
    g_call(TRANSFORM_ADD_TRANSLATION_80076780);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 800E588C (obj) -> 804D33A8 + 0x14 * i: the word at obj + 0x24 = 0, then entry i of
// three tables of 0x14-byte entries (i = the word at obj + 0x58, read again before each
// of the fifteen stores; 0x14 * i wraps at 32 bits) is cleared one word at a time: for
// k = 0 to 4, word k of the entry in the table at 804D32F8 (stored as the integer 0),
// then in 804D33D0 and in 804D33A8 (stored as the single read from 805DAFF0, 0.0, its
// 32 bits copied). The tables lie close together (804D33A8 is 0xB0 past 804D32F8, and
// 804D33D0 two entries past 804D33A8), so what they are is not clear. r3 is left at the
// address of the last entry stored to, as the original leaves it. Float registers:
// f0 = that 0.0 (both halves), no other. Callers (all direct): 800E5AB8 and 800E5B3C
// (in 800E5A1C). Time: 97 (67 instructions, fifteen of them mulli at 3).
void ClearTableEntries58_800E588C(void) {
    uint32_t obj = G_ARG(0);
    g_charge(97);
    g_write32(obj + 0x24, 0);
    uint32_t zero = g_read32(ZERO_805DAFF0);
    uint32_t entry = 0;
    for (uint32_t k = 0; k < 5; k++) {
        g_write32(TABLE_804D32F8 + g_read32(obj + 0x58) * 0x14 + 4 * k, 0);
        g_write32(TABLE_804D33D0 + g_read32(obj + 0x58) * 0x14 + 4 * k, zero);
        entry = TABLE_804D33A8 + g_read32(obj + 0x58) * 0x14;
        g_write32(entry + 4 * k, zero);
    }
    g_set_fpr_single(0, load_single(ZERO_805DAFF0));
    G_RETURN(entry);
}

// 800EE510 (p; f1): the single at p + 0x48 = f1 (bits picked, not rounded). No float
// register is changed; r3 is left as it came. Callers (all direct): 800EDD90 and
// 800EDF14 (in 800ED3D0), 8011FBB4 (in 8011FA6C). Time: 2.
void SetFloat48_800EE510(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    g_write32(p + 0x48, store_single_bits(g_fpr(1)));
}

// 800F4EAC (rec, a, b, c, d, n) -> f1 = the single at one of four addresses, by n
// (compared signed): n = 1: c when bit 0 of the byte at rec + 0x74 is set, else b;
// n = -1: a; any other n: d when bit 1 (mask 2) of the byte at rec + 0x75 is set, else
// b. f1 (both halves) is the only float register changed; r3 is left as it came.
// Caller: 800F53F8 (in 800F53C4; the only direct one). Time: 7 for n = 1, 6 for n = -1,
// 9 otherwise.
void PickFloatByDirection_800F4EAC(void) {
    uint32_t rec = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3), d = G_ARG(4);
    int32_t n = (int32_t)G_ARG(5);
    uint32_t from;
    if (n == 1) {
        g_charge(7);
        from = (g_read8(rec + 0x74) & 1) ? c : b;
    } else if (n == -1) {
        g_charge(6);
        from = a;
    } else {
        g_charge(9);
        from = (g_read8(rec + 0x75) & 2) ? d : b;
    }
    g_set_fpr_single(1, load_single(from));
}

// 8010BDE8 (unused, src, out) -> src. With kind = the word at src - 0xC (signed): for
// kind 0x6A, the single at out + 0 = -1.0 when the word at 805D88A8 is not 0, else 1.0
// (the 32 bits of the constants at 805DB590 and 805DB560), and the word at out + 0xC =
// 8; for 0x6B the same with the word at 805D88AC; any other kind writes nothing. The
// same 16-byte records with a value at +0 and a tag at +0xC as the functions of
// tagged_values_r8f.c (8 the tag of a float, a guess); what the two words are (a
// setting that turns an axis round, by the look of it) is a guess. r3 on entry is not
// read. Float registers: f0 = the constant stored (both halves) for kinds 0x6A and 0x6B,
// none otherwise. No direct caller (reached through a pointer).
// Time: 0x6A: 17 for a word not 0, 16 for 0; 0x6B: 13 and 12; above 0x6B 6; below
// 0x6A 9.
void TaggedValue_SignFloat6A6B_8010BDE8(void) {
    uint32_t src = G_ARG(1), out = G_ARG(2);
    int32_t kind = (int32_t)g_read32(src - 0xC);
    g_charge(3);
    uint32_t word_addr;
    if (kind == 0x6B) {
        g_charge(3);
        word_addr = WORD_805D88AC;
    } else if (kind > 0x6B) {
        g_charge(1 + 2);
        G_RETURN(src);
        return;
    } else if (kind >= 0x6A) {
        g_charge(1 + 2 + 3 + 1);  // + 1: its store block ends in a branch, 0x6B's does not
        word_addr = WORD_805D88A8;
    } else {
        g_charge(1 + 2 + 1 + 2);
        G_RETURN(src);
        return;
    }
    uint32_t constant;
    if (g_read32(word_addr) != 0) {
        g_charge(2);
        constant = MINUS_ONE_805DB590;
    } else {
        g_charge(1);
        constant = ONE_805DB560;
    }
    g_charge(3 + 2);
    g_write32(out + 0, g_read32(constant));
    g_write32(out + 0xC, 8);
    g_set_fpr_single(0, load_single(constant));
    G_RETURN(src);
}

// 80116BB4 (p) -> the single at p + 0x70 truncated to an integer, low 16 bits,
// zero-extended. The conversion is fctiwz as the reference does it: a NaN, and values
// below the int range, give 0x80000000, values from 2^31 up give 0x7FFFFFFF. The
// original passes the integer through an 8-byte temporary in its frame (below the
// caller's stack pointer, dead after the return); that is not written here. Float
// registers: f0 = what fctiwz leaves (0xFFF80000 above the integer, and bit 32 set when
// the integer is 0 and the single was negative) in its first half, and the loaded single
// in its second half (lfs sets both, fctiwz rewrites only the first); no other. What the float is (a count kept as a float) is a guess.
// Caller: 801114B8 (in 80111460; the only direct one). Time: 8.
void Float70ToHalf_80116BB4(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    double value = load_single(p + 0x70);
    uint32_t result;
    if (isnan(value)) {
        result = 0x80000000u;
    } else {
        double t = trunc(value);
        if (t >= 2147483648.0)
            result = 0x7FFFFFFFu;
        else if (t < -2147483648.0)
            result = 0x80000000u;
        else
            result = (uint32_t)(int32_t)t;
    }
    uint64_t bits = 0xFFF8000000000000ull | result |
                    ((result == 0 && signbit(value)) ? 0x100000000ull : 0ull);
    double wide;
    memcpy(&wide, &bits, sizeof wide);
    g_set_fpr_single(0, value);  // lfs sets both halves; fctiwz then rewrites the first
    g_set_fpr(0, wide);
    G_RETURN(result & 0xFFFF);
}
