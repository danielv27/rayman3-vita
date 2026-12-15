// 8008E270: finds an entry in a fixed table of 50 entries of 0xA8 bytes at 80434854.
//
// (owner r3, id r4) -> the index (0..49) of the first entry whose byte at +0x00 is not
// zero, whose word at +0x04 equals owner and whose signed halfword at +0x24 equals id
// (the low 16 bits of r4, sign-extended); -1 if there is none. Nothing is written.
// In the scripted run it is called from 8005991C with an object pointer and small ids
// (0x2C-0x2F). That the byte at +0x00 marks an entry in use is our reading; what the
// entries are is not established.
#include "guest/guest.h"
#include "native.h"

enum {
    TABLE = 0x80434854,
    ENTRY_SIZE = 0xA8,
    ENTRIES = 50,
};

void SlotTable_FindByOwnerAndId(void) {
    uint32_t owner = G_ARG(0);
    int16_t id = (int16_t)G_ARG(1);
    unsigned charge = 5 + 3;  // set-up, then the first loop test
    for (int32_t i = 0; i < (int32_t)ENTRIES; i++) {
        uint32_t entry = TABLE + (uint32_t)i * ENTRY_SIZE;
        // Each entry that does not match costs its tests, the two increments and the
        // next loop test.
        if (g_read8(entry) == 0) {
            charge += 3 + 5;
            continue;
        }
        if (g_read32(entry + 4) != owner) {
            charge += 6 + 5;
            continue;
        }
        if ((int16_t)g_read16(entry + 0x24) != id) {
            charge += 9 + 5;
            continue;
        }
        g_charge(charge + 9 + 2);
        G_RETURN(i);
        return;
    }
    g_charge(charge + 2);
    G_RETURN(-1);
}
