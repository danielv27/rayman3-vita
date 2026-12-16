// Round 10 batch d: functions of 80065924-80074D40 that call nothing. Three get, set or
// flip one global word, one reads a field, two store words in a record of the table of
// 0xFC-byte records at 8042F620 (cursor_table_fc_r3b.c, float_fields_r8c.c), and one
// clears a list of words and its count. What the globals and records are is not known
// unless a comment says so; the names say what is read and written.
//
// Time: each block as the generated code charges it (tools/blocks.py); a loop moved into
// a helper (loop_XXXXXXXX) is charged per pass as the helper charges it. Callers named
// are every direct `bl` site in the binary (tools/blocks.py --callers). None has a float
// instruction. Every VOID function here leaves r3 as it came.
#include "guest/guest.h"
#include "native.h"

enum {
    WORD_805D72F8 = 0x805D72F8,  // .sdata, r13 - 0x7C88
    COUNT_805D89D0 = 0x805D89D0,  // .sbss, r13 - 0x65B0: a byte, how many words of the list
    BYTE_805D89D8 = 0x805D89D8,   // .sbss, r13 - 0x65A8: a byte flag (8007071C reads it,
                                  // and calls 8007074C when it is set)
    LIST_8042F5F8 = 0x8042F5F8,   // words (made with lis/addi; .bss)
    TABLE_8042F620 = 0x8042F620,  // records of 0xFC bytes (.bss)
};

// 80065924 (value): the word at 805D72F8 = value. 11 direct callers, from 800624FC (in
// 80062308) to 80063538 (in 800634D0). Time: 2.
void SetWord805D72F8_80065924(void) {
    g_charge(2);
    g_write32(WORD_805D72F8, G_ARG(0));
}

// 8006592C () -> the word at 805D72F8. Caller: 80061F78 (in 80061DC0, the only direct
// one). Time: 2.
void GetWord805D72F8_8006592C(void) {
    g_charge(2);
    G_RETURN(g_read32(WORD_805D72F8));
}

// 80065934 (): the word at 805D72F8 = 1 - that word (flips a flag kept as 0 or 1; the
// carry the original sets is a scratch bit). Caller: 80061F4C (in 80061DC0, the only
// direct one). Time: 4.
void FlipWord805D72F8_80065934(void) {
    g_charge(4);
    g_write32(WORD_805D72F8, 1u - g_read32(WORD_805D72F8));
}

// 8006FFE8 () -> 0. With n = the byte at 805D89D0: the n words at 8042F5F8 are set to 0,
// first in passes of 8 words while more than 8 remain (ceil((n - 8) / 8) passes when n
// is more than 8, none otherwise), then the rest one at a time up to the byte read again;
// then the bytes at 805D89D0 and 805D89D8 are set to 0. r3 ends as 0 on every path.
// So the byte is the length of a list of words at 8042F5F8, and 805D89D8 a flag that
// goes with it (8007071C tests it; in the recorded runs it is never set); what the list
// holds is not known. Caller: 8003C654 (in 8003C624, the only direct one). Time: 4 + 4
// when n is 0; 4 + 3 + 11 + 3 a word + 4 when n is 1 to 8; 4 + 3 + 9 + 11 a pass of 8 +
// 11 + 3 a word + 4 when n is larger.
void ClearList8042F5F8_8006FFE8(void) {
    uint32_t n = g_read8(COUNT_805D89D0);
    int32_t done = 0;
    g_charge(4);
    if ((int32_t)n > 0) {
        g_charge(3);
        if ((int32_t)n > 8) {
            int32_t left = (int32_t)n - 8;
            uint32_t passes = (uint32_t)(left + 7) >> 3;
            uint32_t at = LIST_8042F5F8;
            g_charge(9);
            if (left > 0) {
                for (uint32_t pass = 0; pass < passes; pass++) {
                    g_charge(11);
                    for (uint32_t k = 0; k < 8; k++)
                        g_write32(at + 4 * k, 0);
                    done += 8;
                    at += 0x20;
                }
            }
        }
        int32_t count = (int32_t)g_read8(COUNT_805D89D0);
        g_charge(11);
        if (done < count) {
            uint32_t at = LIST_8042F5F8 + ((uint32_t)done << 2);
            for (int32_t i = done; i < count; i++) {
                g_charge(3);
                g_write32(at, 0);
                at += 4;
            }
        }
    }
    g_charge(4);
    g_write8(COUNT_805D89D0, 0);
    g_write8(BYTE_805D89D8, 0);
    G_RETURN(0);
}

// 800711CC (p) -> the word at p + 0xC. Callers: 80090984 (in 80090658), 80091680 (in
// 80091664). Time: 2.
void GetField0C_800711CC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0xC));
}

// 80074724 (i, a, b) -> the address of record i & 0xFF of the 0xFC-byte records at
// 8042F620 (r3 as the original leaves it). Its words at +0x230 and +0x234 = a and b, in
// that order: 0x230 is past the end of a record, so these are words of a later record or
// of an array that starts inside the table; not known. Caller: 8012C0A8 (in 8012BC08,
// the only direct one). Time: 10 (the `mulli` counts 3).
void Table8042F620_SetWords230Two_80074724(void) {
    uint32_t record = TABLE_8042F620 + (G_ARG(0) & 0xFF) * 0xFC;
    g_charge(10);
    g_write32(record + 0x230, G_ARG(1));
    g_write32(record + 0x234, G_ARG(2));
    G_RETURN(record);
}

// 80074D40 (i, a, b, c, d) -> the address of record i & 0xFF, as 80074724, with four
// words: +0x230, +0x234, +0x238, +0x23C = a, b, c, d in that order. Caller: 8012CFC0 (in
// 8012CEF0, the only direct one). Time: 12.
void Table8042F620_SetWords230Four_80074D40(void) {
    uint32_t record = TABLE_8042F620 + (G_ARG(0) & 0xFF) * 0xFC;
    g_charge(12);
    g_write32(record + 0x230, G_ARG(1));
    g_write32(record + 0x234, G_ARG(2));
    g_write32(record + 0x238, G_ARG(3));
    g_write32(record + 0x23C, G_ARG(4));
    G_RETURN(record);
}
