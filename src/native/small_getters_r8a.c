// Fourteen leaf readers of 8002C408-80044FA4 (none calls another function, none has more
// than one path): fields read through a pointer, entries of tables reached through a
// record, two constants and a test of a global word. Which structures they serve is
// not known; only the offsets are.
//
// Time: one amount each, as the generated code charges the single block
// (tools/blocks.py; a multiply by a constant counts 3). Callers named are every direct
// `bl` site in the binary (tools/blocks.py --callers); calls through a pointer are not
// found that way.
#include "guest/guest.h"
#include "native.h"

enum {
    COUNT_805D84D0 = 0x805D84D0,    // a word (small data, r13 - 0x6AB0): the number of
                                    // entries in use of the table at 803DBF7C
                                    // (table_803dbf7c_r8a.c)
    WORD_805D84F4 = 0x805D84F4,     // a word (small data, r13 - 0x6A8C)
    ADDRESS_803DCC50 = 0x803DCC50,  // what is there is not known
    TABLE_80240078 = 0x80240078,    // words 0x50 apart (the first word of 0x50-byte
                                    // records from 80240078, or a field of records that
                                    // start earlier: not known)
};

// 8002C408 (p, i, j) -> the word at +4 of the 12-byte entry j of row i: rows are the
// words at (the word at p + 0x10) + 4 * i, a row's first word points to its entries.
// i and j are signed halfwords. Caller: 800447D0. Time: 12.
void RowEntryWord4_8002C408(void) {
    uint32_t p = G_ARG(0);
    int32_t i = (int16_t)G_ARG(1), j = (int16_t)G_ARG(2);
    g_charge(12);
    uint32_t rows = g_read32(p + 0x10);
    uint32_t row = g_read32(rows + ((uint32_t)i << 2));
    uint32_t entries = g_read32(row);
    G_RETURN(g_read32(entries + (uint32_t)j * 0xC + 4));
}

// 8002C430 (p, i) -> the signed halfword at +4 of row i (rows as in 8002C408); i is a
// signed halfword. Caller: 800447B4. Time: 6.
void RowHalf4_8002C430(void) {
    uint32_t p = G_ARG(0);
    int32_t i = (int16_t)G_ARG(1);
    g_charge(6);
    uint32_t rows = g_read32(p + 0x10);
    uint32_t row = g_read32(rows + ((uint32_t)i << 2));
    G_RETURN((int32_t)(int16_t)g_read16(row + 4));
}

// 8002CB40 () -> the word at 805D84D0. Callers: 800895E8, 80089874, 800898E4, 80089944.
// Time: 2.
void GetCount805D84D0_8002CB40(void) {
    g_charge(2);
    G_RETURN(g_read32(COUNT_805D84D0));
}

// 8002D928 (p, i) -> the signed halfword i of the array the word at p + 0xC points to;
// i is a signed halfword. Caller: 80044750. Time: 5.
void HalfArray0C_Get_8002D928(void) {
    uint32_t p = G_ARG(0);
    int32_t i = (int16_t)G_ARG(1);
    g_charge(5);
    uint32_t array = g_read32(p + 0xC);
    G_RETURN((int32_t)(int16_t)g_read16(array + ((uint32_t)i << 1)));
}

// 8002D9D4 (p) -> the signed halfword at p. Caller: 80034FEC. Time: 2.
void GetHalf0_8002D9D4(void) {
    g_charge(2);
    G_RETURN((int32_t)(int16_t)g_read16(G_ARG(0)));
}

// 8002D9DC (p) -> the signed halfword at p + 2. Caller: 80044738. Time: 2.
void GetHalf2_8002D9DC(void) {
    g_charge(2);
    G_RETURN((int32_t)(int16_t)g_read16(G_ARG(0) + 2));
}

// 800306D4 () -> the address 803DCC50. Callers: 800EC15C, 801116DC, 8013B970, 80151C64,
// 80151C9C, 80151CE0, 80151D24, 80195574, 80195644. Time: 3.
void Address803DCC50_800306D4(void) {
    g_charge(3);
    G_RETURN(ADDRESS_803DCC50);
}

// 80030C20 (i) -> the word at 80240078 + 0x50 * i. Callers: 8008C280, 8008C290,
// 8008C2D8, 8008C464, 800EC1B0, 801526DC. Time: 7.
void Table80240078_Word_80030C20(void) {
    uint32_t i = G_ARG(0);
    g_charge(7);
    G_RETURN(g_read32(TABLE_80240078 + i * 0x50));
}

// 80032C30 () -> 1 when the word at 805D84F4 is 0, else 0. Callers: 800561B8, 80056230,
// 800566E4, 8005843C, 80059C40, 80059CB8, 80059D8C, 8005A8E8, 8005F114, 8005F130.
// Time: 4.
void Word805D84F4IsZero_80032C30(void) {
    g_charge(4);
    G_RETURN(g_read32(WORD_805D84F4) == 0 ? 1 : 0);
}

// 8003609C (p) -> the word at p + 0x38. Callers: 800317C0, 800317D0. Time: 2.
void GetWord38_8003609C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x38));
}

// 800360CC (p, mask) -> the byte at p + 0x4F and the low byte of mask, anded.
// Callers: 800EE09C, 800EE2C8. Time: 4.
void Byte4FAnd_800360CC(void) {
    uint32_t p = G_ARG(0), mask = G_ARG(1);
    g_charge(4);
    G_RETURN(g_read8(p + 0x4F) & mask & 0xFF);
}

// 80041FA8 () -> 0x8C. That is the size of the records 80033398 walks (searches_r8a.c);
// whether this is that size is a guess. Callers: 800420C4, 800420E0. Time: 2.
void Return8C_80041FA8(void) {
    g_charge(2);
    G_RETURN(0x8C);
}

// 80041FF0 (p) -> the byte at p + 0x8B. Caller: 801059A8. Time: 2.
void GetByte8B_80041FF0(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x8B));
}

// 80044FA4 (p) -> the halfword at p + 0xC, unsigned. 13 direct callers, the first
// 800446A8. Time: 2.
void GetHalf0C_80044FA4(void) {
    g_charge(2);
    G_RETURN(g_read16(G_ARG(0) + 0xC));
}
