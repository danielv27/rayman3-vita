// List code of 8017Bxxx and 80190xxx: a search down a singly linked list of
// entries, and the unlink and insert of a node in a doubly linked list.
//
// Time: each function charges its own blocks as the generated code does
// (gen/dolrecomp/generated/chunks/). Callers named are every direct `bl` in the binary.
#include "guest/guest.h"
#include "native.h"

// 8017B580 (list, key) -> the object of the first entry whose object has key at +0x70,
// or 0. The word at list is the first entry; an entry holds a pointer to an object at
// +0 and the next entry at +4 (0 ends the list). The object's word at +0x70 is compared
// with key, unsigned (equality only). On a match the original tests the match a second
// time (reads the entry's object and its +0x70 again) before it returns the object; the
// second reads are made here too. What the list and its objects are is not known.
// Callers: 8017B680, 8017B6F8, 8017B74C.
//
// Time: 2 to start; per entry tested, 2 for the end test and 4 for the comparison, and 1
// to step to the next entry after a mismatch; then 2 for the second end test, and on a
// match 4 for the second comparison, on the end of the list 2 to return 0. So 8 + 7k on
// no match among k entries, 14 + 7k on a match after k mismatches.
void ListFindByField70_8017B580(void) {
    uint32_t key = G_ARG(1);
    uint32_t entry = g_read32(G_ARG(0));
    unsigned time = 2;
    for (;;) {
        time += 2;
        if (entry == 0)
            break;
        time += 4;
        if (g_read32(g_read32(entry) + 0x70) == key)
            break;
        time += 1;
        entry = g_read32(entry + 4);
    }
    time += 2;
    if (entry != 0) {
        uint32_t object = g_read32(entry);
        time += 4;
        if (g_read32(object + 0x70) == key) {
            g_charge(time);
            G_RETURN(object);
            return;
        }
    }
    // Reached when the list ends, or (never, unless the second reads differ from the
    // first) when the second comparison fails.
    g_charge(time + 2);
    G_RETURN(0);
}

// 80190508 (node): takes node out of a doubly linked list whose next link is at +4 and
// previous link at +8, then clears both links. The previous node (if any) gets node's
// next, then the next node (if any) gets node's previous; each link of node is read
// again just before it is used, as the original does. Returns nothing (r3 is left as
// node, as the original leaves it). Callers: 801904D8, 8019059C. What the list holds is
// not known.
//
// Time: 3 for the first test, 2 for the store into the previous node, 3 for the second
// test, 2 for the store into the next node, 4 to clear and return: 10 + 2 per neighbour
// (10, 12, 14).
void DList_Unlink_80190508(void) {
    uint32_t node = G_ARG(0);
    unsigned time = 3;
    uint32_t prev = g_read32(node + 8);
    if (prev != 0) {
        time += 2;
        g_write32(prev + 4, g_read32(node + 4));
    }
    time += 3;
    uint32_t next = g_read32(node + 4);
    if (next != 0) {
        time += 2;
        g_write32(next + 8, g_read32(node + 8));
    }
    g_charge(time + 4);
    g_write32(node + 4, 0);
    g_write32(node + 8, 0);
}

// 80190540 (node, after): puts node into a doubly linked list (next at +4, previous at
// +8) right after the node `after`: node's next = after's next, node's previous = after,
// node's next (read again) gets node as its previous if there is one, and after's next =
// node. Returns nothing (r3 left as node). Callers: 801905F8, 8019176C. The list is the
// one 80190508 unlinks from.
//
// Time: 8 when after had no next node, 9 when it had one.
void DList_InsertAfter_80190540(void) {
    uint32_t node = G_ARG(0), after = G_ARG(1);
    g_write32(node + 4, g_read32(after + 4));
    g_write32(node + 8, after);
    uint32_t next = g_read32(node + 4);
    if (next != 0) {
        g_charge(9);
        g_write32(next + 8, node);
    } else {
        g_charge(8);
    }
    g_write32(after + 4, node);
}
