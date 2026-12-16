// Small functions of 8018FD1C-8019FF30 that call nothing: one-word reads, stores and
// copies (several are the same code at other addresses), a word with a byte flag,
// doubly linked lists kept in .sbss (two pushes, an unlink onto a free list), and a
// push onto a word table. What the records and globals are is not known unless a
// comment says so; the names say what is read and written.
//
// Time: each block as the generated code charges it (tools/blocks.py). Callers listed
// are every direct `bl` site in the binary (tools/blocks.py --callers). Functions
// declared VOID leave r3 as it came on every path, as the originals do.
#include "guest/guest.h"
#include "native.h"

enum {
    WORD_805D7CD8 = 0x805D7CD8,   // .sdata, r13 - 0x72A8: the index of the last entry of 803B5638
    BYTE_805D7D40 = 0x805D7D40,   // .sdata, r13 - 0x7240
    LIST_HEAD_805D9670 = 0x805D9670,   // .sbss, r13 - 0x5910: first node of the list of 801945D4
    FREE_HEAD_805D9674 = 0x805D9674,   // .sbss, r13 - 0x590C: first node of its free list
    LIST_TAIL_805D9678 = 0x805D9678,   // .sbss, r13 - 0x5908: last node of the list of 801945D4
    LIST_HEAD_805D96FC = 0x805D96FC,   // .sbss, r13 - 0x5884: the list 801949FC pushes onto
    LIST_HEAD_805D9700 = 0x805D9700,   // .sbss, r13 - 0x5880: the list 8019496C pushes onto
    TABLE_803B5638 = 0x803B5638,       // .bss: words, filled by 80196A94
};

// One word copied: the word at dst = the word at src.
static void copy_word(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(3);
    g_write32(dst, g_read32(src));
}

// The word at p = value.
static void store_word(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// Returns the word at p.
static void read_word(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// The word at dst = the word at src, then the byte at dst + 4 = the byte at flag, in
// that order.
static void copy_word_and_byte(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1), flag = G_ARG(2);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(flag));
}

// 8018FD1C (dst, src): the word at dst = the word at src. Caller: 8018FA10. Time: 3.
void CopyWord_8018FD1C(void) { copy_word(); }

// 80190008 (value): the byte at 805D7D40 = the low byte of value. Caller: 8018F7B4.
// Time: 2.
void SetByte805D7D40_80190008(void) {
    g_charge(2);
    g_write8(BYTE_805D7D40, (uint8_t)G_ARG(0));
}

// 80191DF8 (p) -> the word at p + 8. Caller: 801907F8. Time: 2.
void GetWord08_80191DF8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 80192F40 (p, value): the word at p = value. Callers: 80192F08, 80194108. Time: 2.
void StoreWord_80192F40(void) { store_word(); }

// 801945D4 (node): nothing when node is null. Otherwise node is taken out of a doubly
// linked list (next at node + 0, previous at node + 4; first node at 805D9670, last at
// 805D9678) and put at the front of a singly linked free list through node + 0 (first
// node at 805D9674), its previous link cleared. In the original's order: the previous
// node's next (or the first-node word, when there is no previous node) = node's next;
// node's next is read again, and its previous (or the last-node word) = node's
// previous; node's previous = 0, node's next = the old free-list head, the head = node.
// That the second list holds free nodes is a guess from the shape. Callers: 801937C0,
// 80194A84. Time: 2 for null; else 3, then 3 with a previous node or 2 without, 3, then
// 3 with a next node or 2 without, and 6.
void UnlinkToFreeList_801945D4(void) {
    uint32_t node = G_ARG(0);
    g_charge(2);
    if (node == 0)
        return;
    g_charge(3);
    uint32_t prev = g_read32(node + 4);
    if (prev != 0) {
        g_charge(3);
        g_write32(prev, g_read32(node));
    } else {
        g_charge(2);
        g_write32(LIST_HEAD_805D9670, g_read32(node));
    }
    g_charge(3);
    uint32_t next = g_read32(node);
    if (next != 0) {
        g_charge(3);
        g_write32(next + 4, g_read32(node + 4));
    } else {
        g_charge(2);
        g_write32(LIST_TAIL_805D9678, g_read32(node + 4));
    }
    g_charge(6);
    g_write32(node + 4, 0);
    g_write32(node, g_read32(FREE_HEAD_805D9674));
    g_write32(FREE_HEAD_805D9674, node);
}

// 8019495C (p, a, b, c): the words at p + 8, p + 0xC and p + 0x10 = a, b and c, in that
// order. Caller: 80194940. Time: 4.
void SetWords08To10_8019495C(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    g_charge(4);
    g_write32(p + 8, a);
    g_write32(p + 0xC, b);
    g_write32(p + 0x10, c);
}

