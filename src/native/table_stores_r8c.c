// Functions of 8005F5A0-80085634 that store: a byte and a halfword setter, stores into
// three tables of fixed-size entries (8042CE78, 80427B98, 8042F620), and three that
// call a native function for each word they store. What the tables hold is not known;
// only the entry sizes and offsets are.
//
// Time: each block as the generated code charges it (tools/blocks.py); the block with
// a `bl` is charged before the call, and the callee passes its own time. The three
// that call build the original's stack frame (docs/NATIVE.md, "The stack frame").
// Callers named are the functions holding every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Four of these leave a scratch value in r3 (a table address, a word just copied). They
// are declared INT and leave r3 exactly as the original does on every path, so that
// nothing rests on what their callers read.
#include "guest/guest.h"
#include "native.h"

enum {
    SUM_ENTRY_WORDS_8005F51C = 0x8005F51C,        // () -> sums the second words of entries 1-9
    STORE_RECORD_SLOT_WORD_8006EC4C = 0x8006EC4C,  // (value, record, slot); leaves r3
    FIELD_ADDRESS_34_8002CB28 = 0x8002CB28,       // (p) -> p + 0x34
    PAIRS_8042CE78 = 0x8042CE78,    // ten 8-byte entries of two words
    RECORDS_80427B98 = 0x80427B98,  // entries of 0x250 bytes
    TABLE_8042F620 = 0x8042F620,    // entries of 0xFC bytes, and a list header at +0x12E0
    BYTE_805D8951 = 0x805D8951,     // a byte (r13 - 0x662F)
    WORD_805D8888 = 0x805D8888,     // a word (r13 - 0x66F8): zero or not is all that is read
    WORD_805D8800 = 0x805D8800,     // a word (r13 - 0x6780): the same
    INDEX_805D8904 = 0x805D8904,    // a word (r13 - 0x667C): an entry number of 80427B98
    WORD_805D7168 = 0x805D7168,     // a word (r13 - 0x7E18): set to 1
};

// stwu r1, -size(r1) and the return address at sp + 4, as the prologue writes them;
// r1 = the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }

// lwz rN from its slot, as the epilogue does.
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// 8005F5A0 (i, value) -> what SumEntryWords_8005F51C returns: for i below 10
// (unsigned), value becomes the second word of entry i of the table at 8042CE78; then,
// whatever i is, the sums are made again by that function (which takes no argument; it
// is called with r3 = the entry's address and r5 = 80430000 after a store, as the
// original leaves them, and r3 = i otherwise). Entry 0's second word is the sum, so a
// store there is overwritten by the call. Time: 11 before the call after a store, 6
// without one; 5 after. Callers: 8005F5DC, 8005F724 (twice), 8005F7D0 (twice), 80061CA8
// (four times). Frame 0x10: back chain, return address.
void SetEntryWord4AndSum_8005F5A0(void) {
    uint32_t i = G_ARG(0), value = G_ARG(1);
    uint32_t sp = enter_frame(0x10);
    if (i < 10) {
        g_charge(11);
        uint32_t entry = PAIRS_8042CE78 + (i << 3);
        g_write32(entry + 4, value);
        g_set_gpr(5, 0x80430000u);
        g_set_gpr(3, entry);
    } else {
        g_charge(6);
    }
    g_call(SUM_ENTRY_WORDS_8005F51C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8005F650 (i, value): for i below 10 (unsigned), value becomes the first word of
// entry i of the table at 8042CE78; r3 is left holding the table's address. For any
// other i nothing is done and r3 is left as it came. Time: 7 for a store, 2 otherwise.
// Callers: 8005F7D0 (twice), 80061CA8 (four times), 8011CAF4 (a jump at its end).
void SetEntryWord0_8005F650(void) {
    uint32_t i = G_ARG(0), value = G_ARG(1);
    if (i >= 10) {
        g_charge(2);
        return;
    }
    g_charge(7);
    g_write32(PAIRS_8042CE78 + (i << 3), value);
    G_RETURN(PAIRS_8042CE78);
}

// 8005F8F0 (value): the low byte of value goes to 805D8951. r3 is left as it came.
// Caller: 8011CB0C (a jump at its end).
void SetByte805D8951_8005F8F0(void) {
    g_charge(2);
    g_write8(BYTE_805D8951, (uint8_t)G_ARG(0));
}

// 80061240 (i): in entry i of the table of 0x250-byte entries at 80427B98, the ten
// bytes at +0x22E to +0x237 are cleared, in rising order. Then, when the word at
// 805D8888 (read before the clearing) is zero, the byte at +0x231 of the entry whose
// number is the word at 805D8904 is set to 1; and when the word at 805D8800 is zero,
// the byte at +0x22F of that entry (805D8904 read again) is set to 1. Last, the word at
// 805D7168 is set to 1. Whether entry i and the entry of 805D8904 are the same one is
// not known. r3 is left as the original leaves it: the address of the entry of 805D8904
// when either byte was set, else 0. Time: 26, plus 7 for the first byte and 9 for the
// second. Callers: 800612D0, 8006135C, 8006176C, 8006183C, 80061A3C.
void ClearRecordBytes22E_80061240(void) {
    uint32_t i = G_ARG(0);
    uint32_t first_gate = g_read32(WORD_805D8888);
    uint32_t entry = RECORDS_80427B98 + i * 0x250;
    uint32_t result = 0;
    unsigned charge = 26;
    for (uint32_t k = 0; k < 10; k++)
        g_write8(entry + 0x22E + k, 0);
    if (first_gate == 0) {
        charge += 7;
        result = RECORDS_80427B98 + g_read32(INDEX_805D8904) * 0x250;
        g_write8(result + 0x231, 1);
    }
    if (g_read32(WORD_805D8800) == 0) {
        charge += 9;
        result = RECORDS_80427B98 + g_read32(INDEX_805D8904) * 0x250;
        g_write8(result + 0x22F, 1);
    }
    g_write32(WORD_805D7168, 1);
    g_charge(charge);
    G_RETURN(result);
}

// 8006EC88 (value, record): StoreRecordSlotWord_8006EC4C (value, record, slot) for the
// slots 0, 1 and 2, in that order: value goes into each of the record's three slots.
// r3, r4 and r5 are set before every call, as the original sets them. r3 is left
// holding value (the callee leaves r3 alone), so nothing is returned. Time: 17 before
// the first call, 8 before each of the others, 12 after the last. Callers: 8006ECEC,
// 8006ED18.
// Frame 0x20: back chain, return address, r31 at +0x1C, r30 +0x18, r29 +0x14 (r31 =
// slot, r30 = record, r29 = value during the calls; one call site in a loop, named).
void StoreRecordSlotWords_8006EC88(void) {
    uint32_t value = G_ARG(0), record = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, record);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, value);
    g_charge(13);
    for (uint32_t slot = 0; slot < 3; slot++) {
        g_charge(4);
        g_set_gpr(31, slot);
        g_set_gpr(3, value);
        g_set_gpr(4, record);
        g_set_gpr(5, slot);
        g_call_from(STORE_RECORD_SLOT_WORD_8006EC4C, 0x8006ECBC);
        g_charge(4);
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 800711D4 (): walks the list whose count is the word at 8042F620 + 0x12E0 and whose
// 0x34-byte entries start at the address in the word at + 0x12E4: in every entry whose
// byte at +0x30 is 1, the word at +0x28 is cleared. The count and the start are read
// again on every pass, as in the original. Then the byte at 8042F620 + 0x12F8 is
// cleared. r3 is left holding 8042F620. The same fields (+0x28, +0x30) are those of
// Word28IsMinus1_80071424 and ClearByte30SetWord28Minus2_80073D64. Time: 14, plus 10
// for each entry and 1 more for each one cleared. Callers: 80053A84, 8007122C.
void ClearWord28WhereByte30IsOne_800711D4(void) {
    unsigned charge = 6;
    uint32_t offset = 0;
    for (uint32_t k = 0;; k++, offset += 0x34) {
        charge += 3;
        if (k >= g_read32(TABLE_8042F620 + 0x12E0))
            break;
        charge += 7;
        uint32_t entry = g_read32(TABLE_8042F620 + 0x12E4) + offset;
        if (g_read8(entry + 0x30) == 1) {
            charge += 1;
            g_write32(entry + 0x28, 0);
        }
    }
    g_write8(TABLE_8042F620 + 0x12F8, 0);
    g_charge(charge + 5);
    G_RETURN(TABLE_8042F620);
}

// 80073D64 (p): for p not null, the byte at p + 0x30 is cleared and the word at
// p + 0x28 set to -2, in that order. r3 is left as it came. Next to
// SetFlag30AndMinus2_80073D48, which sets the byte instead. Time: 2 for null, 7
// otherwise. Caller: 8011EE18.
void ClearByte30SetWord28Minus2_80073D64(void) {
    uint32_t p = G_ARG(0);
    if (p == 0) {
        g_charge(2);
        return;
    }
    g_charge(7);
    g_write8(p + 0x30, 0);
    g_write32(p + 0x28, 0xFFFFFFFEu);
}

// 80074960 (i, out): copies the three words at +0x2D8 of entry i of the table of
// 0xFC-byte entries at 8042F620 to out; i is the low byte of r3. The first two words
// are read before either is written and the third after, as in the original. Three
// floats, by GetEntryFloat2EC_80074A54 (float_fields_r8c.c) reading a float just after
// them: a guess. r3 is left holding the first word, as the original leaves it.
// Time: 14. Callers: 80107158, 8010B640 (a jump at its end).
void GetEntryWords2D8_80074960(void) {
    uint32_t entry = TABLE_8042F620 + (G_ARG(0) & 0xFF) * 0xFC, out = G_ARG(1);
    g_charge(14);
    uint32_t first = g_read32(entry + 0x2D8);
    uint32_t second = g_read32(entry + 0x2DC);
    g_write32(out, first);
    g_write32(out + 4, second);
    g_write32(out + 8, g_read32(entry + 0x2E0));
    G_RETURN(first);
}

// 8007DFA4 (dst, src): copies the three words at src + 0x34 to dst + 0x1A0. The address
// comes from FieldAddress34 (src), called anew before each word, as in the original;
// each word is read after its call and stored before the next. Returns what the third
// call returns (src + 0x34). Time: 9 before the first call, 4 before the second and the
// third, 9 after. Callers: 8007DA4C, 8007E9D8 (three times).
// Frame 0x10: back chain, return address, r31 at +0xC and r30 at +8 (r31 = src, r30 =
// dst during the calls); the three calls name their sites.
void CopyField34To1A0_8007DFA4(void) {
    static const uint32_t sites[3] = {0x8007DFC4, 0x8007DFD4, 0x8007DFE4};
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, src);
    save_reg(30, frame + 8);
    g_set_gpr(30, dst);
    g_charge(9);
    for (uint32_t k = 0; k < 3; k++) {
        g_set_gpr(3, src);
        g_call_from(FIELD_ADDRESS_34_8002CB28, sites[k]);
        g_charge(k < 2 ? 4 : 9);
        g_write32(dst + 0x1A0 + 4 * k, g_read32(g_gpr(3) + 4 * k));
    }
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80085634 (p): the halfword at p + 0x2E is set to 99. r3 is left as it came. What
// Half2EIsNot99_80085664 tests (small_reads_r8c.c). 26 direct call sites, in
// 8008053C-8008AC1C (the first 800808E4).
void SetHalf2ETo99_80085634(void) {
    g_charge(3);
    g_write16(G_ARG(0) + 0x2E, 0x63);
}
