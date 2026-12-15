// One-line word helpers in 80185E8C-80190000: reading the word at a pointer (five
// separate copies of the same two instructions), storing or copying a word, comparing
// two words as signed numbers, returning the second argument, and reading a global.
//
// They sit near each other in the code; what the pointers point to is not established.
// field_accessors_8013.c holds the same kind of helper from this region (StoreWord at
// 801875A4, WordsEqual at 80187678, ReadWord at 80188850).
//
// Originals: 80185E8C, 80186988, 80186CC8, 80188B90, 8018AB6C, 8018BD54, 8018D2D8,
// 80190000 (2 instructions each), 80187858 (3), 801879BC (8). None calls another function.
#include "guest/guest.h"
#include "native.h"

// 80185E8C: (p, value) stores the word value at p. Returns nothing. Seen called from
// 80185E70.
void StoreWord_80185E8C(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 80186988: (p) returns the word at p. Seen called from 80186B14 and 80186D70.
void ReadWord_80186988(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 80186CC8: (p) returns the word at p. Seen called from 8018734C.
void ReadWord_80186CC8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 80187858: (dst, src) copies the word at src to dst. Returns nothing. Seen called from
// 8018783C and 8018AB24.
void CopyWord_80187858(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801879BC: (unused, a, b) returns 1 if the word at a is less than the word at b, both
// taken as signed, else 0. Computed without a compare: with x = *a ^ *b, the result is
// the sign bit of ((x >> 1, arithmetic) - (x & *b)), which is that signed comparison.
// The bit operations are kept as they are. r3 is not read; the shape (context, a, b)
// suggests a comparison callback, which is a guess. Seen called from 8018A424.
void SignedWordLess_801879BC(void) {
    uint32_t a = g_read32(G_ARG(1));
    uint32_t b = g_read32(G_ARG(2));
    uint32_t x = b ^ a;
    uint32_t half = (uint32_t)((int32_t)x >> 1);
    g_charge(8);
    G_RETURN((half - (x & b)) >> 31);
}

// 80188B90: (p) returns the word at p. Seen called from 8018A284.
void ReadWord_80188B90(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8018AB6C: (unused, value) returns value (its second argument). Seen called from
// 8018A384.
void ReturnArg1_8018AB6C(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 8018BD54: (p) returns the word at p. Seen called from 8018BEE0 and 8018C13C.
void ReadWord_8018BD54(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8018D2D8: (p) returns the word at p. Seen called from 8018D464 and 8018D6C0.
void ReadWord_8018D2D8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 80190000: () returns the word at 805D9948 (r13 - 0x5638). Seen called from 801D2044
// and 801D1700.
void GetWord805D9948(void) {
    g_charge(2);
    G_RETURN(g_read32(0x805D9948));
}
