// Three small functions that fill a result record: a 32-bit value at +0x00 and a type
// tag at +0x0C (6 or 8). They are reached through the pointer tables in
// handler_tables.c, called indirectly.
//
// The tag 8 always goes with a value moved by a single-precision float load and store,
// and the tag 6 with a value moved as a plain word; that 8 means "float" and 6 some
// integer-like type is our reading, not established. The bytes +0x04..+0x0B of the
// record are not touched.
//
// Floats are moved as their 32 bits, which is what loading and storing a single does.
#include "guest/guest.h"
#include "native.h"

// 80134A68: (value pointer r3, unused r4, record r5). Copies the float at r3 into the
// record with tag 8 and returns 1.
void TaggedValue_SetFloatFromPointer(void) {
    g_charge(6);
    uint32_t from = G_ARG(0), record = G_ARG(2);
    g_write32(record + 0x00, g_read32(from));
    g_write32(record + 0x0C, 8);
    G_RETURN(1);
}

// 80135918: (unused r3, 12-byte node r4, record r5). Copies the node's first word into
// the record with tag 6 and returns the address of the next node (r4 + 12).
void TaggedValue_SetWordFromNode(void) {
    g_charge(6);
    uint32_t node = G_ARG(1), record = G_ARG(2);
    g_write32(record + 0x00, g_read32(node));
    g_write32(record + 0x0C, 6);
    G_RETURN(node + 12);
}

// 801359C0: (unused r3, 12-byte node r4, record r5). Copies the node's first word, as a
// float, into the record with tag 8 and returns the address of the next node (r4 + 12).
void TaggedValue_SetFloatFromNode(void) {
    g_charge(6);
    uint32_t node = G_ARG(1), record = G_ARG(2);
    g_write32(record + 0x00, g_read32(node));
    g_write32(record + 0x0C, 8);
    G_RETURN(node + 12);
}
