// Small functions with no call and no float register: setters of one or two fields or
// globals, getters, a table write that returns 1, a fill of eight words, a list append
// guarded by a flag bit and a 16-byte copy out of a table of tables. What the globals,
// records and fields are is not known unless a comment says so; the names say what is
// read and written.
//
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
// Time: each block as the generated code charges it (`mulli` counts 3).
#include "guest/guest.h"
#include "native.h"

enum {
    WORD_805D7150 = 0x805D7150,     // .sbss, r13 - 0x7E30
    FLAGS_802593D8 = 0x802593D8,    // words (.bss), indexed by a signed halfword
    TABLE_8042F620 = 0x8042F620,    // records of 0xFC bytes (.bss)
    TABLES_80431860 = 0x80431860,   // words: the address of table i (as range_tables_r5a.c)
    WORD_805D7428 = 0x805D7428,     // .sbss, r13 - 0x7B58
    WORD_805D8A68 = 0x805D8A68,     // .sbss, r13 - 0x6518
    WORD_805D8A6C = 0x805D8A6C,     // .sbss, r13 - 0x6514
    LIST_COUNT_805D8AB0 = 0x805D8AB0,  // a signed halfword (.sbss, r13 - 0x64D0)
    LIST_80436B34 = 0x80436B34,     // up to 32 words (.bss): record addresses
    BYTE_805D85B4 = 0x805D85B4,     // .sbss, r13 - 0x69CC
    BUS_CLOCK_800000F8 = 0x800000F8,  // the OS globals' bus clock (public GameCube docs)
    WORD_805D74D0 = 0x805D74D0,     // .sbss, r13 - 0x7AB0 (read back by 8009F460)
    WORD_805D9098 = 0x805D9098,     // .sbss, r13 - 0x5EE8
    WORD_805D90A0 = 0x805D90A0,     // .sbss, r13 - 0x5EE0
    PAIR_805D76A0 = 0x805D76A0,     // two words (.sdata, as key_table_r2c.c)
};

// 8003CE1C (p, value): the word at p + 4 = value. r3 is left as it came. Caller:
// 800370E4 (in 80037078). Time: 2.
void SetWord4_8003CE1C(void) {
    g_charge(2);
    g_write32(G_ARG(0) + 4, G_ARG(1));
}

// 80040618 (p): the word at p + 0x10 = 0. r3 is left as it came. Callers: 800406C0 (in
// 800406AC), 80040748 (in 80040734). Time: 3.
void ClearWord10_80040618(void) {
    g_charge(3);
    g_write32(G_ARG(0) + 0x10, 0);
}

// 8004B034 (p) -> the byte at p + 4 (zero-extended). Caller: 8004AF30 (in 8004AE8C).
// Time: 2.
void GetByte4_8004B034(void) {
    uint32_t p = G_ARG(0);
    g_charge(2);
    G_RETURN(g_read8(p + 4));
}

// 8005F05C (value): the word at 805D7150 = value. Callers: 8003C218, 8003C224 (in
// 8003C160), 8005EFF0, 8005EFFC, 8005F014, 8005F020 (in 8005EDD4). Time: 2.
void SetWord805D7150_8005F05C(void) {
    g_charge(2);
    g_write32(WORD_805D7150, G_ARG(0));
}

// 8006F4CC (i) -> 1: the word at 802593D8 + 4 * i (i the signed low halfword of r3) = 1.
// Caller: 8006FDEC (in 8006FDD8), which tests the result for 1. Time: 8.
void SetFlag802593D8_8006F4CC(void) {
    int32_t i = (int16_t)G_ARG(0);
    g_charge(8);
    g_write32(FLAGS_802593D8 + ((uint32_t)i << 2), 1);
    G_RETURN(1);
}

// 8006F4EC (unused, out) -> 1: fills eight words of out, in this order: +0 and +4 with
// 0x48, +0xC and +0x10 with 0x3B, +0x1C and +0x18 with 0x96, +0x24 and +0x20 with 0xFF.
// r3 is not read. Caller: 8006FE68 (in 8006FDD8). Three pairs of 8-bit values, perhaps
// colours or limits, is a guess. Time: 14.
void FillDefaults_8006F4EC(void) {
    uint32_t out = G_ARG(1);
    g_charge(14);
    g_write32(out + 0x00, 0x48);
    g_write32(out + 0x04, 0x48);
    g_write32(out + 0x0C, 0x3B);
    g_write32(out + 0x10, 0x3B);
    g_write32(out + 0x1C, 0x96);
    g_write32(out + 0x18, 0x96);
    g_write32(out + 0x24, 0xFF);
    g_write32(out + 0x20, 0xFF);
    G_RETURN(1);
}

// 80074AC4 (i) -> the word at 8042F620 + (i & 0xFF) * 0xFC + 0x2F4: that is three
// records past record i of the 0xFC-byte table (0x2F4 = 3 * 0xFC), its first word; the
// same field object_transforms_r4c.c calls +0x2F4 of record i. Callers: 8010741C (in
// 80107404), 8010B6D8. Time: 9.
void Record252_GetWord2F4_80074AC4(void) {
    uint32_t i = G_ARG(0) & 0xFF;
    g_charge(9);
    G_RETURN(g_read32(TABLE_8042F620 + i * 0xFC + 0x2F4));
}

