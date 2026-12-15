// Two more writers into the large structure whose address is kept at 805D9328, and into
// the second structure it points to (word at +0x5A66C). They belong with
// global_struct_fields.c; they are kept apart only so that parallel work does not edit
// the same file. What the structures are is not established; only the offsets are.
//
// Originals: 80139934 (11 instructions), 80146B60 (7). Neither calls another function;
// neither returns a value.
#include "guest/guest.h"
#include "native.h"

enum {
    STRUCT_POINTER = 0x805D9328,
    FIELD_SUB = 0x5A66C,  // address of the second structure
    SUB_LIST = 0x52838,   // address of a short list: count byte, then eight words
};

// 80139934: () -> nothing. Stores 0 in the words at +0x5A6B8, +0x5A6B4 and +0x5A6BC of
// the structure, in that order, reading the structure's address again before each.
// The original leaves the structure's address + 0x60000 in r3; every static caller
// (19 call sites, 8008F820 among them) sets r3 again before reading it, or returns to a
// caller that does. Seen in the scripted run from 8008F820 and 80094E00.
void GlobalStruct_Clear5A6B4To5A6BC(void) {
    g_charge(11);
    g_write32(g_read32(STRUCT_POINTER) + 0x5A6B8, 0);
    g_write32(g_read32(STRUCT_POINTER) + 0x5A6B4, 0);
    g_write32(g_read32(STRUCT_POINTER) + 0x5A6BC, 0);
}

// 80146B60: (value) -> nothing. Stores value in the word at +0x24 of the short list of
// the second structure: the word right after the list's eight slots (+0x04..+0x23),
// which SubStruct_AppendToList fills. What that word is for is not known; in the
// scripted run the value is FF000000 (perhaps a colour), from 80153874.
void SubStruct_SetListWord24(void) {
    g_charge(7);
    uint32_t sub = g_read32(g_read32(STRUCT_POINTER) + FIELD_SUB);
    g_write32(g_read32(sub + SUB_LIST) + 0x24, G_ARG(0));
}
