// Four more functions that fill a result record: value at +0x00 (and for one, +0x04 and
// +0x08), a type tag at +0x0C. Same kind as tagged_values.c (a new file only so that
// parallel work does not edit the same one).
//
// All four take (value pointer r3, unused r4, record r5) and are called indirectly from
// 80134DF4 and 80134E58, through the pointer HandlerTableE_Get returns. Tags seen here:
// 6 for a word or a sign-extended byte, 0x15 for three words, 0x1E for a word whose
// return value says whether it is non-zero. That 0x15 is a three-float vector and 0x1E a
// pointer or handle is a guess from the shapes; the code only moves 32-bit words. The
// bytes of the record these do not name are not touched. Writes are in the originals'
// order.
#include "guest/guest.h"
#include "native.h"

// 80134B64: copies the word at r3 into the record with tag 0x1E. Returns 1 if the word
// is non-zero, else 0.
void TaggedValue_SetWordTag1E(void) {
    g_charge(8);
    uint32_t value = g_read32(G_ARG(0)), record = G_ARG(2);
    g_write32(record + 0x00, value);
    g_write32(record + 0x0C, 0x1E);
    G_RETURN(value != 0 ? 1 : 0);
}

// 80134BA4: copies three words from r3 into the record (+0x00..+0x0B), each read just
// before it is written, then the tag 0x15. Returns 1.
void TaggedValue_SetThreeWordsTag15(void) {
    g_charge(10);
    uint32_t from = G_ARG(0), record = G_ARG(2);
    for (uint32_t i = 0; i < 12; i += 4)
        g_write32(record + i, g_read32(from + i));
    g_write32(record + 0x0C, 0x15);
    G_RETURN(1);
}

// 80134C8C: the signed byte at r3, extended to a word, into the record with tag 6.
// Returns 1.
void TaggedValue_SetSignedByteFromPointer(void) {
    g_charge(7);
    uint32_t record = G_ARG(2);
    g_write32(record + 0x00, (uint32_t)(int32_t)(int8_t)g_read8(G_ARG(0)));
    g_write32(record + 0x0C, 6);
    G_RETURN(1);
}

// 80134D0C: the word at r3 into the record with tag 6. Returns 1.
void TaggedValue_SetWordFromPointer(void) {
    g_charge(6);
    uint32_t record = G_ARG(2);
    g_write32(record + 0x00, g_read32(G_ARG(0)));
    g_write32(record + 0x0C, 6);
    G_RETURN(1);
}
