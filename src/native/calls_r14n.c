// Round 14 batch n: functions of 801A22FC-801B6434 that call other game functions. Most
// work on three kinds of container whose layout the code shows: a string field (the
// address of a heap copy of a NUL-terminated string, or the shared empty string whose
// address is the word at 805D83A8); a sorted tree whose nodes have the word at +0 to the
// left, +4 up, +8 to the right, +0xC a colour or flag and the key from +0x10, with the
// end node 80238FC8 and the container's first word its header node; and a list of
// 0xC-byte nodes (+0 next, +4 previous, +8 value) whose first word is the head node.
// That the trees are red-black maps and the lists doubly linked lists is a guess from
// the code here (801DBE24 rebalances after an insert, the walks are in-order), not
// checked. The others build an object behind a pointer (no direct caller) or let go of
// a reference-counted record.
//
// Callees named by what they do here, a guess from the arguments unless marked native:
// 800187A0 strlen (by the binary's symbol); 80196798 and 80196878 allocate (size) ->
// address; 801967E0 frees a string (native); 8019699C copies (to, from, size) (native);
// 80018504 compares two strings (as in calls_r11k.c).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2 and `lmw`/`stmw` 11. The
// loops of 801AB4C4, 801AB5F8, 801ACF24 and 801AD108 that walk a tree are charged as the
// generated loop helpers charge them: the first test of a loop with the block that
// enters it, each pass back less than its instructions (the numbers are at the loops).
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames (since round 11): each function builds the original's stack frame around its
// calls, on every path as the original does: the back chain at sp - size, the return
// address g_lr() at sp + 4, each register the original saves in its slot, r1 at the
// frame during the calls, the callee-saved registers holding what the original has in
// them during each call, any other word the original writes into its frame at the
// original's address; at the end the saved registers are loaded back from their slots,
// as the original does, and r1 is put back. Argument registers are set as the original
// sets them before each call (also r4-r7 that a callee may merely find set), and every
// call names its site (g_call_from). r3 is left as the original leaves it on every path,
// so all are declared INT.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRCMP_80018504 = 0x80018504,     // (a, b) -> <0, 0, >0
    STRLEN_800187A0 = 0x800187A0,     // strlen
    DELETE_80010508 = 0x80010508,     // (p): by its callers here a delete of p, a guess
    RETURN_SECOND_801861D4 = 0x801861D4,  // ReturnSecondArg_801861D4 (size, p) -> p (native)
    ALLOC_80196798 = 0x80196798,      // (size) -> address
    ALLOC_80196878 = 0x80196878,      // (size) -> address or 0
    FREE_STRING_801967E0 = 0x801967E0,    // Call8006D374OnLocalCopy_801967E0 (native)
    MEMMOVE_8019699C = 0x8019699C,    // MemmoveVia800031EC_8019699C (to, from, size) (native)
    END_NODE = 0x80238FC8,            // the end node of every tree here
    LIS_80240000 = 0x80240000,        // the `lis` half of END_NODE, left in r3 or r4
    EMPTY_STRING_WORD = 0x805D83A8,   // .sdata (r13 - 0x6BD8): the empty string's address
    PAIR_805D9730 = 0x805D9730,       // .sbss (r13 - 0x5850): two words, a null handle?
};

// ---------------------------------------------------------------------------------
// Frames

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the frame's address.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp - size;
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

// The epilogue's r1: the back chain in the frame.
static void leave_frame(uint32_t frame) { g_set_gpr(1, g_read32(frame)); }

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// small_fields_r8f.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

// The empty-tree header every constructor here sets up: a node from `alloc` (already
// returned in r3) gets +4 = END_NODE, +0xC = 0; the container's word `at` = the node,
// its word `count_at` = 0; the node's +0 and +8 = itself, read back through the
// container each time as the original does. r4 is left as the original leaves it (the
// node), r3 as given.
static void init_header(uint32_t node, uint32_t c, uint32_t at, uint32_t count_at) {
    g_write32(node + 4, END_NODE);
    g_write32(node + 0xC, 0);
    g_write32(c + at, node);
    g_write32(c + count_at, 0);
    uint32_t h = g_read32(c + at);
    g_write32(h, h);
    h = g_read32(c + at);
    g_write32(h + 8, h);
    g_set_gpr(4, h);
}

// ---------------------------------------------------------------------------------
// Strings

// 801A22FC (p, q) -> 801A2FB8's result: the string field at p + 0x1C becomes a copy of
// the string whose address is the word at q (its length taken as 16 bits; a null word
// counts as empty): the shared empty string when empty, else a new block of length + 1
// bytes (80196798) filled by 8019699C; the old field's string is freed (801967E0) unless
// it was the shared empty one; then 801A2FB8 (p). What 801A2FB8 does is not known.
// Frame 0x20: r31 at +0x1C, r30 at +0x18, r29 at +0x14, r28 at +0x10; during the calls
// r28 = p, r29 = q (strlen) then the source string, r30 = the length, r31 = the old
// string. Callers: 801A1FD8 (in 801A1F78), 801BB20C (in 801BB194).
// Time: 12; 1 (strlen) and 2, or 1 when the word is null; 4; 3 when empty, else 2
// (alloc) and 5 (copy); 3; 2 (free) when not the empty string; 2 (801A2FB8); 9.
void AssignString1C_801A22FC(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(12);
    uint32_t f = enter_frame(0x20);
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    save_reg(29, f + 0x14);
    g_set_gpr(29, q);
    save_reg(28, f + 0x10);
    g_set_gpr(28, p);
    uint32_t s = g_read32(q);
    g_set_gpr(3, s);
    uint32_t len;
    if (s != 0) {
        g_charge(1);
        g_call_from(STRLEN_800187A0, 0x801A232C);
        len = g_gpr(3) & 0xFFFF;
        g_charge(2);
    } else {
        len = 0;
        g_charge(1);
    }
    g_set_gpr(30, len);
    uint32_t src = g_read32(q);
    g_set_gpr(29, src);
    uint32_t old = g_read32(p + 0x1C);
    g_set_gpr(31, old);
    g_charge(4);
    if (len == 0) {
        g_write32(p + 0x1C, g_read32(EMPTY_STRING_WORD));
        g_charge(3);
    } else {
        g_charge(2);
        g_set_gpr(3, len + 1);
        g_call_from(ALLOC_80196798, 0x801A235C);
        g_write32(p + 0x1C, g_gpr(3));
        g_charge(5);
        g_set_gpr(4, src);
        g_set_gpr(5, len + 1);
        g_set_gpr(3, g_read32(p + 0x1C));
        g_call_from(MEMMOVE_8019699C, 0x801A2370);
    }
    g_charge(3);
    if (old != g_read32(EMPTY_STRING_WORD)) {
        g_charge(2);
        g_set_gpr(3, old);
        g_call_from(FREE_STRING_801967E0, 0x801A2384);
    }
    g_charge(2);
    g_set_gpr(3, p);
    g_call_from(0x801A2FB8, 0x801A238C);
    g_charge(9);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    load_reg(28, f + 0x10);
    leave_frame(f);
}

// 801A3330 (p, s) -> p: sets up an object: +0 = 802376D0 (a table of functions, by the
// look), byte +0xC = 0, byte +0x14 = the byte at 805D97A0, byte +0x15 = a byte of this
// function's frame that nothing here writes (frame + 0xC; the original copies a byte of
// an uninitialised local), an empty tree at +8 (header from 80196798 (0x14)) with its
// count +0x10 = 0, and the string field +0x18 = a copy of s (as in 801A22FC, the length
// not cut to 16 bits). The byte at 805D97A0 is also stored at frame + 8.
// Frame 0x20: r31 at +0x1C, r30 at +0x18, r29 at +0x14; r29 = p, r30 = s, r31 the length.
// Callers: 801923EC, 8019ED24, 8019F1D4, 801A091C, 801A0A3C, 801A22CC, 801CCED0.
// Time: 20 (alloc); 13 (strlen); 2; 3 when empty, else 2 (alloc) and 5 (copy); 9.
void InitObjectWithTreeAndString_801A3330(void) {
    uint32_t p = G_ARG(0), s = G_ARG(1);
    g_charge(20);
    uint32_t f = enter_frame(0x20);
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    g_set_gpr(30, s);
    save_reg(29, f + 0x14);
    g_set_gpr(29, p);
    g_write32(p, 0x802376D0);
    g_set_gpr(3, 0x14);
    uint8_t stale = g_read8(f + 0xC);
    uint8_t b = g_read8(0x805D97A0);
    g_set_gpr(4, b);
    g_set_gpr(5, 0);
    g_write8(p + 0xC, 0);
    g_write8(p + 0x14, b);
    g_write8(f + 8, b);
    g_write8(p + 0x15, stale);
    g_call_from(ALLOC_80196798, 0x801A337C);
    uint32_t node = g_gpr(3);
    g_charge(13);
    g_write32(node + 4, END_NODE);
    g_write32(node + 0xC, 0);
    g_write32(p + 8, node);
    g_set_gpr(3, s);
    g_write32(p + 0x10, 0);
    uint32_t h = g_read32(p + 8);
    g_write32(h, h);
    h = g_read32(p + 8);
    g_write32(h + 8, h);
    g_set_gpr(4, h);
    g_call_from(STRLEN_800187A0, 0x801A33B0);
    uint32_t len = g_gpr(3);
    g_set_gpr(31, len);
    g_charge(2);
    if (len == 0) {
        g_charge(3);
        g_write32(p + 0x18, g_read32(EMPTY_STRING_WORD));
    } else {
        g_charge(2);
        g_set_gpr(3, len + 1);
        g_call_from(ALLOC_80196798, 0x801A33CC);
        g_write32(p + 0x18, g_gpr(3));
        g_charge(5);
        g_set_gpr(4, s);
        g_set_gpr(5, len + 1);
        g_set_gpr(3, g_read32(p + 0x18));
        g_call_from(MEMMOVE_8019699C, 0x801A33E0);
    }
    g_charge(9);
    g_set_gpr(3, p);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    leave_frame(f);
}

