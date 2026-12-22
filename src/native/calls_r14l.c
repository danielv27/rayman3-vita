// Round 14 batch l: functions of 8018BBD4-80194A24 that call other game functions, many
// of which can make the thread sleep or give way to another (tools/g_call_check.py:
// `switch`). Several work on the sorted containers of tree_r14l.c (a node's word +0 is
// its left child, +4 its parent, +8 its right child, the end node is 80238FC8); the
// others create objects in loops, run a queue, or pick a call by a state byte. What the
// objects are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block that ends
// in a call is charged before the call, the callee passes its own time; `mtlr` counts 2
// and `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Frames: each function builds its original's stack frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there,
// temporaries whose address goes to a callee in the original's place; at the end the
// saved registers are loaded back from their slots, as the original does, and r1 is put
// back. Every call names its site (g_call_from), so a callee called from a loop or from
// two places gets the return address the original's bl leaves. Registers the original
// does not set before a call are left as the previous callee left them. Functions whose
// r3 is whatever the last callee leaves are declared INT and leave it so.
#include "guest/guest.h"
#include "native.h"

enum {
    DELETE_80010508 = 0x80010508,          // (p): frees p, by its use after a destructor
    CALL_8001EB04 = 0x8001EB04,
    SET_PAIR_80053794 = 0x80053794,        // (a, b): writes a and b into 803F2EA8's block
    ARGUMENT2_801861D0 = 0x801861D0,
    ARGUMENT2_801861D4 = 0x801861D4,       // (a, b) -> b
    CHECK_EQUAL_8018764C = 0x8018764C,     // (&a, &b) -> 1 when the words differ, else 0
    CALL_80187B28 = 0x80187B28,
    CALL_801881B0 = 0x801881B0,
    CALL_801886D4 = 0x801886D4,
    CALL_8018B868 = 0x8018B868,            // (object, key, value): sets the object up
    CALL_8018B920 = 0x8018B920,            // (object, flag): destroys object, by its shape
    CALL_8018B9E4 = 0x8018B9E4,
    TREE_FIRST_8018C360 = 0x8018C360,
    TREE_CALL_8018C384 = 0x8018C384,
    TREE_CALL_8018C3B4 = 0x8018C3B4,
    TREE_FIND_8018CA40 = 0x8018CA40,
    TREE_CALL_8018CAEC = 0x8018CAEC,
    TREE_CALL_8018CB38 = 0x8018CB38,
    TREE_CALL_8018CBA8 = 0x8018CBA8,
    CALL_8018BFC8 = 0x8018BFC8,            // (out, &it) -> out: copies the word
    CALL_8018CBF8 = 0x8018CBF8,
    CALL_8018CCE8 = 0x8018CCE8,
    FIND_8018CEB4 = 0x8018CEB4,            // (map, key) -> value or 0, by its use here
    CALL_8018D890 = 0x8018D890,
    CALL_8018D8E4 = 0x8018D8E4,
    CALL_8018DF50 = 0x8018DF50,
    CALL_8018DF7C = 0x8018DF7C,
    CALL_8018DFA8 = 0x8018DFA8,
    CALL_8018E02C = 0x8018E02C,
    CALL_8018E100 = 0x8018E100,
    ALLOCATE_8018E128 = 0x8018E128,        // (size) -> memory or 0, by its use
    CALL_8018E52C = 0x8018E52C,
    ALLOCATE_8018E584 = 0x8018E584,
    TAKE_QUEUED_8018E5C8 = 0x8018E5C8,     // () -> the head of the list at 805D9678, unlinked
    CALL_8018E610 = 0x8018E610,
    CALL_8018E648 = 0x8018E648,
    CALL_8018E930 = 0x8018E930,
    CALL_8018EAB8 = 0x8018EAB8,
    CALL_8018EBBC = 0x8018EBBC,
    CALL_8018EE14 = 0x8018EE14,
    CALL_8018EE88 = 0x8018EE88,
    CALL_8018F17C = 0x8018F17C,
    CALL_80190724 = 0x80190724,
    CALL_801914B8 = 0x801914B8,
    CALL_801915DC = 0x801915DC,
    CALL_801919A4 = 0x801919A4,
    CALL_80191ABC = 0x80191ABC,
    ALLOCATE_80191DD8 = 0x80191DD8,
    ALLOCATE_80191E30 = 0x80191E30,
    CALL_801923D0 = 0x801923D0,
    CALL_801923D8 = 0x801923D8,
    CALL_8019447C = 0x8019447C,
    CALL_801945D4 = 0x801945D4,
    CALL_80194920 = 0x80194920,
    CALL_8019496C = 0x8019496C,
    CALL_80194994 = 0x80194994,
    CALL_80194AC0 = 0x80194AC0,
    CALL_80196B48 = 0x80196B48,
    CALL_80196D7C = 0x80196D7C,
    ALLOCATE_80196E34 = 0x80196E34,
    ALLOCATE_80196E70 = 0x80196E70,
    STORE_WORD_8019BDE4 = 0x8019BDE4,      // (p, v): v at p
    STATIC_WORD_8019BDEC = 0x8019BDEC,     // () -> 805D9754, set on first use
    CALL_801AEEC0 = 0x801AEEC0,

