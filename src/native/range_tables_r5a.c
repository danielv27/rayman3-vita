// Tables of address ranges, and a flag byte, used by 8006CEF4-8006D3A0 and 8013C4B4-
// 8013D038. What the code shows: up to 256 tables, the address of table i in the word
// array at 80431860 (0 for none) and its number of entries in the byte array at 80431C5C;
// an entry is 16 bytes, a first address at +0 (-1 when the entry is unused) and a last
// address at +4. The byte at 805D84E0 is how many tables are searched. 8008BC60 finds the
// entry whose range holds an address, trying the last one found first (its table and
// entry numbers kept in the bytes at 805D8A48 and 805D8A49), and gives back its number,
// (table << 8) | entry, 0xFFFF for none. 8008BDB8 fills an 8-byte slot of the array whose
// address is the word at 805D8A54 with a table number, an entry number and, unless the
// entry number is 0xFF, the entry's address. What the ranges are (blocks of memory
// handed out, by the look of the callers) is a guess.
//
// None calls another function. Time: each path's blocks as the generated code charges
// them. Callers named are all the direct calls in the binary; none reads r3 after
// 8008BDB8 (which leaves a scratch value there), so all four are VOID.
#include "guest/guest.h"
#include "native.h"

enum {
    TABLES = 0x80431860,     // words: address of table i, or 0
    COUNTS = 0x80431C5C,     // bytes: entries of table i
    TABLE_COUNT = 0x805D84E0,
    LAST_TABLE = 0x805D8A48,
    LAST_ENTRY = 0x805D8A49,
    SLOTS = 0x805D8A54,      // word: address of the 8-byte slots
    FLAG_805D7401 = 0x805D7401,
};

// Is addr in the range of the 16-byte entry at e, as the original tests it: the first
// address not -1, addr >= first and addr <= last (unsigned)? Adds the time of the tests
// made to *charge: 6, 2 and 3 in the fast path's blocks (`first`, `low`, `high`).
static bool in_range(uint32_t addr, uint32_t e, unsigned *charge, unsigned first,
                     unsigned low, unsigned high) {
    uint32_t start = g_read32(e + 0);
    *charge += first;
    if (start == 0xFFFFFFFFu)
        return false;
    *charge += low;
    if (addr < start)
        return false;
    *charge += high;
    return addr <= g_read32(e + 4);
}

// 8008BC60 (addr, number, start): finds the entry whose range holds addr. The halfword at
// `number` gets (table << 8) | entry and the word at `start` the entry's first address
// (read again for the write), or the halfword gets 0xFFFF and `start` is not written.
// First the last entry found (805D8A48, 805D8A49) is tried: its table must exist and the
// entry number be below its count. Otherwise the halfword is set to 0xFFFF and every
// table from 0 while i < the byte at 805D84E0 is searched, each from entry 0 while
// j < its count; each step goes on only while the halfword at `number` reads 0xFFFF,
// read again from memory each time. A match also stores the table and entry numbers in
// 805D8A48 and 805D8A49. An entry address of 0 is skipped (it can only come from a
// table address near the top of memory). Counts and the number of tables are read
// again at each test, as in the original. r3 is left as it came. Callers: 8006D1A0,
// 8006D39C, 8008EFE8.
//
// Time: the last entry's test: 9; table there, 6; entry number in range, 6; first
// address not -1, 2; not above addr, 3; in range, 5 + 3 = 34 in all. Otherwise the
// time up to the failed test, then 7, and per table: 4 for the test i < count, 3 for the
// test of the halfword, 5 to look the table up, 1 to step on when it is 0; with a table,
// 5, then per entry 4 + 3 for the tests, 2 for the zero test, 4, 2 and 3 for the range
// tests as far as they go, 7 for a match, 2 to step on; 1 at the end of the table. 3 to
// return.
void RangeTables_Find_8008BC60(void) {
    uint32_t addr = G_ARG(0), number = G_ARG(1), start = G_ARG(2);
    unsigned charge = 9;
    uint32_t i = g_read8(LAST_TABLE);
    uint32_t table = g_read32(TABLES + ((i << 2) & 0x3FC));
    if (table != 0) {
        uint32_t j = g_read8(LAST_ENTRY);
        charge += 6;
        if (j < g_read8(COUNTS + i)) {
            uint32_t e = table + ((j << 4) & 0xFF0);
            if (in_range(addr, e, &charge, 6, 2, 3)) {
                g_write16(number, (uint16_t)(((i << 8) & 0xFF00) | j));
                g_write32(start, g_read32(e + 0));
                g_charge(charge + 5 + 3);
                return;
            }
        }
    }

    charge += 7;
    g_write16(number, 0xFFFF);
    for (uint32_t t = 0;; t++) {
        charge += 4;
        if ((t & 0xFF) >= g_read8(TABLE_COUNT))
            break;
        charge += 3;
        if (g_read16(number) != 0xFFFF)
            break;
        charge += 5;
        uint32_t index = t & 0xFF;
        uint32_t e = g_read32(TABLES + ((t << 2) & 0x3FC));
        if (e != 0) {
            charge += 5;
            uint32_t high = (t << 8) & 0xFF00;
            for (uint32_t j = 0;; j++) {
                charge += 4;
                if ((j & 0xFF) >= g_read8(COUNTS + index))
                    break;
                charge += 3;
                if (g_read16(number) != 0xFFFF)
                    break;
                charge += 2;
                if (e != 0 && in_range(addr, e, &charge, 4, 2, 3)) {
                    charge += 7;
                    g_write16(number, (uint16_t)(high | (j & 0xFF)));
                    g_write32(start, g_read32(e + 0));
                    g_write8(LAST_TABLE, (uint8_t)t);
                    g_write8(LAST_ENTRY, (uint8_t)j);
                }
                charge += 2;
                e += 0x10;
            }
        }
        charge += 1;
    }
    g_charge(charge + 3);
}

// 8008BDB8 (table, entry, slot): slot number slot (its low eight bits) of the 8-byte
// slots whose address is the word at 805D8A54 gets the entry number at +1 and the table
// number at +0 (bytes, in that order, the array's address read again for each), and,
// when the entry number's low byte is not 0xFF, at +4 the address of that entry: the
// table's address (80431860, by the table number's low byte) plus entry * 16 (low byte).
// The array's address is read a third time for that write. Time: 9 with entry 0xFF, 19
// otherwise. 12 callers.
void RangeSlot_Set_8008BDB8(void) {
    uint32_t table = G_ARG(0), entry = G_ARG(1);
    uint32_t offset = (G_ARG(2) << 3) & 0x7F8;
    g_write8(g_read32(SLOTS) + offset + 1, (uint8_t)entry);
    g_write8(g_read32(SLOTS) + offset, (uint8_t)table);
    if ((entry & 0xFF) == 0xFF) {
        g_charge(9);
        return;
    }
    uint32_t slot = g_read32(SLOTS) + offset;
    uint32_t base = g_read32(TABLES + ((table << 2) & 0x3FC));
    g_write32(slot + 4, base + ((entry << 4) & 0xFF0));
    g_charge(19);
}

// 8008BFBC (): the byte at 805D7401 = 0. What it flags is not known. Time: 3. Callers:
// 8006CF40, 8006D0BC.
void ClearFlag805D7401_8008BFBC(void) {
    g_write8(FLAG_805D7401, 0);
    g_charge(3);
}

// 8008BFC8 (): the byte at 805D7401 = 1. Time: 3. Caller: 8006D0F8.
void SetFlag805D7401_8008BFC8(void) {
    g_write8(FLAG_805D7401, 1);
    g_charge(3);
}
