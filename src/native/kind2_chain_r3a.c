// Functions over records whose first word is a kind and whose word at +0x1C links to a
// parent (the chain Chain1C_FindKind2 walks), and over the list whose head is the word
// at 803E8210 (GetWord803E8210; next node at +8, GetField08; node value at +4,
// GetField04). Batch r3a of decision 0004. All callees are already native; g_call runs
// them (docs/NATIVE.md, "A function that calls other functions"). What kind 2 means,
// what the list holds and what the records are is not known.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_FIELD04 = 0x8003CE24,           // GetField04
    GET_WORD_803E8210 = 0x8003CE2C,     // GetWord803E8210: the list head
    GET_FIELD08 = 0x8003CE3C,           // GetField08
    CHAIN1C_FIND_KIND2 = 0x8003CEF4,    // Chain1C_FindKind2
    ID_LIST_803F2CC0_FIND = 0x8004B0A0, // IdList803F2CC0_Find
    RECORD34_UNPACK = 0x8004CB64,       // Record34_Unpack_8004CB64
    GET_FIELD0 = 0x8004E07C,            // GetField0_8004E07C
    GET_FIELD0C_OR_ZERO = 0x8004ED44,   // GetField0COrZero
    LIST_HEAD = 0x803E8210,
};

// The original's stack frame (docs/NATIVE.md, "The stack frame"), as enter_frame,
// save_reg and load_reg in calls_r11d.c. The prologue's stwu and saved return address:
// the back chain at sp - size, g_lr() at sp + 4, r1 lowered to the frame. Returns the
// caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }

// lwz rN from its slot, as the epilogue does.
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// 8003CDB4: is a value (r3) in the list at 803E8210? Walks the nodes from the head
// (read directly, not through GetWord803E8210) along the word at +8, and calls
// GetField04 on each; returns 1 at the first whose result equals r3 (unsigned compare),
// 0 if none does.
// Time: 10 + 2 to the first test; per node 2 before the call and 2 after it, then 2 + 7
// on a match or 1 + 2 to the next test; at the end of the list 1 + 7.
// Frame 0x10 bytes: the back chain, the return address, r31 saved at +0xC and r30 at +8;
// r30 = the value and r31 = the node during the calls.
void List803E8210_Contains_8003CDB4(void) {
    uint32_t value = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    g_set_gpr(4, 0x803E0000);  // the original leaves this in r4 before the first call
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, value);
    uint32_t node = g_read32(LIST_HEAD);
    g_set_gpr(31, node);
    g_charge(10 + 2);
    while (node != 0) {
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_FIELD04);
        g_charge(2);
        if (g_gpr(3) == value) {
            g_charge(2 + 7);
            load_reg(31, frame + 0xC);
            load_reg(30, frame + 8);
            g_set_gpr(1, sp);
            G_RETURN(1);
            return;
        }
        node = g_read32(node + 8);
        g_set_gpr(31, node);
        g_charge(1 + 2);
    }
    g_charge(1 + 7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(0);
}

// 8003CF34: takes two record pointers (r3, r4) and a destination (r5). Returns 0 and
// does nothing else if r5 is 0 or if r3's chain has no kind-2 record (Chain1C_FindKind2).
// Otherwise takes the kind-2 record of r4's chain if there is one, else that of r3's;
// if the word at +0x24 of that record is 0, returns 0; else copies the three words at
// +0x34, +0x38, +0x3C of what it points to (floats, copied as bits via the stack, as
// lfs/stfs pairs do) to r5 +0, +4, +8 and returns 1. Reading them as a position is a
// guess.
// Time: 11 to the first test; 10 at the end on every path; 1 before the first call,
// 2 after it; 2 before the second, 2 after it, 1 more if it found a record; 3 for the
// test of +0x24; 13 for the copy.
// Frame 0x30 bytes: the back chain, the return address, r31, r30, r29, r28 saved at
// +0x2C, +0x28, +0x24, +0x20 (on every path); during the calls r31 = 0, r29 = r5,
// r28 = r4, and r30 = the first call's result during the second. The three words are
// copied through temporaries at +8, +0xC, +0x10, in the original's order.
static void leave_8003CF34(uint32_t sp, uint32_t frame) {
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    load_reg(28, frame + 0x20);
    g_set_gpr(1, sp);
}