    BYTE_805D91C0 = 0x805D91C0,
    QUEUE_HEAD_805D9678 = 0x805D9678,
    QUEUE_COUNT_805D967C = 0x805D967C,
    QUEUE_LIMIT_805D7C30 = 0x805D7C30,
    PENDING_805D9688 = 0x805D9688,
    STARTED_805D9689 = 0x805D9689,
    WORD_805D9670 = 0x805D9670,
    BLOCK_803E7C0C = 0x803E7C0C,
    TABLE_80236CF8 = 0x80236CF8,
};

// ---------------------------------------------------------------------------------
// Frames

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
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

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

// ---------------------------------------------------------------------------------

// 8018BBD4 (map, key) -> 1 when the key was found and its entry taken out, else 0. The
// key is stored in the frame (frame + 8) and its address passed on; iterators live at
// frame + 0x1C, + 0x18, + 0x14, + 0x10, + 0xC. In order: 8018C3B4 (frame + 0x1C),
// 8018CAEC (frame + 0x18, map, frame + 8), 8018C384 (frame + 0x1C, frame + 0x18),
// 8018CA40 (frame + 0x14, map), 8018764C (frame + 0x1C, frame + 0x14); when that says
// they differ: 8018C360 (frame + 0x1C), 8018CBA8 (its result's word + 4), 8018BFC8
// (frame + 0xC, frame + 0x1C), 8018CB38 (frame + 0x10, map, that result). That this
// finds the key and erases its entry is a guess from the callees' shapes. Frame 0x30,
// r31 at +0x2C (0 from the second call on), r30 at +0x28 (= map). Caller: 8018BB90 (in
// 8018BAAC). Time: 9, 5, 3, 3, 3, 2; found: 2, 2, 3, 4, 1; then 8.
void FindAndErase_8018BBD4(void) {
    uint32_t map = G_ARG(0), key = G_ARG(1);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, map);
    g_write32(frame + 8, key);
    g_charge(9);
    g_set_gpr(3, frame + 0x1C);
    g_call_from(TREE_CALL_8018C3B4, 0x8018BBF4);
    g_charge(5);
    g_set_gpr(4, map);
    g_set_gpr(3, frame + 0x18);
    g_set_gpr(5, frame + 8);
    g_set_gpr(31, 0);
    g_call_from(TREE_CALL_8018CAEC, 0x8018BC08);
    g_charge(3);
    g_set_gpr(3, frame + 0x1C);
    g_set_gpr(4, frame + 0x18);
    g_call_from(TREE_CALL_8018C384, 0x8018BC14);
    g_charge(3);
    g_set_gpr(4, map);
    g_set_gpr(3, frame + 0x14);
    g_call_from(TREE_FIND_8018CA40, 0x8018BC20);
    g_charge(3);
    g_set_gpr(3, frame + 0x1C);
    g_set_gpr(4, frame + 0x14);
    g_call_from(CHECK_EQUAL_8018764C, 0x8018BC2C);
    g_charge(2);
    uint32_t result = 0;
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        g_set_gpr(3, frame + 0x1C);
        g_call_from(TREE_FIRST_8018C360, 0x8018BC3C);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3) + 4));
        g_call_from(TREE_CALL_8018CBA8, 0x8018BC44);
        g_charge(3);
        g_set_gpr(3, frame + 0xC);
        g_set_gpr(4, frame + 0x1C);
        g_call_from(CALL_8018BFC8, 0x8018BC50);
        g_charge(4);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(4, map);
        g_set_gpr(3, frame + 0x10);
        g_call_from(TREE_CALL_8018CB38, 0x8018BC60);
        g_charge(1);
        result = 1;
        g_set_gpr(31, 1);
    }
    g_charge(8);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 8018CE00 (list): takes entries off a container one at a time, at most 30,000: while
