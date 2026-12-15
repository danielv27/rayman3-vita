// Lookups through tables of pointers.
//
// The table at 8050D040 (in .bss) holds pointers, indexed by a signed 16-bit number; each
// points at an array of words read from +0x60 on, indexed by a second signed 16-bit
// number. What the tables hold is not established. In the scripted run both functions
// are called from 8013CC5C-8013CE04 with index 0.
//
// 8013C400 reads an object holding the address of a word array at +0x10 and its length
// at +0x14.
//
// Originals: 8013C400 (10 instructions, two paths), 8013C84C (10), 8013C874 (6). None
// calls another function. Index arithmetic wraps at 32 bits, as the shifts do.
#include "guest/guest.h"
#include "native.h"

enum { TABLE_8050D040 = 0x8050D040 };

// 8013C874: (index) -> the word at 8050D040 + 4 * index, index sign-extended from 16
// bits. No range check.
void Table8050D040_Get(void) {
    g_charge(6);
    uint32_t index = (uint32_t)(int32_t)(int16_t)G_ARG(0);
    G_RETURN(g_read32(TABLE_8050D040 + (index << 2)));
}

// 8013C84C: (index, slot) -> with p = the word at 8050D040 + 4 * index, the word at
// p + 0x60 + 4 * slot. Both numbers are sign-extended from 16 bits. No range checks.
void Table8050D040_GetSlot60(void) {
    g_charge(10);
    uint32_t index = (uint32_t)(int32_t)(int16_t)G_ARG(0);
    uint32_t slot = (uint32_t)(int32_t)(int16_t)G_ARG(1);
    uint32_t p = g_read32(TABLE_8050D040 + (index << 2));
    G_RETURN(g_read32(p + (slot << 2) + 0x60));
}

// 8013C400: (object, index) -> the word at index i of the array whose address is at
// object + 0x10, where i is the low byte of index; 0 when i is not below the signed word
// at object + 0x14 (signed compare). Called from 80096F50 in the scripted run, with
// index 0.
void ArrayAt10_GetOrZero_8013C400(void) {
    uint32_t object = G_ARG(0);
    uint32_t i = G_ARG(1) & 0xFF;
    if ((int32_t)i >= (int32_t)g_read32(object + 0x14)) {
        g_charge(6);
        G_RETURN(0);
        return;
    }
    g_charge(8);
    G_RETURN(g_read32(g_read32(object + 0x10) + 4 * i));
}
