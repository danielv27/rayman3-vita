// Five functions of one module (the code around 80059230-80059A90), all called from the
// function around 80059A00 in the scripted run except the copy loop (80059348), which is
// called from 800946CC. None calls another function.
//
// Two tables are involved:
//   - 0x144-byte records at 80240F90, handed out one after another; the number handed
//     out is the word at 805D86D0.
//   - 12-byte entries at 803F3A3C, handed out in blocks; the number handed out is the
//     word at 805D86D4, and the highest it has reached is kept at 805D86D8.
// What the records and entries hold is not established; only the offsets are. Seen in
// the scripted run: the two output pointers of the block allocation are +0x00 and +0x04
// of a record just handed out.
//
// Originals: 800592B8 (25 instructions), 8005931C (8), 80059348 (29), 800593CC (20),
// 8005941C (39).
#include "guest/guest.h"
#include "native.h"

enum {
    RECORDS = 0x80240F90,
    RECORD_SIZE = 0x144,
    RECORD_COUNT = 0x805D86D0,   // u32
    ENTRIES = 0x803F3A3C,
    ENTRY_SIZE = 12,
    ENTRY_COUNT = 0x805D86D4,    // u32
    ENTRY_PEAK = 0x805D86D8,     // u32
    SORTED_TABLE_PTR = 0x805D86CC,
};

// 800592B8: (n, out_a, out_b, twice). Writes to out_a the address of the next free
// 12-byte entry and advances the count by n; when the new count is above the peak
// (unsigned compare) the peak is raised to it. When twice is non-zero, does the same
// for out_b without touching the peak (as the original does). Returns nothing. The
// count is read again after each store, as the original does.
void Entries12_TakeBlocks(void) {
    uint32_t n = G_ARG(0), out_a = G_ARG(1), out_b = G_ARG(2), twice = G_ARG(3);
    unsigned cost = 16;  // 14 instructions, one of them mulli
    g_write32(out_a, ENTRIES + g_read32(ENTRY_COUNT) * ENTRY_SIZE);
    uint32_t count = g_read32(ENTRY_COUNT) + n;
    uint32_t peak = g_read32(ENTRY_PEAK);
    g_write32(ENTRY_COUNT, count);
    if (count > peak) {
        g_write32(ENTRY_PEAK, count);
        cost += 1;
    }
    if (twice != 0) {
        cost += 12;  // 10 instructions, one of them mulli
        g_write32(out_b, ENTRIES + g_read32(ENTRY_COUNT) * ENTRY_SIZE);
        g_write32(ENTRY_COUNT, g_read32(ENTRY_COUNT) + n);
    }
    g_charge(cost);
}

// 8005931C: () returns the address of the next 0x144-byte record and adds one to the
// record count. No bound is checked.
void Records144_Next(void) {
    g_charge(10);
    uint32_t count = g_read32(RECORD_COUNT);
    g_write32(RECORD_COUNT, count + 1);
    G_RETURN(RECORDS + count * RECORD_SIZE);
}

// 80059348: () for every record handed out (the count is read again before each one),
// follows two pointer chains from it:
//   target = ***(rec + 0x114), through +0x0C at the second step: *(*(*(rec+0x114))+0x0C)
//   source = **(rec + 0x134)
// and copies the word at source + 0x3C to target + 0x3C, then the signed halfword at
// source + 0x40 to target + 0x40 (both chains are followed again for it, as in the
// original), then stores the word at rec + 0x114 into the word whose address is at
// rec + 0x110. Returns nothing.
static uint32_t chain_target(uint32_t rec) {
    return g_read32(g_read32(g_read32(g_read32(rec + 0x114)) + 0x0C));
}

static uint32_t chain_source(uint32_t rec) {
    return g_read32(g_read32(rec + 0x134));
}

