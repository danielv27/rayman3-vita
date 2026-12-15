// Small list and record helpers of 80185xxx-80190xxx that call nothing: a search of a
// singly linked list by two keys, two pointer steps, a counter increment, a three-word
// store, and a function that returns its second argument. What the records are is not
// known beyond the fields named below.
#include "guest/guest.h"
#include "native.h"

// 80185804 (obj, key, p) -> node or 0. tag = the word at p + 0x28, or 0 when p is 0.
// Walks the singly linked list whose first node is the word at obj + 0xC (next at +0)
// and returns the first node whose word at +0x24 equals tag and whose word at +0x20
// equals key; 0 when none does. Callers (all direct): 8018589C, 8018ED48, 8018F370.
// Time: 2, then 2 with p or 1 without, then 2; for each node reached 2 + 3, + 3 when
// the +0x24 word matches, and + 1 to go on to the next node unless both matched; at the
// end of the list 2 + 2.
void FindNodeByTagAndKey_80185804(void) {
    uint32_t obj = G_ARG(0), key = G_ARG(1), p = G_ARG(2);
    unsigned time = 2;
    uint32_t tag;
    if (p != 0) {
        tag = g_read32(p + 0x28);
        time += 2;
    } else {
        tag = 0;
        time += 1;
    }
    time += 2;
    uint32_t node = g_read32(obj + 0xC);
    for (;;) {
        time += 2;
        if (node == 0) {
            g_charge(time + 2);
            G_RETURN(0);
            return;
        }
        time += 3;
        if (g_read32(node + 0x24) == tag) {
            time += 3;
            if (g_read32(node + 0x20) == key) {
                g_charge(time);
                G_RETURN(node);
                return;
            }
        }
        time += 1;
        node = g_read32(node);
    }
}

// 801861D4 (unused, value) -> value. Callers: ten direct calls, 801872DC to 801AD408.
// Time: 2.
void ReturnSecondArg_801861D4(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 8018E610 (p) -> p + 4. Callers (all direct): 8018E2A4, 8018E3B8, 8018F234, 8018F380,
// 801919D0. Time: 2.
void AddressPlus4_8018E610(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 4);
}

// 80190010 (p) -> the word at +0xC of the node whose address is the word at p, or 0 when
// that word is 0. Callers: thirteen direct calls, 8018EC24 to 801CFB5C. Time: 3 + 2 on
// either path.
void NodeField0C_80190010(void) {
    uint32_t node = g_read32(G_ARG(0));
    g_charge(5);
    G_RETURN(node != 0 ? g_read32(node + 0xC) : 0);
}

// 801904F8 (p): adds 1 to the word at p + 0xC (wrapping at 32 bits). No direct caller
// (called through a pointer); r3 is left as p, as in the original. Time: 4.
void IncrementField0C_801904F8(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    g_write32(p + 0xC, g_read32(p + 0xC) + 1);
}

// 80190564 (p, a, b, c): stores a, b and c at p + 0x10, + 0x14, + 0x18, in that order.
// Caller (the only direct one): 80191760, which sets r3 afresh after it. Time: 4.
void StoreThreeWords10_80190564(void) {
    uint32_t p = G_ARG(0);
    g_charge(4);
    g_write32(p + 0x10, G_ARG(1));
    g_write32(p + 0x14, G_ARG(2));
    g_write32(p + 0x18, G_ARG(3));
}
