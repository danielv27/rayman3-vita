// The thirteen words at 805D8740..805D8770 (.sbss, r13-relative): pointers to the parts
// of one block in memory, set either by laying the parts out after a header
// (8005AE58) or by choosing one of the sets kept in thirteen tables (8005E7E8). Batch r3a
// of decision 0004. That they are section pointers of one loaded block is read from the
// code (a header with counts, then parts at sizes of 12, 8, 4, 6, 14, 16, 38 bytes per
// item and more, four of the part starts rounded up to 4); what the block is (a mesh, a map part, ...)
// is not known.
#include "guest/guest.h"
#include "native.h"

enum {
    ROUND_UP_WORD_TO_MULTIPLE = 0x8005AE34,  // RoundUpWordToMultiple: *r3 up to a multiple of r4
    GET_WORD_803E7C70 = 0x80053A74,          // GetWord803E7C70
    PART_INDEX = 0x805D8738,                 // the byte index 8005E7E8 chose, as a word
    PART_40 = 0x805D8740,
    PART_44 = 0x805D8744,
    PART_48 = 0x805D8748,
    PART_4C = 0x805D874C,
    PART_50 = 0x805D8750,
    PART_54 = 0x805D8754,
    PART_58 = 0x805D8758,
    PART_5C = 0x805D875C,
    PART_60 = 0x805D8760,
    PART_64 = 0x805D8764,
    PART_68 = 0x805D8768,
    PART_6C = 0x805D876C,
    HEADER = 0x805D8770,       // the block's start (its header)
    TABLES = 0x804205C8,       // thirteen tables of words, 0x190 bytes apart
    TABLE_804DD728 = 0x804DD728,
};

// The original calls it from four places: site is the address of the bl this call
// stands for (g_call_from).
static void round_up_to_4(uint32_t addr, uint32_t site) {
    g_set_gpr(3, addr);
    g_set_gpr(4, 4);
    g_call_from(ROUND_UP_WORD_TO_MULTIPLE, site);
}

// 8005AE58: takes the address of a block's header (r3) and sets the thirteen words from
// 805D8770 down to 805D8740 to the starts of its parts. The first part starts at +0x3C;
// each next start is the previous one plus a count from the header (unsigned halfwords
// at +2, +4, +6, +8, +0xE, +0xA, +0x18, +0x28, the difference of the halfwords at +0x1E
// and +0x1C, and the word at +0x14) times an item size; after the 7th, 9th, 11th and
// 13th word RoundUpWordToMultiple rounds the word just written up to a multiple of 4.
// After each call the header pointer and the rounded word are read again from memory,
// as in the original. All arithmetic wraps at 32 bits.
// Time: 37 before the first call, 19, 23 and 17 before the next three, 5 at the end
// (each `mulli` counts 3, each `mullw` 5).
// Frame 0x10 bytes: the back chain and the return address, no saved register.
void Block805D8740_LayOut_8005AE58(void) {
    uint32_t header = G_ARG(0);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_charge(37);
    uint32_t at = header + 0x3C;
    g_write32(HEADER, header);
    g_write32(PART_6C, at);
    at += g_read16(header + 2) * 12u;
    g_write32(PART_68, at);
    at += g_read16(header + 4) * 8u;
    g_write32(PART_64, at);
    at += g_read16(header + 6) * 4u;
    g_write32(PART_60, at);
    uint32_t next = at + g_read16(header + 8) * 6u;
    g_write32(PART_5C, next);
    uint32_t lo = g_read16(header + 0x1C);
    uint32_t hi = g_read16(header + 0x1E);
    g_write32(PART_58, next + (hi - lo) * 14u);
    round_up_to_4(PART_58, 0x8005AED0u);

    g_charge(19);
    header = g_read32(HEADER);
    at = g_read32(PART_58) + g_read16(header + 0xE) * 16u;
    g_write32(PART_54, at);
    uint32_t e = g_read16(header + 0xE);
    uint32_t a = g_read16(header + 0xA);
    g_write32(PART_50, at + e * a * 2u);
    round_up_to_4(PART_50, 0x8005AF0Cu);

    g_charge(23);
    header = g_read32(HEADER);
    at = g_read32(PART_50);
    lo = g_read16(header + 0x1C);
    hi = g_read16(header + 0x1E);
    e = g_read16(header + 0xE);
    at += e * (hi - lo) * 4u;
    g_write32(PART_4C, at);
    g_write32(PART_48, at + g_read32(header + 0x14) * 14u);
    round_up_to_4(PART_48, 0x8005AF50u);

    g_charge(17);
    header = g_read32(HEADER);
    at = g_read32(PART_48) + g_read16(header + 0x18) * 12u;
    g_write32(PART_44, at);
    g_write32(PART_40, at + g_read16(header + 0x28) * 0x26u);
    round_up_to_4(PART_40, 0x8005AF84u);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8005E7E8: takes an index (r3; its low byte is used). Stores the index at 805D8738 and,
// for k = 0..12, word `index` of table k (at 804205C8 + 0x190 k) at 805D8770 - 4k: all
// thirteen words are read first, then written. So the tables hold up to 100 sets of the
// part pointers 8005AE58 computes; which blocks they are is not known.
// Time: 66, one block.
void Block805D8740_Select_8005E7E8(void) {
    uint32_t index = G_ARG(0) & 0xFF;
    uint32_t words[13];
    for (unsigned k = 0; k < 13; k++) words[k] = g_read32(TABLES + 0x190 * k + index * 4);
    g_charge(66);
    g_write32(PART_INDEX, index);
    for (unsigned k = 0; k < 13; k++) g_write32(HEADER - 4 * k, words[k]);
    G_RETURN(words[12]);  // r3 as the original leaves it
}

// 8005AD1C: takes two indices (r3, r4) and stores GetWord803E7C70 (the word at
// 803E7C70) at +4 of entry r4 of the pointer table that is entry r3 of the table at
// 804DD728. The entry's address is read before the call. Index scaling wraps at 32 bits.
// Time: 11 before the call, 7 after it.
// Frame 0x10 bytes: the back chain, the return address, r31 saved at +0xC; r31 = the
// entry during the call.
void Table804DD728_SetField4_8005AD1C(void) {
    uint32_t i4 = G_ARG(0) << 2, j4 = G_ARG(1) << 2;
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_charge(11);
    uint32_t inner = g_read32(TABLE_804DD728 + i4);
    uint32_t entry = g_read32(inner + j4);
    g_set_gpr(31, entry);
    g_set_gpr(1, sp - 0x10);
    // Registers as the original leaves them at the call (the callee reads none of them).
    g_set_gpr(3, inner);
    g_set_gpr(5, 0x804E0000);
    g_set_gpr(6, i4);
    g_call(GET_WORD_803E7C70);
    g_charge(7);
    g_write32(entry + 4, g_gpr(3));
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
}
