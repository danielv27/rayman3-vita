// Five functions of 8002C868-80042010 that walk an array or a linked list: two leaves (a
// test for certain values in an array of halfwords, a number looked up in a list) and
// three that call other functions (two list searches and a byte set in one or all of a
// record's entries).
// Which structures they serve is not known; only the offsets are.
//
// Time: as the generated code charges the blocks (tools/blocks.py; a multiply by a
// constant counts 3, mtlr 2); none of these loops is in a loop helper. For the three
// that call (docs/NATIVE.md, "A function that calls other functions"): their own blocks
// only, the block with the call charged before it; each builds the original's stack
// frame on every path (docs/NATIVE.md, "The stack frame"). Callers named
// are every direct `bl` site in the binary (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

enum {
    GLOBAL_803E8204_80030F5C = 0x80030F5C,   // () -> the word at 803E8204
    CHAIN_FIRST_MARKED_80030F6C = 0x80030F6C,  // (node, all): with all 0 -> the word at node
    FLAGS30_SET_OR_CLEAR_8003335C = 0x8003335C,  // (p, clear): bits 0x83 of the word at p + 0x30
    GET_WORD_0C_80041FF8 = 0x80041FF8,       // (p) -> the word at p + 0xC
    LIST_801FA418 = 0x801FA418,              // its word at +4 is the first node of a list
};

// stwu r1, -size(r1) and the return address at sp + 4, as the prologue writes them;
// r1 = the frame. Returns the caller's sp.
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

// 8002C868 (p) -> 1 when one of the n signed halfwords of the array the word at p + 0xC
// points to is 1, 7 or 8, else 0; n is the signed halfword at p + 2. The search stops at
// the first one found. The pointer is read again for every element, as in the original.
// (The array is the one 8002D928 in small_getters_r8a.c reads; what the values 1, 7 and
// 8 are is not known.) Caller: 8002C92C. Time: 7, then for each element passed over 12
// when it is below 7 and 11 when it is 9 or more, then 2 at the end of the array; or at
// the element found 8 (it is 1, or 7 or 8: the two ways cost the same).
void HalfArray0C_Has1Or7Or8_8002C868(void) {
    uint32_t p = G_ARG(0);
    int32_t count = (int16_t)g_read16(p + 2);
    unsigned charge = 7;
    for (int32_t i = 0; i < count; i++) {
        int32_t value = (int16_t)g_read16(g_read32(p + 0xC) + (uint32_t)i * 2);
        if (value == 1 || value == 7 || value == 8) {
            g_charge(charge + 8);
            G_RETURN(1);
            return;
        }
        charge += value < 7 ? 12 : 11;
    }
    g_charge(charge + 2);
    G_RETURN(0);
}

// 80031208 (p) -> 1 or 0. n = the word at (the word at p + 4) + 8, signed. 1 when n is
// 0x10000 or more; else 1 when a node of the list from the word at 801FA41C (linked
// through the word at +0 of each node) has the same n, found the same way from the word
// at +0x10 of the node (the node's own p, it seems); else 0. Callers: 8004E888,
// 8004E8EC, 8004E940, 8004E9B8, 8010A7EC, 8011239C. Time: 7 for a large n; else 11,
// then 8 for each node passed over, then 2 at the end of the list or 7 at the node
// found.
void NumberLargeOrInList_80031208(void) {
    uint32_t p = G_ARG(0);
    int32_t n = (int32_t)g_read32(g_read32(p + 4) + 8);
    if (n >= 0x10000) {
        g_charge(7);
        G_RETURN(1);
        return;
    }
    unsigned charge = 11;
    for (uint32_t node = g_read32(LIST_801FA418 + 4); node != 0; node = g_read32(node)) {
        uint32_t other = g_read32(node + 0x10);
        if (n == (int32_t)g_read32(g_read32(other + 4) + 8)) {
            g_charge(charge + 7);
            G_RETURN(1);
            return;
        }
        charge += 8;
    }
    g_charge(charge + 2);
    G_RETURN(0);
}