// 801A58C8 (p, x, s) -> r3 as the last call leaves it: two temporary strings in the
// frame, frame + 8 a copy of s and frame + 0x1C a copy of that (each as in 801A22FC; the
// second's length cut to 16 bits, a null string counting as empty), then frame + 0x20 =
// x and 801A5A10 (frame + 0x14, p + 0x2C, frame + 0x1C), 801A59FC (frame + 0xC,
// frame + 0x14), 801A59E8 (frame + 0x24, frame + 0xC, frame + 0x10): by the look an
// insert of the pair (copy, x) into the tree at p + 0x2C, the result copied out (a
// guess); the two copies are then freed unless empty, the second first.
// Frame 0x40: r31 at +0x3C, r30 at +0x38, r29 at +0x34, r28 at +0x30; r28 = p, r29 = x,
// r30 = s then the first copy, r31 the length. Callers: 801A5150 (in 801A4F98).
// Time: 12 (strlen); 2; 3 when empty, else 2 (alloc) and 4 (copy); 3; 1 (strlen) and 2,
// or 1 when null; 3; 3 when empty, else 2 (alloc) and 4 (copy); 5, 3, 4 (the three
// calls); 4 and 1 (free); 4 and 1 (free); 9.
void InsertStringCopy_801A58C8(void) {
    uint32_t p = G_ARG(0), x = G_ARG(1), s = G_ARG(2);
    g_charge(12);
    uint32_t f = enter_frame(0x40);
    save_reg(31, f + 0x3C);
    save_reg(30, f + 0x38);
    g_set_gpr(30, s);
    save_reg(29, f + 0x34);
    g_set_gpr(29, x);
    save_reg(28, f + 0x30);
    g_set_gpr(28, p);
    g_set_gpr(3, s);
    g_call_from(STRLEN_800187A0, 0x801A58F4);
    uint32_t len = g_gpr(3);
    g_set_gpr(31, len);
    g_charge(2);
    if (len == 0) {
        g_write32(f + 8, g_read32(EMPTY_STRING_WORD));
        g_charge(3);
    } else {
        g_charge(2);
        g_set_gpr(3, len + 1);
        g_call_from(ALLOC_80196798, 0x801A5910);
        g_write32(f + 8, g_gpr(3));
        g_charge(4);
        g_set_gpr(4, s);
        g_set_gpr(5, len + 1);
        g_call_from(MEMMOVE_8019699C, 0x801A5920);
    }
    g_charge(3);
    uint32_t first = g_read32(f + 8);
    g_set_gpr(3, first);
    uint32_t len2;
    if (first != 0) {
        g_charge(1);
        g_call_from(STRLEN_800187A0, 0x801A5930);
        len2 = g_gpr(3) & 0xFFFF;
        g_charge(2);
    } else {
        len2 = 0;
        g_charge(1);
    }
    g_set_gpr(31, len2);
    uint32_t from = g_read32(f + 8);
    g_set_gpr(30, from);
    g_charge(3);
    if (len2 == 0) {
        g_write32(f + 0x1C, g_read32(EMPTY_STRING_WORD));
        g_charge(3);
    } else {
        g_charge(2);
        g_set_gpr(3, len2 + 1);
        g_call_from(ALLOC_80196798, 0x801A595C);
        g_write32(f + 0x1C, g_gpr(3));
        g_charge(4);
        g_set_gpr(4, from);
        g_set_gpr(5, len2 + 1);
        g_call_from(MEMMOVE_8019699C, 0x801A596C);
    }
    g_charge(5);
    g_write32(f + 0x20, x);
    g_set_gpr(3, f + 0x14);
    g_set_gpr(4, p + 0x2C);
    g_set_gpr(5, f + 0x1C);
    g_call_from(0x801A5A10, 0x801A5980);
    g_charge(3);
    g_set_gpr(3, f + 0xC);
    g_set_gpr(4, f + 0x14);
    g_call_from(0x801A59FC, 0x801A598C);
    g_charge(4);
    g_set_gpr(3, f + 0x24);
    g_set_gpr(4, f + 0xC);
    g_set_gpr(5, f + 0x10);
    g_call_from(0x801A59E8, 0x801A599C);
    g_charge(4);
    uint32_t copy = g_read32(f + 0x1C);
    g_set_gpr(3, copy);
    if (copy != g_read32(EMPTY_STRING_WORD)) {
        g_charge(1);
        g_call_from(FREE_STRING_801967E0, 0x801A59B0);
    }
    g_charge(4);
    copy = g_read32(f + 8);
    g_set_gpr(3, copy);
    if (copy != g_read32(EMPTY_STRING_WORD)) {
        g_charge(1);
        g_call_from(FREE_STRING_801967E0, 0x801A59C4);
    }
    g_charge(9);
    load_reg(31, f + 0x3C);
    load_reg(30, f + 0x38);
    load_reg(29, f + 0x34);
    load_reg(28, f + 0x30);
    leave_frame(f);
}

// ---------------------------------------------------------------------------------
// Reference-counted handles

// 801A63E0 (p) -> 801A7584's result (frame + 8): 801A74EC (frame + 8) fills a temporary
// handle, 801A6470 (frame + 0x14, p + 0x1C, frame + 8), 801A645C (frame + 0xC,
// frame + 0x14) and 801A6448 (frame + 0x1C, frame + 0xC, frame + 0x10) pass it on (by
// the look an insert into the container at p + 0x1C, a guess), and 801A7584
// (frame + 8, -1) lets the temporary go. Frame 0x30: r31 at +0x2C, = p during the calls.
// Callers: 801A50B4 (in 801A4F98). Time: 7, 4, 3, 4, 3 before the five calls; 6.
void InsertTemporaryHandle_801A63E0(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t f = enter_frame(0x30);
    save_reg(31, f + 0x2C);
    g_set_gpr(31, p);
    g_set_gpr(3, f + 8);
    g_call_from(0x801A74EC, 0x801A63F8);
    g_charge(4);
    g_set_gpr(3, f + 0x14);
    g_set_gpr(4, p + 0x1C);
    g_set_gpr(5, f + 8);
    g_call_from(0x801A6470, 0x801A6408);
    g_charge(3);
    g_set_gpr(3, f + 0xC);
    g_set_gpr(4, f + 0x14);
    g_call_from(0x801A645C, 0x801A6414);
    g_charge(4);
    g_set_gpr(3, f + 0x1C);
    g_set_gpr(4, f + 0xC);
    g_set_gpr(5, f + 0x10);
    g_call_from(0x801A6448, 0x801A6424);
    g_charge(3);
    g_set_gpr(3, f + 8);
    g_set_gpr(4, 0xFFFFFFFF);
    g_call_from(0x801A7584, 0x801A6430);
    g_charge(6);
    load_reg(31, f + 0x2C);
    leave_frame(f);
}

// The release shared by 801A7584 and 801AF088: the handle's record r (its word at +0)
// is left alone when its words +4 and +8 equal the pair at 805D9730 (a null record, by
// the look); otherwise its count at +0 goes down by one, and when it reaches 0 with the
// word +0xC zero, 8019ABA8 () -> m and 8019A07C (m, r) dispose of it (a guess: m a
// manager). r31 = r during the calls; r3 and r4 are left as the original leaves them.
// Time: 6; 5; 1 (the pair matched); 2; 6; 3; 1 (8019ABA8); 2 (8019A07C). `matched_at`
// and the sites name the copy.
static void release_record(uint32_t r, uint32_t site_aba8, uint32_t site_a07c,
                           int first_block) {
    uint32_t flag = 0;
    g_set_gpr(4, 0);
    uint32_t a = g_read32(PAIR_805D9730);
    g_set_gpr(3, a);
    g_charge((unsigned)first_block);
    if (a == g_read32(r + 4)) {
        g_charge(5);
        uint32_t b = g_read32(PAIR_805D9730 + 4);
        g_set_gpr(3, b);
        if (b == g_read32(r + 8)) {
            g_charge(1);
            flag = 1;
            g_set_gpr(4, 1);
        }
    }
    g_charge(2);
    if (flag)
        return;
    g_charge(6);
    uint32_t count = g_read32(r);
    g_set_gpr(3, count);
    g_write32(r, count - 1);
    if ((int32_t)g_read32(r) != 0)
        return;
    g_charge(3);
    if (g_read32(r + 0xC) != 0)
        return;
    g_charge(1);
    g_call_from(0x8019ABA8, site_aba8);
    g_charge(2);
    g_set_gpr(4, r);
    g_call_from(0x8019A07C, site_a07c);
}

// 801A7584 (h, flag) -> h: lets a handle go (release_record on the record at h's word
// +0), then when h is not null and flag (16 bits, signed) is above 0, 80010508 (h)
// (a delete, a guess). Nothing when h is null. Frame 0x20: r31 at +0x1C (= the record),
// r30 at +0x18 (= flag), r29 at +0x14 (= h). Callers: 11, in 801A600C (6), 801A61F4,
// 801A623C, 801A627C, 801A63E0, 801A7204.
// Time: 9; then release_record's (6 first); 2, and 2 (delete); 9. Null: 9, 9.
void ReleaseHandle_801A7584(void) {
    uint32_t h = G_ARG(0), flag = G_ARG(1);
    g_charge(9);
    uint32_t f = enter_frame(0x20);
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    g_set_gpr(30, flag);
    save_reg(29, f + 0x14);
    g_set_gpr(29, h);
    if (h != 0) {
        uint32_t r = g_read32(h);
        g_set_gpr(31, r);
        release_record(r, 0x801A7604, 0x801A760C, 6);
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, h);
            g_call_from(DELETE_80010508, 0x801A761C);
        }
    }
    g_charge(9);
    g_set_gpr(3, h);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    leave_frame(f);
}