// 8018764C (frame + 0xC, frame + 8) says the iterators that 8018DF7C (frame + 0xC, list)
// and 8018DF50 (frame + 8, list) give differ (begin and end, by the look), 8018DF7C
// (frame + 0x18, list), 8018D890 (frame + 0x18) -> entry, 8018B920 (entry's word + 4,
// 1), 8018DF7C (frame + 0x10, list), 8018DFA8 (frame + 0x14, list, frame + 0x10). That
// this destroys every object of a list is a guess. 8018D8E4 (frame + 0x1C) first. Frame
// 0x30, r31 at +0x2C (the count), r30 at +0x28 (= list). Callers: 80190348 (in
// 801902F4), 80193944 (in 801935C4). r3 is left as the last callee leaves it. Time: 8,
// 2; a pass: 3, 2, 3, 3, 4, 1; a test: 3, 3, 3, 2 (+ 2 when the iterators differ); 7.
void DrainList_8018CE00(void) {
    uint32_t list = G_ARG(0);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, list);
    g_charge(8);
    g_set_gpr(3, frame + 0x1C);
    g_call_from(CALL_8018D8E4, 0x8018CE1C);
    g_charge(2);
    int32_t count = 0;
    g_set_gpr(31, 0);
    for (;;) {
        g_charge(3);
        g_set_gpr(4, list);
        g_set_gpr(3, frame + 8);
        g_call_from(CALL_8018DF50, 0x8018CE70);
        g_charge(3);
        g_set_gpr(4, list);
        g_set_gpr(3, frame + 0xC);
        g_call_from(CALL_8018DF7C, 0x8018CE7C);
        g_charge(3);
        g_set_gpr(3, frame + 0xC);
        g_set_gpr(4, frame + 8);
        g_call_from(CHECK_EQUAL_8018764C, 0x8018CE88);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) break;
        g_charge(2);
        if (count >= 0x7530) break;
        g_charge(3);
        g_set_gpr(4, list);
        g_set_gpr(3, frame + 0x18);
        g_call_from(CALL_8018DF7C, 0x8018CE30);
        g_charge(2);
        g_set_gpr(3, frame + 0x18);
        g_call_from(CALL_8018D890, 0x8018CE38);
        g_charge(3);
        g_set_gpr(3, g_read32(g_gpr(3) + 4));
        g_set_gpr(4, 1);
        g_call_from(CALL_8018B920, 0x8018CE44);
        g_charge(3);
        g_set_gpr(4, list);
        g_set_gpr(3, frame + 0x10);
        g_call_from(CALL_8018DF7C, 0x8018CE50);
        g_charge(4);
        g_set_gpr(4, list);
        g_set_gpr(3, frame + 0x14);
        g_set_gpr(5, frame + 0x10);
        g_call_from(CALL_8018DFA8, 0x8018CE60);
        g_charge(1);
        count++;
        g_set_gpr(31, (uint32_t)count);
    }
    g_charge(7);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    g_set_gpr(1, sp);
}

// 8018CF40 (map, key, value) -> the entry for key, or 0. Keys -3, -2 and -1 are refused
// (0, nothing called). Otherwise 8018CEB4 (map, key, value, as they came) looks the key
// up; an entry found gets value at +0x14 unless it holds it already; none found: a new
// 0x18-byte one from 8018E128, set up by 8018B868 (it, key, value), and when there is
// one, 8018E100 (frame + 0x10, frame + 8, frame + 0xC) and 8018E02C (frame + 0x18, map,
// that result) enter it (a guess from the shapes: a map of key to entry). The key is at
// frame + 8 and the entry at frame + 0xC, where the result is read from. Frame 0x30,
// r31 at +0x2C (= value), r30 at +0x28 (= map), r29 at +0x24 (the new entry, after its
// allocation). Callers: 8018EF8C (in 8018EF5C), 8018F27C (in 8018F17C). Time: 13, then
// a refused key: + 0, + 2, + 2 for -3, -2, -1; else 2 + 2 + 1, the call, 3; found: 3
// (+ 2 when the value differs); not found: 2, the call, 2, (3, the call when allocated),
// 3, (4, 4 and the calls when allocated); then 9.
void SetOrInsert_8018CF40(void) {
    uint32_t map = G_ARG(0), key = G_ARG(1), value = G_ARG(2);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, value);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, map);
    save_reg(29, frame + 0x24);
    g_write32(frame + 8, key);
    g_write32(frame + 0xC, 0);
    g_charge(13);
    int32_t k = (int32_t)key;
    if (k == -3) goto out;
    g_charge(2);
    if (k == -2) goto out;
    g_charge(2);
    if (k == -1) goto out;
    g_charge(1);
    g_call_from(FIND_8018CEB4, 0x8018CF84);
    g_charge(3);
    uint32_t entry = g_gpr(3);
    g_write32(frame + 0xC, entry);
    if (entry != 0) {
        g_charge(3);
        if (g_read32(entry + 0x14) == value) goto out;
        g_charge(2);
        g_write32(entry + 0x14, value);
        goto out;
    }
    g_charge(2);
    g_set_gpr(3, 0x18);
    g_call_from(ALLOCATE_8018E128, 0x8018CFAC);
    g_charge(2);
    uint32_t created = g_gpr(3);
    g_set_gpr(29, created);
    if (created != 0) {
        g_charge(3);
        g_set_gpr(4, g_read32(frame + 8));
        g_set_gpr(5, value);
        g_call_from(CALL_8018B868, 0x8018CFC0);
    }
    g_charge(3);
    g_write32(frame + 0xC, created);
    if (created == 0) goto out;
    g_charge(4);
    g_set_gpr(3, frame + 0x10);
    g_set_gpr(4, frame + 8);
    g_set_gpr(5, frame + 0xC);
    g_call_from(CALL_8018E100, 0x8018CFDC);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(4, map);
    g_set_gpr(3, frame + 0x18);
    g_call_from(CALL_8018E02C, 0x8018CFEC);
