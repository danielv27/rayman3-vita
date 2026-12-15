// Small functions that look something up and return 0 or 1. None calls another function.
//
// What the tables and structures hold is not established; only the addresses, offsets
// and tests are.
//
// Originals: 8005ACF4 (10 instructions), 8006BB98 (15, six paths), 8006F5A8 (9),
// 800713CC (11, three paths), 8008E224 (19, a loop).
#include "guest/guest.h"
#include "native.h"

enum {
    POINTER_TABLE = 0x804DD728,  // addresses of word arrays, indexed by the first argument
    WORD_TABLE = 0x802593E8,     // words, indexed by a signed halfword
    SLOTS = 0x80434854,          // 50 entries of 0xA8 bytes (see slot_table_find.c)
    SLOT_SIZE = 0xA8,
    SLOT_COUNT = 50,
};

// 8005ACF4: (a, b) returns 1 if word b of the array whose address is word a of the table
// at 804DD728 is non-zero, else 0. Neither index is range-checked (the arithmetic wraps
// at 32 bits). In the scripted run called from 80036904 and 80056F78.
void PointerTable804DD728_IsSet(void) {
    g_charge(10);
    uint32_t array = g_read32(POINTER_TABLE + (G_ARG(0) << 2));
    G_RETURN(g_read32(array + (G_ARG(1) << 2)) != 0 ? 1 : 0);
}

// 8006BB98: (p) returns 1 if the signed word at p is 3, 4, 6, 7 or 8, else 0. The values
// are tested in the order 4, 3, 7, 6, 8, which sets the cost. In the scripted run called
// from 8006B26C. What the word is (a kind or a state) is not known.
void Word0IsKind3_4_6_7_8(void) {
    int32_t kind = (int32_t)g_read32(G_ARG(0));
    unsigned cost;
    switch (kind) {
    case 4: cost = 7; break;
    case 3: cost = 9; break;
    case 7: cost = 11; break;
    case 6: cost = 13; break;
    case 8: cost = 15; break;
    default: cost = 14; break;
    }
    g_charge(cost);
    G_RETURN(cost != 14 ? 1 : 0);
}

// 8006F5A8: (i) returns 1 if the word at index i (the low halfword of r3, sign-extended)
// of the table at 802593E8 is zero, else 0. In the scripted run called from 80053AA8 and
// 8006FFAC.
void WordTable802593E8_IsZero(void) {
    g_charge(9);
    int32_t i = (int16_t)G_ARG(0);
    G_RETURN(g_read32(WORD_TABLE + ((uint32_t)i << 2)) == 0 ? 1 : 0);
}

// 800713CC: (p) returns 1 if p is not null and the signed word at p + 0x28 is 1, else 0.
// In the scripted run called from 8003CA14, 8003CA40 and 80103B00.
void IsField28One_800713CC(void) {
    uint32_t p = G_ARG(0);
    if (p == 0) {
        g_charge(7);
        G_RETURN(0);
        return;
    }
    bool one = (int32_t)g_read32(p + 0x28) == 1;
    g_charge(one ? 11 : 10);
    G_RETURN(one ? 1 : 0);
}

// 8008E224: (owner) returns 1 if any of the 50 entries of 0xA8 bytes at 80434854 has a
// non-zero byte at +0x00 and the word owner at +0x04, else 0. The same table, and the
// same two tests, as SlotTable_FindByOwnerAndId (8008E270), which also matches an id.
// In the scripted run called from 80059888.
void SlotTable_HasOwner(void) {
    uint32_t owner = G_ARG(0);
    unsigned cost = 4;  // set-up
    for (uint32_t i = 0;; i++) {
        cost += 3;  // the loop test
        if (i >= SLOT_COUNT) {
            g_charge(cost + 2);
            G_RETURN(0);
            return;
        }
        uint32_t entry = SLOTS + i * SLOT_SIZE;
        cost += 3;
        if (g_read8(entry) != 0) {
            cost += 3;
            if (g_read32(entry + 4) == owner) {
                g_charge(cost + 2);
                G_RETURN(1);
                return;
            }
        }
        cost += 2;  // to the next entry
    }
}