// 801AF088 (out, key) -> r3 as left: when the record at out's word +0 differs from key
// in its words +4, +8 (against key's +0, +4), the old record is let go
// (release_record), and out's word +0 = 801992C0 (8019ABA8 (), key) (by the look the
// manager's record for key, a guess). Frame 0x20: r31 at +0x1C (= the old record), r30
// at +0x18 (= key), r29 at +0x14 (= out). Callers: 801AF044 (in 801AF00C).
// Time: 14; 4 when +4 matched; 1 when they differ; 2; then (differ) release_record's
// (5 first), 1 (8019ABA8), 2 (801992C0), 1; 8.
void ReplaceRecord_801AF088(void) {
    uint32_t out = G_ARG(0), key = G_ARG(1);
    g_charge(14);
    uint32_t f = enter_frame(0x20);
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    g_set_gpr(30, key);
    g_set_gpr(4, 0);
    save_reg(29, f + 0x14);
    g_set_gpr(29, out);
    uint32_t r = g_read32(out);
    g_set_gpr(31, r);
    uint32_t k0 = g_read32(key);
    uint32_t w = g_read32(r + 4);
    g_set_gpr(3, w);
    uint32_t differ = 1;
    if (w == k0) {
        g_charge(4);
        w = g_read32(r + 8);
        g_set_gpr(3, w);
        if (w == g_read32(key + 4))
            differ = 0;
    }
    if (differ) {
        g_charge(1);
        g_set_gpr(4, 1);
    }
    g_charge(2);
    if (differ) {
        release_record(r, 0x801AF134, 0x801AF13C, 5);
        g_charge(1);
        g_call_from(0x8019ABA8, 0x801AF140);
        g_charge(2);
        g_set_gpr(4, key);
        g_call_from(0x801992C0, 0x801AF148);
        g_charge(1);
        g_write32(out, g_gpr(3));
    }
    g_charge(8);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    leave_frame(f);
}

// ---------------------------------------------------------------------------------
// Destructors

// 801A8710 (p, flag) -> p: when p is not null, 801A8C60 (p + 0x20, -1) and 801A8C60
// (p + 0x10, -1) (each skipped when its address is 0, which a non-null p never gives
// but for p near the top of memory), 801A8798 (p, -1), and when flag (16 bits, signed)
// is above 0, 801968E4 (p) (by the look the members' destructors and a delete, a
// guess). Frame 0x10: r31 at +0xC (= flag), r30 at +8 (= p). Callers: 9 (801A86E0,
// 801AC84C, 801ADE80, 801AE088, 801AF35C, 801BB164, 801C0978, 801CED08, 801CF5B0).
// Time: 8; 2 and 3 (call); 2 and 3 (call); 2 and 3 (call); 2, and 2 (delete); 8.
// Null: 8, 8.
void Destroy_801A8710(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(8);
    uint32_t f = enter_frame(0x10);
    save_reg(31, f + 0xC);
    g_set_gpr(31, flag);
    save_reg(30, f + 8);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(2);
        if (p + 0x20 != 0) {
            g_charge(3);
            g_set_gpr(3, p + 0x20);
            g_set_gpr(4, 0xFFFFFFFF);
            g_call_from(0x801A8C60, 0x801A8740);
        }
        g_charge(2);
        if (p + 0x10 != 0) {
            g_charge(3);
            g_set_gpr(3, p + 0x10);
            g_set_gpr(4, 0xFFFFFFFF);
            g_call_from(0x801A8C60, 0x801A8754);
        }
        g_charge(2);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, 0xFFFFFFFF);
        g_call_from(0x801A8798, 0x801A8768);
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call_from(0x801968E4, 0x801A8778);
        }
    }
    g_charge(8);
    g_set_gpr(3, p);
    load_reg(31, f + 0xC);
    load_reg(30, f + 8);
    leave_frame(f);
}

// The destructor shape of 801A9128, 801A9414 and 801B494C (p, flag) -> p: when p is not
// null, begin (frame + 0x10, p) and end (frame + 0xC, p) fill two iterators in the
// frame, erase (frame + 8, p, frame + 0xC, frame + 0x10) erases the range, header (p)
// -> h, drop (p, h) frees the header node, set (p, 0), and p's word +8 = 0; then when
// flag (16 bits, signed) is above 0, 80010508 (p). By the look a container's destructor
// (a guess). Frame 0x20: r31 at +0x1C (= flag), r30 at +0x18 (= p).
// Time: 8; 1; 3, 3, 5, 2, 3, 3 before the six calls; 2; 2, and 2 (delete); 8.
// Null: 8, 8. The calls of each original are named in dc_call, step by step (0 begin,
// 1 end, 2 erase, 3 header, 4 drop, 5 set, 6 delete), each at its own bl.
enum { DC_801A9128, DC_801A9414, DC_801B494C };

static void dc_call(int k, int step) {
    switch (k * 8 + step) {
    case DC_801A9128 * 8 + 0: g_call_from(0x801A8C3C, 0x801A9154); break;
    case DC_801A9128 * 8 + 1: g_call_from(0x801A8C48, 0x801A9160); break;
    case DC_801A9128 * 8 + 2: g_call_from(0x801A91D4, 0x801A9174); break;
    case DC_801A9128 * 8 + 3: g_call_from(0x801A8924, 0x801A917C); break;
    case DC_801A9128 * 8 + 4: g_call_from(0x801A8AD8, 0x801A9188); break;
    case DC_801A9128 * 8 + 5: g_call_from(0x801A91CC, 0x801A9194); break;
    case DC_801A9128 * 8 + 6: g_call_from(DELETE_80010508, 0x801A91AC); break;
    case DC_801A9414 * 8 + 0: g_call_from(0x801A9104, 0x801A9440); break;
    case DC_801A9414 * 8 + 1: g_call_from(0x801A9110, 0x801A944C); break;
    case DC_801A9414 * 8 + 2: g_call_from(0x801A94C0, 0x801A9460); break;
    case DC_801A9414 * 8 + 3: g_call_from(0x801A8DEC, 0x801A9468); break;
    case DC_801A9414 * 8 + 4: g_call_from(0x801A8FA0, 0x801A9474); break;
    case DC_801A9414 * 8 + 5: g_call_from(0x801A94B8, 0x801A9480); break;
    case DC_801A9414 * 8 + 6: g_call_from(DELETE_80010508, 0x801A9498); break;
    case DC_801B494C * 8 + 0: g_call_from(0x801B4D78, 0x801B4978); break;
    case DC_801B494C * 8 + 1: g_call_from(0x801B4D84, 0x801B4984); break;
    case DC_801B494C * 8 + 2: g_call_from(0x801B4A1C, 0x801B4998); break;
    case DC_801B494C * 8 + 3: g_call_from(0x8018FACC, 0x801B49A0); break;
    case DC_801B494C * 8 + 4: g_call_from(0x801B49F8, 0x801B49AC); break;
    case DC_801B494C * 8 + 5: g_call_from(0x801B49F0, 0x801B49B8); break;
    case DC_801B494C * 8 + 6: g_call_from(DELETE_80010508, 0x801B49D0); break;
    }
}

static void destroy_container(int k) {
    uint32_t p = G_ARG(0), flag = G_ARG(1);
    g_charge(8);
    uint32_t f = enter_frame(0x20);
    save_reg(31, f + 0x1C);
    g_set_gpr(31, flag);
    save_reg(30, f + 0x18);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(1);
        g_charge(3);
        g_set_gpr(4, p);
        g_set_gpr(3, f + 0x10);
        dc_call(k, 0);
        g_charge(3);
        g_set_gpr(4, p);
        g_set_gpr(3, f + 0xC);
        dc_call(k, 1);
        g_charge(5);
        g_set_gpr(4, p);
        g_set_gpr(3, f + 8);
        g_set_gpr(5, f + 0xC);
        g_set_gpr(6, f + 0x10);
        dc_call(k, 2);
        g_charge(2);
        g_set_gpr(3, p);
        dc_call(k, 3);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, p);
        dc_call(k, 4);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, 0);
        dc_call(k, 5);
        g_charge(2);
        g_write32(p + 8, 0);
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            dc_call(k, 6);
        }
    }
    g_charge(8);
    g_set_gpr(3, p);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    leave_frame(f);
}

// 801A9128 (p, flag) -> p: destroy_container with 801A8C3C, 801A8C48, 801A91D4,
// 801A8924, 801A8AD8, 801A91CC. Callers: 13 (801A86D4, 801A93E4, 801AD6CC, 801ADECC,
// 801AE360, 801AE3B0, 801AE52C, 801AE5E0, 801AF350, 801BB158, 801C096C, 801CECFC,
// 801CF5A4).
void DestroyContainer_801A9128(void) { destroy_container(DC_801A9128); }

// 801A9414 (p, flag) -> p: destroy_container with 801A9104, 801A9110, 801A94C0,
// 801A8DEC, 801A8FA0, 801A94B8. Callers: 14, two each in 801A9388, 801AD684, 801ADD88,
// and eight in 801AE254.
void DestroyContainer_801A9414(void) { destroy_container(DC_801A9414); }