void Kind2_GetVec34_8003CF34(void) {
    uint32_t second = G_ARG(1), dest = G_ARG(2);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, 0);
    save_reg(30, frame + 0x28);
    save_reg(29, frame + 0x24);
    g_set_gpr(29, dest);
    save_reg(28, frame + 0x20);
    g_set_gpr(28, second);
    if (dest == 0) {
        g_charge(11 + 10);
        leave_8003CF34(sp, frame);
        G_RETURN(0);
        return;
    }
    g_charge(11 + 1);
    g_call_from(CHAIN1C_FIND_KIND2, 0x8003CF60u);  // r3 is still the first record
    uint32_t record = g_gpr(3);
    g_set_gpr(30, record);
    g_charge(2);
    if (record == 0) {
        g_charge(10);
        leave_8003CF34(sp, frame);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    g_set_gpr(3, second);
    g_call_from(CHAIN1C_FIND_KIND2, 0x8003CF70u);
    g_charge(2);
    if (g_gpr(3) != 0) {
        record = g_gpr(3);
        g_charge(1);
    }
    uint32_t target = g_read32(record + 0x24);
    g_charge(3);
    if (target == 0) {
        g_charge(10);
        leave_8003CF34(sp, frame);
        G_RETURN(0);
        return;
    }
    uint32_t x = g_read32(target + 0x34);
    uint32_t y = g_read32(target + 0x38);
    g_write32(frame + 8, x);
    uint32_t z = g_read32(target + 0x3C);
    g_write32(frame + 0xC, y);
    g_write32(frame + 0x10, z);
    g_write32(dest, x);
    g_write32(dest + 4, y);
    g_write32(dest + 8, z);
    g_charge(13 + 10);
    leave_8003CF34(sp, frame);
    G_RETURN(1);
}

