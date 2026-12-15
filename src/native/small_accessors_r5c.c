// One-line accessors of 80187xxx-80192xxx: reads, stores and a decrement of single
// words. Each has one path and calls nothing. What the structures are is not known; the
// callers named are every direct `bl` site in the binary. The VOID ones leave r3 as
// the original leaves it (their first argument, untouched).
#include "guest/guest.h"
#include "native.h"

// 80187598 (p) -> (the word at p) + 4. 39 callers, 80186A78 to 801CDB80. Time: 3.
void ReadWordPlus4_80187598(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 80187690 (p, value): stores value at p + 0xC. Callers: 80186F20, 80188DE8, 80189A1C,
// 80189B5C, 8018A258, 8018C2EC, 8018D870, 80192C30, 80195F48, 801AB19C, 801AD33C.
// Time: 2.
void StoreField0C_80187690(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0xC, G_ARG(1));
}

// (p) -> the word at p. Time: 2. Three copies:
// 80188EE4. Callers: 80188E58, 80188FE8, 80189000, 8018904C, 80189070, 80189140,
// 801892CC, 80189AE4, 80189AFC, 801C9648, 801C9660, 801C97F4, 801CB8D8.
void ReadWord_80188EE4(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}
// 80189484. Callers: 80189404, 80189588, 801895A0, 801895EC, 80189610, 801896E0,
// 8018986C, 801899A4, 801899BC, 801C94C8, 801C94E0, 801C9720, 801CB7A0.
void ReadWord_80189484(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}
// 8018E798. Callers: 801915B8, 80191C04, 80191C40, 80191C9C, 801920E0, 801941AC,
// 80195094, 80195188, 801955E4.
void ReadWord_8018E798(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8018ADC0 (p): the word at p + 0x38 minus 1 (wrapping at 32 bits). Caller: 80188ED0.
// A count of something; what it counts is not known. Time: 4.
void DecrementField38_8018ADC0(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    g_write32(p + 0x38, g_read32(p + 0x38) - 1);
}

// 801921B8 (p, a, b): stores a at p and b at p + 4, in that order (a two-word pair
// set). Callers: 80191868, 80191878, 8019560C, 80195754. Time: 3. Two of the callers
// go on to use r3, which the original leaves as p: declared INT in natives.def so that
// the test compares it.
void StoreTwoWords_801921B8(void) {
    uint32_t p = G_ARG(0);
    g_charge(3);
    g_write32(p, G_ARG(1));
    g_write32(p + 4, G_ARG(2));
}

// 80192668 (unused, value) -> value. Callers: 801927C8, 801928B0, 80192A8C, 80192C68.
// Time: 2.
void ReturnSecondArg_80192668(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}