// 8008BF80 (table, entry, out) -> r3: copies the four words of entry (low byte, 16
// bytes each) of table number table (low byte) to out, each word read just before it
// is written; the table's address is word table of 80431860. r3 is left the entry's
// address (INT, as the original leaves it; the caller, 8006DE14 in 8006DDEC, does not
// read it). Time: 15.
void CopyTableEntry16_8008BF80(void) {
    uint32_t table = G_ARG(0), entry = G_ARG(1), out = G_ARG(2);
    g_charge(15);
    uint32_t src = g_read32(TABLES_80431860 + ((table << 2) & 0x3FC)) + ((entry << 4) & 0xFF0);
    for (uint32_t k = 0; k < 16; k += 4)
        g_write32(out + k, g_read32(src + k));
    G_RETURN(src);
}

// 8008F5D4 (): the word at 805D7428 = 1. Caller: 8003C1E4 (in 8003C160). Time: 3.
void SetWord805D7428To1_8008F5D4(void) {
    g_charge(3);
    g_write32(WORD_805D7428, 1);
}

// 8009026C (): the words at 805D8A6C and then 805D8A68 = 0. Callers: 8003C1E8 (in
// 8003C160), 80092614 (in 800925C8). Time: 4.
void ClearWords805D8A68_8009026C(void) {
    g_charge(4);
    g_write32(WORD_805D8A6C, 0);
    g_write32(WORD_805D8A68, 0);
}

// 800961DC (p): when bit 0x20 of the word at p + 0x30 is set, nothing. Otherwise bits
// 0x21 are set in that word, and when the signed halfword count at 805D8AB0 is below
// 32, the count is raised by one and p is stored at 80436B34 + 4 * the old count: p is
// put once on a list of up to 32, bit 0x20 marking it as listed (that bit 0x01 is set
// with it is shown by the code; what it means is not known). Bit 0x20 is set even when
// the list is full and p is not put on it. r3 is left p on every path.
// Callers: 80053160 (in 80052F38), 801125E0 (in 80111FBC), 8012E42C, 8012E55C (in
// 8012E300), 8012EF6C (in 8012EF34). Time: 4 when already listed; else 4 + 5 when the
// list is full, 4 + 5 + 7 otherwise.
void ListOnce_800961DC(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    uint32_t flags = g_read32(p + 0x30);
    if ((flags & 0x20) == 0x20)
        return;
    g_charge(5);
    g_write32(p + 0x30, flags | 0x21);
    int32_t count = (int16_t)g_read16(LIST_COUNT_805D8AB0);
    if (count >= 32)  // signed, as the original
        return;
    g_charge(7);
    g_write16(LIST_COUNT_805D8AB0, (uint16_t)(count + 1));
    g_write32(LIST_80436B34 + ((uint32_t)count << 2), p);
}

// 8009D798 (): the byte at 805D85B4 = 1. Caller: 8003C37C (in 8003C160). Time: 3.
void SetByte805D85B4To1_8009D798(void) {
    g_charge(3);
    g_write8(BYTE_805D85B4, 1);
}

// 8009F19C () -> the word at 800000F8 shifted right by 2 (unsigned). By the public
// GameCube documentation 800000F8 holds the bus clock in Hz, and a quarter of it is
// the rate of the time base: this returns the timer's ticks per second. Callers:
// 80034780 (in 80034758), 800347C0 (in 800347B0), 8009F0F8 (in 8009F0B8), 8013EDC4 (in
// 8013EC44). Time: 4.
void TimerClock_8009F19C(void) {
    g_charge(4);
    G_RETURN(g_read32(BUS_CLOCK_800000F8) >> 2);
}

// 8009F458 (value): the word at 805D74D0 = value (8009F460, just after, reads it back).
// Caller: 8009F4AC (in 8009F4A0). Time: 2.
void SetWord805D74D0_8009F458(void) {
    g_charge(2);
    g_write32(WORD_805D74D0, G_ARG(0));
}

// 800D43B4 (): the word at 805D9098 = 0. Caller: 800C809C (in 800C8038). Time: 3.
void ClearWord805D9098_800D43B4(void) {
    g_charge(3);
    g_write32(WORD_805D9098, 0);
}

// 800D49F0 (): the word at 805D90A0 = 0. Caller: 800C8084 (in 800C8038). Time: 3.
void ClearWord805D90A0_800D49F0(void) {
    g_charge(3);
    g_write32(WORD_805D90A0, 0);
}

// 800EB19C (p, i, value): i is kept when it is 0 or 1 (unsigned) and made 0 otherwise
// (done without a branch, through the carry); the word at p + 0x58 = that i, and word
// i of the pair at 805D76A0 = value. r3 is left p. Callers: 800EAB88, 800EAC70 (both in
// 800E9868). Time: 10.
void SetPairEntry805D76A0_800EB19C(void) {
    uint32_t p = G_ARG(0), i = G_ARG(1), value = G_ARG(2);
    g_charge(10);
    uint32_t kept = i < 2 ? i : 0;
    g_write32(p + 0x58, kept);
    g_write32(PAIR_805D76A0 + (kept << 2), value);
}

// 80123C24 (p, value): the byte at p + 8 = the low byte of value. Caller: 8011CF6C (in
// 8011CE04). Time: 2.
void SetByte8_80123C24(void) {
    g_charge(2);
    g_write8(G_ARG(0) + 8, (uint8_t)G_ARG(1));
}
