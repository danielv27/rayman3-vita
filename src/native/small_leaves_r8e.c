// Leaf functions of 800EB984-80134CDC (none calls another function): a bare return,
// a float square, one-word and one-byte readers, two accessors of a table of 20-byte
// entries, two one-field setters, a scan of a table of 0x68-byte records, constants and
// two sizes worked out from a count, and two setters of a value-and-type record. Which
// structures they serve is not known; only the offsets are. The readers belong with
// the one-word helpers of field_getters.c and small_fields_r7c.c, the value-and-type
// setters with tagged_values_from_pointer.c and small_ops_r7b.c, the bare return with
// empty_functions.c, the square with float_square.c.
//
// Time: one amount per path, as the generated code charges the blocks
// (tools/blocks.py). Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers); "no direct caller" means reached through a pointer.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    TABLE_80228A58 = 0x80228A58,  // 20-byte entries; what they hold is not known
};

// 800EB984 (): a single return instruction. Leaves every register and all memory as
// they were, r3 included. 27 direct callers in 800DD9FC-800E86D4, the first 800DDA1C.
// Time: 1.
void Nothing_800EB984(void) { g_charge(1); }

// Rounds the significand of a double to 25 bits (ties away from zero, by adding the
// first dropped bit), as the second factor of a single-precision multiply is on this
// CPU and in the reference. Denormal doubles keep 25 significant bits counted from
// their leading one. As round_to_25_bits in float_square.c.
static double round_to_25_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint64_t fraction = bits & 0x000FFFFFFFFFFFFFull;
    uint64_t keep = 0xFFFFFFFFF8000000ull, round = 0x0000000008000000ull;
    if ((bits & 0x7FF0000000000000ull) == 0 && fraction != 0) {
        unsigned shift = (unsigned)__builtin_clzll(fraction) - 11;
        if (shift < 28) {
            keep = ~((1ull << (27 - shift)) - 1);
            round >>= shift;
        } else {
            keep = ~0ull;
            round = 0;
        }
    }
    bits = (bits & keep) + (bits & round);
    memcpy(&value, &bits, sizeof value);
    return value;
}

// 800EBB2C (f1 = x) -> f1 = x * x, one single-precision multiply (the second factor
// rounded to 25 bits first, which changes nothing when x is a single already; the
// product rounded once to single, in the game's non-IEEE mode). Leaves f1 = the
// result and touches no other float register. 18 direct callers, in threes (800DF5C8,
// 800DF5D4, 800DF5E0 and so on: likely the three parts of a vector; a guess). The
// same code as SquareSingle (800291C4). Time: 2.
void SquareSingle_800EBB2C(void) {
    g_charge(2);
    double x = g_fpr(1);
    g_set_fpr_single(1, (double)g_single(x * round_to_25_bits(x)));
}

// 800F05C8 (p) -> the word at p + 0x94. 17 direct callers, the first 800EF8AC; each is
// followed two instructions later by a call of 800F05D0 below. Time: 2.
void GetWord94_800F05C8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x94));
}

// 800F05D0 (base, index) -> 0 when base is null, else the first word of the 140-byte
// record number index (its low 16 bits) at base. 17 direct callers, the first
// 800EF8B4, each after a call of 800F05C8. Time: 4 for a null base, else 8.
void Record8C_FirstWord_800F05D0(void) {
    uint32_t base = G_ARG(0), index = G_ARG(1);
    if (base == 0) {
        g_charge(4);
        G_RETURN(0);
        return;
    }
    g_charge(8);
    G_RETURN(g_read32(base + (index & 0xFFFF) * 0x8C));
}

// 801033F8 (p) -> the word at p + 0x10. Caller: 80101014 (in 80100F48). Time: 2.
void GetWord10_801033F8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x10));
}

// 80106A34 (p) -> the word at p + 4. Caller: 80105998 (in 801058A4). Time: 2.
void GetWord4_80106A34(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 4));
}

// 80106A3C (index) -> the address of entry number index of the table of 20-byte
// entries at 80228A58, plus 8 (no memory is read). Caller: 8013337C (in 80133360).
// Time: 8.
void Table80228A58_AddressPlus8_80106A3C(void) {
    g_charge(8);
    G_RETURN(TABLE_80228A58 + G_ARG(0) * 0x14 + 8);
}

// 80106A54 (index) -> the first word of entry number index of the same table. Caller:
// 80136060 (in 80136030). Time: 7.
void Table80228A58_FirstWord_80106A54(void) {
    g_charge(7);
    G_RETURN(g_read32(TABLE_80228A58 + G_ARG(0) * 0x14));
}

// 80111F38 (p) -> the byte at p + 2, unsigned. Caller: 8010C9AC (in 8010C8A8). Time: 2.
void GetByte2_80111F38(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 2));
}

// 80111F64 (p) -> the word at p + 4. Callers: 8010A7FC (in 8010A6F8), 801123AC (in
// 80111FBC). Time: 2.
void GetWord4_80111F64(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 4));
}

