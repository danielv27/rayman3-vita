// Two more functions over the renderer's tracked list (up to 50 object pointers in a
// table at 80506DA8, with the count at 805D92E0). They belong with tracked_list.c; they
// are kept apart only so that parallel work does not edit the same file. What the
// objects are is not established; the byte at +0xB0 of an object is not named.
//
// Originals: 801528B0 (7 instructions), 801528D8 (12). Neither calls another function;
// neither returns a value (r3 is left as it came).
#include "guest/guest.h"
#include "native.h"

enum {
    TRACKED_LIST = 0x80506DA8,   // u32[50]
    TRACKED_COUNT = 0x805D92E0,  // s32
};

// 801528B0: (unused r3, n r4) -> nothing. Lowers the count by n and stores it; if the
// result is negative (as a signed word), stores 0 over it. A negative result is two
// writes, as in the original. Called from 8008FE6C in the scripted run.
void TrackedList_Shrink(void) {
    int32_t count = (int32_t)(g_read32(TRACKED_COUNT) - G_ARG(1));
    g_write32(TRACKED_COUNT, (uint32_t)count);
    if (count >= 0) {
        g_charge(4);
        return;
    }
    g_charge(7);
    g_write32(TRACKED_COUNT, 0);
}

// 801528D8: (value) -> nothing. Stores the low byte of value at +0xB0 of every listed
// object, in list order. The count is read again before each step (signed compare), as
// in the original. Called from 80094544 in the scripted run.
//
// Time: 8 with no object and 4 more for each object, as the reference counts it: the
// recompiled loop charges only its 4-instruction body on each pass, not the 3-instruction
// count check that follows it (measured: 28 for 5 objects, 48 for 10; 8 for none rests
// on reading the recompiled code).
void TrackedList_SetByteB0(void) {
    uint8_t value = (uint8_t)G_ARG(0);
    int32_t i = 0;
    for (; i < (int32_t)g_read32(TRACKED_COUNT); i++)
        g_write8(g_read32(TRACKED_LIST + 4 * (uint32_t)i) + 0xB0, value);
    g_charge(8 + 4 * (uint32_t)i);
}
