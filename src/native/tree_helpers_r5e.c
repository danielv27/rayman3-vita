// Small helpers used by the lookups of 80198558, 801988EC, 80199320, 8019A07C, 8019A884,
// 8019A99C, 801C9698 and 801CB778. Those walk a binary tree: from a node they read a key
// at +0x10, compare it with the key looked for through a "less" helper, and go on to the
// word at +0 or +8 until they reach a sentinel node (80238FC8). That these are sorted
// trees (a map container) is a guess from the shape of the callers; what the keys stand
// for is not known.
//
// The same code sits at several addresses, each copy called by its own callers; each is
// listed on its own. Every function here has one path except PairLess_8019A020 (two),
// and each charges as many instructions as it has on that path (the generated code
// charges each function as one block, two for the pair compare). Callers named are all
// the direct `bl` sites in the binary (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

// (unused, a, b) -> 1 if the word at a is below the word at b, unsigned, else 0. The
// first argument (a comparator object, by the callers' code) is not read.
static void word_less(void) {
    uint32_t a = g_read32(G_ARG(1));
    uint32_t b = g_read32(G_ARG(2));
    g_charge(7);
    G_RETURN(a < b);
}

// (p) -> p + 0x10, the address of a node's key.
static void address_plus_10(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x10);
}

// (p) -> the word at p, plus 4.
static void read_word_plus_4(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801988B4: (a, b) -> b. Callers: 8019869C, 801986E4 (both in 80198668).
void ReturnSecondArg_801988B4(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 801988BC: word_less above. Callers: 801985B4 (in 80198558), 80198948 (in 801988EC).
void WordLess_801988BC(void) { word_less(); }

// 801988D8: address_plus_10. Callers: 801985A4, 80198938.
void AddressPlus10_801988D8(void) { address_plus_10(); }

// 801988E0: read_word_plus_4. Callers: 80198580, 80198914.
void ReadWordPlus4_801988E0(void) { read_word_plus_4(); }

// 8019A020: (unused, a, b) -> 1 if the pair of words at a is below the pair at b, the
// first words compared first and the second ones only when the first are equal, both
// unsigned; else 0. The first argument is not read. Time: 4 for the first compare, then
// 5 when the first words differ, 7 when they are equal. Callers: 801993B0, 8019A0CC,
// 8019A8D4, 8019A9F8, 801C9740, 801C981C, 801CB7C8, 801CB900.
void PairLess_8019A020(void) {
    uint32_t a = G_ARG(1), b = G_ARG(2);
    uint32_t b0 = g_read32(b);
    uint32_t a0 = g_read32(a);
    if (b0 != a0) {
        g_charge(4 + 5);
        G_RETURN(a0 < b0);
        return;
    }
    uint32_t a1 = g_read32(a + 4);
    uint32_t b1 = g_read32(b + 4);
    g_charge(4 + 7);
    G_RETURN(a1 < b1);
}

// 8019A060: address_plus_10. Callers: 801993A0, 8019A0BC, 8019A8C4, 8019A9E8.
void AddressPlus10_8019A060(void) { address_plus_10(); }

// 8019A068: (p) -> the word at p. Callers: 80199388, 8019A0A4, 8019A8AC, 8019A9D0,
// 8019AF90, 8019AFA8.
void ReadWord_8019A068(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8019A070: read_word_plus_4. Callers: 8019937C, 8019A098, 8019A8A0, 8019A9C4.
void ReadWordPlus4_8019A070(void) { read_word_plus_4(); }

// 801CA544: address_plus_10. Callers: 801C980C, 801CB8F0.
void AddressPlus10_801CA544(void) { address_plus_10(); }

// 801CA54C: read_word_plus_4. Callers: 801C97E8, 801CB8CC.
void ReadWordPlus4_801CA54C(void) { read_word_plus_4(); }

// 801CA558: address_plus_10. Callers: 801C9730, 801CB7B8.
void AddressPlus10_801CA558(void) { address_plus_10(); }

// 801CA560: read_word_plus_4. Callers: 801C9714, 801CB794.
void ReadWordPlus4_801CA560(void) { read_word_plus_4(); }

// 801D1178: (p) -> the word at p + 0x10. Callers: 801C9A14 (in 801C9698), and 801D1268,
// which ends with a jump to it.
void ReadField10_801D1178(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x10));
}
