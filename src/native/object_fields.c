// Small accessors on objects of one module (the code around 80093000-80097000; callers
// at 80093880, 80093A54, 80093F5C, 800944C8, 80096A18, 80096BD0). What the objects are
// is not established; these read a flag word at +0x30 and keep a counter at +0x28.
#include "guest/guest.h"
#include "native.h"

enum {
    FIELD_FLAGS = 0x30,
    FIELD_STAMP = 0x28,
    STAMP_SOURCE = 0x805D8B10,  // s32 global copied into +0x28; its meaning is unknown
};

// 80094F7C: (object) -> flags & 0x2. Returns the masked bit, not 0/1.
void Flags30_Bit2(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0) + FIELD_FLAGS) & 0x2);
}

// 80094F88: (object) -> 2 if flags & 0x20000, else 0 (the bit shifted down by 16).
void Flags30_Bit20000(void) {
    g_charge(3);
    G_RETURN((g_read32(G_ARG(0) + FIELD_FLAGS) >> 16) & 0x2);
}

// 80094F94: (object) -> flags & 0x20. Returns the masked bit, not 0/1.
void Flags30_Bit20(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0) + FIELD_FLAGS) & 0x20);
}

// 80096C6C: (object) -> nothing. Stores the global at STAMP_SOURCE into +0x28.
void Stamp28_Set(void) {
    g_charge(3);
    g_write32(G_ARG(0) + FIELD_STAMP, g_read32(STAMP_SOURCE));
}

// 80096974: (object) -> nothing. If +0x28 holds -1, leaves it alone. Otherwise stores
// STAMP_SOURCE - 1 there, or -2 when STAMP_SOURCE is 0 (so the stored value is never
// -1). Why the value is set one behind the global is not established.
void Stamp28_SetBehind(void) {
    uint32_t object = G_ARG(0);
    if ((int32_t)g_read32(object + FIELD_STAMP) == -1) {
        g_charge(3);
        return;
    }
    g_charge(9);
    int32_t source = (int32_t)g_read32(STAMP_SOURCE);
    g_write32(object + FIELD_STAMP, (uint32_t)(source != 0 ? source - 1 : source - 2));
}