out:
    g_charge(9);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    uint32_t result = g_read32(frame + 0xC);
    load_reg(29, frame + 0x24);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 8018E248 (): runs queued records: while the count at 805D967C is below the limit at
// 805D7C30 (unsigned) and the list at 805D9678 is not empty, 8018E5C8 () takes the next
// record r; the byte at 805D91C0 is set to r's word +0x1C for the length of 801915DC
// (r+0x18, r+8, r+0xC, r+0x14) and put back; when r's word +0x10 is not -1, 8018E648
// (r's word +8, plus 0x2C), 8018E610 (its result) and 801919A4 (r+0x18, r+0x10, that
// result); the count goes up by one. At the end the count is 0. Frame 0x10, r31 at +0xC
// (the record), r30 at +8 (the saved byte); both keep the last pass's values into the
// next. r3 is left as the original leaves it: the count as last read. Caller: 8018F608
// (in 8018F5E8). Time: 6; a pass: 1, 9, 4 (+ 3, 1, 4 when +0x10 is not -1), 3; a test:
// 4 (+ 3 when below the limit); 9.
void RunQueued_8018E248(void) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_charge(6);
    uint32_t count;
    for (;;) {
        g_charge(4);
        count = g_read32(QUEUE_COUNT_805D967C);
        g_set_gpr(3, count);
        if (count >= g_read32(QUEUE_LIMIT_805D7C30)) break;
        g_charge(3);
        if (g_read32(QUEUE_HEAD_805D9678) == 0) break;
        g_charge(1);
        g_call_from(TAKE_QUEUED_8018E5C8, 0x8018E260);
        g_charge(9);
        uint32_t saved = g_read8(BYTE_805D91C0);
        g_set_gpr(30, saved);
        uint32_t r = g_gpr(3);
        g_set_gpr(31, r);
        g_write8(BYTE_805D91C0, (uint8_t)g_read32(r + 0x1C));
        g_set_gpr(3, g_read32(r + 0x18));
        g_set_gpr(4, g_read32(r + 8));
        g_set_gpr(5, g_read32(r + 0xC));
        g_set_gpr(6, g_read32(r + 0x14));
        g_call_from(CALL_801915DC, 0x8018E284);
        g_charge(4);
        g_write8(BYTE_805D91C0, (uint8_t)saved);
        if ((int32_t)g_read32(r + 0x10) != -1) {
            g_charge(3);
            g_set_gpr(3, g_read32(r + 8) + 0x2C);
            g_call_from(CALL_8018E648, 0x8018E2A0);
            g_charge(1);
            g_call_from(CALL_8018E610, 0x8018E2A4);
            g_charge(4);
            g_set_gpr(5, g_gpr(3));
            g_set_gpr(3, g_read32(r + 0x18));
            g_set_gpr(4, g_read32(r + 0x10));
            g_call_from(CALL_801919A4, 0x8018E2B4);
        }
        g_charge(3);
        g_write32(QUEUE_COUNT_805D967C, g_read32(QUEUE_COUNT_805D967C) + 1);
    }
    g_charge(9);
    g_write32(QUEUE_COUNT_805D967C, 0);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(count);
}

// 8018E6D8 (a, b): 8018EAB8 (a, frame + 8, 0x100) fills a 0x100-byte buffer in the
// frame; when it says yes (low byte not 0), 80196D7C (b, a) and 8018E930 (frame + 8,
// that result). Frame 0x110, r31 at +0x10C (= b), r30 at +0x108 (= a). r3 is left as
// the last callee leaves it. Callers: 19 (80035E98 to 80196D48). Time: 10, 2, (3, 3),
// 7.
void WithBuffer_8018E6D8(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x110), frame = sp - 0x110;
    save_reg(31, frame + 0x10C);
    g_set_gpr(31, b);
    save_reg(30, frame + 0x108);
    g_set_gpr(30, a);
    g_set_gpr(5, 0x100);
    g_set_gpr(4, frame + 8);
    g_charge(10);
    g_call_from(CALL_8018EAB8, 0x8018E6FC);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(3, b);
        g_set_gpr(4, a);
        g_call_from(CALL_80196D7C, 0x8018E710);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, frame + 8);
        g_call_from(CALL_8018E930, 0x8018E71C);
    }
    g_charge(7);
    load_reg(31, frame + 0x10C);
    load_reg(30, frame + 0x108);
    g_set_gpr(1, sp);
}

