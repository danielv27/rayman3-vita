// Accessors on objects of the module around 80093000-80097000 (the same module as
// object_fields.c and state_stacks.c): a word at +0x20 with its setter and getter, two
// bits of the byte at +0x29, and one bit of the flag word at +0x30.
//
// The setter and getter of +0x20 and the byte +0x29 functions were seen on the same
// objects (for example 81259F50) in the scripted run, so they serve one structure. The
// values stored at +0x20 look like bit sets (0x00040800, 0x1000A800, 2), which is a
// guess. Whether these objects are the ones whose word at +0x28 object_fields.c
// stamps (byte +0x29 lies inside that word) is not established.
#include "guest/guest.h"
#include "native.h"

enum {
    FIELD_20 = 0x20,
    FLAGS_29 = 0x29,  // byte
    FLAGS_30 = 0x30,  // word
};

// 80094FF0: (object, value) -> nothing. Stores value at +0x20. Called from 800942AC
// and 80123D6C.
void Field20_Set(void) {
    g_charge(2);
    g_write32(G_ARG(0) + FIELD_20, G_ARG(1));
}

// 80097394: (object) -> the word at +0x20. Called from 80105930, 80123CE0, 80123D54.
void Field20_Get(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + FIELD_20));
}

// 80094FC8: (object, on) -> nothing. Sets bit 0x20 of the byte at +0x29 when the low
// byte of on is not zero, clears it otherwise; the byte is written in both cases.
// Called from 8009426C (on = 1) and 80094298 (on = 0).
void Flags29_SetBit20(void) {
    g_charge(6);
    uint32_t flags = G_ARG(0) + FLAGS_29;
    uint8_t value = g_read8(flags);
    g_write8(flags, (G_ARG(1) & 0xFF) != 0 ? value | 0x20 : value & ~0x20);
}

// 80094FF8: (object) -> 1 if bit 0x04 of the byte at +0x29 is set, else 0. Called from
// 80093F74.
void Flags29_Bit4(void) {
    g_charge(3);
    G_RETURN((g_read8(G_ARG(0) + FLAGS_29) >> 2) & 1);
}

// 80090034: (object) -> 2 if bit 0x800 of the word at +0x30 is set, else 0 (the bit
// shifted down, as Flags30_Bit20000 in object_fields.c does). Called from 8008FC50 and
// 800939B0.
void Flags30_Bit800(void) {
    g_charge(3);
    G_RETURN((g_read32(G_ARG(0) + FLAGS_30) >> 10) & 0x2);
}