// 801B494C (p, flag) -> p: destroy_container with 801B4D78, 801B4D84, 801B4A1C,
// 8018FACC, 801B49F8, 801B49F0. Callers: 801B4908 (in 801B4808).
void DestroyContainer_801B494C(void) { destroy_container(DC_801B494C); }

// ---------------------------------------------------------------------------------
// Trees and lists

// 801AB4C4 and 801AB5F8 (tree, list): walk the tree in order from its first node (the
// header's word +0) to the header, and for every node whose byte +0x1C is non-zero
// (801AB4C4) or zero (801AB5F8) put a new 0xC-byte list node (80196798) holding the
// address of the node's key (node + 0x14) before the list's head (list + 4 is the head
// node's address), the list's count at +8 going up by one. As the original, the new
// node's +4 is the head's previous (itself when that is null), its +0 the head (itself
// when the head is null), and frame + 0xC, frame + 8 = the head, frame + 0x24 = the
// frame's own address (where the original stores r1) before the value goes in. Frame
// 0x50: r25-r31 at +0x34 (stmw); during the call r25 = the head, r26 = its previous,
// r27 = tree, r28 = list, r29 = node + 0x14, r30 = the node, r31 = the frame. r3 is left
// as the walk leaves it. Callers: 801ABC68 (801AB4C4), 801ABC5C (801AB5F8), both in
// 801ABC14. Time: 20; per node 4 for the test and, for a node taken, 6 (alloc), 2 + 1,
// 3 + 2 or 3 + 1, 7, 2 (value stored), 3; then 5 and either 1 + 5 + 1 per further left
// step + 2 (down the right subtree), or 2 + 3 + 2 per further step up + 3, and 1 when
// the parent is the next node; 3 for the loop's test; 18 at the end.
static void collect_keys(int want_set) {
    uint32_t tree = G_ARG(0), list = G_ARG(1);
    g_charge(20);
    uint32_t f = enter_frame(0x50);
    save_regs_from(25, f + 0x34);
    g_set_gpr(27, tree);
    g_set_gpr(31, f);
    g_set_gpr(28, list);
    uint32_t r3 = g_read32(tree);
    g_set_gpr(3, r3);
    uint32_t node = g_read32(r3);
    g_set_gpr(30, node);
    for (;;) {
        g_charge(3);
        if (node == g_read32(tree))
            break;
        g_charge(4);
        uint8_t mark = g_read8(node + 0x1C);
        g_set_gpr(29, node + 0x14);
        if ((mark != 0) == (want_set != 0)) {
            g_charge(6);
            uint32_t head = g_read32(list + 4);
            g_set_gpr(25, head);
            g_set_gpr(3, 0xC);
            g_write32(f + 0xC, head);
            uint32_t prev = g_read32(head + 4);
            g_set_gpr(26, prev);
            g_write32(f + 8, head);
            g_call_from(ALLOC_80196798, want_set ? 0x801AB510 : 0x801AB644);
            uint32_t n = g_gpr(3);
            g_charge(2);
            if (prev == 0) {
                g_charge(1);
                prev = n;
                g_set_gpr(26, prev);
            } else {
                g_charge(1);
            }
            g_charge(3);
            g_write32(n + 4, prev);
            uint32_t next;
            if (head == 0) {
                g_charge(1);
                next = n;
            } else {
                g_charge(2);
                next = head;
            }
            g_charge(7);
            g_write32(n, next);
            g_write32(head + 4, n);
            uint32_t r4 = g_read32(head + 4);
            g_set_gpr(4, r4);
            r3 = g_read32(r4 + 4);
            g_set_gpr(3, r3);
            uint32_t r5 = r4 + 8;
            g_set_gpr(5, r5);
            g_write32(r3, r4);
            if (r5 != 0) {
                g_charge(2);
                g_write32(f + 0x24, f);
                g_write32(r5, node + 0x14);
            }
            g_charge(3);
            uint32_t count = g_read32(list + 8);
            g_write32(list + 8, count + 1);
        }
        // The next node in order.
        g_charge(5);
        g_set_gpr(3, LIS_80240000);
        uint32_t r4 = g_read32(node + 8);
        g_set_gpr(4, r4);
        if (r4 != END_NODE) {
            g_charge(1);
            g_charge(5);
            uint32_t r5 = g_read32(r4);
            g_set_gpr(5, r5);
            while (r5 != END_NODE) {
                g_charge(1);
                r4 = r5;
                g_set_gpr(4, r4);
                r5 = g_read32(r4);
                g_set_gpr(5, r5);
            }
            g_charge(2);
            node = r4;
        } else {
            g_charge(2);
            r3 = g_read32(node + 4);
            g_set_gpr(3, r3);
            g_charge(3);
            while (node == g_read32(r3 + 8)) {
                g_charge(2);
                node = r3;
                r3 = g_read32(r3 + 4);
                g_set_gpr(3, r3);
            }
            g_charge(3);
            if (g_read32(node + 8) != r3) {
                g_charge(1);
                node = r3;
            }
        }
        g_set_gpr(30, node);
    }
    g_charge(18);
    load_regs_from(25, f + 0x34);
    leave_frame(f);
}

void CollectMarkedKeys_801AB4C4(void) { collect_keys(1); }

void CollectUnmarkedKeys_801AB5F8(void) { collect_keys(0); }

// 801ABE38 (out, tree, key) -> the byte left at out + 4: an insert of key into the tree
// if no equal key is there (by its shape the unique insert of a sorted map, a guess):
// 801A8FC8 (tree) -> &root, 801A8DEC (tree) -> the header; then down from the root, at
// each node 801AB4BC (node) -> &its key, 801AC1DC (frame + 8, key) -> &key's key, and
// 8018FD28 (tree + 0xD, key's key, node's key) -> less (a byte), left when less, else
// right. With the tree's byte +4 set, 801AC0B4 (frame + 0x14, tree, END_NODE (where the
// walk ended), parent, key) inserts there and 801AC0A0 (frame + 0x28, frame + 0x14,
// 805D7FB0) makes the result. Otherwise the iterator at frame + 0x10 = 801A8FD4 of
// 801AC098 (frame + 0x18, parent); when the last step went left, 801A9110 (frame +
// 0x1C, tree) and 80187678 (frame + 0x10, frame + 0x1C) test it against the first node:
// equal inserts (801AC0B4 at frame + 0x20, result with 805D7FB1); else 801AC010
// (frame + 0x10) steps back. Then 801AC1DC (frame + 0xC, key), 801AC008 (frame + 0x10)
// -> node, 801AB4BC and 8018FD28 compare: the earlier node's key less than key inserts
// (801AC0B4 at frame + 0x24, result with 805D7FB2), else the result is the existing one
// (801AC0A0 (frame + 0x28, frame + 0x10, 805D7FB3)). out's word +0 and byte +4 = the
// result's (frame + 0x28, + 0x2C). Frame 0x50: r25-r31 at +0x34 (stmw); r25 the last
// less (1 at first), r26 = END_NODE then &key's key, r27 = out, r28 = tree, r29 = key,
// r30 the walk's node, r31 the parent (801A8DEC's result at first). Callers: 801ABCC0,
// 801ABD20 (in 801ABC14). Time: 19; 3; 5; per step 3, 4, 4, 3, 2 or 1, and 2 for the
// test; 3; then the paths' blocks as written below; 20 at the end.
void InsertUnique_801ABE38(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    g_charge(19);
    uint32_t f = enter_frame(0x50);
    save_regs_from(25, f + 0x34);
    g_set_gpr(28, tree);
    g_set_gpr(27, out);
    g_set_gpr(29, key);
    g_set_gpr(3, tree);
    g_call_from(0x801A8FC8, 0x801ABE58);
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(30, node);
    g_set_gpr(3, tree);
    g_call_from(0x801A8DEC, 0x801ABE64);
    g_charge(5);
    g_set_gpr(4, LIS_80240000);
    uint32_t parent = g_gpr(3);
    g_set_gpr(31, parent);
    uint32_t less = 1;
    g_set_gpr(25, less);
    g_set_gpr(26, END_NODE);
    for (;;) {
        g_charge(2);
        if (node == END_NODE)
            break;
        g_charge(3);
        parent = node;
        g_set_gpr(31, parent);
        g_set_gpr(3, node);
        g_call_from(0x801AB4BC, 0x801ABE84);
        g_charge(4);
        uint32_t node_key = g_gpr(3);
        g_set_gpr(25, node_key);
        g_set_gpr(4, key);
        g_set_gpr(3, f + 8);
        g_call_from(0x801AC1DC, 0x801ABE94);
        g_charge(4);
        g_set_gpr(4, g_read32(g_gpr(3)));
        g_set_gpr(3, tree + 0xD);
        g_set_gpr(5, g_read32(node_key));
        g_call_from(0x8018FD28, 0x801ABEA4);
        g_charge(3);
        less = g_gpr(3);
        g_set_gpr(25, less);
        if ((less & 0xFF) != 0) {
            g_charge(2);
            node = g_read32(node);
        } else {
            g_charge(1);
            node = g_read32(node + 8);
        }
        g_set_gpr(30, node);
    }
    g_charge(3);
    // 801AC0B4 (frame + at, tree, node, parent, key), then 801AC0A0 (frame + 0x28,
    // frame + at, flag byte's address).
    #define INSERT_AT(at, site_insert, site_result, flag_addr)    \
        do {                                                       \
            g_charge(6);                                           \
            g_set_gpr(4, tree);                                    \
            g_set_gpr(5, node);                                    \
            g_set_gpr(6, parent);                                  \
            g_set_gpr(7, key);                                     \
            g_set_gpr(3, f + (at));                                \
            g_call_from(0x801AC0B4, site_insert);                  \
            g_charge(4);                                           \
            g_set_gpr(3, f + 0x28);                                \
            g_set_gpr(4, f + (at));                                \
            g_set_gpr(5, flag_addr);                               \
            g_call_from(0x801AC0A0, site_result);                  \
            g_charge(1);                                           \
        } while (0)
    if (g_read8(tree + 4) != 0) {
        INSERT_AT(0x14, 0x801ABEE8, 0x801ABEF8, 0x805D7FB0);
    } else {
        g_charge(3);
        g_set_gpr(4, parent);
        g_set_gpr(3, f + 0x18);
        g_call_from(0x801AC098, 0x801ABF08);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, f + 0x10);
        g_call_from(0x801A8FD4, 0x801ABF14);
        g_charge(2);
        int done = 0;
        if ((less & 0xFF) != 0) {
            g_charge(3);
            g_set_gpr(4, tree);
            g_set_gpr(3, f + 0x1C);
            g_call_from(0x801A9110, 0x801ABF28);
            g_charge(3);
            g_set_gpr(3, f + 0x10);
            g_set_gpr(4, f + 0x1C);
            g_call_from(0x80187678, 0x801ABF34);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                INSERT_AT(0x20, 0x801ABF54, 0x801ABF64, 0x805D7FB1);
                done = 1;
            } else {
                g_charge(2);
                g_set_gpr(3, f + 0x10);
                g_call_from(0x801AC010, 0x801ABF70);
            }
        }
        if (!done) {
            g_charge(3);
            g_set_gpr(4, key);
            g_set_gpr(3, f + 0xC);
            g_call_from(0x801AC1DC, 0x801ABF7C);
            g_charge(3);
            uint32_t key_key = g_gpr(3);
            g_set_gpr(26, key_key);
            g_set_gpr(3, f + 0x10);
            g_call_from(0x801AC008, 0x801ABF88);
            g_charge(1);
            g_call_from(0x801AB4BC, 0x801ABF8C);
            g_charge(4);
            g_set_gpr(4, g_read32(g_gpr(3)));
            g_set_gpr(3, tree + 0xD);
            g_set_gpr(5, g_read32(key_key));
            g_call_from(0x8018FD28, 0x801ABF9C);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                INSERT_AT(0x24, 0x801ABFBC, 0x801ABFCC, 0x805D7FB2);
            } else {
                g_charge(4);
                g_set_gpr(3, f + 0x28);
                g_set_gpr(4, f + 0x10);
                g_set_gpr(5, 0x805D7FB3);
                g_call_from(0x801AC0A0, 0x801ABFE0);
            }
        }
    }
    #undef INSERT_AT
    g_charge(20);
    uint8_t b = g_read8(f + 0x2C);
    g_set_gpr(3, b);
    g_write32(out, g_read32(f + 0x28));
    g_write8(out + 4, b);
    load_regs_from(25, f + 0x34);
    leave_frame(f);
}

