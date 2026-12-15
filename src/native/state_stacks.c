// Two small stacks kept by one module of the game (the code around 80093000-80097000),
// and the copy used to fill the second one.
//
// Pointer stack: up to 50 guest pointers in a table at 80436CB4, with its depth at
// 805D8AC0. After every push or pop the entry now on top is copied into two globals,
// 805D8AC8 and 805D938C. The pushed pointers seen in the scripted run are object field
// addresses (+0x24 of some object); what they point to is not established.
//
// Record stack: 84-byte (0x54) records in a table at 80437E38, depth at 805D8AC4,
// address of the top record at 805D8AB8. The reset to one record (800951A0) is in
// module_8009_calls_r3c.c. What the records hold is not established.
#include "guest/guest.h"
#include "native.h"

enum {
    PTR_STACK = 0x80436CB4,      // u32[50]
    PTR_DEPTH = 0x805D8AC0,      // s32
    PTR_TOP_A = 0x805D8AC8,      // u32: copy of the top entry
    PTR_TOP_B = 0x805D938C,      // u32: another copy of the top entry
    PTR_STACK_SIZE = 50,
    RECORD_STACK = 0x80437E38,   // 84-byte records
    RECORD_DEPTH = 0x805D8AC4,   // u32
    RECORD_TOP = 0x805D8AB8,     // address of the top record
    RECORD_SIZE = 0x54,
};

// Copies the top entry into the two globals. With an empty stack this reads the word
// just before the table, as the original does.
static void publish_top(int32_t depth) {
    uint32_t top = g_read32(PTR_STACK + 4 * (uint32_t)depth - 4);
    g_write32(PTR_TOP_A, top);
    g_write32(PTR_TOP_B, top);
}

// 80095158: push(pointer). Returns 0 if the stack is full (depth 50), else 1.
void PtrStack_Push(void) {
    uint32_t pointer = G_ARG(0);
    int32_t depth = (int32_t)g_read32(PTR_DEPTH);
    g_charge(depth == PTR_STACK_SIZE ? 5 : 16);
    if (depth == PTR_STACK_SIZE) {
        G_RETURN(0);
        return;
    }
    g_write32(PTR_DEPTH, (uint32_t)(depth + 1));
    g_write32(PTR_STACK + 4 * (uint32_t)depth, pointer);
    publish_top(depth + 1);
    G_RETURN(1);
}

// 80095118: pop(). No arguments. Returns 0 if the stack is empty, else 1. The popped
// value is not returned; the new top is published.
void PtrStack_Pop(void) {
    int32_t depth = (int32_t)g_read32(PTR_DEPTH);
    g_charge(depth == 0 ? 5 : 14);
    if (depth == 0) {
        G_RETURN(0);
        return;
    }
    g_write32(PTR_DEPTH, (uint32_t)(depth - 1));
    publish_top(depth - 1);
    G_RETURN(1);
}

// 8009528C: pop() for the record stack. No arguments. Returns 0 if the depth is 0, else
// lowers it by one, points RECORD_TOP at the record now on top and returns 1. Popping
// the last record leaves RECORD_TOP one record before the table, as the original does.
void RecordStack_Pop(void) {
    uint32_t depth = g_read32(RECORD_DEPTH);
    g_charge(depth == 0 ? 5 : 15);
    if (depth == 0) {
        G_RETURN(0);
        return;
    }
    depth -= 1;
    g_write32(RECORD_DEPTH, depth);
    g_write32(RECORD_TOP, RECORD_STACK + (depth - 1) * RECORD_SIZE);
    G_RETURN(1);
}

// 800787DC: copy(to, from), 84 bytes as 21 words, front to back. Returns nothing. Used
// for these records (and for records that sit next to each other in other tables).
// The original reads two words, then writes two, ten times, then moves the last word;
// the order is kept so that overlapping records come out the same.
void Record84_Copy(void) {
    g_charge(58);
    uint32_t to = G_ARG(0), from = G_ARG(1);
    for (uint32_t i = 0; i < RECORD_SIZE - 4; i += 8) {
        uint32_t first = g_read32(from + i), second = g_read32(from + i + 4);
        g_write32(to + i, first);
        g_write32(to + i + 4, second);
    }
    g_write32(to + RECORD_SIZE - 4, g_read32(from + RECORD_SIZE - 4));
}
