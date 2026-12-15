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
void ListAtC_AppendFlagged_8008F6D0(void) {
    uint32_t first = G_ARG(0);
    g_charge(11);
    g_set_gpr(3, G_ARG(1));
    g_call(GET_WORD4);
    g_charge(2 + 2);
    uint32_t node = g_read32(g_gpr(3) + 0xC);
    uint32_t count = 0;
    while (node != 0) {
        g_charge(3);
        uint32_t object = g_read32(node);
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
        }
        g_charge(1 + 2);
        node = g_read32(node + 4);
    }
    g_charge(10);
    G_RETURN(count);
}
