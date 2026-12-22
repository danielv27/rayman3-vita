// Three functions of 800920BC-800925C8 on the doubly linked lists and the records of
// list_calls_r8d.c and call_wrappers_r7b.c (where they belong). Each takes an object and
// reaches its record with GetWord4_8006C4CC (the word at object + 4). What the records
// are, and what their bytes at +0x194 to +0x196 mean, is not known; the comments say
// what the code does with them, and a reading of it marked as a guess.
//
// Time: each block as the generated code charges it (tools/blocks.py); a callee passes
// its own time. Each builds the original's stack frame around its calls (since round
// 12; docs/NATIVE.md, "The stack frame"): the back chain and the return address on
// every path, the saved registers in their slots and holding the original's values
// during the calls, r1 lowered to the frame for the calls.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD_4_8006C4CC = 0x8006C4CC,
    LIST_PUSH_FRONT_80090078 = 0x80090078,
    RECORD_SET_BYTE_194_8009010C = 0x8009010C,
    LIST_REMOVE_80090140 = 0x80090140,
    RECORD_CLEAR_BYTE_194_8009020C = 0x8009020C,
    BYTE_195_IS_ONE_NOT_194_80092490 = 0x80092490,
    BYTE_195_IS_ZERO_NOT_194_800924DC = 0x800924DC,
};

static uint32_t get_word4(uint32_t object) {
    g_set_gpr(3, object);
    g_call(GET_WORD_4_8006C4CC);
    return g_gpr(3);
}

// The same for a call the original makes from one of two places (the bl at site).
static uint32_t get_word4_from(uint32_t object, uint32_t site) {
    g_set_gpr(3, object);
    g_call_from(GET_WORD_4_8006C4CC, site);
    return g_gpr(3);
}

// The original's prologue: the back chain at sp - size and the return address at
// sp + 4; r1 is not changed. Returns the frame's address.
static uint32_t write_frame(uint32_t sp, uint32_t size) {
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    return sp - size;
}

// 800920BC (object, node) -> list: moves node to the front of list = GetWord4 (object).
// A node has next at +4, previous at +8 and its list at +0xC; a list has its first node
// at +0, its last at +4 and a count at +8. First node is taken out of the list it is
// in: next's previous = node's previous (when next is not null), previous's next =
// node's next (when previous is not null), and when node's list is not null its count
// goes down by one and its first and last are moved off node (each compared with node
// after reading node's list again). Then node's next, previous, list and previous again
// are stored as 0. Then GetWord4 (object) is called before each use, six times in all
// (all with r3 = object): node's next = list's first, node's list = list; when list's
// last is 0 it becomes node, otherwise list's first node's previous becomes node; list's
// first = node; list's count goes up by one. Every field is read again where the
// original reads it again, so overlapping records behave as in the original.
// r3 is left as the last GetWord4 leaves it (list), as the original leaves it. Caller:
// 8004DF30 (in 8004DEE4; the only direct one).
// Time: 10, then + 2 when next is not null; 3, + 2 when previous is not null; 3, and
// when node's list is not null 7 + 4 and 2 for each of first and last that was node;
// then 7, 4, 3 before the first three calls, 3 + 2 before the fourth and 2 after it, 2
// and 3 before the last two, 10 after.
// Frame 0x10 bytes: r31 saved at +0xC, r30 at +8; r31 = node, r30 = object during the
// calls. The fourth call is the one at 80092190 (list's last 0) or 800921A0.
void List_MoveToFront_800920BC(void) {
    uint32_t object = G_ARG(0), node = G_ARG(1);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(10);
    uint32_t frame = write_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, node);
    g_write32(frame + 8, saved30);
    g_set_gpr(30, object);
    uint32_t next = g_read32(node + 4);
    if (next != 0) {
        g_charge(2);
        g_write32(next + 8, g_read32(node + 8));
    }
    g_charge(3);
    uint32_t prev = g_read32(node + 8);
    if (prev != 0) {
        g_charge(2);
        g_write32(prev + 4, g_read32(node + 4));
    }
    g_charge(3);
    uint32_t owner = g_read32(node + 0xC);
    if (owner != 0) {
        g_charge(7);
        g_write32(owner + 8, g_read32(owner + 8) - 1);
        uint32_t list = g_read32(node + 0xC);
        if (g_read32(list) == node) {
            g_charge(2);
            g_write32(list, g_read32(node + 4));
        }
        g_charge(4);
        list = g_read32(node + 0xC);
        if (g_read32(list + 4) == node) {
            g_charge(2);
            g_write32(list + 4, g_read32(node + 8));
        }
    }
    g_charge(7);
    g_write32(node + 4, 0);
    g_write32(node + 8, 0);
    g_write32(node + 0xC, 0);
    g_write32(node + 8, 0);
    g_set_gpr(1, frame);
    uint32_t list = get_word4(object);
    g_charge(4);
    g_write32(node + 4, g_read32(list));
    list = get_word4(object);
    g_charge(3);
    g_write32(node + 0xC, list);
    list = get_word4(object);
    g_charge(3);
    if (g_read32(list + 4) == 0) {
        g_charge(2);
        list = get_word4_from(object, 0x80092190);
        g_charge(2);
        g_write32(list + 4, node);
    } else {
        g_charge(2);
        list = get_word4_from(object, 0x800921A0);
        g_charge(2);
        g_write32(g_read32(list) + 8, node);
    }
    g_charge(2);
    list = get_word4(object);
    g_charge(3);
    g_write32(list, node);
    list = get_word4(object);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(10);
    g_write32(list + 8, g_read32(list + 8) + 1);
    G_RETURN(list);
}

