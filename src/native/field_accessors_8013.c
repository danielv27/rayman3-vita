// One-line accessors: reading a field of a structure, storing a word, comparing two
// words. They sit in different parts of the code and their callers are not studied;
// what the structures are is not established, only the offsets.
//
// Originals: 8013A0A8, 80152D94, 80152DC8, 80185D60, 801875A4, 80188850, 801AC6DC
// (2 instructions each) and 80187678 (6). None calls another function.
#include "guest/guest.h"
#include "native.h"

// 8013A0A8: (p) -> the unsigned 16-bit value at p + 0x5A. Called from 8013A7A0.
void GetHalf5A(void) {
    g_charge(2);
    G_RETURN(g_read16(G_ARG(0) + 0x5A));
}

// 80152D94: (p) -> the unsigned 16-bit value at p + 0x08. Called from many places
// (800362A8 among them). The renderer's tracked objects (gli_tracked_fields.c) have a
// 16-bit field at +0x08 too; whether these are the same objects is not established.
void GetHalf08(void) {
    g_charge(2);
    G_RETURN(g_read16(G_ARG(0) + 0x08));
}

// 80152DC8: (p) -> the byte at p + 0xB1, zero-extended. Called from 8008F70C, among
// others.
void GetByteB1(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0xB1));
}

// 80185D60: (p) -> p + 0xAC, the address of a field; reads nothing.
void AddressOfFieldAC(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0xAC);
}

// 801875A4: (p, value) -> nothing. Stores the word value at p.
void StoreWord(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 80187678: (a, b) -> 1 if the words at a and b are equal, else 0. The word at a is
// read first.
void WordsEqual(void) {
    uint32_t a = g_read32(G_ARG(0));
    uint32_t b = g_read32(G_ARG(1));
    g_charge(6);
    G_RETURN(a == b ? 1 : 0);
}

// 80188850: (p) -> the word at p.
void ReadWord(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801AC6DC: (p) -> the word at p + 0x08.
void GetWord08(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x08));
}