// 80111F6C (p) -> the byte at p + 0x1C, unsigned. Caller: 80116078 (in 80116010).
// Time: 2.
void GetByte1C_80111F6C(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x1C));
}

// 80116D50 (unused, x, out) -> x: the word at out = 0, the word at out + 0xC = 11 (a
// value and its type, as ZeroAndTen_80116D68 next to it stores 0 and 10). No direct
// caller. Time: 6.
void ZeroAndEleven_80116D50(void) {
    uint32_t x = G_ARG(1), out = G_ARG(2);
    g_charge(6);
    g_write32(out + 0, 0);
    g_write32(out + 0xC, 11);
    G_RETURN(x);
}

// 8011EE88 (unused, x) -> x. No direct caller. Time: 2.
void ReturnSecondArgument_8011EE88(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 80123C6C (p, v): the word at p + 0x10 = v. r3 is left as it came. Caller: 8011E240
// (in 8011E170). Time: 2.
void StoreWord10_80123C6C(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0x10, G_ARG(1));
}

// 80123C7C (p): the byte at p + 0x154 = 1. r3 is left as it came. Callers: 801255F8
// (in 80125278), 8012704C (in 80127034). Time: 3.
void SetByte154_80123C7C(void) {
    g_charge(3);
    g_write8(G_ARG(0) + 0x154, 1);
}

// 80133AD8 (obj) -> a number. p = the word at obj + 0x10; n = the byte at p + 4 and
// m = the byte at p + 5, both unsigned. When m is n or more the result is n. Otherwise
// the n 0x68-byte records at the word at p + 0 are gone through in order, and the
// result is the number of the first whose byte at +0x64 is 0, or n when none is.
// n looks like a capacity, m like the number in use and the byte like "in use", so
// this would find the first free record; a guess. Caller: 801361AC (in 801360C4).
// Time: 5 at entry, then 2 when m >= n (7); else 3, then per record 3 for the bound
// and 3 for the byte, which ends it when 0, or 2 more to step on; when none is free 3
// for the last bound and 2 at the end.
void FirstRecord68WithByte64Zero_80133AD8(void) {
    uint32_t p = g_read32(G_ARG(0) + 0x10);
    uint32_t n = g_read8(p + 4);
    uint32_t m = g_read8(p + 5);
    if (m >= n) {
        g_charge(5 + 2);
        G_RETURN(n);
        return;
    }
    uint32_t record = g_read32(p + 0);
    unsigned charge = 5 + 3;
    for (uint32_t i = 0;; i++, record += 0x68) {
        charge += 3;
        if ((i & 0xFF) >= n)
            break;
        charge += 3;
        if (g_read8(record + 0x64) == 0) {
            g_charge(charge);
            G_RETURN(i);
            return;
        }
        charge += 2;
    }
    g_charge(charge + 2);
    G_RETURN(n);
}

// 80134998 () -> 1. No direct caller (next to Return1_80134988). Time: 2.
void Return1_80134998(void) {
    g_charge(2);
    G_RETURN(1);
}

// 801349E0, 801349F0 () -> 4. No direct caller (next to Return4_801349D0). Time: 2.
void Return4_801349E0(void) {
    g_charge(2);
    G_RETURN(4);
}

void Return4_801349F0(void) {
    g_charge(2);
    G_RETURN(4);
}

// 80134A38 (unused, n) -> 12 * (the low byte of n) + 8. No direct caller. It stands in
// the row of functions that return a constant 4 or 12, so it looks like the size of a
// record with n 12-byte items after an 8-byte head; a guess. Time: 7.
void Size12PerItemPlus8_80134A38(void) {
    g_charge(7);
    G_RETURN((((G_ARG(1) & 0xFF) * 3) << 2) + 8);
}

// 80134A4C (unused, n) -> 4 * ((the low byte of n) - 1) + 12, in 32 bits (8 for n = 0).
// No direct caller. By its place a size like the one above, of n words after a
// 12-byte head that holds the first; a guess. The two instructions after its return
// (at 80134A60: return 0) are not reached from it and are not part of this. Time: 5.
void Size4PerItemPlus8_80134A4C(void) {
    g_charge(5);
    G_RETURN((((G_ARG(1) & 0xFF) - 1) << 2) + 0xC);
}

// 80134CDC (src, unused, out) -> 1: the signed halfword at src, extended to a word,
// into the word at out, and 6 into the word at out + 0xC (a value and its type; the
// same type as TaggedValue_SetSignedByteFromPointer at 80134C8C stores). No direct
// caller. Time: 6.
void TaggedValue_SetSignedHalfFromPointer_80134CDC(void) {
    uint32_t src = G_ARG(0), out = G_ARG(2);
    g_charge(6);
    int32_t value = (int16_t)g_read16(src);
    g_write32(out + 0, (uint32_t)value);
    g_write32(out + 0xC, 6);
    G_RETURN(1);
}
