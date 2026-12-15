// Walks along chains of nodes linked by a word at +0x00, and small structure helpers.
//
// What the nodes are, what the fixed address 80238FC8 holds (it ends one chain, so it
// may be a list head or a sentinel node) and what the list at 805D9670 contains are not
// established; only the offsets.
//
// Originals: 8018762C (8 instructions, a loop), 8018E434 (12, a loop), 801AA1C0 (9,
// three paths), 801AB080 (7), 801BFA58 (7, two paths). None calls another function.
#include "guest/guest.h"
#include "native.h"

enum { CHAIN_END_80238FC8 = 0x80238FC8 };

// 8018762C: (node) follows the word at +0x00 from node until it reaches a node whose
// word at +0x00 is 80238FC8, and returns that node (node itself if its own link is
// 80238FC8). There is no null check: a chain that does not reach 80238FC8 does not end.
// Time: 7 for the first link read, then 1 for each further one. That is what the
// recompiled original counts, not its instruction count (7 + 4 per further link): the
// recompiler moves the loop's back half into a helper that counts one instruction per
// pass. Seen called from 801875D8.
void FindLinkTo80238FC8_8018762C(void) {
    uint32_t node = G_ARG(0);
    unsigned links = 1;
    uint32_t next;
    while ((next = g_read32(node)) != CHAIN_END_80238FC8) {
        node = next;
        links++;
    }
    g_charge(6 + links);
    G_RETURN(node);
}

// 8018E434: (key) returns 1 if a node of the null-terminated list whose first node is
// the word at 805D9670 (r13 - 0x5910), linked through +0x00, has the word key at +0x18;
// else 0. Time: 6 per node passed, then 5 + 4 if found, 2 + 4 at the end of the list.
// Seen called from 80190F84.
void ListAt805D9670_HasField18_8018E434(void) {
    uint32_t key = G_ARG(0);
    uint32_t node = g_read32(0x805D9670);
    unsigned passed = 0;
    while (node != 0 && g_read32(node + 0x18) != key) {
        node = g_read32(node);
        passed++;
    }
    g_charge(2 + 6 * passed + (node != 0 ? 9 : 6));
    G_RETURN(node != 0 ? 1 : 0);
}

// 801AA1C0: (p) returns 1 if the word at p + 0x28 is not null and the byte at
// (that word) + 0x0E is 0; else 0 (null: 4 instructions; byte not 0: 7; 1: 9). Seen
// called from 80190FA0.
void Field28ByteEIsZero_801AA1C0(void) {
    uint32_t q = g_read32(G_ARG(0) + 0x28);
    if (q == 0) {
        g_charge(4);
        G_RETURN(0);
        return;
    }
    bool zero = g_read8(q + 0x0E) == 0;
    g_charge(zero ? 9 : 7);
    G_RETURN(zero ? 1 : 0);
}

// 801AB080: (p) sets the word at p to 1, the word at p + 0x08 to 0, and the word at
// p + 0x04 to p + 0x08, in that order. Returns nothing. Seen called from 801AA5E0.
void InitHeader_801AB080(void) {
    g_charge(7);
    uint32_t p = G_ARG(0);
    g_write32(p + 0x0, 1);
    g_write32(p + 0x8, 0);
    g_write32(p + 0x4, p + 0x8);
}

// 801BFA58: (p) returns the word at (word at p) + 0x0C, or 0 when the word at p is
// null. Both paths take 5 instructions. Seen called from 801BFD18.
void GetField0FieldC_801BFA58(void) {
    uint32_t q = g_read32(G_ARG(0));
    g_charge(5);
    G_RETURN(q != 0 ? g_read32(q + 0x0C) : 0);
}
