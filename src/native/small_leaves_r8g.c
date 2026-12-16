// Leaves of round 8 batch g, 80189C4C-8019F6A8: one-word readers and copies, the
// seven-word record of the queue at 805D9670 (its setter, and taking its oldest
// record), and a postfix step of an iterator over an ordered tree. None calls another
// function and none has a float instruction.
//
// What the one-word objects are (iterators or handles, by the shape of their callers)
// is not known; only the offsets are. Callers named are every direct `bl` site in the
// binary (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

enum {
    QUEUE_NEWEST_805D9670 = 0x805D9670,  // .sbss (r13 - 0x5910): where records are added
    FREE_RECORDS_805D9674 = 0x805D9674,  // .sbss (r13 - 0x590C): records to use again
    QUEUE_OLDEST_805D9678 = 0x805D9678,  // .sbss (r13 - 0x5908): where records are taken
    TREE_END_80238FC8 = 0x80238FC8,      // the tree's end node (as in tree_wrappers_r6c.c)
};

// 80189C4C (p) -> the word at p. 14 callers, in 80189B7C, 80189C54, 80189DA8, 80189DCC,
// 80189F10, 8018A090, 8018A1A0, 80193BC0, 80193C48, 80193C6C and 80193E5C. Time: 2.
void ReadWord_80189C4C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8018C11C (p) -> the word at p + 8. Callers: 8018BD8C, 8018CB24. Time: 2.
void ReadWord8_8018C11C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 8018E5A4 (p, a, b, c, d, e, f): fills the seven words of the record at p, in this
// order: +8 = a, +0 = e, +4 = f, +0x18 = d, +0xC = b, +0x10 = -1, +0x14 = c. r3 is left
// alone. The record is one of the queue at 805D9670: its callers (8018E4B8 in 8018E464,
// 8018E548 in 8018E52C) pass the word at 805D9670 as e and 0 as f, so +0 and +4 are
// its two links; what a to d are is not known. Time: 9.
void QueueRecord_Set_8018E5A4(void) {
    uint32_t p = G_ARG(0);
    g_charge(9);
    g_write32(p + 8, g_gpr(4));
    g_write32(p, g_gpr(8));
    g_write32(p + 4, g_gpr(9));
    g_write32(p + 0x18, g_gpr(7));
    g_write32(p + 0xC, g_gpr(5));
    g_write32(p + 0x10, 0xFFFFFFFF);
    g_write32(p + 0x14, g_gpr(6));
}

// 8018E5C8 () -> the record at 805D9678, or 0 when there is none. The record is taken
// off its queue: the word at its +4 becomes the new 805D9678; if that is not null its
// word at +0 is cleared, else 805D9670 is cleared (the queue is empty). The record
// then goes to the front of the list at 805D9674, linked through +0 (its +0 = the old
// 805D9674, 805D9674 = the record), and is returned; its other words stay as they are
// and the caller reads them afterwards. That 805D9678 is the oldest record and
// 805D9674 a list of records to use again follows from 8018E464, which adds at
// 805D9670 and takes from 805D9674 first. Caller: 8018E260 (in 8018E248).
// Time: 4 when there is none; 16 when another record follows, 15 when it was the last.
void Queue_TakeOldest_8018E5C8(void) {
    uint32_t record = g_read32(QUEUE_OLDEST_805D9678);
    if (record == 0) {
        g_charge(4);
        G_RETURN(0);
        return;
    }
    uint32_t next = g_read32(record + 4);
    g_write32(QUEUE_OLDEST_805D9678, next);
    if (next != 0) {
        g_charge(16);
        g_write32(next, 0);
    } else {
        g_charge(15);
        g_write32(QUEUE_NEWEST_805D9670, 0);
    }
    uint32_t free_list = g_read32(FREE_RECORDS_805D9674);
    g_write32(record, free_list);
    g_write32(FREE_RECORDS_805D9674, record);
    G_RETURN(record);
}

