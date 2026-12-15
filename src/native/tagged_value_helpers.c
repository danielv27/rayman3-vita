// More helpers around the tagged result records of tagged_values.c: a 32-bit value at
// +0x00 and a type tag at +0x0C. These belong with that file; they are kept apart only
// so that parallel work does not edit the same file.
//
// As there, that tag 8 means "float" is our reading: the code moves a tag-8 value as a
// single and converts any other value from a signed integer. Tag 11 (0x0B) is new here;
// what it stands for is not known. The byte at 805D92A0 is cleared by the code at
// 80135ED8 before it calls a handler through a pointer, and read back after; what sets
// it in between, and what it means, is not established.
//
// Originals: 80134EC0 (18 instructions, with a stack frame for the conversion),
// 80135990 (6), 80135EC8 (2), 80135ED0 (2). None calls another function.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    RECORD_VALUE = 0x00,
    RECORD_TAG = 0x0C,
    TAG_FLOAT = 8,
    TAG_11 = 11,
    FLAG_BYTE = 0x805D92A0,
};

// 80134EC0: (out r3, unused r4, record r5). Stores the record's value at out as a
// single: a tag-8 value is copied as its 32 bits; any other value is taken as a signed
// 32-bit integer and converted, rounded to nearest. Returns 1. Called through a pointer
// (from 80135338).
void TaggedValue_ToFloat(void) {
    uint32_t out = G_ARG(0), record = G_ARG(2);
    if ((int32_t)g_read32(record + RECORD_TAG) == TAG_FLOAT) {
        g_charge(10);
        g_write32(out, g_read32(record + RECORD_VALUE));
    } else {
        g_charge(16);
        // The original builds the double 2^52 + 2^31 + value and subtracts the constant
        // 2^52 + 2^31 with fsubs: the difference is exact, rounded once to single. That
        // is the same as converting the integer to float directly.
        float value = (float)(int32_t)g_read32(record + RECORD_VALUE);
        uint32_t bits;
        memcpy(&bits, &value, sizeof bits);
        g_write32(out, bits);
    }
    G_RETURN(1);
}

// 80135990: (unused r3, 12-byte node r4, record r5). Copies the node's first word into
// the record with tag 11 and returns the address of the next node (r4 + 12).
void TaggedValue_SetTag11FromNode(void) {
    g_charge(6);
    uint32_t node = G_ARG(1), record = G_ARG(2);
    g_write32(record + RECORD_VALUE, g_read32(node));
    g_write32(record + RECORD_TAG, TAG_11);
    G_RETURN(node + 12);
}

// 80135EC8: (value) -> nothing. Stores the low byte of value at 805D92A0.
void SetByte805D92A0(void) {
    g_charge(2);
    g_write8(FLAG_BYTE, (uint8_t)G_ARG(0));
}

// 80135ED0: () -> the byte at 805D92A0, zero-extended.
void GetByte805D92A0(void) {
    g_charge(2);
    G_RETURN(g_read8(FLAG_BYTE));
}
