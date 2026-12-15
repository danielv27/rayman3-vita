// Writes into the large structure whose address is kept at 805D9328 (the same one
// scaled_global.c reads +0x5A6D0 of), into a second structure it points to, and into
// two plain globals.
//
// What the structures are is not established; only the offsets are. The second one is
// reached through the word at +0x5A66C of the first; at +0x52838 it holds the address
// of a short list (a count byte at +0x00, then up to eight words from +0x04), and at
// +0x52844 / +0x52848 a counter and a flag word.
//
// Originals: 80139920 (5 instructions), 80141C00 (2), 80141C08 (4), 80146B20 (16),
// 80147E38 (18), 80178FF4 (3). None calls another function; none returns a value.
#include "guest/guest.h"
#include "native.h"

enum {
    STRUCT_POINTER = 0x805D9328,
    FIELD_SET_TO_ONE = 0x5A6BC,
    FIELD_WORD = 0x5A590,
    FIELD_SUB = 0x5A66C,         // address of the second structure
    SUB_LIST = 0x52838,          // address of the list
    SUB_COUNTER = 0x52844,
    SUB_FLAGS = 0x52848,
    LIST_CAPACITY = 8,
    WORD_805D9324 = 0x805D9324,
    WORD_805D95A0 = 0x805D95A0,
};

static uint32_t sub_struct(void) {
    return g_read32(g_read32(STRUCT_POINTER) + FIELD_SUB);
}

// 80139920: () -> nothing. Stores 1 in the word at +0x5A6BC of the structure.
void GlobalStruct_Set5A6BC(void) {
    g_charge(5);
    g_write32(g_read32(STRUCT_POINTER) + FIELD_SET_TO_ONE, 1);
}

// 80141C00: (value) -> nothing. Stores value in the word at 805D9324 (the word just
// before the structure pointer; whether they are related is not known).
void SetWord805D9324(void) {
    g_charge(2);
    g_write32(WORD_805D9324, G_ARG(0));
}

// 80141C08: (value) -> nothing. Stores value in the word at +0x5A590 of the structure.
void GlobalStruct_Set5A590(void) {
    g_charge(4);
    g_write32(g_read32(STRUCT_POINTER) + FIELD_WORD, G_ARG(0));
}

// 80146B20: (value) -> nothing. Appends value to the list of the second structure: if
// the count byte is below 8, the word at +0x04 + 4 * count is set and the count goes up
// by one; otherwise nothing is written. The original reads the list's address again
// after storing the word, and the count again before raising it; both are kept.
// The values seen in the scripted run are guest addresses (callers 801535A0, 8015365C).
void SubStruct_AppendToList(void) {
    uint32_t value = G_ARG(0);
    uint32_t sub = sub_struct();
    uint32_t list = g_read32(sub + SUB_LIST);
    uint8_t count = g_read8(list);
    if (count >= LIST_CAPACITY) {
        g_charge(8);
        return;
    }
    g_charge(16);
    g_write32(list + 4 + 4 * (uint32_t)count, value);
    list = g_read32(sub + SUB_LIST);
    g_write8(list, (uint8_t)(g_read8(list) + 1));
}

// 80147E38: () -> nothing. If bit 0 of the flag word of the second structure is clear,
// raises the counter by one and then sets that bit; if it is set, does nothing. Between
// the two writes the original reads the structure pointers and the flag word again;
// so does this.
void SubStruct_CountOnce(void) {
    uint32_t sub = sub_struct();
    if (g_read32(sub + SUB_FLAGS) & 1) {
        g_charge(7);
        return;
    }
    g_charge(18);
    g_write32(sub + SUB_COUNTER, g_read32(sub + SUB_COUNTER) + 1);
    sub = sub_struct();
    g_write32(sub + SUB_FLAGS, g_read32(sub + SUB_FLAGS) | 1);
}

// 80178FF4: () -> nothing. Stores 0 in the word at 805D95A0.
void ClearWord805D95A0(void) {
    g_charge(3);
    g_write32(WORD_805D95A0, 0);
}
