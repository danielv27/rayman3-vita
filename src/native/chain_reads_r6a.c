// Five readers of one 20-byte entry, found through a chain of pointers, that differ only
// in the field they return (8005A6C4-8005A7C8, each called from a one-line wrapper just
// after it: 8005A7CC, 8005A7F0, 8005A838, 8005A85C, 8005A880).
//
// (a, b) -> a field: with p the word at b + 4 and h the halfword at a + 4 (unsigned),
// the entry is (((word at p) +0x14) +0x28) +0xC (each a word read) + h * 0x14, and the
// record its word at +4 points to holds the field. What a, b, the chain and the entry
// are is not known; h is an index into a table of 20-byte entries.
//
// Time: one block of 11 instructions, `mulli` counting 3: 13. One path each.
#include "guest/guest.h"
#include "native.h"

static uint32_t entry_record(uint32_t a, uint32_t b) {
    uint32_t p = g_read32(b + 4);
    uint32_t h = g_read16(a + 4);
    uint32_t q = g_read32(p);
    q = g_read32(q + 0x14);
    q = g_read32(q + 0x28);
    q = g_read32(q + 0xC);
    g_charge(13);
    return g_read32(q + h * 0x14 + 4);
}

// 8005A6C4: the byte at +4 of the record. Caller (only): 8005A7DC.
void EntryRecordByte4_8005A6C4(void) { G_RETURN(g_read8(entry_record(G_ARG(0), G_ARG(1)) + 4)); }
// 8005A6F0: the word at +0 of the record. Caller (only): 8005A800.
void EntryRecordWord0_8005A6F0(void) { G_RETURN(g_read32(entry_record(G_ARG(0), G_ARG(1)))); }
// 8005A748: the byte at +7 of the record. Caller (only): 8005A848.
void EntryRecordByte7_8005A748(void) { G_RETURN(g_read8(entry_record(G_ARG(0), G_ARG(1)) + 7)); }
// 8005A774: the byte at +5 of the record. Caller (only): 8005A86C.
void EntryRecordByte5_8005A774(void) { G_RETURN(g_read8(entry_record(G_ARG(0), G_ARG(1)) + 5)); }
// 8005A7A0: the word at +8 of the record. Caller (only): 8005A890.
void EntryRecordWord8_8005A7A0(void) { G_RETURN(g_read32(entry_record(G_ARG(0), G_ARG(1)) + 8)); }