// 801AC0B4 (out, tree, x, parent, key) -> 801DBE24's result: a new tree node (80196798
// (0x18)) with +4 = parent, +0xC = 0, +0 = +8 = END_NODE and the two words of key at
// +0x10 (stored when node + 0x10 is not 0; frame + 0x1C = the frame's address there, as
// the original stores r1); the tree's count +8 goes up by one; the node goes left of
// parent when parent is the header, x is not the end node, or 80018504 (key's word,
// parent's +0x10) is below 0, keeping the header's +4 (root) and +8 (leftmost) right,
// else right of parent, keeping the header's +8 (rightmost; the field names are
// guesses); then 801DBE24 (tree, x, parent, node) and out's word = node. Frame 0x40:
// r25-r31 at +0x24 (stmw); r25 = out, r26 = tree, r27 = x, r28 = parent, r29 = key,
// r30 = the node, r31 = the frame. Callers: 801ABEE8, 801ABF54, 801ABFBC (in 801ABE38).
// Time: 22 (alloc); 10; 5 (key stored); 6; 4; 3 (strcmp); 2; 4 + 4 (parent the header),
// or 4 + 3 (+ 2 when it is the header's leftmost); 5 (+ 1) going right; 5 (801DBE24); 19.
void InsertNode_801AC0B4(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), x = G_ARG(2), parent = G_ARG(3), key = G_ARG(4);
    g_charge(22);
    uint32_t f = enter_frame(0x40);
    save_regs_from(25, f + 0x24);
    g_set_gpr(25, out);
    g_set_gpr(31, f);
    g_set_gpr(26, tree);
    g_set_gpr(27, x);
    g_set_gpr(28, parent);
    g_set_gpr(29, key);
    g_set_gpr(3, 0x18);
    g_call_from(ALLOC_80196798, 0x801AC0E0);
    g_charge(10);
    uint32_t n = g_gpr(3);
    g_write32(n + 4, parent);
    g_set_gpr(30, n);
    g_set_gpr(5, 0);
    g_set_gpr(4, LIS_80240000);
    g_write32(n + 0xC, 0);
    uint32_t r3 = n + 0x10;
    g_set_gpr(3, r3);
    g_write32(n, END_NODE);
    g_write32(n + 8, END_NODE);
    if (r3 != 0) {
        g_charge(5);
        uint32_t k0 = g_read32(key);
        g_write32(f + 0x1C, f);
        g_write32(r3, k0);
        g_write32(r3 + 4, g_read32(key + 4));
    }
    g_charge(6);
    r3 = g_read32(tree + 8);
    g_set_gpr(3, r3);
    g_write32(tree + 8, r3 + 1);
    int left = 1;
    if (parent != g_read32(tree)) {
        g_charge(4);
        g_set_gpr(3, LIS_80240000);
        if (x == END_NODE) {
            g_charge(3);
            g_set_gpr(3, g_read32(key));
            g_set_gpr(4, g_read32(parent + 0x10));
            g_call_from(STRCMP_80018504, 0x801AC150);
            g_charge(2);
            if ((int32_t)g_gpr(3) >= 0)
                left = 0;
        }
    }
    if (left) {
        g_charge(4);
        g_write32(parent, n);
        r3 = g_read32(tree);
        g_set_gpr(3, r3);
        if (parent == r3) {
            g_charge(4);
            g_write32(r3 + 4, n);
            r3 = g_read32(tree);
            g_set_gpr(3, r3);
            g_write32(r3 + 8, n);
        } else {
            g_charge(3);
            if (parent == g_read32(r3)) {
                g_charge(2);
                g_write32(r3, n);
            }
        }
    } else {
        g_charge(5);
        g_write32(parent + 8, n);
        r3 = g_read32(tree);
        g_set_gpr(3, r3);
        if (parent == g_read32(r3 + 8)) {
            g_charge(1);
            g_write32(r3 + 8, n);
        }
    }
    g_charge(5);
    g_set_gpr(3, tree);
    g_set_gpr(4, x);
    g_set_gpr(5, parent);
    g_set_gpr(6, n);
    g_call_from(0x801DBE24, 0x801AC1B8);
    g_charge(19);
    g_write32(out, n);
    load_regs_from(25, f + 0x24);
    leave_frame(f);
}

// 801AC234 (p, x) -> p: sets up three empty trees at p, p + 0x10, p + 0x20 (headers from
// 80196798 (0x20), (0x18), (0x18)), each with its byte +4 = 0, +0xC = the byte at
// 805D9818, 805D981C, 805D9820 and +0xD = a byte of this function's frame that nothing
// writes (frame + 0x1C, + 0x14, + 0xC: the original copies bytes of uninitialised
// locals), the three bytes also stored at frame + 0x18, + 0x10, + 8; then p + 0x30 = x.
// Frame 0x30: r31 at +0x2C (= x), r30 at +0x28 (= p). Callers: 801AC778 (in 801AC744)
// and 801AE2CC, 801AE36C, 801AE3BC, 801AE538 (in 801AE254). Time: 16, 19, 19 before the
// three calls; 20.
void InitThreeTrees_801AC234(void) {
    uint32_t p = G_ARG(0), x = G_ARG(1);
    static const struct { uint32_t at, byte_addr, stale_at, copy_at, size, site; } t[3] = {
        {0x00, 0x805D9818, 0x1C, 0x18, 0x20, 0x801AC270},
        {0x10, 0x805D981C, 0x14, 0x10, 0x18, 0x801AC2BC},
        {0x20, 0x805D9820, 0x0C, 0x08, 0x18, 0x801AC308},
    };
    g_charge(16);
    uint32_t f = enter_frame(0x30);
    uint8_t stale = g_read8(f + t[0].stale_at);
    save_reg(31, f + 0x2C);
    g_set_gpr(31, x);
    save_reg(30, f + 0x28);
    g_set_gpr(30, p);
    for (int i = 0; i < 3; i++) {
        if (i > 0) {
            uint32_t node = g_gpr(3);
            g_set_gpr(5, 0);
            stale = g_read8(f + t[i].stale_at);
            init_header(node, p, t[i - 1].at, t[i - 1].at + 8);
            g_set_gpr(3, t[i].size);
        } else {
            g_set_gpr(3, 0);
            g_set_gpr(3, t[i].size);
        }
        uint8_t b = g_read8(t[i].byte_addr);
        if (i == 0)
            g_set_gpr(5, b);
        else
            g_set_gpr(4, b);
        g_write8(p + t[i].at + 4, 0);
        g_write8(p + t[i].at + 0xC, b);
        g_write8(f + t[i].copy_at, b);
        g_write8(p + t[i].at + 0xD, stale);
        g_call_from(ALLOC_80196798, t[i].site);
        g_charge(i < 2 ? 19 : 20);
    }
    init_header(g_gpr(3), p, 0x20, 0x28);
    g_write32(p + 0x30, x);
    g_set_gpr(3, p);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    leave_frame(f);
}

