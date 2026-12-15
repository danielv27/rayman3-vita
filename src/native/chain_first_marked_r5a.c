#include "guest/guest.h"
#include "native.h"

// 80030F6C (p, all) -> a node of a chain linked through the word at +0 of each node.
// With the low byte of `all` 0, the word at p (the first node, possibly 0). Otherwise
// the first node from there on whose byte at +0x10 is not 0, or 0 when the chain ends
// first. What the byte marks is not known. Time: all 0, 3; else 4, then 6 for each node
// passed over, then 2 at the end of the chain or 2 + 4 at the node found.
// Callers: 80030F34, 80030FDC, 8003105C, 800310AC, 80038348.
void Chain_FirstMarked10_80030F6C(void) {
    uint32_t node = g_read32(G_ARG(0));
    if ((G_ARG(1) & 0xFF) == 0) {
        g_charge(3);
        G_RETURN(node);
        return;
    }
    unsigned charge = 4;
    for (;;) {
        charge += 2;
        if (node == 0)
            break;
        charge += 3;
        if (g_read8(node + 0x10) != 0) {
            charge += 1;
            break;
        }
        charge += 1;
        node = g_read32(node);
    }
    g_charge(charge);
    G_RETURN(node);
}

