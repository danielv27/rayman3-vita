// A pool of 0x400 records of 0x80 bytes taken and given back by index, with a table of
// halfword "in use" marks, and the counters kept beside it in .sbss:
//   805D86E0  how many records are taken (may pass 0x400: see below)
//   805D86E4  the index the last search ended at (the next search starts there)
//   805D86E8  the address of the records (record i at + i * 0x80)
//   805D86F0  the highest count seen (raised by one at a time, never above 805D86E0)
// The marks are 0x400 halfwords at 80240760 (.bss): 1 taken, 0 free. When the count
// goes past 0x400 a single spare record at 805D86E8 + 0x20000 (just past the last one)
// is handed out instead, without a mark. Reading the pool as one of linked objects
// (a record has two neighbour links at +0x14 and +0x18 and an owner at +0x1C whose
// +8/+0xC look like the first and last of a list and +0x10 like its length) is a guess
// from the code below; what the records are is not known.
//
// Time: each block as the generated code charges it (gen/dolrecomp/generated/chunks/).
#include "guest/guest.h"
#include "native.h"

enum {
    TAKEN_COUNT = 0x805D86E0,
    SEARCH_INDEX = 0x805D86E4,
    RECORDS = 0x805D86E8,
    HIGH_COUNT = 0x805D86F0,
    MARKS = 0x80240760,
    SLOTS = 0x400,
    SPARE_OFFSET = 0x20000,
};

// 80056D50 () -> a record: the count at 805D86E0 is raised by one (and stored). When
// the new count is below 0x400 (unsigned), the marks are searched from the index at
// 805D86E4 for a 0 (the start index tested first, then each next one, 0x3FF wrapping to
// 0); the index found is stored back, its mark set to 1 and the record at that index
// taken; otherwise the spare record (805D86E8 + 0x20000) is taken and no mark set. Then
// the record's +0x2C = -1 and +0x30 = 0; the high count is raised by one when it is
// below the (re-read) count, unsigned; the record is unlinked from its neighbours (when
// the one at +0x14 is not 0 its +0x18 gets the record's +0x18; when the one at +0x18 is
// not 0 its +0x14 gets the record's +0x14) and from its owner at +0x1C, when not 0
// (owner +0x10 lowered by one; owner +8, when it is the record, gets the record's +0x14;
// owner +0xC, when it is the record, gets its +0x18; the owner word re-read each time);
// last +0x14, +0x18 and +0x1C are set to 0, +0 to 1 and +4 to 0. Fields are read again
// where the original reads them again. With every mark set and the count below 0x400
// the search never ends, as in the original.
//
// Time: 5 to enter; spare 3; search 4, then 4 for each mark tested, 3 for each step on
// and 1 more for a wrap to 0, then 8. After: 8, +2 when the high count is raised; 3, +2
// with a neighbour at +0x14; 3, +2 with one at +0x18; 3; with an owner 7, +2, 4, +2 (the
// +2 when the record is the owner's +8, +0xC); 8.
// Callers (all direct): 8004337C, 80054EB4, 800571C0, 800573BC, 800573DC.
void SlotPool_Take_80056D50(void) {
    uint32_t count = g_read32(TAKEN_COUNT) + 1;
    g_write32(TAKEN_COUNT, count);
    unsigned charge = 5;
    uint32_t rec;
    if (count >= SLOTS) {
        charge += 3;
        rec = g_read32(RECORDS) + SPARE_OFFSET;
    } else {
        charge += 4;
        uint32_t i = g_read32(SEARCH_INDEX);
        for (;;) {
            charge += 4;
            if (g_read16(MARKS + (i << 1)) == 0)
                break;
            charge += 3;
            i += 1;
            if (i == SLOTS) {
                charge += 1;
                i = 0;
            }
        }
        charge += 8;
        rec = g_read32(RECORDS) + (i << 7);
        g_write32(SEARCH_INDEX, i);
        g_write16(MARKS + (i << 1), 1);
    }
    charge += 8;
    g_write32(rec + 0x2C, 0xFFFFFFFFu);
    g_write32(rec + 0x30, 0);
    uint32_t high = g_read32(HIGH_COUNT);
    if (high < g_read32(TAKEN_COUNT)) {
        charge += 2;
        g_write32(HIGH_COUNT, high + 1);
    }
    charge += 3;
    uint32_t next = g_read32(rec + 0x14);
    if (next != 0) {
        charge += 2;
        g_write32(next + 0x18, g_read32(rec + 0x18));
    }
    charge += 3;
    uint32_t prev = g_read32(rec + 0x18);
    if (prev != 0) {
        charge += 2;
        g_write32(prev + 0x14, g_read32(rec + 0x14));
    }
    charge += 3;
    uint32_t owner = g_read32(rec + 0x1C);
    if (owner != 0) {
        charge += 7;
        g_write32(owner + 0x10, g_read32(owner + 0x10) - 1);
        owner = g_read32(rec + 0x1C);
        if (g_read32(owner + 8) == rec) {
            charge += 2;
            g_write32(owner + 8, g_read32(rec + 0x14));
        }
        charge += 4;
        owner = g_read32(rec + 0x1C);
        if (g_read32(owner + 0xC) == rec) {
            charge += 2;
            g_write32(owner + 0xC, g_read32(rec + 0x18));
        }
    }
    charge += 8;
    g_write32(rec + 0x14, 0);
    g_write32(rec + 0x18, 0);
    g_write32(rec + 0x1C, 0);
    g_write32(rec + 0, 1);
    g_write32(rec + 4, 0);
    g_charge(charge);
    G_RETURN(rec);
}

// 80056E78 (record) -> the count before: unless the record is the spare one (805D86E8 +
// 0x20000), its mark is cleared (index = (record - 805D86E8) / 0x80, a signed division
// rounding toward zero, as the original's shift and carry-add do); then the count at
// 805D86E0 is lowered by one. r3 is left holding the count before the decrement, as in
// the original (no caller seen reading it; declared INT so the test compares it).
// Time: 4, +8 when a mark is cleared, +4.
// Callers (all direct): 8005507C, 8005567C, 80057690, 80057740, 80057908, 800579C0.
void SlotPool_Release_80056E78(void) {
    uint32_t rec = G_ARG(0);
    uint32_t base = g_read32(RECORDS);
    unsigned charge = 4;
    if (rec != base + SPARE_OFFSET) {
        charge += 8;
        int32_t index = (int32_t)(rec - base) / 0x80;
        g_write16(MARKS + ((uint32_t)index << 1), 0);
    }
    charge += 4;
    uint32_t count = g_read32(TAKEN_COUNT);
    g_write32(TAKEN_COUNT, count - 1);
    g_charge(charge);
    G_RETURN(count);
}
