// Four functions on the table at 803DBF7C: 28-byte (0x1C) entries of three words, three
// floats and a word, with the number in use in the word at 805D84D0 (at most 50, by the
// test in 8002CBCC). The reader of the count, 8002CB40, is in small_getters_r8a.c.
// What the entries stand for is not known: the first three words are copied from a
// record as they are, the floats are three floats of that record plus three offsets, and
// the last word is a number the caller gives and 8002CB94 raises.
//
// Time: as the generated code charges the blocks (tools/blocks.py; a multiply by a
// constant counts 3, mtctr 2). Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    TABLE_803DBF7C = 0x803DBF7C,   // entries of 0x1C bytes
    ENTRY_SIZE = 0x1C,
    MAX_ENTRIES = 0x32,
    COUNT_805D84D0 = 0x805D84D0,   // a word (small data, r13 - 0x6AB0): entries in use
    SOURCE_805D84D4 = 0x805D84D4,  // a word (small data, r13 - 0x6AAC): points to a
                                   // pointer to three words/floats, followed (at +4,
                                   // +8, +0xC) by three floats
};

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// float_fields_r2e.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// 8002CB34 (): the count at 805D84D0 = 0 (the table is emptied). r3 is not touched.
// Callers: 8003509C, 8008573C. Time: 3.
void Table803DBF7C_Clear_8002CB34(void) {
    g_charge(3);
    g_write32(COUNT_805D84D0, 0);
}

// 8002CB48 (i, out_a, out_b, out_word) -> the address of entry i: the entry's first
// three words go to out_a, the next three to out_b and the last to out_word, each word
// read and then written, in address order. i is not checked against the count. The
// original leaves the entry's address in r3, and it is returned so (INT); the code
// after the five call sites (800890A8, 800892F8, 8008930C, 80089698, 800898A0) sets r3
// again without reading it, as far as it was read. Time: 21.
void Table803DBF7C_GetEntry_8002CB48(void) {
    uint32_t i = G_ARG(0), out_a = G_ARG(1), out_b = G_ARG(2), out_word = G_ARG(3);
    g_charge(21);
    uint32_t entry = TABLE_803DBF7C + i * ENTRY_SIZE;
    g_write32(out_a + 0, g_read32(entry + 0x00));
    g_write32(out_a + 4, g_read32(entry + 0x04));
    g_write32(out_a + 8, g_read32(entry + 0x08));
    g_write32(out_b + 0, g_read32(entry + 0x0C));
    g_write32(out_b + 4, g_read32(entry + 0x10));
    g_write32(out_b + 8, g_read32(entry + 0x14));
    g_write32(out_word, g_read32(entry + 0x18));
    G_RETURN(entry);
}

// 8002CB94 (from): in each entry in use, the last word (+0x18), when it is `from` or
// more (signed), is raised by 1. Nothing when the count is 0 or less. r3 is not touched.
// Callers: 8002CF70, 8002D00C. Time: 7 with no entry; else 7, then 5 for each entry and
// 2 more for each one raised, then 1.
void Table803DBF7C_RaiseFrom_8002CB94(void) {
    int32_t from = (int32_t)G_ARG(0);
    int32_t count = (int32_t)g_read32(COUNT_805D84D0);
    unsigned charge = 7;
    if (count <= 0) {
        g_charge(charge);
        return;
    }
    uint32_t entry = TABLE_803DBF7C;
    for (uint32_t left = (uint32_t)count; left != 0; left--) {
        int32_t value = (int32_t)g_read32(entry + 0x18);
        charge += 3;
        if (value >= from) {
            g_write32(entry + 0x18, (uint32_t)value + 1);
            charge += 2;
        }
        entry += ENTRY_SIZE;
        charge += 2;
    }
    g_charge(charge + 1);
}

// 8002CBCC (number) -> the index of the new entry, or 0 when the table is full (the
// count 50 or more, signed; nothing is written then, and the result cannot be told from
// index 0). The new entry, at the count's index: its three words from the record that
// (the word at (the word at 805D84D4)) points to; its three floats that record's three
// words taken as floats, each plus the float at +4, +8, +0xC of (the word at 805D84D4);
// its last word `number`. The count is raised by 1 (written after the third sum is made,
// before the third float and the last word). The pointer at (the word at 805D84D4) is
// read again before every read through it, as the original does. Caller: 8002D060.
// Float registers on the adding path: f0 = the third sum, f1 = the record's third float;
// on the full path none is touched. Time: 5 when full, else 39.
void Table803DBF7C_Add_8002CBCC(void) {
    uint32_t number = G_ARG(0);
    uint32_t count = g_read32(COUNT_805D84D0);
    if ((int32_t)count >= (int32_t)MAX_ENTRIES) {  // signed, as the original compares
        g_charge(5);
        G_RETURN(0);
        return;
    }
    g_charge(39);
    uint32_t source = g_read32(SOURCE_805D84D4);
    uint32_t entry = TABLE_803DBF7C + count * ENTRY_SIZE;
    uint32_t record = g_read32(source);
    g_write32(entry + 0, g_read32(record + 0));
    record = g_read32(source);
    g_write32(entry + 4, g_read32(record + 4));
    record = g_read32(source);
    g_write32(entry + 8, g_read32(record + 8));

    double offset, base;
    float sum;
    record = g_read32(source);
    offset = load_single(source + 4);
    base = load_single(record + 0);
    sum = g_single(base + offset);
    store_float(entry + 0xC, sum);

    record = g_read32(source);
    offset = load_single(source + 8);
    base = load_single(record + 4);
    sum = g_single(base + offset);
    store_float(entry + 0x10, sum);

    record = g_read32(source);
    offset = load_single(source + 0xC);
    base = load_single(record + 8);
    sum = g_single(base + offset);
    g_write32(COUNT_805D84D0, count + 1);
    store_float(entry + 0x14, sum);
    g_write32(entry + 0x18, number);

    G_RETURN(count);
    g_set_fpr_single(0, (double)sum);
    g_set_fpr_single(1, base);
}