// 8018E9A8 () -> 1 when the state byte at 803E9746 (803E7C0C + 0x1B3A) is below 6
// (unsigned), else 0 with nothing done. Below 6: 8019BDEC () (with r3 = 803E0000 as the
// original leaves it) and 8019BDE4 (its result, the word of the table at 80236CF8 for
// the state); the first time (byte 805D9689 is 0) 805D9688 and 805D9689 are set to 1;
// when 805D9688 is set, 80053794 (0x3F, 0x72) for state 0, (0x3F, 0x65) for 2, 4 and
// any other, (0x4C, 0x72) for 3, the state byte read again; then 805D9688 = 0. What the
// pairs mean is not known. Frame 0x20, r31 at +0x1C (= 803E7C0C), r30 at +0x18 (the
// state), r29 at +0x14 (the result). Caller: 801953BC (in 801953AC). Time: 12; below 6:
// 1, 5, 4, (3), 3, then when set: 3 and by the byte 0: 1 + 2 + 3 + 1; 2: 3 + 1; 3: 1 +
// 2 + 1 + 1 + 3 + 1; 4: 1 + 2 + 3 + 1; 1: 1 + 2 + 1 + 3; 5 or more: 1 + 2 + 1 + 3;
// then 2; 9.
void CallByState_8018E9A8(void) {
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    g_set_gpr(3, 0x803E0000);
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, BLOCK_803E7C0C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, 0);
    uint32_t state = g_read8(BLOCK_803E7C0C + 0x1B3A);
    g_set_gpr(30, state);
    g_charge(12);
    uint32_t result = 0;
    if (state < 6) {
        g_charge(1);
        g_call_from(STATIC_WORD_8019BDEC, 0x8018E9D8);
        g_charge(5);
        g_set_gpr(4, g_read32(TABLE_80236CF8 + state * 4));
        g_call_from(STORE_WORD_8019BDE4, 0x8018E9EC);
        g_charge(4);
        uint8_t started = (uint8_t)g_read8(STARTED_805D9689);
        result = 1;
        g_set_gpr(29, 1);
        if ((int8_t)started == 0) {
            g_charge(3);
            g_write8(PENDING_805D9688, 1);
            g_write8(STARTED_805D9689, 1);
        }
        g_charge(3);
        if (g_read8(PENDING_805D9688) != 0) {
            g_charge(3);
            int32_t now = (int32_t)g_read8(BLOCK_803E7C0C + 0x1B3A);
            uint32_t a, b, site;
            if (now == 2) {
                a = 0x3F, b = 0x65, site = 0x8018EA5C;
            } else if (now < 2) {
                g_charge(1 + 2);
                if (now == 0) {
                    a = 0x3F, b = 0x72, site = 0x8018EA4C;
                } else {
                    g_charge(1);
                    a = 0x3F, b = 0x65, site = 0x8018EA8C;
                }
            } else {
                g_charge(1 + 2);
                if (now == 4) {
                    a = 0x3F, b = 0x65, site = 0x8018EA7C;
                } else if (now > 4) {
                    g_charge(1);
                    a = 0x3F, b = 0x65, site = 0x8018EA8C;
                } else {
                    g_charge(1 + 1);
                    a = 0x4C, b = 0x72, site = 0x8018EA6C;
                }
            }
            g_charge(3);
            g_set_gpr(3, a);
            g_set_gpr(4, b);
            g_call_from(SET_PAIR_80053794, site);
            if (site != 0x8018EA8C) g_charge(1);
        }
        g_charge(2);
        g_write8(PENDING_805D9688, 0);
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 8018F00C (a, b, c, d, e, f, g) -> -2, or what 8018F17C returns. 8018EE14 (1, ...)
// first, with b to g as they came; when it says no (low byte 0) the result is -2 and
// nothing else is called. Else 8018CCE8 () and 8018CEB4 (its result, a) -> entry; when
// there is an entry and 8018CBF8 (entry) says no, the work is skipped; otherwise the
// word at e is stored at frame + 8 and 8018F17C (b, c, d, frame + 8, ..., f, g) gives
// the result, which with an entry and other than -2 goes on to 8018B9E4 (entry, b, d,
// result). 8018EE88 () at the end of every path but the first. A guess from the shapes:
// 8018EE14/8018EE88 bracket the work (a lock, perhaps). Frame 0x30, r24-r31 by stmw at
// +0x10: r24 = b, r25 = c, r26 = d, r27 = e, r28 = f, r29 = g, r30 = a then the entry,
// r31 = -2 then the result. Callers: 8005A5B8 (in 8005A474), 800EF998 (in 800EF93C),
// 800F02F0 (in 800F026C). Time: 24, 2; then 2, 2, 2, (entry: 1, 1, 2), 9, 3, (entry:
// 2, (not -2: 5)), 1; 17.
void Call7_8018F00C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    uint32_t e = G_ARG(4), f = G_ARG(5), g = G_ARG(6);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(24, frame + 0x10);
    g_set_gpr(30, a);
    g_set_gpr(24, b);
    g_set_gpr(25, c);
    g_set_gpr(26, d);
    g_set_gpr(27, e);
    g_set_gpr(28, f);
    g_set_gpr(29, g);
    g_set_gpr(31, (uint32_t)-2);
    g_set_gpr(3, 1);
    g_charge(24);
    g_call_from(CALL_8018EE14, 0x8018F040);
    g_charge(2);
    uint32_t result = (uint32_t)-2;
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        g_set_gpr(31, (uint32_t)-2);
        g_call_from(CALL_8018CCE8, 0x8018F050);
        g_charge(2);
        g_set_gpr(4, a);
        g_call_from(FIND_8018CEB4, 0x8018F058);
        g_charge(2);
        uint32_t entry = g_gpr(3);
        g_set_gpr(30, entry);
        bool go = true;
        if (entry != 0) {
            g_charge(1 + 1);
            g_call_from(CALL_8018CBF8, 0x8018F068);
            g_charge(2);
            go = (g_gpr(3) & 0xFF) != 0;
        }
        if (go) {
            g_charge(9);
            uint32_t word = g_read32(e);
            g_set_gpr(3, b);
            g_set_gpr(4, c);
            g_set_gpr(5, d);
            g_write32(frame + 8, word);
            g_set_gpr(7, f);
            g_set_gpr(8, g);
            g_set_gpr(6, frame + 8);
            g_call_from(CALL_8018F17C, 0x8018F094);
            g_charge(3);
            result = g_gpr(3);
            g_set_gpr(31, result);
            if (entry != 0) {
                g_charge(2);
                if ((int32_t)result != -2) {
                    g_charge(5);
                    g_set_gpr(3, entry);
                    g_set_gpr(4, b);
                    g_set_gpr(5, d);
                    g_set_gpr(6, result);
                    g_call_from(CALL_8018B9E4, 0x8018F0BC);
                }
            }
        }
        g_charge(1);
        g_call_from(CALL_8018EE88, 0x8018F0C0);
    }
    g_charge(17);
    load_regs_from(24, frame + 0x10);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 8018F3D8 (a, b, c) -> -1 when c is -2; 3 when 801881B0 (801886D4's result, b) or
// 80187B28 (that result, a) gives 0; else walks the list whose head is the record's
// word +0xC (linked by +0): for each with word +0x24 = 0, 801914B8 (it, c); the result
// is 0 as soon as one says yes (low byte not 0), 2 when none does. 801886D4 gets a, b, c
// as they came. Frame 0x20, r31 at +0x1C (= a, then the result), r30 at +0x18 (= b,
// then the walk), r29 at +0x14 (= c). Callers: 800EF54C (in 800EF4AC), 8018BB10 (in
// 8018BAAC), 80196CB8 (in 80196C80). Time: 11; c = -2: 2; else 1, 2, 2, (0: 2), 2, 2,
// (0: 2), 3; a record: 3, (+0x24 = 0: 3, 2, (yes: 1)), 1; a test: 2 (+ 2 when not
// at the end); 1; then 8.
void WalkUntilYes_8018F3D8(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, a);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, b);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, c);
    g_charge(11);
    uint32_t result;
    if ((int32_t)c == -2) {
        g_charge(2);
        result = (uint32_t)-1;
        goto out;
    }
    g_charge(1);
    g_call_from(CALL_801886D4, 0x8018F40C);
    g_charge(2);
    g_set_gpr(4, b);
    g_call_from(CALL_801881B0, 0x8018F414);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(2);
        result = 3;
        goto out;
    }
    g_charge(2);
    g_set_gpr(4, a);
    g_call_from(CALL_80187B28, 0x8018F42C);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(2);
        result = 3;
        goto out;
    }
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3) + 0xC);
    g_set_gpr(30, node);
    result = 2;
    g_set_gpr(31, 2);
    for (;;) {
        g_charge(2);
        if (node == 0) break;
        g_charge(2);
        if ((int32_t)result != 2) break;
        g_charge(3);
        if (g_read32(node + 0x24) == 0) {
            g_charge(3);
            g_set_gpr(3, node);
            g_set_gpr(4, c);
            g_call_from(CALL_801914B8, 0x8018F460);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(1);
                result = 0;
                g_set_gpr(31, 0);
            }
        }
        g_charge(1);
        node = g_read32(node);
        g_set_gpr(30, node);
    }
    g_charge(1);