// 801AC744 (p, x, y) -> p: bytes +0, +1, +2 = 0, 801AC234 (p + 4, y) (three trees),
// +0x38 = x, and a fourth empty tree at +0x3C (header from 80196798 (0x20)) with byte
// +0x40 = 0, +0x48 = the byte at 805D9838 (also stored at frame + 8), +0x49 = a byte of
// this function's frame that nothing writes (frame + 0xC), count +0x44 = 0. Frame 0x20:
// r31 at +0x1C (= x), r30 at +0x18 (= p). Callers: 801A85CC, 801AF2BC, 801BB064,
// 801C09D0, 801CEC90, 801CF4F0. Time: 14, 10 before the two calls; 19.
void InitFourTrees_801AC744(void) {
    uint32_t p = G_ARG(0), x = G_ARG(1), y = G_ARG(2);
    g_charge(14);
    uint32_t f = enter_frame(0x20);
    save_reg(31, f + 0x1C);
    g_set_gpr(31, x);
    g_set_gpr(4, y);
    save_reg(30, f + 0x18);
    g_set_gpr(30, p);
    g_write8(p, 0);
    g_set_gpr(3, p + 4);
    g_write8(p + 1, 0);
    g_write8(p + 2, 0);
    g_call_from(0x801AC234, 0x801AC778);
    g_charge(10);
    g_write32(p + 0x38, x);
    g_set_gpr(4, 0);
    uint8_t stale = g_read8(f + 0xC);
    g_set_gpr(3, 0x20);
    uint8_t b = g_read8(0x805D9838);
    g_set_gpr(5, b);
    g_write8(p + 0x40, 0);
    g_write8(p + 0x48, b);
    g_write8(f + 8, b);
    g_write8(p + 0x49, stale);
    g_call_from(ALLOC_80196798, 0x801AC7A0);
    g_charge(19);
    init_header(g_gpr(3), p, 0x3C, 0x44);
    g_set_gpr(3, p);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    leave_frame(f);
}

// 801AC7EC (p, q) -> 801A8710's result: a temporary object at frame + 0x24 built by
// 801AD6FC (frame + 0x24, q) (a copy of q, by the look), with frame + 0x20 = q's word
// +0x30; 801AC890 (frame + 0x10, p, frame + 0x20), 801AC87C (frame + 8, frame + 0x10)
// and 801AC868 (frame + 0x18, frame + 8, frame + 0xC) pass it on (an insert into p, a
// guess), and 801A8710 (frame + 0x24, -1) destroys it. Frame 0x60: r31 at +0x5C
// (= frame + 0x24), r30 at +0x58 (= p). Callers: 801AE33C, 801AE38C, 801AE508, 801AE5BC
// (in 801AE254). Time: 11, 4, 3, 4, 3 before the five calls; 7.
void InsertTemporaryCopy_801AC7EC(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(11);
    uint32_t f = enter_frame(0x60);
    save_reg(31, f + 0x5C);
    g_set_gpr(31, f + 0x24);
    save_reg(30, f + 0x58);
    g_set_gpr(30, p);
    g_set_gpr(3, f + 0x24);
    g_write32(f + 0x20, g_read32(q + 0x30));
    g_call_from(0x801AD6FC, 0x801AC814);
    g_charge(4);
    g_set_gpr(4, p);
    g_set_gpr(3, f + 0x10);
    g_set_gpr(5, f + 0x20);
    g_call_from(0x801AC890, 0x801AC824);
    g_charge(3);
    g_set_gpr(3, f + 8);
    g_set_gpr(4, f + 0x10);
    g_call_from(0x801AC87C, 0x801AC830);
    g_charge(4);
    g_set_gpr(3, f + 0x18);
    g_set_gpr(4, f + 8);
    g_set_gpr(5, f + 0xC);
    g_call_from(0x801AC868, 0x801AC840);
    g_charge(3);
    g_set_gpr(3, f + 0x24);
    g_set_gpr(4, 0xFFFFFFFF);
    g_call_from(0x801A8710, 0x801AC84C);
    g_charge(7);
    load_reg(31, f + 0x5C);
    load_reg(30, f + 0x58);
    leave_frame(f);
}

// 801ACDBC (_, p, v) -> r3 as left: 801861D4 (0x38, p) -> p (ReturnSecondArg: a
// placement new, by the look); when p is not null, frame + 0x1C = the frame's address
// (where the original stores r1) and 801ACE48 (p, v) (a constructor, a guess). The
// original's code at 801ACE04-801ACE1C is reached by no branch (an exception handler's
// landing pad, a guess) and is not written. Frame 0x30: r31 at +0x2C (= the frame), r30
// at +0x28 (= p), r29 at +0x24 (= 801861D4's result), r28 at +0x20 (= v). Callers:
// 801AC934, 801ACA8C, 801ACC50 (in 801AC890). Time: 12; 2; 3 and 1 when not null; 11.
void ConstructInPlace_801ACDBC(void) {
    uint32_t p = G_ARG(1), v = G_ARG(2);
    g_charge(12);
    uint32_t f = enter_frame(0x30);
    g_set_gpr(3, 0x38);
    save_reg(31, f + 0x2C);
    g_set_gpr(31, f);
    save_reg(30, f + 0x28);
    g_set_gpr(30, p);
    save_reg(29, f + 0x24);
    save_reg(28, f + 0x20);
    g_set_gpr(28, v);
    g_call_from(RETURN_SECOND_801861D4, 0x801ACDE8);
    g_charge(2);
    uint32_t obj = g_gpr(3);
    g_set_gpr(29, obj);
    if (obj != 0) {
        g_charge(3);
        g_write32(f + 0x1C, f);
        g_set_gpr(4, v);
        g_call_from(0x801ACE48, 0x801ACDFC);
        g_charge(1);
    }
    g_charge(11);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    load_reg(28, f + 0x20);
    leave_frame(f);
}

// The copy of 801ACF24 and 801AD108 (dst, src) -> r3 as left: copies src's nodes into
// dst's (empty) tree. From src's root (its header's +4), node by node as the original
// goes (to each node's +0 after its right subtree is copied by `copy_right`): make
// (node's key) -> v (80187764), create (dst, prev, v) -> the new node, the first new
// node kept as the root, copy_right (dst, node's +8, new) -> new's +8, set_key (dst,
// new + 0x10, node + 0x10), and prev's +0 = new. Then prev's +0 = END_NODE, the
// header's +4 = the root, dst's count +8 = src's, and the header's +0 and +8 the leftmost
// and rightmost (or the header itself when the root is the end node). By the look the
// copy of a red-black map (a guess). Frame 0x30: r24-r31 at +0x10 (stmw); r24 = src,
// r25 = the header, r26 = prev, r27 = src's node, r28 = the root, r29 = the new node,
// r30 = END_NODE, r31 = dst. Time: 24; per node 2 (loop test), 2, 4, 3 (+ 1 at the
// first), 4, 5, 3; 2 for the last test; 10; then 1 + 3 + 1 per further left step, 6,
// 3 + 1 per further right step, 2; or 3 (empty); 16.
// The calls of each original, step by step (0 make, 1 create, 2 copy_right, 3 set_key),
// each at its own bl.
enum { CT_801ACF24, CT_801AD108 };

static void ct_call(int k, int step) {
    switch (k * 4 + step) {
    case CT_801ACF24 * 4 + 0: g_call_from(0x80187764, 0x801ACF60); break;
    case CT_801ACF24 * 4 + 1: g_call_from(0x801AB380, 0x801ACF70); break;
    case CT_801ACF24 * 4 + 2: g_call_from(0x801AB0F0, 0x801ACF90); break;
    case CT_801ACF24 * 4 + 3: g_call_from(0x801AB348, 0x801ACFA4); break;
    case CT_801AD108 * 4 + 0: g_call_from(0x80187764, 0x801AD144); break;
    case CT_801AD108 * 4 + 1: g_call_from(0x801AD5A0, 0x801AD154); break;
    case CT_801AD108 * 4 + 2: g_call_from(0x801AD290, 0x801AD174); break;
    case CT_801AD108 * 4 + 3: g_call_from(0x801AD22C, 0x801AD188); break;
    }
}

