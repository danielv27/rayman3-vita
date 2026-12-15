// Small functions on globals, none of which calls another: a lazily set word with a
// setter, a 9-byte copy out of a global record and a constant address. What the globals
// hold is not known.
#include "guest/guest.h"
#include "native.h"

enum {
    VALUE_805D9698 = 0x805D9698,     // .sbss word, r13-relative
    SET_FLAG_805D969C = 0x805D969C,  // .sbss byte: nonzero once VALUE has been set up
    RECORD_805D6D44 = 0x805D6D44,
    ADDRESS_803B61C4 = 0x803B61C4,
};

// 8018EF04 (set, value) -> the word at 805D9698. On the first call (the byte at 805D969C,
// taken as signed, is 0) stores -2 in that word and 1 in the byte. Then, if set is not
// 0, stores value in the word. Returns the word, read back. -2 as "not yet chosen" is a
// guess. Callers: 8018EF48, 8018F3B8 (the direct ones).
// Time: 3, then 4 if the byte was 0, 2 for the test of set, 1 if the store is made, 2.
// Paths: 12 (first call, set), 11 (first call, not set), 8 (set), 7 (get only).
void LazyWord805D9698_SetOrGet_8018EF04(void) {
    uint32_t set = G_ARG(0), value = G_ARG(1);
    unsigned charge = 3;
    if ((int8_t)g_read8(SET_FLAG_805D969C) == 0) {
        charge += 4;
        g_write32(VALUE_805D9698, (uint32_t)-2);
        g_write8(SET_FLAG_805D969C, 1);
    }
    charge += 2;
    if (set != 0) {
        charge += 1;
        g_write32(VALUE_805D9698, value);
    }
    g_charge(charge + 2);
    G_RETURN(g_read32(VALUE_805D9698));
}

// 80194B50 (unused, out) -> 805D6D44. Copies the record at 805D6D44 to out: the word at
// +0, the word at +4, the byte at +8, each read and stored in turn. The original leaves
// the record's address in r3, and its only caller (801947BC) returns that r3 to its own
// caller, so it is returned here. No call; 8.
void CopyRecord805D6D44_80194B50(void) {
    uint32_t out = G_ARG(1);
    g_charge(8);
    g_write32(out + 0, g_read32(RECORD_805D6D44 + 0));
    g_write32(out + 4, g_read32(RECORD_805D6D44 + 4));
    g_write8(out + 8, g_read8(RECORD_805D6D44 + 8));
    G_RETURN(RECORD_805D6D44);
}

// 801CED38: () -> 803B61C4, the address of something in the data section. No direct
// `bl` to it in the binary (reached through a pointer, presumably). No call; 3.
void Address803B61C4_801CED38(void) {
    g_charge(3);
    G_RETURN(ADDRESS_803B61C4);
}