out:
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 80191B00 (n, m): creates n objects with 80191DD8 (0x68) -> o, 80190724 (o, 1) when o
// is not 0, 80191ABC (o); then m more alike with 80190724 (o, -1). Counts compared
// signed. What the objects are is not known. Frame 0x20, r31 at +0x1C (the count), r30
// at +0x18 (= m), r29 at +0x14 (= n), r28 at +0x10 (the object). r3 is left as the
// last callee leaves it. Caller: 80194738 (in 8019468C). Time: 11; an object: 2, 2,
// (2), 2, 1; a test: 2; 2 between the loops; 9.
void CreateObjects_80191B00(void) {
    uint32_t n = G_ARG(0), m = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, 0);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, m);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, n);
    save_reg(28, frame + 0x10);
    g_charge(11);
    for (int32_t i = 0;;) {
        g_charge(2);
        if (!(i < (int32_t)n)) break;
        g_charge(2);
        g_set_gpr(3, 0x68);
        g_call_from(ALLOCATE_80191DD8, 0x80191B30);
        g_charge(2);
        uint32_t o = g_gpr(3);
        g_set_gpr(28, o);
        if (o != 0) {
            g_charge(2);
            g_set_gpr(4, 1);
            g_call_from(CALL_80190724, 0x80191B40);
        }
        g_charge(2);
        g_set_gpr(3, o);
        g_call_from(CALL_80191ABC, 0x80191B48);
        g_charge(1);
        i++;
        g_set_gpr(31, (uint32_t)i);
    }
    g_charge(2);
    g_set_gpr(31, 0);
    for (int32_t i = 0;;) {
        g_charge(2);
        if (!(i < (int32_t)m)) break;
        g_charge(2);
        g_set_gpr(3, 0x68);
        g_call_from(ALLOCATE_80191DD8, 0x80191B64);
        g_charge(2);
        uint32_t o = g_gpr(3);
        g_set_gpr(28, o);
        if (o != 0) {
            g_charge(2);
            g_set_gpr(4, (uint32_t)-1);
            g_call_from(CALL_80190724, 0x80191B74);
        }
        g_charge(2);
        g_set_gpr(3, o);
        g_call_from(CALL_80191ABC, 0x80191B7C);
        g_charge(1);
        i++;
        g_set_gpr(31, (uint32_t)i);
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 80192350 (a, b, c) -> the new object: 80191E30 (0x20, b, c) -> o; 801923D8 (o, b)
// when o is not 0; a at o + 4 (also when o is 0, as the original); when c is not 0,
// 801923D0 (c) and 8018EBBC (o). No direct caller (reached through a pointer). Frame
// 0x20, r31 at +0x1C (= c), r30 at +0x18 (= b), r29 at +0x14 (= a), r28 at +0x10 (=
// o). Time: 12, 2, (2), 3, (2, 2), 10.
void CreateWithParent_80192350(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, c);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, b);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, a);
    g_set_gpr(3, 0x20);
    save_reg(28, frame + 0x10);
    g_charge(12);
    g_call_from(ALLOCATE_80191E30, 0x8019237C);
    g_charge(2);
    uint32_t o = g_gpr(3);
    g_set_gpr(28, o);
    if (o != 0) {
        g_charge(2);
        g_set_gpr(4, b);
        g_call_from(CALL_801923D8, 0x8019238C);
    }
    g_charge(3);
    g_write32(o + 4, a);
    if (c != 0) {
        g_charge(2);
        g_set_gpr(3, c);
        g_call_from(CALL_801923D0, 0x801923A0);
        g_charge(2);
        g_set_gpr(3, o);
        g_call_from(CALL_8018EBBC, 0x801923A8);
    }
    g_charge(10);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    G_RETURN(o);
}

