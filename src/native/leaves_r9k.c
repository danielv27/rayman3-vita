// Round 9 batch k: functions of 8018B194-8019C9E0 that call nothing. Most store, copy
// or read one to three words of a record; one tests 15 words, one walks a tree. What
// the records and globals are is not known unless a comment says so; the names say what
// is read and written. That the one-word records are iterators into a list or tree (as in
// word_wrappers_r3e.c and word_wrappers_r8g.c, which these sit next to) is the likeliest
// reading of the shape, a guess.
//
// Time: each block as the generated code charges it (tools/blocks.py); a loop moved into
// a helper (loop_XXXXXXXX) is charged per pass as the helper charges it. Callers named
// are every direct `bl` site in the binary (tools/blocks.py --callers). None has a float
// instruction. Every VOID function here leaves r3 as it came.
#include "guest/guest.h"
#include "native.h"

enum {
    WORD_805D7C38 = 0x805D7C38,   // .sbss, r13 - 0x7348
    WORD_805D7C3C = 0x805D7C3C,   // .sbss, r13 - 0x7344
    WORD_805D96EC = 0x805D96EC,   // .sbss, r13 - 0x5894
    TREE_NIL_80238FC8 = 0x80238FC8,  // the node that stands for "no child" in the tree
                                     // that 8019B7B8 walks (made with lis/addi)
};

// 8018B194 (p) -> 1 when each of the 15 words at p, p + 4, ..., p + 0x38 is not 0, else
// 0. The words are read in that order and the reading stops at the first 0. Caller:
// 8018823C (at 80188290, the only direct one). Time: 4 for the first word, 3 for each
// further word read; then 2 after a 0, or 1 + 2 when all 15 are set (49 in all).
void AllWords15NonZero_8018B194(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    for (uint32_t i = 0; i < 15; i++) {
        if (i != 0)
            g_charge(3);
        if (g_read32(p + 4 * i) == 0) {
            g_charge(2);
            G_RETURN(0);
            return;
        }
    }
    g_charge(3);
    G_RETURN(1);
}

// 8018BFA0 (): does nothing (a lone return). Caller: 8018BF7C (at 8018BF8C, the only
// direct one). Time: 1.
void Nothing_8018BFA0(void) {
    g_charge(1);
}

// 8018CBC8 (p, a, b, c): the words at p, p + 4 and p + 8 = a, b and c, in that order.
// Caller: 8018B9E4 (at 8018BA60, the only direct one). Time: 4.
void StoreThreeWords_8018CBC8(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    g_charge(4);
    g_write32(p, a);
    g_write32(p + 4, b);
    g_write32(p + 8, c);
}

// (p, a, b): the word at p = the word at a, then the word at p + 4 = the word at b, each
// read just before it is written. Time: 5.
static void store_two_words_from(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(5);
    g_write32(p, g_read32(a));
    g_write32(p + 4, g_read32(b));
}

// (p, q): the two words at q to p, word by word (read, write, read, write). Time: 5.
static void copy_two_words(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(5);
    g_write32(p, g_read32(q));
    g_write32(p + 4, g_read32(q + 4));
}

// (p, q): the word at q to p. Time: 3.
static void copy_word(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(3);
    g_write32(p, g_read32(q));
}

// 8018CCC0. Caller: 8018B9E4 (at 8018BA7C, the only direct one).
void StoreTwoWordsFrom_8018CCC0(void) { store_two_words_from(); }
// 8018CCD4. Caller: 8018C75C (at 8018C794, the only direct one).
void CopyTwoWords_8018CCD4(void) { copy_two_words(); }
// 8018E100. Caller: 8018CF40 (at 8018CFDC, the only direct one).
void StoreTwoWordsFrom_8018E100(void) { store_two_words_from(); }
// 8018E114. Caller: 8018DE74 (at 8018DEAC, the only direct one).
void CopyTwoWords_8018E114(void) { copy_two_words(); }

// 8018ECE0 (p, q): the word at q to p. Callers (all direct): 8018EBE0 (at 8018ECC0),
// 8018ECEC (at 8018EDE4), 8018EEAC (at 8018EED4).
void CopyWord_8018ECE0(void) { copy_word(); }

// 8018EEF4 (): the words at 805D7C38 and 805D7C3C = 0, in that order. Callers (all
// direct): 8018EEAC (at 8018EED8), 801902F4 (at 80190350). Time: 4.
void ClearWords805D7C38_8018EEF4(void) {
    g_charge(4);
    g_write32(WORD_805D7C38, 0);
    g_write32(WORD_805D7C3C, 0);
}

