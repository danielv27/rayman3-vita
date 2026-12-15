// Small accessors: functions that read one field of a structure (sometimes through a
// table) and return it or store it, plus one test of a field.
//
// What the structures are is not established; only the offsets and widths are. Several
// of these are the same code at different addresses (a word at +0 or +4); they are kept
// apart because the game calls them from different modules and they may serve different
// structure types. Their names say what they read and carry the address.
//
// Originals: 8006C4CC, 8006C4D4, 800711BC, 800711C4, 800755E4 (2 instructions each),
// 8006C6C4 (3), 80075600, 80075618 (6 each), 8006C690 (7), 800713F8 (11). None calls
// another function.
#include "guest/guest.h"
#include "native.h"

// (p): returns the word at p + 4. Called from the module around 80090000-80093000.
void GetWord4_8006C4CC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 4));
}

// (p): returns the word at p + 0. Called from the module around 80093000-80097000.
void GetWord0_8006C4D4(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// (p): returns the word at p + 0. Called from 80097084 and 800970F4.
void GetWord0_800711BC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// (p): returns the word at p + 4. Called from 800970DC.
void GetWord4_800711C4(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 4));
}

// (p): returns the byte at p + 0x23, zero-extended (the original loads the word at
// +0x20 and keeps its low 8 bits, which on this big-endian machine is that byte).
void GetField20_LowByte(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0) + 0x20) & 0xFF);
}

// (p, i, out): i is taken as a signed 16-bit index. The word at p + 0x14 is the address
// of a table of pointers; the word at the address in entry i is stored at out. Returns
// nothing.
void PtrTable14_CopyFirstWord(void) {
    g_charge(7);
    uint32_t p = G_ARG(0), out = G_ARG(2);
    int32_t i = (int16_t)G_ARG(1);
    uint32_t entry = g_read32(g_read32(p + 0x14) + 4 * (uint32_t)i);
    g_write32(out, g_read32(entry));
}

// (p): returns the signed 16-bit value at p + 0, sign-extended. In the scripted run it is
// called just before the two functions below, on the same p (from 8013BE58); that this
// is the number of entries in their table is a guess.
void GetS16At0(void) {
    g_charge(2);
    G_RETURN((uint32_t)(int32_t)(int16_t)g_read16(G_ARG(0)));
}

// Address of entry i (signed 16-bit) of a table of 12-byte entries whose address is the
// word at p + 4.
static uint32_t table12_entry(uint32_t p, uint32_t i) {
    return g_read32(p + 4) + (uint32_t)((int32_t)(int16_t)i * 12);
}

// (p, i): returns the word at +4 of entry i of the 12-byte table at *(p + 4).
void Table12_Field4(void) {
    g_charge(8);  // 6 instructions; the multiply counts for 3
    G_RETURN(g_read32(table12_entry(G_ARG(0), G_ARG(1)) + 4));
}

// (p, i): returns the word at +8 of entry i of the 12-byte table at *(p + 4).
void Table12_Field8(void) {
    g_charge(8);  // 6 instructions; the multiply counts for 3
    G_RETURN(g_read32(table12_entry(G_ARG(0), G_ARG(1)) + 8));
}

// (p): returns 1 if p is not null and the signed word at p + 0x28 is greater than 0,
// else 0. The counterpart of IsNullOrField28Negative (80071450, small_reads.c), which
// tests the same field.
void IsNonNullAndField28Positive(void) {
    uint32_t p = G_ARG(0);
    bool positive = p != 0 && (int32_t)g_read32(p + 0x28) > 0;
    g_charge(p == 0 ? 7 : positive ? 11 : 10);
    G_RETURN(positive ? 1 : 0);
}
