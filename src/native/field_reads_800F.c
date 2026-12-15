// One-field reads: each takes a structure address (r3) and returns one field of it. The
// three that return the word at +0x00 are the same two instructions at three addresses;
// each is a separate function in the binary and is replaced separately.
//
// 801033CC and 801033C4 are called from 80113140 and 80113648 on the same structures
// (the first looks like a link to the next element of a list that 80113130-80113650
// walks, and the second a word next to it, but that is not established). 8010574C and
// 8010572C are called from 801131A8 and 801131CC on another structure reached from it.
// What the fields hold is not known.
#include "guest/guest.h"
#include "native.h"

// 800FF5F8: (p) -> word at p + 0x00. Called from 80133F3C, 80133F94, 8011BD2C, among others.
void ReadWord0_800FF5F8(void) { g_charge(2); G_RETURN(g_read32(G_ARG(0))); }

// 801033CC: (p) -> word at p + 0x00.
void ReadWord0_801033CC(void) { g_charge(2); G_RETURN(g_read32(G_ARG(0))); }

// 801033C4: (p) -> word at p + 0x04.
void ReadWord4_801033C4(void) { g_charge(2); G_RETURN(g_read32(G_ARG(0) + 0x04)); }

// 8010574C: (p) -> word at p + 0x24.
void ReadWord24_8010574C(void) { g_charge(2); G_RETURN(g_read32(G_ARG(0) + 0x24)); }

// 8010572C: (p) -> bit 0 of the byte at p + 0x29 (0 or 1).
void ReadByte29Bit0_8010572C(void) { g_charge(3); G_RETURN(g_read8(G_ARG(0) + 0x29) & 1); }