// 801962D8 (p) -> the word at p + 8. Callers (all direct): 80195980 (at 8019598C),
// 80196014 (at 80196044). Time: 2.
void GetWord08_801962D8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 80196780 (): the word at 805D96EC = 1. Callers (all direct): 8003C160 (at 8003C204
// and 8003C330), 800ED3D0 (at 800EE044). Time: 3.
void SetWord805D96ECTo1_80196780(void) {
    g_charge(3);
    g_write32(WORD_805D96EC, 1);
}

// 8019678C (): the word at 805D96EC = 0. Callers (all direct): 8003C160 (at 8003C1F8
// and 8003C324), 800ED3D0 (at 800EDFE8). Time: 3.
void SetWord805D96ECTo0_8019678C(void) {
    g_charge(3);
    g_write32(WORD_805D96EC, 0);
}

// 8019B7B8 (it): steps the tree position in the word at it one node back, in the shape
// of a red-black tree iterator's decrement with a shared "nil" node at 80238FC8 (node
// words: +0 left, +4 parent, +8 right, +0xC colour; the names are the likeliest
// reading, a guess). n = the word at it.
//  - When the word at n + 0xC is 0 and the parent of n's parent is n (n is the tree's
//    header): it = the word at n + 8. Time: 4 + 4 + 3.
//  - Otherwise, when n's left is not nil: from the left, follow the words at +8 until
//    the one read is nil, and it = the last node. Time: 4 (+ 4 when +0xC was 0), 5,
//    1, 3 for the first step, 1 for each further one (the loop helper charges each
//    pass so), 2.
//  - Otherwise: y = n's parent; while the word at it equals y's left: it = y, then y =
//    the parent of the node now at it (it is read back after the write). Then it = y.
//    Time: 4 (+ 4), 5, 2, 4 for the first test, 3 for each step up (the loop helper),
//    2.
// r3 is left as it came. Caller: 8019B650 (at 8019B738, the only direct one).
void TreeIteratorDecrement_8019B7B8(void) {
    uint32_t it = G_ARG(0);
    g_charge(4);
    uint32_t n = g_read32(it);
    if ((int32_t)g_read32(n + 0xC) == 0) {
        g_charge(4);
        uint32_t parent = g_read32(n + 4);
        if (g_read32(parent + 4) == n) {
            g_charge(3);
            g_write32(it, g_read32(n + 8));
            return;
        }
    }
    g_charge(5);
    uint32_t left = g_read32(n);
    if (left != TREE_NIL_80238FC8) {
        g_charge(1 + 3);
        uint32_t y = left;
        uint32_t right = g_read32(y + 8);
        while (right != TREE_NIL_80238FC8) {
            g_charge(1);
            y = right;
            right = g_read32(y + 8);
        }
        g_charge(2);
        g_write32(it, y);
        return;
    }
    g_charge(2 + 4);
    uint32_t y = g_read32(n + 4);
    uint32_t at = g_read32(it);
    while (at == g_read32(y)) {
        g_charge(3);
        g_write32(it, y);
        y = g_read32(g_read32(it) + 4);
        at = g_read32(it);
    }
    g_charge(2);
    g_write32(it, y);
}

// 8019B940 (p, q): the word at p = the word at the address held at q. Caller: 8019B650
// (at 8019B6F0, the only direct one). Time: 4.
void CopyWordBehind_8019B940(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(4);
    uint32_t inner = g_read32(q);
    g_write32(p, g_read32(inner));
}

// 8019BDE4 (p, value): the word at p = value. Caller: 8018E9A8 (at 8018E9EC, the only
// direct one). Time: 2.
void StoreWord_8019BDE4(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 8019C578 (p) -> the word at p, plus 8. Callers (all direct): 8019C32C (at 8019C54C),
// 8019D0C4 (at 8019D1EC). Time: 3.
void ReadWordPlus8_8019C578(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 8);
}

// 8019C58C (p) -> the word at p. Callers (all direct): 8019C32C (at 8019C534), 8019D0C4
// (at 8019D1D4). Time: 2.
void ReadWord_8019C58C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8019C760 (p) -> the word at p, plus 4. Callers (all direct): 8019C32C (at 8019C4F4),
// 8019D0C4 (at 8019D194). Time: 3.
void ReadWordPlus4_8019C760(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 8019C89C (p, q): the word at q to p. Callers (all direct): 8019C32C (at 8019C490),
// 8019D0C4 (at 8019D130).
void CopyWord_8019C89C(void) { copy_word(); }

// 8019C8B8 (p) -> the word at p + 8. Callers (all direct): 8019C32C (at 8019C45C),
// 8019D0C4 (at 8019D0FC). Time: 2.
void GetWord08_8019C8B8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 8019C9E0 (p, q, r): the word at p = the word at q, then the byte at p + 4 = the byte
// at r. Caller: 8019C8C8 (at 8019C928, the only direct one). Time: 5.
void CopyWordAndByte_8019C9E0(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1), r = G_ARG(2);
    g_charge(5);
    g_write32(p, g_read32(q));
    g_write8(p + 4, g_read8(r));
}
