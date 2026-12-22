// Functions of round 8 batch d that call other game functions, all of them native
// already: GetWord4_8006C4CC, ReadWord_8007E66C, GetField04_04_20 and the empty
// 800EBA74. Four of them keep a doubly linked list of objects.
//
// The list (shown by the code of 80090078 and 80090140): its first object is the word
// at 805D8A6C, its last the word at 805D8A68, and the 16-bit number of objects is at
// 805D8A70. An object is linked through the structure its word at +4 points to
// (GetWord4_8006C4CC), here called its record: the record's word at +0x184 is the next
// object (towards the last), the word at +0x188 the one before, and the byte at +0x196
// is 1 while the object is in the list. What the objects are and what the list is for
// is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each builds the original's stack frame
// on every path (docs/NATIVE.md, "The stack frame"). Callers named are all direct
// callers (tools/blocks.py --callers).
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD4_8006C4CC = 0x8006C4CC,        // (p) -> the word at p + 4
    READ_WORD_8007E66C = 0x8007E66C,        // (p) -> the word at p
    GET_FIELD_04_04_20_8004ED7C = 0x8004ED7C,  // (p) -> the word at +0x20 of **(p + 4) + 4
    NOTHING_800EBA74 = 0x800EBA74,          // a bare return
    LIST_TAIL_805D8A68 = 0x805D8A68,        // .sbss (r13 - 0x6518): the last object
    LIST_HEAD_805D8A6C = 0x805D8A6C,        // .sbss (r13 - 0x6514): the first object
    LIST_COUNT_805D8A70 = 0x805D8A70,       // .sbss (r13 - 0x6510): 16 bits
    TABLE_80228058 = 0x80228058,            // stored by 800EB93C; not read here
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

