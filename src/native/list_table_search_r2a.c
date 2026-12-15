// Searches through singly linked lists and one word table. None writes memory.
//
// Each list is followed through a "next" word in its nodes; the layouts below are only
// the offsets these functions use. What the nodes are is not established.
//
// Originals: 80033968 (20 instructions), 8003CEF4 (16), 8004B0A0 (14), 8004DB58 (14).
// None calls another function. The time charged grows with the number of nodes or
// entries passed over, as in the originals' loops.
#include "guest/guest.h"
#include "native.h"

// 80033968: (head, key) -> value. head is the address of a word holding the first node
// (null head: returns -1). Nodes: +0x00 next, +0x0C unsigned 16-bit key, +0x0E signed
// 16-bit value. key is the low 16 bits of r4. The nodes are walked in order: a node whose
// key equals key gives its value (sign-extended); a node whose key is greater ends the
// search with -1, so the list is taken to be sorted by ascending key; the end of the list
// also gives -1. In the scripted run it is called from 800339C4 only.
void SortedList16_Lookup(void) {
    uint32_t head = G_ARG(0);
    if (head == 0) {
        g_charge(4);
        G_RETURN(-1);
        return;
    }
    uint32_t key = G_ARG(1) & 0xFFFF;
    unsigned charge = 5;  // the null test, then loading the first node
    for (uint32_t node = g_read32(head);; node = g_read32(node)) {
        charge += 2;  // the loop test
        if (node == 0)
            break;
        uint32_t node_key = g_read16(node + 0x0C);
        if (node_key == key) {
            g_charge(charge + 5);
            G_RETURN((int32_t)(int16_t)g_read16(node + 0x0E));
            return;
        }
        if (node_key > key) {
            g_charge(charge + 6);
            G_RETURN(-1);
            return;
        }
        charge += 5;
    }
    g_charge(charge + 2);
    G_RETURN(-1);
}

// 8003CEF4: (node) -> the first node, starting with node itself and following the word
// at +0x1C, whose word at +0x00 is 2; 0 if there is none. node = 0 or -1 gives 0 at once.
// Callers seen in the scripted run: 8003CF60, 8003CF70, 8003D7FC. That +0x00 is a kind
// and +0x1C a link to a parent or next node is our reading.
void Chain1C_FindKind2(void) {
    uint32_t node = G_ARG(0);
    if (node == 0) {
        g_charge(5);
        G_RETURN(0);
        return;
    }
    if (node == 0xFFFFFFFF) {
        g_charge(7);
        G_RETURN(0);
        return;
    }
    unsigned charge = 6;  // both tests and the jump to the loop test
    for (;; node = g_read32(node + 0x1C)) {
        charge += 2;  // the loop test
        if (node == 0)
            break;
        if (g_read32(node) == 2) {
            g_charge(charge + 7);
            G_RETURN(node);
            return;
        }
        charge += 4;
    }
    g_charge(charge + 2);
    G_RETURN(0);
}

// 8004B0A0: (id) -> the word at +0x10 of the first node, in the list whose first node's
// address is at 803F2CC0, whose word at +0x0C equals id; 0 if there is none. Nodes:
// +0x00 next. Callers seen in the scripted run: 8003D6F4, 8004B0F8, 8004B284, 8004B4D4,
// 8004B6C8, all with id 3.
void IdList803F2CC0_Find(void) {
    uint32_t id = G_ARG(0);
    unsigned charge = 4;  // loading the first node, the jump to the loop test
    for (uint32_t node = g_read32(0x803F2CC0);; node = g_read32(node)) {
        charge += 2;  // the loop test
        if (node == 0)
            break;
        if (g_read32(node + 0x0C) == id) {
            g_charge(charge + 5);
            G_RETURN(g_read32(node + 0x10));
            return;
        }
        charge += 4;
    }
    g_charge(charge + 2);
    G_RETURN(0);
}

// 8004DB58: (value) -> 1 if value is one of the words in the table at 803F0580, whose
// count is the word at 803F057C; 0 if not (or if the count is 0). Callers seen in the
// scripted run: 8005F1D4, 8009461C.
void WordTable803F057C_Contains(void) {
    uint32_t value = G_ARG(0);
    uint32_t count = g_read32(0x803F057C);
    // Loading the count and the test for 0; mtctr counts 2 in the reference (an mtspr).
    unsigned charge = 6;
    for (uint32_t i = 0; i < count; i++) {
        if (g_read32(0x803F0580 + 4 * i) == value) {
            g_charge(charge + 5);
            G_RETURN(1);
            return;
        }
        charge += 5;
    }
    g_charge(charge + 2);
    G_RETURN(0);
}