// 800923DC (object, value) -> 0 or 1: r = GetWord4 (object) (called with r4 = value as
// it came); v = the low byte of value, signed. 0 when v is -1, or when it equals the
// signed byte at r + 0x195 (b). Otherwise b becomes the low byte of value when b is 0
// and v is 1, or when b is -1; for b above 0 or below -1 it is left. Then, when v is 1
// and the byte at r + 0x196 is 0, List_PushFront_80090078 (object) is called (with
// r4 = v, as the original leaves it), and 1 is returned. So +0x195 holds a state asked
// for (-1 none) that 80092528 (below) puts into effect, and +0x196 says whether the
// record is in the list (as List_PushFront and List_Remove keep it): a guess.
// Callers (all direct): 80037F24 and 80037F40 (in 80037F08), 80037F88 and 80037FA4 (in
// 80037F6C).
// Time: 8 before the call; after it 3 + 2 + 7 for v = -1 (20), 3 + 4 + 2 + 7 for v = b
// (24); otherwise 3 + 4 + 2, then 2 (b = 0, v not 1), 3 (b = 0, v = 1, stored), 1
// (b above 0), 5 (b = -1, stored), 4 (b below -1); then 3 + 1 + 7 for v not 1, 3 + 3 +
// 1 + 7 for v = 1 with the byte not 0, 3 + 3 + 2 before the push and 1 + 7 after.
// Frame 0x10 bytes: r31 saved at +0xC, r30 at +8; r31 = value, r30 = object during the
// calls.
void Record_SetPending195_800923DC(void) {
    uint32_t object = G_ARG(0), value = G_ARG(1);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(8);
    uint32_t frame = write_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, value);
    g_write32(frame + 8, saved30);
    g_set_gpr(30, object);
    g_set_gpr(1, frame);
    g_set_gpr(3, object);
    g_set_gpr(4, value);
    g_call(GET_WORD_4_8006C4CC);
    g_set_gpr(1, sp);
    uint32_t r = g_gpr(3);
    int32_t v = (int8_t)(uint8_t)value;
    g_charge(3);
    if (v == -1) {
        g_set_gpr(31, saved31);
        g_set_gpr(30, saved30);
        g_charge(2 + 7);
        G_RETURN(0);
        return;
    }
    g_charge(4);
    int32_t b = (int8_t)g_read8(r + 0x195);
    if (b == v) {
        g_set_gpr(31, saved31);
        g_set_gpr(30, saved30);
        g_charge(2 + 7);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    if (b == 0) {
        g_charge(2);
        if (v == 1) {
            g_charge(1);
            g_write8(r + 0x195, (uint8_t)value);
        }
    } else if (b > 0) {
        g_charge(1);
    } else {
        g_charge(1 + 2);
        if (b >= -1) {
            g_charge(2);
            g_write8(r + 0x195, (uint8_t)value);
        } else {
            g_charge(1);
        }
    }
    g_charge(3);
    if (v == 1) {
        g_charge(3);
        if (g_read8(r + 0x196) == 0) {
            g_charge(2);
            g_set_gpr(3, object);
            g_set_gpr(4, (uint32_t)v);
            g_set_gpr(1, frame);
            g_call(LIST_PUSH_FRONT_80090078);
            g_set_gpr(1, sp);
        }
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_charge(1 + 7);
    G_RETURN(1);
}

// 80092528 (object) -> the word at r + 0x188 as it was before the calls, or 0:
// r = GetWord4 (object). 0 when the byte at r + 0x196 is 0 (not in the list, as read in
// 800923DC above). Otherwise the word at r + 0x188 is read, then:
// Byte195IsOneNot194_80092490 (object) not 0 -> Record_SetByte194_8009010C (object);
// else Byte195IsZeroNot194_800924DC (object) not 0 -> Record_ClearByte194_8009020C
// (object) and List_Remove_80090140 (object). Last the byte at r + 0x195 becomes 0xFF
// (-1), through the r of the first call. So the state asked for at +0x195 is put into
// +0x194, a record whose state becomes 0 leaves the list, and the request is cleared: a
// guess, as above. All callees get r3 = object only. Caller: 80037FE4 (in 80037FD0; the
// only direct one).
// Time: 8 before the first call; after it 4 + 2 + 8 when the byte is 0 (22); otherwise
// 4 + 3, then 2 + 2 before the set and 1 + 3 + 8 after; or 2 + 2 before the second test
// and 2 after it, then 2 before the clear and 2 before the removal, 3 + 8 after it; or
// without a removal 3 + 8.
// Frame 0x20 bytes: r31 saved at +0x1C, r30 at +0x18, r29 at +0x14; r29 = object
// during the calls, r31 = r and r30 = the word at r + 0x188 from the second call on
// (both as they came during the first).
void Record_CommitPending195_80092528(void) {
    uint32_t object = G_ARG(0);
    uint32_t sp = g_gpr(1);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_charge(8);
    uint32_t frame = write_frame(sp, 0x20);
    g_write32(frame + 0x1C, saved31);
    g_write32(frame + 0x18, saved30);
    g_write32(frame + 0x14, saved29);
    g_set_gpr(29, object);
    g_set_gpr(1, frame);
    uint32_t r = get_word4(object);
    g_set_gpr(31, r);
    g_charge(4);
    if (g_read8(r + 0x196) == 0) {
        g_set_gpr(31, saved31);
        g_set_gpr(30, saved30);
        g_set_gpr(29, saved29);
        g_set_gpr(1, sp);
        g_charge(2 + 8);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    uint32_t result = g_read32(r + 0x188);
    g_set_gpr(30, result);
    g_set_gpr(3, object);
    g_call(BYTE_195_IS_ONE_NOT_194_80092490);
    g_charge(2);
    if ((int32_t)g_gpr(3) != 0) {
        g_charge(2);
        g_set_gpr(3, object);
        g_call(RECORD_SET_BYTE_194_8009010C);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, object);
        g_call(BYTE_195_IS_ZERO_NOT_194_800924DC);
        g_charge(2);
        if ((int32_t)g_gpr(3) != 0) {
            g_charge(2);
            g_set_gpr(3, object);
            g_call(RECORD_CLEAR_BYTE_194_8009020C);
            g_charge(2);
            g_set_gpr(3, object);
            g_call(LIST_REMOVE_80090140);
        }
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    g_charge(3 + 8);
    g_write8(r + 0x195, 0xFF);
    G_RETURN(result);
}
