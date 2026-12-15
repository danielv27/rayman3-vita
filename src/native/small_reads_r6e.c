// One- and two-step reads of 801Cxxxx-801Dxxxx that return a word or an address in r3.
// None calls another function; each has one path and charges its instructions (one
// block). What the structures read are is not known. Callers named are all the direct
// `bl` sites in the binary (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

enum { POINTER_805D9940 = 0x805D9940 };  // .sbss (r13 - 0x5640): a pointer

// (p) -> the word at p. 2 instructions.
static void read_word(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801C0F18 (p) -> the word at +0xC of the structure the word at p points to. 3
// instructions. Callers: 801C0B98 (in 801C0B80), 801C0BF0 (in 801C0BC8).
void ReadIndirectC_801C0F18(void) {
    g_charge(3);
    G_RETURN(g_read32(g_read32(G_ARG(0)) + 0xC));
}

// 801CA63C: read_word. Callers: 801CA5C0 (in 801CA56C), 801CAAC0, 801CAAD8 (in 801CA9BC).
void ReadWord_801CA63C(void) { read_word(); }

// 801CAB48: read_word. Caller: 801CAACC (in 801CA9BC).
void ReadWord_801CAB48(void) { read_word(); }

// 801CAB3C (p) -> the word at p, plus 8 (32-bit wrap). 3 instructions. Caller: 801CAAE4
// (in 801CA9BC).
void ReadWordPlus8_801CAB3C(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 8);
}

// 801CAB50 (p) -> the word at p, plus 4 (32-bit wrap). 3 instructions. Caller: 801CAA8C
// (in 801CA9BC).
void ReadWordPlus4_801CAB50(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801CAC80 (p) -> the word at p + 8. 2 instructions. Caller: 801CA9F4 (in 801CA9BC).
void ReadField8_801CAC80(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 801D8164 () -> the word at +8 of the structure the pointer at 805D9940 points to. 3
// instructions. 27 callers, in 801D1A90, 801D1EB0, 801D30B0 and 801D3B5C.
void Global805D9940Field8_801D8164(void) {
    g_charge(3);
    G_RETURN(g_read32(g_read32(POINTER_805D9940) + 8));
}