static void copy_tree(int k) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(24);
    uint32_t f = enter_frame(0x30);
    save_regs_from(24, f + 0x10);
    g_set_gpr(31, dst);
    g_set_gpr(24, src);
    g_set_gpr(3, LIS_80240000);
    g_set_gpr(30, END_NODE);
    uint32_t r4 = g_read32(src);
    g_set_gpr(4, r4);
    uint32_t header = g_read32(dst);
    g_set_gpr(25, header);
    uint32_t node = g_read32(r4 + 4);
    g_set_gpr(27, node);
    uint32_t prev = header, root = node;
    g_set_gpr(26, prev);
    g_set_gpr(28, root);
    for (;;) {
        g_charge(2);
        if (node == END_NODE)
            break;
        g_charge(2);
        g_set_gpr(3, node);
        ct_call(k, 0);
        g_charge(4);
        g_set_gpr(5, g_gpr(3));
        g_set_gpr(3, dst);
        g_set_gpr(4, prev);
        ct_call(k, 1);
        g_charge(3);
        uint32_t n = g_gpr(3);
        g_set_gpr(29, n);
        if (root == node) {
            g_charge(1);
            root = n;
            g_set_gpr(28, root);
        }
        g_charge(4);
        g_set_gpr(4, g_read32(node + 8));
        g_set_gpr(3, dst);
        g_set_gpr(5, n);
        ct_call(k, 2);
        g_charge(5);
        g_write32(n + 8, g_gpr(3));
        g_set_gpr(3, dst);
        g_set_gpr(4, n + 0x10);
        g_set_gpr(5, node + 0x10);
        ct_call(k, 3);
        g_charge(3);
        g_write32(prev, n);
        prev = n;
        g_set_gpr(26, prev);
        node = g_read32(node);
        g_set_gpr(27, node);
    }
    g_charge(10);
    uint32_t r3 = END_NODE;
    g_write32(prev, END_NODE);
    g_write32(header + 4, root);
    g_write32(dst + 8, g_read32(src + 8));
    r4 = g_read32(dst);
    uint32_t r5 = g_read32(r4 + 4);
    if (r5 != END_NODE) {
        g_charge(1);
        g_charge(3);
        uint32_t r0 = g_read32(r5);
        while (r0 != END_NODE) {
            g_charge(1);
            r5 = r0;
            r0 = g_read32(r5);
        }
        g_charge(6);
        g_write32(r4, r5);
        r4 = g_read32(dst);
        r3 = g_read32(r4 + 4);
        g_charge(3);
        r5 = g_read32(r3 + 8);
        while (r5 != END_NODE) {
            g_charge(1);
            r3 = r5;
            r5 = g_read32(r3 + 8);
        }
        g_charge(2);
        g_write32(r4 + 8, r3);
    } else {
        g_charge(3);
        g_write32(r4, r4);
        r3 = g_read32(dst);
        g_write32(r3 + 8, r3);
    }
    g_set_gpr(3, r3);
    g_set_gpr(4, r4);
    g_set_gpr(5, r5);
    g_charge(16);
    load_regs_from(24, f + 0x10);
    leave_frame(f);
}

// 801ACF24 (dst, src): copy_tree with 801AB380, 801AB0F0, 801AB348. Callers: 801ACF04
// (in 801ACEC0).
void CopyTree_801ACF24(void) { copy_tree(CT_801ACF24); }

// 801AD108 (dst, src): copy_tree with 801AD5A0, 801AD290, 801AD22C. Callers: 801AD0E8
// (in 801AD0A4).
void CopyTree_801AD108(void) { copy_tree(CT_801AD108); }

// The copy constructor of 801AD758 and 801AD8B8 (p, q) -> p: bytes +4, +0xC, +0xD from
// q, an empty tree at p (header from 80196798 (size)), then p's root = copy (p, q's
// root (root_of (q)'s word), header (p)) (the copy of q's tree under p's header), stored
// through root_ref (p); p's count +8 = count (q); and when the root is not the end node,
// p's leftmost = 8018762C (root) (stored through left_ref (p)) and rightmost = 80187744
// (root) (through right_ref (p)), else both = header (p). Frame 0x20: r31 at +0x1C
// (= p), r30 at +0x18 (the value being stored), r29 at +0x14 (= q). Time: 16, 13, 3, 5,
// 3, 3, 3 before the first seven calls; 5; then 2, 2, 3, 3, 2, 3 before the six calls
// and 2; or 2, 3, 3, 3 before the four calls and 1; 9.
// The calls of each original by step, each at its own bl: 0 alloc, 1 header, 2 root_of,
// 3 copy, 4 root_ref, 5 count, 6 root_ref, 7 root_ref, 8 8018762C, 9 left_ref,
// 10 root_ref, 11 80187744, 12 right_ref; on the empty path 13 header, 14 left_ref,
// 15 header, 16 right_ref.
enum { CC_801AD758, CC_801AD8B8 };

static void cc_call(int k, int step) {
    switch (k * 32 + step) {
    case CC_801AD758 * 32 + 0: g_call_from(ALLOC_80196798, 0x801AD794); break;
    case CC_801AD758 * 32 + 1: g_call_from(0x801A8DEC, 0x801AD7C8); break;
    case CC_801AD758 * 32 + 2: g_call_from(0x801AB3E8, 0x801AD7D4); break;
    case CC_801AD758 * 32 + 3: g_call_from(0x801AB0F0, 0x801AD7E8); break;
    case CC_801AD758 * 32 + 4: g_call_from(0x801A8FC8, 0x801AD7F4); break;
    case CC_801AD758 * 32 + 5: g_call_from(0x801A9120, 0x801AD800); break;
    case CC_801AD758 * 32 + 6: g_call_from(0x801A8FC8, 0x801AD80C); break;
    case CC_801AD758 * 32 + 7: g_call_from(0x801A8FC8, 0x801AD828); break;
    case CC_801AD758 * 32 + 8: g_call_from(0x8018762C, 0x801AD830); break;
    case CC_801AD758 * 32 + 9: g_call_from(0x801A8DF4, 0x801AD83C); break;
    case CC_801AD758 * 32 + 10: g_call_from(0x801A8FC8, 0x801AD848); break;
    case CC_801AD758 * 32 + 11: g_call_from(0x80187744, 0x801AD850); break;
    case CC_801AD758 * 32 + 12: g_call_from(0x801A8DE0, 0x801AD85C); break;
    case CC_801AD758 * 32 + 13: g_call_from(0x801A8DEC, 0x801AD86C); break;
    case CC_801AD758 * 32 + 14: g_call_from(0x801A8DF4, 0x801AD878); break;
    case CC_801AD758 * 32 + 15: g_call_from(0x801A8DEC, 0x801AD884); break;
    case CC_801AD758 * 32 + 16: g_call_from(0x801A8DE0, 0x801AD890); break;
    case CC_801AD8B8 * 32 + 0: g_call_from(ALLOC_80196798, 0x801AD8F4); break;
    case CC_801AD8B8 * 32 + 1: g_call_from(0x801A8924, 0x801AD928); break;
    case CC_801AD8B8 * 32 + 2: g_call_from(0x801AB0E4, 0x801AD934); break;
    case CC_801AD8B8 * 32 + 3: g_call_from(0x801AD290, 0x801AD948); break;
    case CC_801AD8B8 * 32 + 4: g_call_from(0x801A8B00, 0x801AD954); break;
    case CC_801AD8B8 * 32 + 5: g_call_from(0x801A8C58, 0x801AD960); break;
    case CC_801AD8B8 * 32 + 6: g_call_from(0x801A8B00, 0x801AD96C); break;
    case CC_801AD8B8 * 32 + 7: g_call_from(0x801A8B00, 0x801AD988); break;
    case CC_801AD8B8 * 32 + 8: g_call_from(0x8018762C, 0x801AD990); break;
    case CC_801AD8B8 * 32 + 9: g_call_from(0x801A892C, 0x801AD99C); break;
    case CC_801AD8B8 * 32 + 10: g_call_from(0x801A8B00, 0x801AD9A8); break;
    case CC_801AD8B8 * 32 + 11: g_call_from(0x80187744, 0x801AD9B0); break;
    case CC_801AD8B8 * 32 + 12: g_call_from(0x801A8918, 0x801AD9BC); break;
    case CC_801AD8B8 * 32 + 13: g_call_from(0x801A8924, 0x801AD9CC); break;
    case CC_801AD8B8 * 32 + 14: g_call_from(0x801A892C, 0x801AD9D8); break;
    case CC_801AD8B8 * 32 + 15: g_call_from(0x801A8924, 0x801AD9E4); break;
    case CC_801AD8B8 * 32 + 16: g_call_from(0x801A8918, 0x801AD9F0); break;
    }
}

static void copy_construct(int k, uint32_t size) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(16);
    uint32_t f = enter_frame(0x20);
    save_reg(31, f + 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, size);
    save_reg(30, f + 0x18);
    save_reg(29, f + 0x14);
    g_set_gpr(29, q);
    g_write8(p + 4, g_read8(q + 4));
    g_write8(p + 0xC, g_read8(q + 0xC));
    g_write8(p + 0xD, g_read8(q + 0xD));
    cc_call(k, 0);
    g_charge(13);
    init_header(g_gpr(3), p, 0, 8);
    g_set_gpr(3, p);
    cc_call(k, 1);
    g_charge(3);
    g_set_gpr(30, g_gpr(3));
    g_set_gpr(3, q);
    cc_call(k, 2);
    g_charge(5);
    g_set_gpr(4, g_read32(g_gpr(3)));
    g_set_gpr(3, p);
    g_set_gpr(5, g_gpr(30));
    cc_call(k, 3);
    g_charge(3);
    g_set_gpr(30, g_gpr(3));
    g_set_gpr(3, p);
    cc_call(k, 4);
    g_charge(3);
    g_write32(g_gpr(3), g_gpr(30));
    g_set_gpr(3, q);
    cc_call(k, 5);
    g_charge(3);
    g_write32(p + 8, g_gpr(3));
    g_set_gpr(3, p);
    cc_call(k, 6);
    g_charge(5);
    g_set_gpr(4, LIS_80240000);
    uint32_t root = g_read32(g_gpr(3));
    g_set_gpr(3, root);
    if (root != END_NODE) {
        g_charge(2);
        g_set_gpr(3, p);
        cc_call(k, 7);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3)));
        cc_call(k, 8);
        g_charge(3);
        g_set_gpr(30, g_gpr(3));
        g_set_gpr(3, p);
        cc_call(k, 9);
        g_charge(3);
        g_write32(g_gpr(3), g_gpr(30));
        g_set_gpr(3, p);
        cc_call(k, 10);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3)));
        cc_call(k, 11);
        g_charge(3);
        g_set_gpr(30, g_gpr(3));
        g_set_gpr(3, p);
        cc_call(k, 12);
        g_charge(2);
        g_write32(g_gpr(3), g_gpr(30));
    } else {
        g_charge(2);
        g_set_gpr(3, p);
        cc_call(k, 13);
        g_charge(3);
        g_set_gpr(30, g_gpr(3));
        g_set_gpr(3, p);
        cc_call(k, 14);
        g_charge(3);
        g_write32(g_gpr(3), g_gpr(30));
        g_set_gpr(3, p);
        cc_call(k, 15);
        g_charge(3);
        g_set_gpr(30, g_gpr(3));
        g_set_gpr(3, p);
        cc_call(k, 16);
        g_charge(1);
        g_write32(g_gpr(3), g_gpr(30));
    }
    g_charge(9);
    g_set_gpr(3, p);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    leave_frame(f);
}