// 80030EDC (p) -> 1 or 0. When bit 0x40 of the byte at ((the word at (the word at
// p + 4) + 4) + 0x29) is clear: 0, and nothing is called. Else it walks the chain that
// starts at Global803E8204_80030F5C () and goes on with Chain_FirstMarked10_80030F6C
// (node, 0), which is the word at +0 of the node, to its end; the result is 1 when some
// node has p in its word at +0xC and 1 in its byte at +0x10. The walk does not stop at
// the node found. The first call is made with r3 holding the pointer whose byte was
// tested, as the original has it (the callee takes no argument). Callers: 8004E2EC,
// 80105460. Time: 20 with the bit clear; else 13 before the first call, 3 after it, and
// for each node 3 when its word at +0xC is not p, 6 when it is and the byte is not 1,
// 7 when both match, then 2 before the call and 2 after it; 8 at the end.
// Frame 0x10: back chain, return address, r31 at +0xC and r30 at +8, on both paths
// (r31 = the result so far, r30 = p during the calls).
void ChainHasOwnerWithByte1_80030EDC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, 0);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    uint32_t q = g_read32(g_read32(p + 4) + 4);
    uint32_t found = 0;
    if ((g_read8(q + 0x29) & 0x40) == 0) {
        g_charge(20);
        G_RETURN(0);
        load_reg(31, frame + 0xC);
        load_reg(30, frame + 8);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(13);
    g_set_gpr(3, q);
    g_call_from(GLOBAL_803E8204_80030F5C, 0x80030F0C);
    g_charge(3);
    uint32_t node;
    while ((node = g_gpr(3)) != 0) {
        if (g_read32(node + 0xC) != p) {
            g_charge(3 + 2);
        } else if (g_read8(node + 0x10) != 1) {
            g_charge(6 + 2);
        } else {
            found = 1;
            g_set_gpr(31, 1);
            g_charge(7 + 2);
        }
        g_set_gpr(4, 0);
        g_call_from(CHAIN_FIRST_MARKED_80030F6C, 0x80030F34);
        g_charge(2);
    }
    g_charge(8);
    G_RETURN(found);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80033398 (p, index, value): r = the word at (the word at p + 4); the word at r + 0x94
// points to records of 0x8C bytes and the word at r + 0x98 is how many there are.
// Nothing when there are no records (the pointer 0). With index (a halfword) 0xFFFF,
// every record is set, else the record of that index alone (not checked against the
// number): the low byte of value goes to the record's byte at +0x8B, and
// Flags30_SetOrClearBits83_8003335C (q, value) is called with q the record's word at +4
// or, when that is 0, its word at +0. (So value 0 sets bits 0x83 of q's flags and
// anything else clears them, and the byte remembers which; what they switch is not
// known.) The original leaves in r3 what its last call left, or r when it called
// nothing; both direct callers (8011E69C, 8011E6B0) set r3 again right after the call,
// so this is VOID, with r3 set the same way all the same. Time: 22 with no records. One
// record: 13 + 4 + 8 + 1 + 2 before the call (28), 1 + 9 after it. All records: 19
// before the loop, 2 for each test of the loop, 7 before each call and 2 after it, 9 at
// the end.
// Frame 0x20: back chain, return address, r31 at +0x1C, r30 +0x18, r29 +0x14, r28 +0x10,
// on every path. During the calls r28 = value, r30 = the record (the first record for
// one index), r31 = the number of records, and r29 the loop's count of records done
// (for one index r29 is left as it came). The two calls name their sites.
void Records8C_SetByte8BAndFlags_80033398(void) {
    uint32_t p = G_ARG(0), index = G_ARG(1) & 0xFFFF, value = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, value);
    uint32_t r = g_read32(g_read32(p + 4));
    uint32_t record = g_read32(r + 0x94);
    g_set_gpr(30, record);
    g_set_gpr(3, r);
    if (record == 0) {
        g_charge(22);
        load_reg(31, frame + 0x1C);
        load_reg(30, frame + 0x18);
        load_reg(29, frame + 0x14);
        load_reg(28, frame + 0x10);
        g_set_gpr(1, sp);
        return;
    }
    uint32_t count = g_read32(r + 0x98);
    g_set_gpr(31, count);
    if (index != 0xFFFF) {
        g_charge(28);
        record += index * 0x8C;
        g_write8(record + 0x8B, (uint8_t)value);
        uint32_t q = g_read32(record + 4);
        if (q == 0)
            q = g_read32(record);
        g_set_gpr(3, q);
        g_set_gpr(4, value);
        g_call_from(FLAGS30_SET_OR_CLEAR_8003335C, 0x80033400);
        g_charge(10);
        load_reg(31, frame + 0x1C);
        load_reg(30, frame + 0x18);
        load_reg(29, frame + 0x14);
        load_reg(28, frame + 0x10);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(19);
    for (uint32_t i = 0; i < count; i++) {
        g_charge(2 + 7);
        g_set_gpr(29, i);
        g_set_gpr(30, record);
        g_write8(record + 0x8B, (uint8_t)value);
        uint32_t q = g_read32(record + 4);
        if (q == 0)
            q = g_read32(record);
        g_set_gpr(3, q);
        g_set_gpr(4, value);
        g_call_from(FLAGS30_SET_OR_CLEAR_8003335C, 0x8003342C);
        g_charge(2);
        record += 0x8C;
    }
    g_charge(2 + 9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 80042010 (p, key) -> the first node of the list from the word at p + 0x60 (linked
// through the word at +0 of each node) for which GetWord0C_80041FF8 (node), the word at
// node + 0xC, is key; 0 when there is none. Callers: 80057C00, 80058114, 80058510.
// Time: 10 before the first node; for each node 2 before the call, then 2 + 1 + 2 when
// it is not the one; 2 + 2 + 7 at the node found, or 1 + 7 at the end of the list.
// Frame 0x10: back chain, return address, r31 at +0xC and r30 at +8, on every path
// (r31 = node, r30 = key during the calls).
void List60_FindByWord0C_80042010(void) {
    uint32_t p = G_ARG(0), key = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, key);
    uint32_t node = g_read32(p + 0x60);
    g_charge(10);
    while (node != 0) {
        g_charge(2);
        g_set_gpr(31, node);
        g_set_gpr(3, node);
        g_call_from(GET_WORD_0C_80041FF8, 0x80042034);
        if (g_gpr(3) == key) {
            g_charge(2 + 2 + 7);
            G_RETURN(node);
            load_reg(31, frame + 0xC);
            load_reg(30, frame + 8);
            g_set_gpr(1, sp);
            return;
        }
        g_charge(2 + 1 + 2);
        node = g_read32(node);
    }
    g_charge(1 + 7);
    G_RETURN(0);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}