// 80193FE4 (a, b): 801861D4 (8, a) -> p (by its code it returns its second argument,
// a: a placement allocation, by the look); when p is not 0, the frame's address is
// stored at frame + 0x1C and 8019447C (p, b) is called. The code after that (801861D0,
// 8001EB04 (0, 0, 0)) is reached from no branch here: an exception handler's landing
// pad, by the shape, never run. The epilogue takes r1 back from the back chain. Frame
// 0x30, r31 at +0x2C (= the frame), r30 at +0x28 (= p), r29 at +0x24 (= b), r28 at
// +0x20 (= a). r3 is left as the last callee leaves it (p when it is 0). Caller:
// 80193FD0 (in 80193FBC). Time: 13, 2, (3, 1), 11.
void PlaceAndInit_80193FE4(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, frame);
    save_reg(30, frame + 0x28);
    save_reg(29, frame + 0x24);
    g_set_gpr(29, b);
    save_reg(28, frame + 0x20);
    g_set_gpr(28, a);
    g_set_gpr(4, a);
    g_set_gpr(3, 8);
    g_charge(13);
    g_call_from(ARGUMENT2_801861D4, 0x80194014);
    g_charge(2);
    uint32_t p = g_gpr(3);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(3);
        g_write32(frame + 0x1C, frame);
        g_set_gpr(4, b);
        g_call_from(CALL_8019447C, 0x80194028);
        g_charge(1);
    }
    g_charge(11);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    load_reg(28, frame + 0x20);
    g_set_gpr(1, g_read32(frame));
}

