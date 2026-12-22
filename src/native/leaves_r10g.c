// Functions of 80123C90-8013C7E0 that call nothing but native functions or nothing at
// all: a word at +0xF8 set and read, three getters of words of a record at 80518664, a
// copy of four words with a counter, the set-up of a table of 100 0x54-byte records
// (Transform_Init_80075648 on each), the fill of two 0x1000-byte tables, and a search
// for the first free of 16 slots. What the records and tables are is not known unless a
// comment says so. Callers named are all the direct callers (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

enum {
    TRANSFORM_INIT_80075648 = 0x80075648,  // (p): sets up one 0x54-byte record
    RECORD_80518664 = 0x80518664,
    TABLE54_8050F990 = 0x8050F990,         // 100 records of 0x54 bytes
    TABLE54_COUNT_805D9388 = 0x805D9388,   // .sbss, r13-relative
    TABLE54_CURRENT_805D938C = 0x805D938C,
    FILL_A_8050A040 = 0x8050A040,          // 0x1000 bytes, each word set to C0DE0005
    FILL_B_8050C040 = 0x8050C040,          // 0x1000 bytes, each word set to 0
    SLOTS_8050D040 = 0x8050D040,           // 16 words; 0 = free (a guess from the search)
};

// 80123C90 (p, value): the word at p + 0xF8 = value. r3 is left as it came. Callers:
// 8011F8E4, 8011FC80, 801206B8. Time: 2.
void SetWordF8_80123C90(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 0xF8, G_ARG(1));
}

// 80123C98 (p) -> the word at p + 0xF8. Caller: 80120664. Time: 2.
void GetWordF8_80123C98(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0xF8));
}

// 8013958C () -> the word at 80518678 (+0x14 of the record at 80518664). Caller:
// 8013ED58. Time: 4.
void Record80518664_Word14_8013958C(void) {
    g_charge(4);
    G_RETURN(g_read32(RECORD_80518664 + 0x14));
}

// 8013959C () -> the word at 8051867C (+0x18 of the record at 80518664). Caller:
// 8013ED50. Time: 4.
void Record80518664_Word18_8013959C(void) {
    g_charge(4);
    G_RETURN(g_read32(RECORD_80518664 + 0x18));
}

// 801395AC () -> the word at 80518680 (+0x1C of the record at 80518664). Caller:
// 8013ED48. Time: 4.
void Record80518664_Word1C_801395AC(void) {
    g_charge(4);
    G_RETURN(g_read32(RECORD_80518664 + 0x1C));
}

// 80139CB8 (p, src): the four words at src are copied to p + 0x14 .. p + 0x20, read two
// at a time and written two at a time (words 0 and 1 read, then written; then 2 and 3),
// and the word at p + 0x5C is counted up by one. r3 is left as it came. Callers:
// 80060108, 8009274C, 8011FE70. Time: 12.
void CopyFourWordsCount5C_80139CB8(void) {
    uint32_t p = G_ARG(0), src = G_ARG(1);
    g_charge(12);
    uint32_t w0 = g_read32(src), w1 = g_read32(src + 4);
    g_write32(p + 0x14, w0);
    g_write32(p + 0x18, w1);
    uint32_t w2 = g_read32(src + 8), w3 = g_read32(src + 0xC);
    g_write32(p + 0x1C, w2);
    g_write32(p + 0x20, w3);
    g_write32(p + 0x5C, g_read32(p + 0x5C) + 1);
}

// 8013A940 () -> 8050F990: the count at 805D9388 = 0; Transform_Init_80075648 on each of
// the 100 0x54-byte records from 8050F990 (r3 = the record, the other registers as the
// previous call leaves them); then with n the count (read again: 0 unless a call
// changed it), the count = n + 1 and the word at 805D938C = 8050F990 + n * 0x54 (the
// first record taken, it seems; a guess). The original leaves r3 at 8050F990. Caller:
// 8013ED28. Time: 11; 7 for each record (3 for the test, 2 before the call, 2 after);
// 3 for the last test; 17. Frame (since round 12, the original's): 0x10 bytes, the back
// chain, the return address at the caller's sp + 4, r31 at +0xC and r30 at +8 holding
// the record and its number during each call, both put back at the end.
void Table54Init_8013A940(void) {
    uint32_t sp = g_gpr(1), frame = sp - 0x10;
    uint32_t saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_charge(11);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 0xC, saved31);
    g_write32(frame + 8, saved30);
    g_set_gpr(1, frame);
    g_write32(TABLE54_COUNT_805D9388, 0);
    uint32_t record = TABLE54_8050F990;
    for (int i = 0; i < 100; i++) {
        g_charge(5);
        g_set_gpr(31, record);
        g_set_gpr(30, (uint32_t)i);
        g_set_gpr(3, record);
        g_call(TRANSFORM_INIT_80075648);
        g_charge(2);
        record += 0x54;
    }
    g_charge(3 + 17);
    uint32_t n = g_read32(TABLE54_COUNT_805D9388);
    g_write32(TABLE54_COUNT_805D9388, n + 1);
    g_write32(TABLE54_CURRENT_805D938C, TABLE54_8050F990 + n * 0x54);
    G_RETURN(TABLE54_8050F990);
    g_set_gpr(31, g_read32(frame + 0xC));
    g_set_gpr(30, g_read32(frame + 8));
    g_set_gpr(1, sp);
}

// 8013B688 () -> C0DE0005: each word of the 0x1000 bytes at 8050A040 = C0DE0005 and each
// word of the 0x1000 bytes at 8050C040 = 0, written in turns (a word of the first, the
// word at the same offset of the second, ...), 16 words of each a pass, 64 passes. The
// original leaves r3 at C0DE0005. Caller: 8013B384. Time: 9; 36 for each pass (the
// generated loop's charge); 1.
void FillTablesC0DE0005_8013B688(void) {
    g_charge(9);
    uint32_t a = FILL_A_8050A040, b = FILL_B_8050C040;
    for (int pass = 0; pass < 64; pass++) {
        g_charge(36);
        for (uint32_t off = 0; off < 0x40; off += 4) {
            g_write32(a + off, 0xC0DE0005u);
            g_write32(b + off, 0);
        }
        a += 0x40;
        b += 0x40;
    }
    g_charge(1);
    G_RETURN(0xC0DE0005u);
}

// 8013C794 (out) -> 1 or 0: the first of the 16 words at 8050D040 that is 0: its index
// goes to the halfword at out and the result is 1; when none is, the halfword at out =
// FFFF and the result is 0. Caller: 8013C9CC. Time: 4; then for each word looked at, 3
// for the test of the index and 3 for the word; 3 when it is 0, else 2; 3 for the last
// test and 4 when none is 0 (13 + 8 i for the index i, 139 for none).
void FindFreeSlot_8013C794(void) {
    uint32_t out = G_ARG(0);
    g_charge(4);
    for (uint32_t i = 0; i < 16; i++) {
        g_charge(6);
        if (g_read32(SLOTS_8050D040 + i * 4) == 0) {
            g_charge(3);
            g_write16(out, (uint16_t)i);
            G_RETURN(1);
            return;
        }
        g_charge(2);
    }
    g_charge(3 + 4);
    g_write16(out, 0xFFFF);
    G_RETURN(0);
}
