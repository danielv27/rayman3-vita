// Two functions over the lists of 12-byte nodes that the tagged-value code of
// tagged_values.c reads (the first word of a node is its value). The first belongs with
// TaggedValue_SetWordFromNode in tagged_values.c; both are kept apart only so that
// parallel work does not edit the same file.
//
// Of the node, these read the word at +0x00, the word at +0x04 and the byte at +0x0A.
// That +0x0A is a nesting depth (so that the second function skips a node's children)
// is our reading of how it is compared, not established; so is any meaning of the value
// 8 in the word at +0x04 or of the tag 0x27.
//
// Originals: 80135CA0 (6 instructions), 80135FC0 (11). Neither calls another function.
#include "guest/guest.h"
#include "native.h"

// 80135CA0: (unused r3, node r4, record r5). Copies the node's first word into the
// record's +0x00 and stores the tag 0x27 at the record's +0x0C (in that order); returns
// the address of the next node (r4 + 12). In the scripted run it is called through a
// pointer, from 80136258.
void TaggedValue_SetTag27FromNode(void) {
    g_charge(6);
    uint32_t node = G_ARG(1), record = G_ARG(2);
    g_write32(record + 0x00, g_read32(node));
    g_write32(record + 0x0C, 0x27);
    G_RETURN(node + 12);
}

// 80135FC0: (node) -> the first node after it whose byte at +0x0A is not above the
// given node's (unsigned compare), or whose word at +0x04 is 8, whichever comes first.
// There is no end marker other than these two; the walk does not stop otherwise. Writes
// nothing. Callers seen in the scripted run: 80109114, 801099AC, 8011B718.
//
// Time: 3 instructions to start, 7 for each node passed over, then 3 when the depth
// stops the walk or 7 when the word 8 does.
void NodeList_SkipDeeper(void) {
    uint32_t node = G_ARG(0);
    uint8_t depth = g_read8(node + 0x0A);
    unsigned passed = 0;
    for (;;) {
        node += 12;
        if (g_read8(node + 0x0A) <= depth) {
            g_charge(6 + 7 * passed);
            break;
        }
        if (g_read32(node + 0x04) == 8) {
            g_charge(10 + 7 * passed);
            break;
        }
        passed++;
    }
    G_RETURN(node);
}