// 801AD758 (p, q) -> p: copy_construct with a 0x18-byte header: header 801A8DEC,
// root_of 801AB3E8, copy 801AB0F0, root_ref 801A8FC8, count 801A9120, left_ref 801A8DF4,
// right_ref 801A8DE0. Callers: 801AD724, 801AD730 (in 801AD6FC).
void CopyConstructTree_801AD758(void) { copy_construct(CC_801AD758, 0x18); }

// 801AD8B8 (p, q) -> p: copy_construct with a 0x20-byte header: header 801A8924,
// root_of 801AB0E4, copy 801AD290, root_ref 801A8B00, count 801A8C58, left_ref 801A892C,
// right_ref 801A8918. Callers: 801AD718 (in 801AD6FC).
void CopyConstructTree_801AD8B8(void) { copy_construct(CC_801AD8B8, 0x20); }

// ---------------------------------------------------------------------------------
// Objects built behind a pointer

// 801AEF24 () -> the object or 0: 80196878 (0x30); when not null, 801AC4F8 (object) (a
// base constructor, a guess), then +0 = 802379E0 (a table of functions, by the look),
// the four singles +0x18-+0x24 = 1.0 (the single at 805DC058), +0x28 = 0, and 801AEFA0
// (object + 0x2C, 0). f0 is left holding 1.0 (lfs) on that path. No direct caller: it is
// registered as a creator by 801AF16C (BuildStatic803B5CF4_801AF16C). Frame 0x10: r31 at
// +0xC (= the object), r30 at +8 (= the object after the test). Time: 7; 2; 2 and 13
// when not null; 8.
void CreateObject_801AEF24(void) {
    g_charge(7);
    uint32_t f = enter_frame(0x10);
    g_set_gpr(3, 0x30);
    save_reg(31, f + 0xC);
    save_reg(30, f + 8);
    g_call_from(ALLOC_80196878, 0x801AEF3C);
    g_charge(2);
    uint32_t obj = g_gpr(3);
    g_set_gpr(31, obj);
    if (obj != 0) {
        g_charge(2);
        g_set_gpr(30, obj);
        g_call_from(0x801AC4F8, 0x801AEF4C);
        g_charge(13);
        g_set_fpr_single(0, load_single(0x805DC058));
        uint32_t one = g_read32(0x805DC058);
        g_write32(obj, 0x802379E0);
        g_set_gpr(3, obj + 0x2C);
        g_set_gpr(4, 0);
        g_write32(obj + 0x18, one);
        g_write32(obj + 0x1C, one);
        g_write32(obj + 0x20, one);
        g_write32(obj + 0x24, one);
        g_write32(obj + 0x28, 0);
        g_call_from(0x801AEFA0, 0x801AEF80);
    }
    g_charge(8);
    g_set_gpr(3, obj);
    load_reg(31, f + 0xC);
    load_reg(30, f + 8);
    leave_frame(f);
}

// 801B5144 () -> the object or 0: 80196878 (0x12C); when not null, 801AC4F8 (object),
// +0 = 80237E60 (a table of functions, by the look), byte +0x18 = 0, +0x1C = 0, 801B7440
// (object + 0x20, 80237E60 in r4), byte +0x118 = the byte at 805D9860 (also stored at
// frame + 8), and an empty list at +0x11C (a 0xC-byte head node from 80196798 linked to
// itself) with +0x120, +0x124, +0x128 = 0. No direct caller: registered as a creator by
// 801B5280 (BuildStatic803B5D9C_801B5280). Frame 0x20: r31 at +0x1C (= the object), r30
// at +0x18 (= the object after the test). Time: 7; 2; 2, 8, 5 before the calls and 7
// when not null; 8.
void CreateObject_801B5144(void) {
    g_charge(7);
    uint32_t f = enter_frame(0x20);
    g_set_gpr(3, 0x12C);
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    g_call_from(ALLOC_80196878, 0x801B515C);
    g_charge(2);
    uint32_t obj = g_gpr(3);
    g_set_gpr(31, obj);
    if (obj != 0) {
        g_charge(2);
        g_set_gpr(30, obj);
        g_call_from(0x801AC4F8, 0x801B516C);
        g_charge(8);
        g_set_gpr(4, 0x80237E60);
        g_set_gpr(3, obj + 0x20);
        g_write32(obj, 0x80237E60);
        g_write8(obj + 0x18, 0);
        g_write32(obj + 0x1C, 0);
        g_call_from(0x801B7440, 0x801B518C);
        g_charge(5);
        uint8_t b = g_read8(0x805D9860);
        g_set_gpr(3, 0xC);
        g_write8(f + 8, b);
        g_write8(obj + 0x118, b);
        g_call_from(ALLOC_80196798, 0x801B51A0);
        g_charge(7);
        uint32_t head = g_gpr(3);
        g_write32(head + 4, head);
        g_write32(head, head);
        g_write32(obj + 0x11C, head);
        g_write32(obj + 0x120, 0);
        g_write32(obj + 0x124, 0);
        g_write32(obj + 0x128, 0);
    }
    g_charge(8);
    g_set_gpr(3, obj);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    leave_frame(f);
}

// ---------------------------------------------------------------------------------
// 801B6434 (p, q) -> 0 or 1 (or q's +0x2C == 0 when q's +0x28 is -1): p's +0x18, when
// set, is given back (801BBB08 () -> m, 801BBA10 (m, it)) and cleared; +0x30 = 0; when
// q's +0x28 is -1 the result is whether q's +0x2C is 0, and nothing more; when p's
// +0x28 is 0 the result is 0; else +0x10, +0xC = 0, +0x2C = q's +0x2C, +0x24 = p's +0x28
// + q's +0x28, and +0x18 = 801BBA64 (801BBB08 (), q's +0x10) when q's +0x10 is set (0
// else): when that is 0, +0x44 = 0 and the result 0; else +0x44 = +0x18, +0x30 = q's
// +0x10 and the result 1. What the fields are is not known (by the callee's look a
// resource taken from a manager, a guess). Frame 0x20: r31 at +0x1C (p's old +0x18,
// then q's +0x10), r30 at +0x18 (= q), r29 at +0x14 (= p). Callers: 801BBCE0 (in
// 801BBBFC). Time: 11; 1, 2, 2 (release); 6; 4 (q's +0x28 is -1); 3; 2 (p's +0x28 is
// 0); 11; 1, 2, 4 and 3 (null) or 5 (taking it); 1 and 5 (q's +0x10 null); 8.
void TakeResource_801B6434(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(11);
    uint32_t f = enter_frame(0x20);
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    g_set_gpr(30, q);
    save_reg(29, f + 0x14);
    g_set_gpr(29, p);
    uint32_t old = g_read32(p + 0x18);
    g_set_gpr(31, old);
    if (old != 0) {
        g_charge(1);
        g_call_from(0x801BBB08, 0x801B6460);
        g_charge(2);
        g_set_gpr(4, old);
        g_call_from(0x801BBA10, 0x801B6468);
        g_charge(2);
        g_write32(p + 0x18, 0);
    }
    g_charge(6);
    g_set_gpr(4, 0);
    g_write32(p + 0x30, 0);
    uint32_t r3 = g_read32(q + 0x28);
    g_set_gpr(3, r3);
    if (r3 == 0xFFFFFFFF) {
        g_charge(4);
        g_set_gpr(3, g_read32(q + 0x2C) == 0 ? 1 : 0);
    } else {
        g_charge(3);
        if (g_read32(p + 0x28) == 0) {
            g_charge(2);
            g_set_gpr(3, 0);
        } else {
            g_charge(11);
            g_write32(p + 0x10, 0);
            g_write32(p + 0xC, 0);
            g_write32(p + 0x2C, g_read32(q + 0x2C));
            r3 = g_read32(p + 0x28);
            g_set_gpr(3, r3);
            g_write32(p + 0x24, r3 + g_read32(q + 0x28));
            uint32_t r = g_read32(q + 0x10);
            g_set_gpr(31, r);
            int taken = 1;
            if (r != 0) {
                g_charge(1);
                g_call_from(0x801BBB08, 0x801B64DC);
                g_charge(2);
                g_set_gpr(4, r);
                g_call_from(0x801BBA64, 0x801B64E4);
                g_charge(4);
                g_write32(p + 0x18, g_gpr(3));
                uint32_t got = g_read32(p + 0x18);
                if (got == 0) {
                    g_charge(3);
                    g_write32(p + 0x44, got);
                    g_set_gpr(3, 0);
                    taken = 0;
                }
            } else {
                g_charge(1);
                g_write32(p + 0x18, 0);
            }
            if (taken) {
                g_charge(5);
                uint32_t got = g_read32(p + 0x18);
                g_set_gpr(3, 1);
                g_write32(p + 0x44, got);
                g_write32(p + 0x30, g_read32(q + 0x10));
            }
        }
    }
    g_charge(8);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    leave_frame(f);
}
