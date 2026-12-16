// Small functions of 80134000-8018C000 that read or copy a few words, tag an output
// record, walk a short table or list, or test a field. None calls another function.
// What the records are is not known; the names say what is read and written.
//
// Time: each block as the generated code charges it (gen/dolrecomp/generated/chunks/,
// tools/blocks.py).
#include "guest/guest.h"
#include "native.h"

// 801349C0, 801349C8, 801349D0 () -> 4. No direct caller (reached through a pointer,
// next to Return4_801349B0). Time: 2.
void Return4_801349C0(void) {
    g_charge(2);
    G_RETURN(4);
}

void Return4_801349C8(void) {
    g_charge(2);
    G_RETURN(4);
}

void Return4_801349D0(void) {
    g_charge(2);
    G_RETURN(4);
}

// 80134C54 (src, unused, out) -> 1 or 0: out[0] = the word at src, out[3] (+0xC) =
// 0x24; returns 0 when the word is -1, else 1. No direct caller. Time: 9.
void CopyWordTag24NotMinus1_80134C54(void) {
    uint32_t src = G_ARG(0), out = G_ARG(2);
    g_charge(9);
    uint32_t word = g_read32(src);
    g_write32(out + 0, word);
    g_write32(out + 0xC, 0x24);
    G_RETURN(word != 0xFFFFFFFFu ? 1 : 0);
}

// 801359A8 (unused, src, out) -> src + 0xC: out[0] = the word at src, out[3] (+0xC) =
// 0x18. No direct caller. Time: 6.
void CopyWordTag18_801359A8(void) {
    uint32_t src = G_ARG(1), out = G_ARG(2);
    g_charge(6);
    uint32_t word = g_read32(src);
    g_write32(out + 0, word);
    g_write32(out + 0xC, 0x18);
    G_RETURN(src + 0xC);
}

// 80135C58 (unused, src, out) -> src + 0xC: as 801359A8 with the tag 0x24. No direct
// caller. Time: 6.
void CopyWordTag24_80135C58(void) {
    uint32_t src = G_ARG(1), out = G_ARG(2);
    g_charge(6);
    uint32_t word = g_read32(src);
    g_write32(out + 0, word);
    g_write32(out + 0xC, 0x24);
    G_RETURN(src + 0xC);
}

// 80135F6C (p) -> q: p is a 12-byte entry of a table; walks the entries after it and
// returns the first whose byte at +0xA is below p's (unsigned), or else whose word at
// +4 is 8. The byte looks like a nesting depth and 8 like an end marker, so this finds
// the entry after p's subtree; a guess. There is no other stop: a table without either
// is walked past its end, as in the original. 19 direct callers, the first 8010392C.
// Time: 3 at entry; per entry looked at 3 for the byte test, which ends it there, or 3
// more for the word test, then 1 when it is 8 (the return) or 1 to step on.
void NextShallowerEntry_80135F6C(void) {
    uint32_t p = G_ARG(0);
    uint32_t depth = g_read8(p + 0xA);
    uint32_t q = p + 0xC;
    unsigned charge = 3;
    for (;;) {
        charge += 3;
        if ((uint32_t)g_read8(q + 0xA) < depth)
            break;
        charge += 3;
        if ((int32_t)g_read32(q + 4) == 8) {
            charge += 1;
            break;
        }
        charge += 1;
        q += 0xC;
    }
    g_charge(charge);
    G_RETURN(q);
}