// 80194864 (n, m): n objects from 80196E34 (0x18) -> o, 80196B48 (o, 0, 0) when o is
// not 0, 80194994 (o, 1); then m from 80196E70 (0x14) -> o, 80194920 (o, 0, 0, 0) when
// not 0, 8019496C (o). Counts compared unsigned. What the objects are is not known.
// Frame 0x20, r31 at +0x1C (the count), r30 at +0x18 (= m), r29 at +0x14 (= n), r28 at
// +0x10 (the object). r3 is left as the last callee leaves it. Caller: 80194754 (in
// 8019468C). Time: 11; first loop: 2, 2, (3), 3, 1; a test 2; 2; second: 2, 2, (4),
// 2, 1; a test 2; 9.
void CreateObjects_80194864(void) {
    uint32_t n = G_ARG(0), m = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, 0);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, m);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, n);
    save_reg(28, frame + 0x10);
    g_charge(11);
    for (uint32_t i = 0;;) {
        g_charge(2);
        if (!(i < n)) break;
        g_charge(2);
        g_set_gpr(3, 0x18);
        g_call_from(ALLOCATE_80196E34, 0x80194894);
        g_charge(2);
        uint32_t o = g_gpr(3);
        g_set_gpr(28, o);
        if (o != 0) {
            g_charge(3);
            g_set_gpr(4, 0);
            g_set_gpr(5, 0);
            g_call_from(CALL_80196B48, 0x801948A8);
        }
        g_charge(3);
        g_set_gpr(3, o);
        g_set_gpr(4, 1);
        g_call_from(CALL_80194994, 0x801948B4);
        g_charge(1);
        i++;
        g_set_gpr(31, i);
    }
    g_charge(2);
    g_set_gpr(31, 0);
    for (uint32_t i = 0;;) {
        g_charge(2);
        if (!(i < m)) break;
        g_charge(2);
        g_set_gpr(3, 0x14);
        g_call_from(ALLOCATE_80196E70, 0x801948D0);
        g_charge(2);
        uint32_t o = g_gpr(3);
        g_set_gpr(28, o);
        if (o != 0) {
            g_charge(4);
            g_set_gpr(4, 0);
            g_set_gpr(5, 0);
            g_set_gpr(6, 0);
            g_call_from(CALL_80194920, 0x801948E8);
        }
        g_charge(2);
        g_set_gpr(3, o);
        g_call_from(CALL_8019496C, 0x801948F0);
        g_charge(1);
        i++;
        g_set_gpr(31, i);
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 80194A24 (n): 801AEEC0 (frame + 8) sets up a temporary in the frame; then n objects
// (count unsigned): 8018E584 (0x20) -> o, 8018E52C (o, frame + 8, r31, r31, r31, the
// word at 805D9670, 0) when o is not 0 (r31 is the caller's own, never set here: the
// original passes it as it is), 801945D4 (o); then 80194AC0 (frame + 8, -1) (a
// destructor, by the -1). Frame 0x50, r31 at +0x4C, r30 at +0x48 (the count), r29 at
// +0x44 (= n), r28 at +0x40 (the object). r3 is left as the last callee leaves it.
// Caller: 80194748 (in 8019468C). Time: 10, 2; an object: 2, 2, (7), 2, 1; a test 2;
// 3, 9.
void CreateObjects_80194A24(void) {
    uint32_t n = G_ARG(0);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_reg(31, frame + 0x4C);
    save_reg(30, frame + 0x48);
    save_reg(29, frame + 0x44);
    g_set_gpr(29, n);
    g_set_gpr(3, frame + 8);
    save_reg(28, frame + 0x40);
    g_charge(10);
    g_call_from(CALL_801AEEC0, 0x80194A48);
    g_charge(2);
    uint32_t r31 = g_gpr(31);
    g_set_gpr(30, 0);
    for (uint32_t i = 0;;) {
        g_charge(2);
        if (!(i < n)) break;
        g_charge(2);
        g_set_gpr(3, 0x20);
        g_call_from(ALLOCATE_8018E584, 0x80194A58);
        g_charge(2);
        uint32_t o = g_gpr(3);
        g_set_gpr(28, o);
        if (o != 0) {
            g_charge(7);
            g_set_gpr(8, g_read32(WORD_805D9670));
            g_set_gpr(5, r31);
            g_set_gpr(6, r31);
            g_set_gpr(7, r31);
            g_set_gpr(4, frame + 8);
            g_set_gpr(9, 0);
            g_call_from(CALL_8018E52C, 0x80194A7C);
        }
        g_charge(2);
        g_set_gpr(3, o);
        g_call_from(CALL_801945D4, 0x80194A84);
        g_charge(1);
        i++;
        g_set_gpr(30, i);
    }
    g_charge(3);
    g_set_gpr(3, frame + 8);
    g_set_gpr(4, (uint32_t)-1);
    g_call_from(CALL_80194AC0, 0x80194A9C);
    g_charge(9);
    load_reg(31, frame + 0x4C);
    load_reg(30, frame + 0x48);
    load_reg(29, frame + 0x44);
    load_reg(28, frame + 0x40);
    g_set_gpr(1, sp);
}
