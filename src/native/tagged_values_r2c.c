// Seven more functions around the tagged result records of tagged_values.c: a 32-bit
// value at +0x00 and a type tag at +0x0C. They belong with that file (and with
// tagged_values_from_pointer.c and tagged_value_helpers.c); a new file only so that
// parallel work does not edit the same one.
//
// Tags seen here: 8 (the value is moved as a single or converted to one, as in
// tagged_values.c), 6 (a zero-extended byte), 0x0A, 0x19 and 0x22. What 0x0A, 0x19 and
// 0x22 stand for is not known; the code only moves a 32-bit word. The bytes of the
// record these do not name are not touched. Writes are in the originals' order.
//
// Callers seen in the scripted run (all indirect calls, through a pointer): 8010B1A0 and
// 8010DCB8 from 80135E40; 80134BFC and 80134CC4 from 80134E58; 80135004 from 801353CC;
// 80135930 and 80135C40 from 80136258.
//
// Originals: 8010B1A0 (8 instructions), 8010DCB8 (16, with a stack frame for the
// conversion), 80134BFC, 80134CC4, 80135930, 80135C40 (6 each), 80135004 (8). None calls
// another function.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    RECORD_VALUE = 0x00,
    RECORD_TAG = 0x0C,
    TAG_FLOAT = 8,
    BIG_STRUCT = 0x803E7C0C,
};

// 8010B1A0: (unused r3, node r4, record r5) -> r4. Copies the float at 803E7CC8 (field
// +0xBC of the structure at 803E7C0C) into the record with tag 8, as its 32 bits (a
// single loaded and stored again), and returns r4 unchanged.
void TaggedValue_SetFloat803E7CC8(void) {
    g_charge(8);
    uint32_t record = G_ARG(2);
    g_write32(record + RECORD_VALUE, g_read32(BIG_STRUCT + 0xBC));
    g_write32(record + RECORD_TAG, TAG_FLOAT);
    G_RETURN(G_ARG(1));
}

// 8010DCB8: (unused r3, node r4, record r5) -> r4. Takes the word at 803E7CC0 (field
// +0xB4 of the structure at 803E7C0C) as an unsigned 32-bit integer, converts it to a
// single (rounded to nearest), stores it in the record with tag 8 and returns r4
// unchanged. The original builds the double 2^52 + value on the stack and subtracts 2^52
// with fsubs: the difference is exact and is rounded once to single, which is the same
// as converting the integer to float directly. (The stack words it uses are below the
// caller's stack pointer.)
void TaggedValue_SetFloatFromWord803E7CC0(void) {
    g_charge(16);
    uint32_t record = G_ARG(2);
    float value = (float)g_read32(BIG_STRUCT + 0xB4);
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(record + RECORD_VALUE, bits);
    g_write32(record + RECORD_TAG, TAG_FLOAT);
    G_RETURN(G_ARG(1));
}

// 80134BFC: (value pointer r3, unused r4, record r5) -> 1. The word at r3 into the record
// with tag 0x0A.
void TaggedValue_SetWordTagA(void) {
    g_charge(6);
    uint32_t record = G_ARG(2);
    g_write32(record + RECORD_VALUE, g_read32(G_ARG(0)));
    g_write32(record + RECORD_TAG, 0x0A);
    G_RETURN(1);
}

// 80134CC4: (value pointer r3, unused r4, record r5) -> 1. The byte at r3, zero-extended,
// into the record with tag 6.
void TaggedValue_SetByteFromPointer(void) {
    g_charge(6);
    uint32_t record = G_ARG(2);
    g_write32(record + RECORD_VALUE, g_read8(G_ARG(0)));
    g_write32(record + RECORD_TAG, 6);
    G_RETURN(1);
}

// 80135004: (out r3, unused r4, record r5) -> 1. Copies the record's first three words
// (+0x00..+0x0B) to out, each read just before it is written. The tag is not read.
void TaggedValue_CopyThreeWordsOut(void) {
    g_charge(8);
    uint32_t out = G_ARG(0), record = G_ARG(2);
    for (uint32_t i = 0; i < 12; i += 4)
        g_write32(out + i, g_read32(record + i));
    G_RETURN(1);
}

// 80135930: (unused r3, 12-byte node r4, record r5) -> r4 + 12. The node's first word
// into the record with tag 0x19.
void TaggedValue_SetTag19FromNode(void) {
    g_charge(6);
    uint32_t node = G_ARG(1), record = G_ARG(2);
    g_write32(record + RECORD_VALUE, g_read32(node));
    g_write32(record + RECORD_TAG, 0x19);
    G_RETURN(node + 12);
}

// 80135C40: (unused r3, 12-byte node r4, record r5) -> r4 + 12. The node's first word
// into the record with tag 0x22.
void TaggedValue_SetTag22FromNode(void) {
    g_charge(6);
    uint32_t node = G_ARG(1), record = G_ARG(2);
    g_write32(record + RECORD_VALUE, g_read32(node));
    g_write32(record + RECORD_TAG, 0x22);
    G_RETURN(node + 12);
}
