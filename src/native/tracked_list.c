// Two writers into tables of the renderer module (code near 80152000).
//
// The tracked list: up to 50 object pointers in a table at 80506DA8, with the count at
// 805D92E0. gli_tracked_fields.c saves and restores fields of the listed objects; the
// append belongs with that code and is in its own file only so that parallel work does
// not edit the same file. What the objects are is not established.
//
// The byte table at 805181C8: its size and meaning are not known. The scripted run fills
// it from 800945C0 with indices 0, 1, 2, ... and value 0.
//
// Originals: 80152778 (4 instructions), 80152888 (10). Neither calls another function
// nor returns a value.
#include "guest/guest.h"
#include "native.h"

enum {
    TRACKED_LIST = 0x80506DA8,   // u32[50]
    TRACKED_COUNT = 0x805D92E0,  // s32
    TRACKED_CAPACITY = 50,
    BYTE_TABLE = 0x805181C8,
};

// 80152778: (index, value) -> nothing. Stores the low byte of value at table[index].
// The index is added as a full 32-bit word; there is no bounds check.
void ByteTable805181C8_Set(void) {
    g_charge(4);
    g_write8(BYTE_TABLE + G_ARG(0), (uint8_t)G_ARG(1));
}

// 80152888: (unused r3, object r4) -> nothing. If the count is not 50, raises it by one
// and stores the object at the old count's slot (the count is written first); at 50 it
// does nothing. The check is for equality only, as in the original.
void TrackedList_Append(void) {
    uint32_t object = G_ARG(1);
    int32_t count = (int32_t)g_read32(TRACKED_COUNT);
    if (count == TRACKED_CAPACITY) {
        g_charge(3);
        return;
    }
    g_charge(10);
    g_write32(TRACKED_COUNT, (uint32_t)(count + 1));
    g_write32(TRACKED_LIST + 4 * (uint32_t)count, object);
}
