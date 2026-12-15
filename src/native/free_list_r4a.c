// A doubly linked list of nodes kept in address order, with sizes: pushing a node on
// the front, unlinking one, and inserting one in address order with merging into its
// neighbours. The node layout seen in all three: +0 the previous node, +4 the next node,
// +8 (for the third only) a size in bytes. A node whose address plus its size is the
// next node's address is merged with it, which makes this look like the free list of a
// memory allocator; that is a guess from the code, not established. Each function takes
// the list's head (r3) and a node (r4) and returns the new head.
//
// None calls another function. Time: each path's blocks as the generated code charges
// them (gen/dolrecomp/generated/chunks/).
#include "guest/guest.h"
#include "native.h"

// 800106F4 (head, node) -> node: node becomes the first node. node->next = head,
// node->prev = 0, and head->prev = node when head is not 0. Time: 8 with a head, 7
// without. Called from 8001090C (the only direct call).
void List_PushFront_800106F4(void) {
    uint32_t head = G_ARG(0), node = G_ARG(1);
    g_write32(node + 4, head);
    g_write32(node + 0, 0);
    if (head != 0) {
        g_write32(head + 0, node);
        g_charge(8);
    } else {
        g_charge(7);
    }
    G_RETURN(node);
}

// 80010714 (head, node) -> the new head: unlinks node. When node->next is not 0, its
// prev becomes node->prev. Then, when node->prev is 0, node was the first and the
// result is node->next; otherwise node->prev->next = node->next and the result is head,
// unchanged. Fields are read again for each step, as the original does. node's own
// fields are left as they were. Time: 3, then 3 when there is a next node, then 3; then
// 2 when there is no previous node, 4 when there is: 8, 10, 11 or 13.
void List_Unlink_80010714(void) {
    uint32_t node = G_ARG(1);
    unsigned charge = 3;
    if (g_read32(node + 4) != 0) {
        uint32_t prev = g_read32(node + 0);
        uint32_t next = g_read32(node + 4);
        g_write32(next + 0, prev);
        charge += 3;
    }
    charge += 3;
    if (g_read32(node + 0) == 0) {
        g_charge(charge + 2);
        G_RETURN(g_read32(node + 4));
        return;
    }
    uint32_t next = g_read32(node + 4);
    uint32_t prev = g_read32(node + 0);
    g_write32(prev + 4, next);
    g_charge(charge + 4);
    // r3 is left as it came: the head.
}

// 80010750 (head, node) -> the new head: inserts node into the list, kept in ascending
// address order (unsigned), before the first node whose address is not below node's.
// Then, if node ends where its next node starts (node + node->size == next), the next
// node is merged into node (sizes added, next's next becomes node's next); and if the
// previous node ends where node starts, node is merged into the previous node the same
// way. The result is node when it went first in the list, head otherwise. Every write
// of the original is made, in its order, including the ones the merges make useless
// (next->prev = node before next is merged away). Sizes add with 32-bit wrap.
//
// Time, by block: 9 to enter, 2 for each test of the walk's end, 2 for each address
// compared, 2 for each step on; 4 after the walk; with a next node 5, plus 8 when it is
// merged, plus 1 when there is one after it; 2; with no previous node 1 (the result
// becomes node), with one 5, plus 7 when it is merged, plus 2 when there is a next
// node; 6 to return.
void List_InsertSortedMerge_80010750(void) {
    uint32_t node = G_ARG(1);
    uint32_t next = G_ARG(0), prev = 0;
    unsigned charge = 9;
    for (;;) {
        charge += 2;  // the walk's end test
        if (next == 0)
            break;
        charge += 2;  // compare
        if (node <= next)
            break;
        charge += 2;  // step on
        prev = next;
        next = g_read32(next + 4);
    }
    charge += 4;
    g_write32(node + 4, next);
    g_write32(node + 0, prev);
    if (next != 0) {
        charge += 5;
        g_write32(next + 0, node);
        if (node + g_read32(node + 8) == next) {
            charge += 8;
            uint32_t size = g_read32(node + 8);
            size += g_read32(next + 8);
            g_write32(node + 8, size);
            next = g_read32(next + 4);
            g_write32(node + 4, next);
            if (next != 0) {
                charge += 1;
                g_write32(next + 0, node);
            }
        }
    }
    charge += 2;
    if (prev == 0) {
        g_charge(charge + 1 + 6);
        G_RETURN(node);
        return;
    }
    charge += 5;
    g_write32(prev + 4, node);
    if (prev + g_read32(prev + 8) == node) {
        charge += 7;
        uint32_t size = g_read32(prev + 8);
        size += g_read32(node + 8);
        g_write32(prev + 8, size);
        g_write32(prev + 4, next);
        if (next != 0) {
            charge += 2;
            g_write32(next + 0, prev);
        }
    }
    g_charge(charge + 6);
    // r3 is left as it came: the head.
}