// 80137A8C (list, key, out) -> 0 or -1: -1 when list or key is null; otherwise walks
// the nodes from the word at list (each node's next at +0) for the first whose word at
// +0xC equals key, stores its word at +0x18 to out and returns 0; -1 when none does.
// Caller: 80138D24 (the only direct one).
// Time: 4 for a null list, 6 for a null key; otherwise 6, then per node 2 (the test)
// and 3, plus 4 when it matches (the end) or 1 to step on; at the end of the list 2 (the
// test) and 2.
void ListFindValue_80137A8C(void) {
    uint32_t list = G_ARG(0), key = G_ARG(1), out = G_ARG(2);
    if (list == 0) {
        g_charge(4);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    if (key == 0) {
        g_charge(6);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    unsigned charge = 6;
    uint32_t node = g_read32(list);
    while (node != 0) {
        charge += 2 + 3;
        if (g_read32(node + 0xC) == key) {
            charge += 4;
            g_charge(charge);
            g_write32(out, g_read32(node + 0x18));
            G_RETURN(0);
            return;
        }
        charge += 1;
        node = g_read32(node);
    }
    g_charge(charge + 2 + 2);
    G_RETURN(0xFFFFFFFFu);
}

// 8013941C (p) -> the word at p + 0x18, or 0 when p is null. Caller: 8011541C (the
// only direct one). Time: 4 either way.
void Field18OrNull_8013941C(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    G_RETURN(p != 0 ? g_read32(p + 0x18) : 0);
}

// 801857A8 (node): takes node out of a doubly linked list whose links are at +0x74
// and +0x78 (which is next and which previous is not known): the node at +0x78, if
// any, gets node's +0x74; the node at +0x74 (read again), if any, gets node's +0x78
// (read again); then both of node's links are cleared. Callers (all direct): 80185A9C,
// 80187BF8, 80190108. r3 is left as node, as in the original.
// Time: 3, 2 when the +0x78 node is there, 3, 2 when the +0x74 node is there, 4.
void Unlink7478_801857A8(void) {
    uint32_t node = G_ARG(0);
    unsigned charge = 3;
    uint32_t b = g_read32(node + 0x78);
    if (b != 0) {
        charge += 2;
        g_write32(b + 0x74, g_read32(node + 0x74));
    }
    charge += 3;
    uint32_t a = g_read32(node + 0x74);
    if (a != 0) {
        charge += 2;
        g_write32(a + 0x78, g_read32(node + 0x78));
    }
    charge += 4;
    g_charge(charge);
    g_write32(node + 0x74, 0);
    g_write32(node + 0x78, 0);
}

// 801857E0 (node, at): links node in next to at, in the list of 801857A8:
// node's +0x74 = at's +0x74, node's +0x78 = at; the node now at node's +0x74 (read
// again), if any, gets node at +0x78; at's +0x74 = node. Callers (all direct):
// 80185AE4, 80187B9C. r3 is left as node. Time: 6, 1 when there is a node at +0x74, 2.
void LinkAfter7478_801857E0(void) {
    uint32_t node = G_ARG(0), at = G_ARG(1);
    unsigned charge = 6;
    g_write32(node + 0x74, g_read32(at + 0x74));
    g_write32(node + 0x78, at);
    uint32_t a = g_read32(node + 0x74);
    if (a != 0) {
        charge += 1;
        g_write32(a + 0x78, node);
    }
    charge += 2;
    g_charge(charge);
    g_write32(at + 0x74, node);
}

// 80185BDC (p) -> 1 or 0: 1 when the signed word at p + 0x1C is -1; otherwise 1 when
// the words at p + 0x40 and p + 0x3C are both non-zero, else 0. Caller: 801858D0 (the
// only direct one). Time: 5 for -1; else 9 when +0x40 is 0, 12 when +0x3C is 0, 13 for 1.
void Field1CUnsetOrBoth40And3C_80185BDC(void) {
    uint32_t p = G_ARG(0);
    if ((int32_t)g_read32(p + 0x1C) == -1) {
        g_charge(5);
        G_RETURN(1);
        return;
    }
    if (g_read32(p + 0x40) == 0) {
        g_charge(9);
        G_RETURN(0);
        return;
    }
    if (g_read32(p + 0x3C) == 0) {
        g_charge(12);
        G_RETURN(0);
        return;
    }
    g_charge(13);
    G_RETURN(1);
}

// 80187764 (p) -> the word at p + 0xC. Callers (all direct): 801876B8, 801AB1C0,
// 801ACF60, 801AD144, 801AD360. Time: 2.
void ReadWordC_80187764(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0xC));
}

// 8018B384 (p, value): stores value at p. Caller: 8018B368. r3 is left as p. Time: 2.
void StoreWord_8018B384(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 8018B3F8 (p) -> the word at p. Callers: 8018B2E0, 8018B63C. Time: 2.
void ReadWord_8018B3F8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8018B5B0 (dst, src): the word at src is copied to dst. Caller: 8018B594. r3 is left
// as dst. Time: 3.
void CopyWord_8018B5B0(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 8018B5E8 (a, b) -> 1 when the words at a and b are equal, else 0. Caller: 8018B5C8.
// Time: 6.
void WordsEqual_8018B5E8(void) {
    g_charge(6);
    uint32_t x = g_read32(G_ARG(0));
    uint32_t y = g_read32(G_ARG(1));
    G_RETURN(x == y ? 1 : 0);
}

// 8018B700 (p): the word at p is replaced by the word it points to (a step along a
// list whose next link is at +0). Caller: 8018B6D8. r3 is left as p. Time: 4.
void StepWord_8018B700(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    g_write32(p, g_read32(g_read32(p)));
}

// 8018B784 (p) -> the word at p, plus 8. Callers: 801884F4, 80188528. Time: 3.
void ReadWordPlus8_8018B784(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 8);
}
