// A function that walks a singly linked list of nodes (+0: an object, +4: the next
// node, 0 at the end) and hands objects to TrackedList_Append (80152888, tracked_list.c).
// It belongs with the tracked-list code (tracked_list.c, gli_tracked_fields.c).
//
// What the list and its owner are is not known. TrackedList_Append ignores its r3; the
// function passes its own first argument there, as the original does.
//
// Time: charged by block as the generated code does; the block with a `bl` is charged
// before the call and the callees pass their own time.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD4 = 0x8006C4CC,
    TRACKED_LIST_APPEND = 0x80152888,
    GET_BYTE_B1 = 0x80152DC8,
};

// 8008F6D0 (r3, owner) -> count. Takes the word at +4 of owner (GetWord4_8006C4CC), then
// walks the list starting at the word at +0xC of that, and appends each node's object
// whose byte at +0xB1 (GetByteB1) has bit 1 (0x02) set. Returns how many times it called
// the append (which does nothing once the tracked list is full, and is still counted).
// Time: 11 before the first call, 2 + 2 to the first test; per node 3 before GetByteB1,
// 2 after, 3 + 1 around the append when the bit is set, 1 + 2 to the next test; 10 at
// the end.
// Frame 0x20 bytes: the back chain, the return address, r31, r30, r29, r28 saved at
// +0x1C, +0x18, +0x14, +0x10; during the calls r31 = the count, r30 = the node, r29 =
// the node's object, r28 = r3 as it came (from where the original sets them).
void ListAtC_AppendFlagged_8008F6D0(void) {
    uint32_t first = G_ARG(0);
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    uint32_t saved[4];  // r28..r31 as they came
    for (int r = 28; r < 32; r++) saved[r - 28] = g_gpr(r);
    g_write32(frame + 0x1C, saved[3]);
    g_set_gpr(31, 0);
    g_write32(frame + 0x18, saved[2]);
    g_write32(frame + 0x14, saved[1]);
    g_write32(frame + 0x10, saved[0]);
    g_set_gpr(28, first);
    g_set_gpr(1, frame);
    g_charge(11);
    g_set_gpr(3, G_ARG(1));
    g_call(GET_WORD4);
    g_charge(2 + 2);
    uint32_t node = g_read32(g_gpr(3) + 0xC);
    g_set_gpr(30, node);
    uint32_t count = 0;
    while (node != 0) {
        g_charge(3);
        uint32_t object = g_read32(node);
        g_set_gpr(29, object);
        g_set_gpr(3, object);
        g_call(GET_BYTE_B1);
        g_charge(2);
        if (g_gpr(3) & 2) {
            g_charge(3);
            g_set_gpr(3, first);
            g_set_gpr(4, object);
            g_call(TRACKED_LIST_APPEND);
            g_charge(1);
            count++;
            g_set_gpr(31, count);
        }
        g_charge(1 + 2);
        node = g_read32(node + 4);
        g_set_gpr(30, node);
    }
    g_charge(10);
    for (int r = 28; r < 32; r++) g_set_gpr(r, saved[r - 28]);
    g_set_gpr(1, sp);
    G_RETURN(count);
}
