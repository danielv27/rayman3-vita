// Small functions of 8000F000-8008F000 that read a field or a global, search a string, or
// forward to a native function, with no common subject. Each would belong
// next to its neighbours: 8000FA14 with global_state_r4a.c (the function it calls),
// 800339B8 with list_table_search_r2a.c and module_8009_r4c.c, the plain field reads with
// field_reads_8002.c.
//
// Time: each path's blocks as the generated code charges them; for the two that call a
// function, the block with the call is charged before it and the callee passes its own
// time. Callers named are all the direct calls in the binary. The two that call build
// the original's stack frame (docs/NATIVE.md, "The stack frame"): 0x10 bytes, the back
// chain and the return address, no saved register, r1 at the frame during the calls.
#include "guest/guest.h"
#include "native.h"

enum {
    BIG_STRUCT_BYTE0_IS_2_6_8 = 0x80035908,  // () -> 1 if the byte at 803E7C0C is 2, 6 or 8
    SORTED_LIST16_LOOKUP = 0x80033968,       // (head, key) -> value, -1 in its low half if none
    TABLE_80434854_FIELD_A4 = 0x8008E420,    // (i) -> word +0xA4 of record i
    BIG_STRUCT = 0x803E7C0C,
    ID_TABLES = 0x803F2B2C,
    WORD_805D7150 = 0x805D7150,
    BYTE_805D89A0 = 0x805D89A0,
};

// 8000FA14 () -> the result of BigStructByte0_Is2Or6Or8_80035908, its low byte only.
// Caller: 8000FA8C. Time: 4 before the call, 6 after.
void BigStructByte0_Is2Or6Or8_Byte_8000FA14(void) {
    g_charge(4);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_call(BIG_STRUCT_BYTE0_IS_2_6_8);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) & 0xFF);
}

// 80026FD0 (s, c) -> the address of the first byte of the string s equal to c, or 0 when
// the string's terminating zero comes first. Bytes are compared as signed (c sign-extended
// from its low byte, so 0x80-0xFF match whichever way they were passed). Unlike strchr, a
// c of 0 finds nothing: the result is then 0. Time: 2, then 7 for each byte passed over;
// at the last byte looked at, 3, then a match 3 + 2 and the end of the string 2 + 2 (a
// match at index k: 10 + 7k; none in a string of length k: 9 + 7k). 37 callers.
void String_FindChar_80026FD0(void) {
    uint32_t p = G_ARG(0);
    int8_t c = (int8_t)G_ARG(1);
    unsigned charge = 2;
    for (;;) {
        int8_t b = (int8_t)g_read8(p);
        charge += 3;
        if (b == 0) {
            g_charge(charge + 2 + 2);
            G_RETURN(0);
            return;
        }
        charge += 3;
        if (b == c) {
            g_charge(charge + 2);
            G_RETURN(p);
            return;
        }
        charge += 1;
        p++;
    }
}

// 80031FE0 () -> 803E7C0D, the address one byte into the structure at 803E7C0C (whose
// first byte 80035908 tests). Time: 4. 30 callers.
void Address803E7C0D_80031FE0(void) {
    g_charge(4);
    G_RETURN(BIG_STRUCT + 1);
}

// 800339B8 (head, key) -> SortedList16_Lookup(head, key); when its low half is -1
// (nothing found), 0; otherwise Table80434854_FieldA4 of the whole value, returned as it
// comes. Caller: 800550C0. Time: 4 before the lookup; then 4 before the second call and
// 6 after, or 9 when nothing was found.
void SortedList16_LookupFieldA4_800339B8(void) {
    g_charge(4);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_call(SORTED_LIST16_LOOKUP);
    if ((int16_t)g_gpr(3) == -1) {
        g_charge(9);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(4);
    g_call(TABLE_80434854_FIELD_A4);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 80041FC0 (p) -> the word at p + 0x78. Time: 2. Callers: 80055CD4, 80055D50, 80055FD0,
// 80056B30, 80056BB4.
void ReadField78_80041FC0(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x78));
}

// 800466A0 (id) -> a word looked up by id (signed). -1: 0. Below 20000: from a table
// chosen by the byte at 803E7C0C + 0x1B3A (803E9746): the word at 803F2B2C + 0xC is the
// address of 8-byte entries, and the first word of entry number byte is the address of
// the words looked up, id * 4 in. 20000 and up: the word at 803F2B2C + 0x10 points to a
// word holding the address of the second table, entry id - 20000. Ids and addresses wrap
// at 32 bits as in the original. What the ids name is not known (130 callers, most in
// 80060000-80069000). Time: -1, 4; below 20000, 15; else 13.
void LookupById_800466A0(void) {
    int32_t id = (int32_t)G_ARG(0);
    if (id == -1) {
        g_charge(4);
        G_RETURN(0);
        return;
    }
    uint32_t offset = (uint32_t)id << 2;
    if (id < 20000) {
        uint32_t which = g_read8(BIG_STRUCT + 0x1B3A);
        uint32_t entries = g_read32(ID_TABLES + 0xC);
        uint32_t table = g_read32(entries + (which << 3));
        g_charge(15);
        G_RETURN(g_read32(table + offset));
        return;
    }
    uint32_t table = g_read32(g_read32(ID_TABLES + 0x10));
    g_charge(13);
    G_RETURN(g_read32(table + offset - 20000 * 4));
}

// 8005F054 () -> the word at 805D7150. What it holds is not known. Time: 2. 18 callers.
void Word805D7150_8005F054(void) {
    g_charge(2);
    G_RETURN(g_read32(WORD_805D7150));
}

// 8006D440 () -> the byte at 805D89A0. What it holds is not known. Time: 2. Callers:
// 8006CFB4, 8006D180, 8006D2A8, 8006D3A0, 8006D40C.
void Byte805D89A0_8006D440(void) {
    g_charge(2);
    G_RETURN(g_read8(BYTE_805D89A0));
}

// 8007563C (p) -> the word at +4 of the structure whose address is the word at p + 4.
// Time: 3. 14 callers.
void ReadField4Field4_8007563C(void) {
    g_charge(3);
    G_RETURN(g_read32(g_read32(G_ARG(0) + 4) + 4));
}

// 8008E564 (p) -> the word at p + 0xC. Time: 2. Callers: 8003586C, 8009557C, 80095604,
// 80095E58, 80112F64.
void ReadFieldC_8008E564(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0xC));
}

// 8008E860 (p) -> the word at p + 4. Time: 2. 12 callers.
void ReadField4_8008E860(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 4));
}
