// Small readers and writers of tables reached through a structure, and two of fixed
// tables in .bss/.data. What the structures are is not known; what is said of each is
// what the code shows.
//
// Time: one block each unless said otherwise; `mulli` counts 3.
#include "guest/guest.h"
#include "native.h"

enum {
    PAIRS_8042CE78 = 0x8042CE78,   // 8-byte entries (.bss); +4 holds a total
    TOTAL_805D8860 = 0x805D8860,   // a word (.sbss)
    TABLE_802593F8 = 0x802593F8,   // ten words (.data)
};

// 800755EC (obj, i) -> the signed halfword at the start of entry i (low 16 bits of r4,
// signed) of the table of 12-byte entries the word at obj + 4 points to. Time: 7.
// Callers (all direct): 8007088C, 800708B0, 800708DC, 80070BE4, 80070C00, 80070EF8,
// 80070F0C, 80071048.
void Entry12Short_800755EC(void) {
    int32_t i = (int16_t)G_ARG(1);
    uint32_t table = g_read32(G_ARG(0) + 4);
    g_charge(7);
    G_RETURN((int32_t)(int16_t)g_read16(table + (uint32_t)(i * 12)));
}

// 80075630 (obj) -> the signed halfword the word at obj + 4 points to (entry 0 of the
// same table). Time: 3. Callers (all direct): 80140E18, 80140E60, 80140E84.
void Entry12ShortFirst_80075630(void) {
    g_charge(3);
    G_RETURN((int32_t)(int16_t)g_read16(g_read32(G_ARG(0) + 4)));
}

// The two setters below: (obj, i, j, a, b, c), with i and j the low 16 bits of r4 and r5,
// signed. The record is the word at (word at obj + 0x14) + i * 4; the three halfwords of
// entry j (6 bytes each) of the table at a word of the record are set to a, b and c (low
// 16 bits of r6-r8), the table word read again before each store, as in the original.
// r3 is left as the original leaves it, the address of entry j (no caller seen reading
// it: each sets r3 next; declared INT so the test compares it). Time: 17.
static void set_short_triple(uint32_t table_field) {
    int32_t i = (int16_t)G_ARG(1), j = (int16_t)G_ARG(2);
    uint32_t record = g_read32(g_read32(G_ARG(0) + 0x14) + ((uint32_t)i << 2));
    uint32_t off = (uint32_t)(j * 6);
    g_write16(g_read32(record + table_field) + off, (uint16_t)G_ARG(3));
    g_write16(g_read32(record + table_field) + off + 2, (uint16_t)G_ARG(4));
    uint32_t entry = g_read32(record + table_field) + off;
    g_write16(entry + 4, (uint16_t)G_ARG(5));
    g_charge(17);
    G_RETURN(entry);
}

// 8006C56C: the table at record + 0xC. Callers (all direct): 800933B0, 800933E8.
void SetShortTripleC_8006C56C(void) { set_short_triple(0xC); }
// 8006C5F0: the table at record + 0x14. Callers (all direct): 800933CC, 80093404.
void SetShortTriple14_8006C5F0(void) { set_short_triple(0x14); }

// 8005F51C (): the words at +0xC, +0x14, ... +0x4C of 8042CE78 (the second word of
// entries 1 to 9 of a table of 8-byte entries) are added up into the word at 8042CE7C
// (entry 0's second word), which is set to 0 first and stored again after each addition,
// as in the original; the total is stored at 805D8860 too. r3 is left holding the sum
// of the first eight (through +0x44), as the original leaves it: three of its callers
// return straight after the call, so a caller further up may read it; declared INT so
// the test compares it. Time: 33.
// Callers (all direct): 8005F5C8, 8005F63C, 8005F680, 8005F6D0, 8005F730, 8005F830,
// 80061CC4, 80061D30, 80061D70.
void SumEntryWords_8005F51C(void) {
    uint32_t total = 0, before_last = 0;
    g_write32(PAIRS_8042CE78 + 4, 0);
    for (uint32_t off = 0xC; off <= 0x4C; off += 8) {
        before_last = total;
        total += g_read32(PAIRS_8042CE78 + off);
        g_write32(PAIRS_8042CE78 + 4, total);
    }
    g_write32(TOTAL_805D8860, total);
    g_charge(33);
    G_RETURN(before_last);
}

// 8005F710 (i) -> the first word of entry i of the same 8-byte table (i * 8, wrapping at
// 32 bits). Time: 5. Callers (all direct): 8005F7A4, 8005F7B0, 80061D00, 80061D10,
// 80062154, 8006564C, 80068460, 8006857C, 800694D0, 8010767C.
void EntryWord_8005F710(void) {
    g_charge(5);
    G_RETURN(g_read32(PAIRS_8042CE78 + (G_ARG(0) << 3)));
}

// 800935C0 (x) -> 1 when x is one of the ten words at 802593F8, else 0; the words are
// compared in order and the search stops at the first equal one. Time: 4 for the first
// compare, 3 for each further one, then 2 (found at k: 6 + 3k; not found: 33).
// Caller (only): 8008FDFC.
void IsInTable802593F8_800935C0(void) {
    uint32_t x = G_ARG(0);
    unsigned charge = 4;
    for (uint32_t k = 0; k < 10; k++) {
        if (k != 0)
            charge += 3;
        if (g_read32(TABLE_802593F8 + 4 * k) == x) {
            g_charge(charge + 2);
            G_RETURN(1);
            return;
        }
    }
    g_charge(charge + 2);
    G_RETURN(0);
}