// Pushes node onto the front of the doubly linked list whose first node is the word at
// head: node's next (at node + next_off) = the first node, node's previous (at
// node + next_off + 4) = 0; the head is read again, and when it is not null its
// previous = node; the head = node. Time: 7, 1 when there was a first node, 2.
static void push_front(uint32_t head, uint32_t next_off) {
    uint32_t node = G_ARG(0);
    g_charge(7);
    g_write32(node + next_off, g_read32(head));
    g_write32(node + next_off + 4, 0);
    uint32_t first = g_read32(head);
    if (first != 0) {
        g_charge(1);
        g_write32(first + next_off + 4, node);
    }
    g_charge(2);
    g_write32(head, node);
}

// 8019496C (node): pushes node onto the front of the list at 805D9700 (next at node + 0,
// previous at node + 4). Callers: 801948F0, 801949C0, 80196FA4. Time: 7, 1 when the
// list was not empty, 2.
void PushFront805D9700_8019496C(void) { push_front(LIST_HEAD_805D9700, 0); }

// 801949FC (node): pushes node onto the front of the list at 805D96FC (next at
// node + 0xC, previous at node + 0x10). Caller: 801949DC. Time: 7, 1 when the list was
// not empty, 2.
void PushFront805D96FC_801949FC(void) { push_front(LIST_HEAD_805D96FC, 0xC); }

// 80196A94 (value): the word at 805D7CD8 is incremented, then the table of words at
// 803B5638 gets value at that new index (the index times 4 wrapping at 32 bits, as the
// original's shift does); the counter is written before the table. A push onto a
// stack whose top index is 805D7CD8 is a guess. Callers: 801DB7B4, 801DC384. Time: 8.
void PushWord803B5638_80196A94(void) {
    uint32_t value = G_ARG(0);
    g_charge(8);
    uint32_t index = g_read32(WORD_805D7CD8) + 1;
    g_write32(WORD_805D7CD8, index);
    g_write32(TABLE_803B5638 + (index << 2), value);
}

// 80196EAC (p, a, b): the words at p and p + 4 = a and b. Caller: 80196B74. Time: 3.
void SetWords0And4_80196EAC(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(3);
    g_write32(p, a);
    g_write32(p + 4, b);
}

// 8019A794 (dst, src): the word at dst = the word at src. Callers: 8019A388, 8019B190,
// 8019B430. Time: 3.
void CopyWord_8019A794(void) { copy_word(); }

// 8019B7B0 (p) -> the word at p. Caller: 8019B740. Time: 2.
void ReadWord_8019B7B0(void) { read_word(); }

// 8019B840 (dst, src, flag): the word at dst = the word at src, then the byte at dst + 4
// = the byte at flag. Callers: 8019B72C, 8019B784, 8019B798. Time: 5.
void CopyWordAndByte_8019B840(void) { copy_word_and_byte(); }

// 8019B950 (dst, src): the word at dst = the word at src. Caller: 8019B6DC. Time: 3.
void CopyWord_8019B950(void) { copy_word(); }

// 8019B95C (p, value): the word at p = value. Caller: 8019B6D0. Time: 2.
void StoreWord_8019B95C(void) { store_word(); }

// 8019B974 (p) -> the word at p, plus 4. Caller: 8019B668. Time: 3.
void ReadWordPlus4_8019B974(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 8019C584 (p) -> the word at p. Callers: 8019C528, 8019C540, 8019D1C8, 8019D1E0.
// Time: 2.
void ReadWord_8019C584(void) { read_word(); }

// 8019C8A8 (dst, pp): the word at dst = the word at the address held at pp. Callers:
// 8019C470, 8019C55C, 8019D110, 8019D1FC. Time: 4.
void CopyWordThroughPointer_8019C8A8(void) {
    uint32_t dst = G_ARG(0), pp = G_ARG(1);
    g_charge(4);
    uint32_t src = g_read32(pp);
    g_write32(dst, g_read32(src));
}

// 8019C8C0 (unused, value) -> value. Callers: 8019C360, 8019C3A8. Time: 2.
void ReturnSecondArg_8019C8C0(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 8019FF1C (dst, src, flag): as 8019B840, the same code. Callers: 8019FEFC, 801AA4C4.
// Time: 5.
void CopyWordAndByte_8019FF1C(void) { copy_word_and_byte(); }

// 8019FF30 (dst, src): the word at dst = the word at src, then the byte at dst + 4 = the
// byte at src + 4: a copy of a word and a byte flag as 8019FF1C makes them. Callers:
// 8019FEEC, 801AA4B4. Time: 5.
void CopyWordAndByte4_8019FF30(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(src + 4));
}