// Game time: 8 + 21 per record. The reference runs this loop as an outlined loop that
// charges the 21-instruction body on each pass but not the 3-instruction loop test after
// the first one (measured by tools/difftest.py: 29, 50, 92, ... for 1, 2, 4, ... records).
void Records144_CopyLinkedFields(void) {
    unsigned cost = 4 + 3;  // set-up and the first loop test
    uint32_t rec = RECORDS;
    for (uint32_t i = 0;; i++, rec += RECORD_SIZE) {
        if (i >= g_read32(RECORD_COUNT))
            break;
        cost += 21;
        uint32_t target = chain_target(rec), source = chain_source(rec);
        g_write32(target + 0x3C, g_read32(source + 0x3C));
        target = chain_target(rec);
        source = chain_source(rec);
        g_write16(target + 0x40, g_read16(source + 0x40));
        uint32_t value = g_read32(rec + 0x114);
        g_write32(g_read32(rec + 0x110), value);
    }
    g_charge(cost + 1);
}

// 800593CC: (p) looks through the signed halfwords of the array whose address is at
// p + 0x10, as many as the signed halfword at p + 0x26, for the first one equal to 13;
// returns the word with the same index in the array whose address is at p + 0x14, or
// 0 when there is none. The array address at +0x10 is read again for every element, as
// in the original. What the 13 stands for is not known.
void FindWordForHalfword13(void) {
    uint32_t p = G_ARG(0);
    int32_t count = (int16_t)g_read16(p + 0x26);
    unsigned cost = 4;
    for (int32_t i = 0;; i++) {
        cost += 3;  // the loop test
        if (i >= count) {
            g_charge(cost + 2);
            G_RETURN(0);
            return;
        }
        int16_t kind = (int16_t)g_read16(g_read32(p + 0x10) + 2 * (uint32_t)i);
        if (kind == 13) {
            g_charge(cost + 9);
            G_RETURN(g_read32(g_read32(p + 0x14) + 4 * (uint32_t)i));
            return;
        }
        cost += 6;
    }
}

// 8005941C: (key, out) looks up key in a table of 8-byte entries that starts with an
// unsigned halfword, sorted in ascending order of it as far as the code assumes: the
// table's address is the word at +0xB8, and its length the word at +0xB4, of the
// structure whose address is at 805D86CC (both read again at every step, as in the
// original). Sets out[0] (a count) and out[1] (an address) to 0 first; on the first
// entry whose halfword equals key, stores the entry's address in out[1] and counts it
// and the entries right after it with the same halfword into out[0], adding one at a
// time. Stops early at the first entry whose halfword is above key. Returns nothing.
void SortedTable_FindRun(void) {
    uint32_t key = G_ARG(0), out = G_ARG(1);
    unsigned cost = 5;
    g_write32(out + 4, 0);
    g_write32(out + 0, 0);
    uint32_t offset = 0;
    for (uint32_t i = 0;; i++, offset += 8) {
        cost += 4;  // the loop test
        uint32_t table = g_read32(SORTED_TABLE_PTR);
        if (!(i < g_read32(table + 0xB4))) {
            g_charge(cost + 1);
            return;
        }
        cost += 5;
        uint32_t entry = g_read32(table + 0xB8) + offset;
        uint32_t value = g_read16(entry);
        if (key != value) {
            cost += 2;
            if (value > key) {
                g_charge(cost);
                return;
            }
            cost += 2;  // to the next entry
            continue;
        }
        // The first match: count the run that starts here (the entry itself included).
        cost += 3;
        g_write32(out + 4, entry);
        uint32_t run = offset;
        for (;;) {
            cost += 4;  // the inner loop test
            table = g_read32(SORTED_TABLE_PTR);
            if (!(i < g_read32(table + 0xB4))) {
                cost += 1 + 2;  // out of the inner loop, then on to the next entry
                break;
            }
            cost += 4;
            if (key != g_read16(g_read32(table + 0xB8) + run)) {
                g_charge(cost);
                return;
            }
            cost += 4 + 3;
            g_write32(out, g_read32(out) + 1);
            run += 8;
            i += 1;
            offset += 8;
        }
    }
}