// 8003D674: takes a record (r3) and an id (r4) and returns 0 or 1. If r3 is not of kind
// 2, it is replaced by the first record of kind 2 along its +0x1C chain (r3 itself
// excluded); with none, the result is 1. Let A be the word at +0x20 of the structure
// the record's word at +4 points to; if A is 0, the result is 1. Otherwise:
// v = GetField0(A); m = GetField0COrZero(word at +4 of IdList803F2CC0_Find(id)); if
// the record is in the list at 803E8210 (GetField04 of a node equals it), 1. Then
// w = GetField0(word at +0x20 of what m's word at +4 points to); if w == v, 1. Then
// the n = word +0x50 entries of a list at word +0x48 of what w's word at +4 points to
// (next at +8) are searched for one whose first word equals v: the result is 1 if its
// word at +4 is non-zero and 0 if it is zero; with no such entry (or n = 0), 1.
// What the test means is not known.
// Time: by block, as the generated code charges it (see the comments in the body);
// 9 for the common exit.
// Frame 0x20 bytes: the back chain, the return address, r31, r30, r29, r28 saved at
// +0x1C, +0x18, +0x14, +0x10 (on every path); during the calls r28 = the record, r29 =
// the id, then the node; r30 = v, r31 = m, from where the original sets them.
static void leave_8003D674(uint32_t sp, uint32_t frame) {
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

void Kind2_CheckAgainstId_8003D674(void) {
    uint32_t record = G_ARG(0);
    uint32_t id = G_ARG(1);
    uint32_t result;
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, id);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, record);
    g_charge(12);
    if (g_read32(record) != 2) {
        uint32_t p = g_read32(record + 0x1C);
        g_charge(2);
        for (;;) {
            g_charge(2);  // null test
            if (p == 0) break;
            g_charge(3);  // kind test
            if (g_read32(p) == 2) break;
            p = g_read32(p + 0x1C);
            g_charge(1);
        }
        g_charge(3);
        record = p;
        g_set_gpr(28, record);
        if (record == 0) {
            g_charge(2 + 9);
            leave_8003D674(sp, frame);
            G_RETURN(1);
            return;
        }
    }
    uint32_t a = g_read32(g_read32(record + 4) + 0x20);
    g_charge(4);
    if (a == 0) {
        g_charge(1 + 9);
        leave_8003D674(sp, frame);
        G_RETURN(1);
        return;
    }
    g_charge(1);
    g_set_gpr(3, a);
    g_call_from(GET_FIELD0, 0x8003D6E8u);
    uint32_t v = g_gpr(3);
    g_set_gpr(30, v);
    g_charge(3);
    g_set_gpr(3, id);
    g_call(ID_LIST_803F2CC0_FIND);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 4));
    g_call(GET_FIELD0C_OR_ZERO);
    uint32_t m = g_gpr(3);
    g_set_gpr(31, m);
    g_charge(2);
    g_call(GET_WORD_803E8210);  // r3 is still m, as in the original
    uint32_t node = g_gpr(3);
    g_set_gpr(29, node);
    g_charge(2);
    for (;;) {
        g_charge(2);  // null test
        if (node == 0) break;
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_FIELD04);
        g_charge(2);
        if (record == g_gpr(3)) {
            g_charge(2 + 9);
            leave_8003D674(sp, frame);
            G_RETURN(1);
            return;
        }
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_FIELD08);
        node = g_gpr(3);
        g_set_gpr(29, node);
        g_charge(1);
    }
    g_charge(3);
    g_set_gpr(3, g_read32(g_read32(m + 4) + 0x20));
    g_call_from(GET_FIELD0, 0x8003D744u);
    uint32_t w = g_gpr(3);
    g_charge(2);
    if (v == w) {
        g_charge(2 + 9);
        leave_8003D674(sp, frame);
        G_RETURN(1);
        return;
    }
    uint32_t owner = g_read32(w + 4);
    uint32_t count = g_read32(owner + 0x50);
    uint32_t entry = g_read32(owner + 0x48);
    g_charge(7);
    result = 1;
    if (count != 0) {
        for (;;) {
            g_charge(3);
            if (g_read32(entry) == v) {
                result = g_read32(entry + 4) != 0;
                g_charge(5 + 9);
                leave_8003D674(sp, frame);
                G_RETURN(result);
                return;
            }
            entry = g_read32(entry + 8);
            g_charge(2);
            if (--count == 0) break;
        }
    }
    g_charge(1 + 9);
    leave_8003D674(sp, frame);
    G_RETURN(result);
}

// 8004CB9C: takes a record (r3) and three destinations (r4, r5, r6), which it passes on
// unchanged. If the record is of kind 2, returns Record34_Unpack_8004CB64 of the word at
// +0x1C of what its word at +4 points to (that function stores two bytes and a float
// through r4, r5, r6 and returns a byte, or returns 0 for a null pointer); otherwise
// returns 0.
// Time: 7 to the test; then 6 (other kinds), or 3 before the call and 1 + 6 after it.
// Frame 0x10 bytes: the back chain and the return address (on both paths), no saved
// register.
void Kind2_UnpackRecord_8004CB9C(void) {
    uint32_t record = G_ARG(0);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(7, 0);  // the original clears r7 first; it holds the result
    if (g_read32(record) != 2) {
        g_charge(7 + 6);
        g_set_gpr(1, sp);
        G_RETURN(0);
        return;
    }
    g_charge(7 + 3);
    g_set_gpr(3, g_read32(g_read32(record + 4) + 0x1C));
    g_call(RECORD34_UNPACK);
    g_charge(1 + 6);
    g_set_gpr(7, g_gpr(3));
    g_set_gpr(1, sp);
}
