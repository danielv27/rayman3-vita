// Allocating and freeing blocks of a pool kept as two lists of nodes, with the list
// helpers of free_list_r4a.c (List_PushFront_800106F4, List_Unlink_80010714,
// List_InsertSortedMerge_80010750). The pools are 12-byte records in a table whose
// address is the word at 805D8450; the code shows record +4 as the head of the list that
// is searched for room and kept in address order with merging (a free list), and +8 as
// the head of a list that taken blocks are pushed on (a used list). +0 of a record is
// not touched here. A node has the layout of free_list_r4a.c (+0 previous, +4 next,
// +8 size in bytes) and 0x20 bytes of header before the caller's memory. Reading the
// records as pools of a memory allocator is a guess from this shape.
//
// Time: each function's own blocks, as the generated code charges them; the block with
// a call is charged before it, and the callee passes its own time. `lmw` counts 11 and
// `mulli` 3. Each builds the original's stack frame (docs/NATIVE.md, "The stack
// frame"), on every path: described at the function; r1 at the frame during the calls,
// r1 and the saved registers back before every return.
#include "guest/guest.h"
#include "native.h"

enum {
    POOL_TABLE = 0x805D8450,                    // word: address of the 12-byte records
    LIST_PUSH_FRONT = 0x800106F4,               // (head, node) -> node
    LIST_UNLINK = 0x80010714,                   // (head, node) -> new head
    LIST_INSERT_SORTED_MERGE = 0x80010750,      // (head, node) -> new head
};

// 80010830 (pool, size) -> the address of a block of at least size bytes, or 0.
// need = (size + 0x3F) with the low five bits cleared (32-bit wrap): the size plus the
// 0x20-byte header, rounded up to 32. The free list (+4) is walked from its head for the
// first node whose size (signed) is not below need (signed compare). None: 0. Found, with
// rest = its size - need: when rest is below 0x40 (unsigned), the whole node is unlinked
// from the free list (+4 = Unlink(+4, node)); otherwise the node keeps need bytes and a
// new node at node + need takes its place in the free list: its size = rest, its
// previous and next = the node's, the next node's previous and the previous node's next
// (or the list head, +4, when there is none) point to it. Then the node is pushed on the
// used list (+8 = PushFront(+8, node)) and node + 0x20 is returned. Fields are read again
// where the original reads them again.
//
// Time: 27 to enter; the walk 2 for each test of its end, 3 for each size compared and 1
// for each step on; 2 after it. None found: 2 + 16. Found: 4; whole node, 3 before the
// unlink and 2 after; split, 10, 2 more when there is a next node, then 3, then 3 with a
// previous node or 1 without; then 3 before the push and 3 + 16 after. Callers (all
// direct): 8001063C, 8001065C, 8001FF90, 8009F2EC, 8009F374, 801ED35C.
// Frame 0x30: the back chain, the return address, r27-r31 saved at frame + 0x1C (stmw),
// pool at frame + 8. During the calls r27 = rest, r28 = need, r29 = the pool's record,
// r31 = the node, r30 = the new node when it was split (else as it came).
void Pool_Alloc_80010830(void) {
    uint32_t pool = G_ARG(0), size = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x30;
    uint32_t saved[5];
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    for (int r = 27; r <= 31; r++) {
        saved[r - 27] = g_gpr(r);
        g_write32(frame + 0x1C + 4 * (uint32_t)(r - 27), saved[r - 27]);
    }
    g_write32(frame + 8, pool);
    g_set_gpr(1, frame);
    uint32_t need = (size + 0x3F) & 0xFFFFFFE0u;
    uint32_t entry = g_read32(POOL_TABLE) + pool * 12;
    unsigned charge = 27;
    uint32_t node = g_read32(entry + 4);
    for (;;) {
        charge += 2;
        if (node == 0)
            break;
        charge += 3;
        if ((int32_t)need <= (int32_t)g_read32(node + 8))
            break;
        charge += 1;
        node = g_read32(node + 4);
    }
    charge += 2;
    if (node == 0) {
        g_charge(charge + 2 + 16);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    charge += 4;
    uint32_t rest = g_read32(node + 8) - need;
    g_set_gpr(27, rest);
    g_set_gpr(28, need);
    g_set_gpr(29, entry);
    g_set_gpr(31, node);
    if (rest < 0x40) {
        g_charge(charge + 3);
        g_set_gpr(3, g_read32(entry + 4));
        g_set_gpr(4, node);
        g_call(LIST_UNLINK);
        g_write32(entry + 4, g_gpr(3));
        charge = 2;
    } else {
        charge += 10;
        g_write32(node + 8, need);
        uint32_t split = node + need;
        g_set_gpr(30, split);
        g_write32(split + 8, rest);
        g_write32(split + 0, g_read32(node + 0));
        g_write32(split + 4, g_read32(node + 4));
        if (g_read32(split + 4) != 0) {
            charge += 2;
            g_write32(g_read32(split + 4) + 0, split);
        }
        charge += 3;
        if (g_read32(split + 0) != 0) {
            charge += 3;
            g_write32(g_read32(split + 0) + 4, split);
        } else {
            charge += 1;
            g_write32(entry + 4, split);
        }
    }
    g_charge(charge + 3);
    g_set_gpr(3, g_read32(entry + 8));
    g_set_gpr(4, node);
    g_call(LIST_PUSH_FRONT);
    g_write32(entry + 8, g_gpr(3));
    g_charge(3 + 16);
    G_RETURN(node + 0x20);
    for (int r = 27; r <= 31; r++)
        g_set_gpr(r, saved[r - 27]);
    g_set_gpr(1, sp);
}

// 80010930 (pool, address): gives back a block Pool_Alloc_80010830 handed out. Its node
// (address - 0x20) is unlinked from the used list (+8 = Unlink(+8, node)) and inserted
// in address order, merged with its neighbours, into the free list
// (+4 = InsertSortedMerge(+4, node)). Returns what InsertSortedMerge returns (the free
// list's new head), which the original leaves in r3. One path. Time: 18 before the first
// call, 4 before the second, 8 after. Callers (all direct): 800106D4, 8001FEF0, 8009F42C,
// 8009F438, 8018F8A8, 801ED38C.
// Frame 0x20: the back chain, the return address, pool at frame + 8, r31 and r30 saved
// at frame + 0x1C and + 0x18, address at frame + 0xC; r31 = the pool's record and r30 =
// the node during both calls.
void Pool_Free_80010930(void) {
    uint32_t pool = G_ARG(0), address = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    uint32_t saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_write32(frame + 8, pool);
    g_write32(frame + 0x1C, saved31);
    g_write32(frame + 0x18, saved30);
    g_write32(frame + 0xC, address);
    g_set_gpr(1, frame);
    uint32_t entry = g_read32(POOL_TABLE) + pool * 12;
    uint32_t node = address - 0x20;
    g_set_gpr(31, entry);
    g_set_gpr(30, node);
    g_charge(18);
    g_set_gpr(3, g_read32(entry + 8));
    g_set_gpr(4, node);
    g_call(LIST_UNLINK);
    g_write32(entry + 8, g_gpr(3));
    g_charge(4);
    g_set_gpr(4, node);
    g_set_gpr(3, g_read32(entry + 4));
    g_call(LIST_INSERT_SORTED_MERGE);
    g_write32(entry + 4, g_gpr(3));
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(8);
}