// 800889F4 (p) -> 1 or 0: q = the word at p + 4; 0 when q is null (nothing is called),
// otherwise 1 when ReadWord_8007E66C (q) returns exactly 1, else 0. Callers: 800882C8
// (in 800882A8), 8011D4B8 (in 8011D340), 80129BDC and 80129C1C (in 80129B00).
// Time: 15 for a null q; otherwise 10 before the call, then 10 for 1 and 9 for 0.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = 0 during the call), on
// every path.
void Word4ReadsOne_800889F4(void) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, 0);
    uint32_t q = g_read32(G_ARG(0) + 4);
    if (q == 0) {
        g_charge(15);
        G_RETURN(0);
        load_reg(31, frame + 0xC);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(10);
    g_set_gpr(3, q);
    g_call(READ_WORD_8007E66C);
    if (g_gpr(3) == 1) {
        g_charge(10);
        G_RETURN(1);
    } else {
        g_charge(9);
        G_RETURN(0);
    }
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8008AE10 (p) -> 1 when the top bit (0x80000000) of GetField04_04_20 (p) is set, else
// 0. The callee is called with the registers as they come. Callers: 8008065C (in
// 8008053C), 80083B4C, 80083C50 and 80084250 (in 800832FC), 800863E8 (in 800862F4).
// Time: 4 before the call, 10 after. Frame 0x10: back chain, return address.
void Field04_04_20_TopBit_8008AE10(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(GET_FIELD_04_04_20_8004ED7C);
    g_charge(10);
    G_RETURN((g_gpr(3) & 0x80000000u) != 0 ? 1 : 0);
    g_set_gpr(1, sp);
}

// 80090078 (object) -> see below: puts object at the front of the list, unless its
// record says it is in the list already (byte at +0x196 not 0; then nothing is
// written). In order: when the list has a first object, that object's record gets
// object as the one before it (GetWord4 is called for it), the record of object gets
// the first object as its next (the word at 805D8A6C, read again), and 805D8A6C becomes
// object; when the list is empty, 805D8A6C and 805D8A68 both become object and the
// record's next becomes 0. Then the record's "before" becomes 0, its byte at +0x196
// becomes 1, and the 16-bit count at 805D8A70 goes up by one.
// r3 is left as the original leaves it: the record when object was in the list
// already, otherwise the count as it was before (16 bits, zero-extended). The only
// caller, 80092470 (in 800923DC), sets r3 itself afterwards; declared INT all the same.
// Time: 7 before the first call, 4 after; then 7 when already in the list; otherwise 3,
// and with a first object 1 before the second call and 5 after, without one 4; then 7
// and 7.
// Frame 0x10: back chain, return address, r31 at +0xC and r30 at +8 (r30 = object
// during the calls, r31 = record during the second), on every path.
void List_PushFront_80090078(void) {
    uint32_t object = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, object);
    g_charge(7);
    g_call_from(GET_WORD4_8006C4CC, 0x80090090);
    uint32_t record = g_gpr(3);
    g_set_gpr(31, record);
    g_charge(4);
    if (g_read8(record + 0x196) != 0) {
        g_charge(7);
        G_RETURN(record);
        load_reg(31, frame + 0xC);
        load_reg(30, frame + 8);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(3);
    uint32_t first = g_read32(LIST_HEAD_805D8A6C);
    if (first != 0) {
        g_charge(1);
        g_set_gpr(3, first);
        g_call_from(GET_WORD4_8006C4CC, 0x800900B0);
        g_charge(5);
        g_write32(g_gpr(3) + 0x188, object);
        g_write32(record + 0x184, g_read32(LIST_HEAD_805D8A6C));
        g_write32(LIST_HEAD_805D8A6C, object);
    } else {
        g_charge(4);
        g_write32(LIST_HEAD_805D8A6C, object);
        g_write32(LIST_TAIL_805D8A68, object);
        g_write32(record + 0x184, 0);
    }
    g_charge(7 + 7);
    g_write32(record + 0x188, 0);
    g_write8(record + 0x196, 1);
    uint32_t count = g_read16(LIST_COUNT_805D8A70);
    g_write16(LIST_COUNT_805D8A70, (uint16_t)(count + 1));
    G_RETURN(count);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8009010C (object) -> its record (GetWord4): makes the byte at +0x194 of the record 1,
// storing only when it is not 1 already (the byte is zero-extended and compared for equality). What the byte
// says is not known (Byte195IsOneNot194_80092490 compares it with the byte at +0x195).
// The only caller, 80092578 (in 80092528), does not read r3 afterwards; declared INT,
// with r3 as the original leaves it. Time: 4 before the call; after it 8 when the byte
// is 1 already, 10 when it is stored. Frame 0x10: back chain, return address.
void Record_SetByte194_8009010C(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(GET_WORD4_8006C4CC);
    uint32_t record = g_gpr(3);
    if (g_read8(record + 0x194) == 1) {
        g_charge(8);
    } else {
        g_charge(10);
        g_write8(record + 0x194, 1);
    }
    g_set_gpr(1, sp);
}

// 80090140 (object) -> see below: takes object out of the list, unless its record says
// it is not in it (byte at +0x196 is 0; then nothing is written). In order, with next
// and before the record's words at +0x184 and +0x188:
// - next not null: the record of next gets before as its "before" (before is read
//   first, then GetWord4 is called for next). Next null: 805D8A68 (the last object)
//   becomes before, and when before is not null its record gets 0 as its next.
// - before, read again, not null: the record of before gets next (read again, before
//   the call) as its next. Before null: 805D8A6C (the first object) becomes next (read
//   again), and when that is not null its record gets 0 as its "before".
// - the record's +0x188 and +0x184 become 0, in that order, its byte at +0x196 becomes
//   0, and the 16-bit count at 805D8A70 goes down by one.
// r3 is left as the original leaves it: the record when object was not in the list,
// otherwise the count as it was before (16 bits, zero-extended). The only caller,
// 8009259C (in 80092528), sets r3 itself afterwards; declared INT all the same.
// Time: 6 before the first call, 4 after; then 7 when not in the list. Otherwise 3;
// next not null 2 before the call and 2 after, next null 4 and, before not null, 2
// before the call and 1 after; then 3; before not null 2 before the call and 2 after,
// before null 4 and, next not null, 2 before the call and 1 after; then 7 and 7.
// Frame 0x10: back chain, return address, r31 at +0xC and r30 at +8, on every path;
// r30 = record after the first call; r31 during the others = before, 0, next and 0 in
// the order they are written below. Each call names its site (five calls of one callee).
void List_Remove_80090140(void) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_charge(6);
    g_call_from(GET_WORD4_8006C4CC, 0x80090154);
    uint32_t record = g_gpr(3);
    g_set_gpr(30, record);
    g_charge(4);
    if (g_read8(record + 0x196) == 0) {
        g_charge(7);
        G_RETURN(record);
        load_reg(31, frame + 0xC);
        load_reg(30, frame + 8);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(3);
    uint32_t next = g_read32(record + 0x184);
    if (next != 0) {
        g_charge(2);
        uint32_t before = g_read32(record + 0x188);
        g_set_gpr(31, before);
        g_set_gpr(3, next);
        g_call_from(GET_WORD4_8006C4CC, 0x80090178);
        g_charge(2);
        g_write32(g_gpr(3) + 0x188, before);
    } else {
        g_charge(4);
        uint32_t before = g_read32(record + 0x188);
        g_write32(LIST_TAIL_805D8A68, before);
        if (before != 0) {
            g_charge(2);
            g_set_gpr(31, 0);
            g_set_gpr(3, before);
            g_call_from(GET_WORD4_8006C4CC, 0x80090198);
            g_charge(1);
            g_write32(g_gpr(3) + 0x184, 0);
        }
    }
    g_charge(3);
    uint32_t before = g_read32(record + 0x188);
    if (before != 0) {
        g_charge(2);
        next = g_read32(record + 0x184);
        g_set_gpr(31, next);
        g_set_gpr(3, before);
        g_call_from(GET_WORD4_8006C4CC, 0x800901B0);
        g_charge(2);
        g_write32(g_gpr(3) + 0x184, next);
    } else {
        g_charge(4);
        next = g_read32(record + 0x184);
        g_write32(LIST_HEAD_805D8A6C, next);
        if (next != 0) {
            g_charge(2);
            g_set_gpr(31, 0);
            g_set_gpr(3, next);
            g_call_from(GET_WORD4_8006C4CC, 0x800901D0);
            g_charge(1);
            g_write32(g_gpr(3) + 0x188, 0);
        }
    }
    g_charge(7 + 7);
    g_write32(record + 0x188, 0);
    g_write32(record + 0x184, 0);
    g_write8(record + 0x196, 0);
    uint32_t count = g_read16(LIST_COUNT_805D8A70);
    g_write16(LIST_COUNT_805D8A70, (uint16_t)(count - 1));
    G_RETURN(count);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8009020C (object) -> its record (GetWord4): makes the byte at +0x194 of the record 0,
// storing only when it is not 0 already. The counterpart of 8009010C. The only caller,
// 80092594 (in 80092528), sets r3 itself afterwards; declared INT, with r3 as the
// original leaves it. Time: 4 before the call; after it 8 when the byte is 0 already,
// 10 when it is stored. Frame 0x10: back chain, return address.
void Record_ClearByte194_8009020C(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(GET_WORD4_8006C4CC);
    uint32_t record = g_gpr(3);
    if (g_read8(record + 0x194) == 0) {
        g_charge(8);
    } else {
        g_charge(10);
        g_write8(record + 0x194, 0);
    }
    g_set_gpr(1, sp);
}

// 80092394 (object) -> the byte at +0x7C of its record (GetWord4), zero-extended.
// Beside Word4Field188_80090248 (call_wrappers_r7b.c). Callers: 800356B8 and 80035704
// (in 80035434), 8010C9C8 (in 8010C8A8). Time: 4 before the call, 6 after.
// Frame 0x10: back chain, return address.
void Word4Byte7C_80092394(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(GET_WORD4_8006C4CC);
    g_charge(6);
    G_RETURN(g_read8(g_gpr(3) + 0x7C));
    g_set_gpr(1, sp);
}

// 800EB93C (p) -> p: stores the address 80228058 in the word at p + 0x1C, then calls
// the empty 800EBA74 with r3 = p + 4 (and r4 = 80230000, the half-built address, as the
// original leaves it). 29 direct callers, each near the start of a small function
// (800DED50 in 800DED3C is the first, 800EB624 in 800EB610 the last). An object's
// set-up that stores the address of its table of functions and sets up a member at +4
// whose own set-up is empty, by the look of it (a C++ constructor); that reading, and
// what is at 80228058, is a guess. Time: 10 before the call, 7 after.
// Frame 0x10: back chain, return address, r31 at +0xC (r31 = p during the call).
void StoreTable80228058_800EB93C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(10);
    g_write32(p + 0x1C, TABLE_80228058);
    g_set_gpr(4, 0x80230000u);
    g_set_gpr(3, p + 4);
    g_call(NOTHING_800EBA74);
    g_charge(7);
    G_RETURN(p);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}