// 80191E08 (p) -> p + 0x88. Callers: 801908E8, 80190908, 801909DC (all in 80190834).
// Time: 2.
void AddressPlus88_80191E08(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x88);
}

// 801942E4 (unused, value) -> value. Callers: 80193B6C, 80193CC8, 80193DB0, 80193EF4.
// Time: 2.
void ReturnSecondArg_801942E4(void) {
    g_charge(2);
    G_RETURN(g_gpr(4));
}

// 80199BDC (dst, src, flag): the word at src to dst, then the byte at flag to dst + 4.
// r3 is left alone. A pair of a word and a byte built from its two parts, by the shape.
// Caller: 80199580 (in 80199320). Time: 5.
void WordAndByte_Set_80199BDC(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1), flag = G_ARG(2);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(flag));
}

// 80199BF0 (dst, src): the word at src to dst, then the byte at src + 4 to dst + 4: a
// copy of the same pair. r3 is left alone. Caller: 80199570 (in 80199320). Time: 5.
void WordAndByte_Copy_80199BF0(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write8(dst + 4, g_read8(src + 4));
}

// 8019A664 (dst, src): the word at src to dst. r3 is left alone. Callers: 8019A3E0,
// 8019B488. Time: 3.
void CopyWord_8019A664(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 8019A724 (out, it): a postfix step of the one-word iterator at `it` over an ordered
// tree whose end node is 80238FC8: node = the word at it. If the word at node + 8 is
// not the end node, the iterator goes to it and from there along the words at +0 until
// the next would be the end node (the leftmost node of the right subtree, if +8 is the
// right child and +0 the left). Otherwise it climbs: n = the word at node + 4 (the
// parent); while the iterator's node is the word at n + 8, the iterator takes n and n
// becomes the word at +4 of it; at the end the iterator takes n unless the word at +8
// of its node is n (the case of the header node, by the look of it). Last, the old
// node is stored at out. The iterator's word is read again from memory each time, as
// the original does. Which child is which and what the header is are readings of the
// shape. r3 is left alone. Callers: 8019A3B0 (in 8019A224), 8019B458 (in 8019B3C4).
// Time: with a node at +8, 14 and 1 more for each further node along +0; otherwise 17,
// 3 for each step up (what the generated loop charges for its 7 instructions), and 1
// more when the iterator is stored at the end.
void TreeIterator_PostStep_8019A724(void) {
    uint32_t out = G_ARG(0), it = G_ARG(1);
    uint32_t node = g_read32(it);
    uint32_t n = g_read32(node + 8);
    if (n != TREE_END_80238FC8) {
        unsigned charge = 14;
        uint32_t below;
        while ((below = g_read32(n)) != TREE_END_80238FC8) {
            n = below;
            charge++;
        }
        g_charge(charge);
        g_write32(it, n);
    } else {
        unsigned charge = 17;
        n = g_read32(node + 4);
        uint32_t current;
        for (;;) {
            current = g_read32(it);
            if (current != g_read32(n + 8))
                break;
            g_write32(it, n);
            n = g_read32(g_read32(it) + 4);
            charge += 3;
        }
        if (g_read32(current + 8) != n) {
            g_charge(charge + 1);
            g_write32(it, n);
        } else {
            g_charge(charge);
        }
    }
    g_write32(out, node);
}

// 8019A7A0 (out, pp): the word at the address the word at pp holds, to out. r3 is left
// alone. Callers: 8019A368, 8019A454, 8019B19C, 8019B410, 8019B4FC. Time: 4.
void CopyWordBehind_8019A7A0(void) {
    uint32_t out = G_ARG(0), pp = G_ARG(1);
    g_charge(4);
    g_write32(out, g_read32(g_read32(pp)));
}

// 8019A7B0 (p) -> the word at p + 8. Callers: 8019A354, 8019B3FC. Time: 2.
void ReadWord8_8019A7B0(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 8019F6A8 (p) -> the word at p. Callers: 8019FB04, 8019FE14, 8019FE2C, 801A0388,
// 801AA38C. Time: 2.
void ReadWord_8019F6A8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}
