// 80133A1C: (p, key) -> index. A search through a table of 0x68-byte entries.
//
// The table is described by a header whose address is at p + 0x10:
//   +0x00  address of the first entry
//   +0x04  number of entries (byte)
//   +0x05  a byte; when it is 0 nothing is searched
// Each entry has a byte at +0x64 (the entry counts only when it is non-zero) and a byte at
// +0x65 compared with the low byte of key. Returns the index of the first entry that
// counts and matches; returns the number of entries when none does, or when the byte at
// +0x05 is 0. What the entries are, and whether +0x05 is a count of used entries or a
// flag, is not established. Called from 8013647C and 801356B8.
#include "guest/guest.h"
#include "native.h"

void TableSearchByte65(void) {
    uint32_t header = g_read32(G_ARG(0) + 0x10);
    uint32_t key = G_ARG(1) & 0xFF;
    uint32_t enabled = g_read8(header + 5);
    uint32_t count = g_read8(header + 4);
    unsigned cost = 5;
    if (enabled == 0) {
        g_charge(cost + 2);
        G_RETURN(count);
        return;
    }
    uint32_t entry = g_read32(header);
    cost += 4;
    for (uint32_t i = 0;; i++, entry += 0x68) {
        cost += 3;  // the loop test
        if ((i & 0xFF) >= count)
            break;
        cost += 3;
        if (g_read8(entry + 0x64) != 0) {
            cost += 3;
            if (g_read8(entry + 0x65) == key) {
                g_charge(cost);
                G_RETURN(i);
                return;
            }
        }
        cost += 2;
    }
    g_charge(cost + 2);
    G_RETURN(count);
}
