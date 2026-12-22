// Round 13 batch n: short functions of 80197650-801AC4F8 that call other game functions,
// some of which can make the thread sleep or give way to another (tools/g_call_check.py:
// `switch`), some through a pointer (`pointer`). Most work on a few kinds of record that
// recur in this part of the binary:
// - a sorted tree whose nodes have the word at +0 to the left, +4 up, +8 to the right,
//   with the end node 80238FC8 (as in calls_r11k.c); 8019A670 and 801A2928 take a node
//   out (the next node in order is found, 801DB7E4 unlinks, 801967E0 frees), 8019B650
//   puts one in unless its key (a string) is there already;
// - objects whose first word is the address of a table at 80236E90-80237944 (by the
//   shape a C++ vtable, a guess), built and taken down here: constructors that call the
//   base constructor and set the table (8019917C, 801A0A28, 801A0E40, 801A22B8,
//   8019E2B8, 801A4840, 801A977C, 801A9E00), destructors that set it, take the members
//   down and free the object when the short second argument is above 0 (8019BD30,
//   8019E0CC, 801AC478: 801968E4 frees, by the look of it), allocate-and-construct
//   pairs (801A0DF4, 801A1D18: 80196878 allocates);
// - a list of 0x28-byte records linked by the word at +0x18, under a mutex at +0x4C of
//   its owner (801DC32C locks, 801DC300 unlocks; 801A9F34, 801AA1E4, 801AA24C,
//   801AA2C0), and a free list of such records (801A48F0, 801A49F0).
// What the records stand for in the game is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2 and `lmw`/`stmw` 11. The
// loops that the generated code moves into a helper are charged per pass as it does.
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds the original's stack frame around its calls, on every
// path, as the original does: the back chain at sp - size, the return address g_lr() at
// sp + 4, each register the original saves written to its slot (f31 with stfd: 8 bytes,
// high word first), r1 at the frame during the calls, the callee-saved registers
// holding during each call what the original has in them, temporaries whose address
// goes to a callee and any other word the original writes into its frame at the
// original's address; at the end the saved registers are loaded back from their slots,
// as the original does, and r1 is put back. Each callee gets the argument registers as
// the original leaves them; registers the original does not set before a call are left
// as the previous callee left them. Functions whose r3 is whatever the last callee
// leaves are declared INT and leave it so.
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_80010688 = 0x80010688,       // (word at 805D9714), not native, not read here
    STRLEN_800187A0 = 0x800187A0,     // strlen, by its symbol
    DVD_CLOSE_800B16A0 = 0x800B16A0,  // DVDClose, by its symbol
    LOOKUP_8018FD28 = 0x8018FD28,     // StringLess_8018FD28 (_, a, b) (native)
    WORDS_EQUAL_80187678 = 0x80187678,  // WordsEqual (a, b) (native)
    ALLOCATE_80196798 = 0x80196798,   // (size) -> memory, not native (by its use, a guess)
    ALLOCATE_80196878 = 0x80196878,   // (size) -> memory or 0, not native (a guess)
    FREE_801967E0 = 0x801967E0,       // Call8006D374OnLocalCopy_801967E0 (p) (native)
    DELETE_801968E4 = 0x801968E4,     // (p), not native (frees, a guess)
    MEMMOVE_8019699C = 0x8019699C,    // MemmoveVia800031EC_8019699C (to, from, n) (native)
    COMPARE_801969BC = 0x801969BC,    // (a, b) -> 0 when equal, not native
    CALL_80198144 = 0x80198144,       // not native
    COPY_WORD_BYTE_80198130 = 0x80198130,   // CopyWordAndByte_80198130 (native)
    BUILD_WORD_BYTE_8019811C = 0x8019811C,  // BuildWordAndByte_8019811C (native)
    INIT_HANDLE_80198CA4 = 0x80198CA4,      // InitHandle_80198CA4 (p) (native)
    CALL_80198FBC = 0x80198FBC,       // not native
    CALL_801990F8 = 0x801990F8,       // (p, 0), not native: a base destructor, a guess
    CALL_80199320 = 0x80199320,       // not native
    REGISTER_8019AB68 = 0x8019AB68,   // (registry, p) (in this batch)
    REGISTRY_8019ABA8 = 0x8019ABA8,   // () -> a static object, not native
    COPY_WORD_BEHIND_8019B940 = 0x8019B940,  // CopyWordBehind_8019B940 (native)
    COPY_WORD_8019B950 = 0x8019B950,  // CopyWord_8019B950 (native)
    STORE_WORD_8019B95C = 0x8019B95C, // StoreWord_8019B95C (native)
    PLUS10_8019B964 = 0x8019B964,     // AddressPlus10_8019B964 (native)
    READ_WORD_8019B96C = 0x8019B96C,  // ReadWord_8019B96C (native)
    READ_WORD_PLUS4_8019B974 = 0x8019B974,  // ReadWordPlus4_8019B974 (native)
    READ_WORD_8019B7B0 = 0x8019B7B0,  // ReadWord_8019B7B0 (native)
    DECREMENT_8019B7B8 = 0x8019B7B8,  // TreeIteratorDecrement_8019B7B8 (native)
    COPY_WORD_BYTE_8019B840 = 0x8019B840,  // CopyWordAndByte_8019B840 (native)
    LINK_NODE_8019B854 = 0x8019B854,  // TreeLinkNode_8019B854 (native)
    CALL_8019E138 = 0x8019E138,       // (p, -1), not native
    INIT_WITH_PAIR_801A0ACC = 0x801A0ACC,   // InitWithPair805D9730_801A0ACC (native)
    SET_WORDS_801A1BB8 = 0x801A1BB8,  // SetWords0To8_801A1BB8 (native)
    INIT_WITH_WORD_801A2140 = 0x801A2140,   // InitWithWord805D83A8_801A2140 (native)
    CALL_801A24DC = 0x801A24DC,       // not native
    SET_WORD_BYTE_801A2AC8 = 0x801A2AC8,    // SetWordAndByte_801A2AC8 (native)
    COPY_WORD_BYTE_801A2ADC = 0x801A2ADC,   // CopyWordAndByte_801A2ADC (native)
    CALL_801A2AF0 = 0x801A2AF0,       // not native
    CALL_801A2EEC = 0x801A2EEC,       // not native
    CALL_801A2FB8 = 0x801A2FB8,       // not native
    BASE_INIT_801A3330 = 0x801A3330,  // (p), not native: a base constructor, a guess
    INIT_801A4840 = 0x801A4840,       // (p, v, f1) (in this batch)
    CALL_801A77DC = 0x801A77DC,       // (word +0x38 of the owner, record, 0), not native
    CALL_801A9824 = 0x801A9824,       // not native
    CALL_801A9A04 = 0x801A9A04,       // not native
    INIT_RECORD_801A9CC4 = 0x801A9CC4,      // InitRecord_801A9CC4 (p) (native)
    CALL_801AA1E4 = 0x801AA1E4,       // (in this batch)
    CALL_801AA598 = 0x801AA598,       // not native
    COPY_TWO_WORDS_801AB09C = 0x801AB09C,   // CopyTwoWordsAndByte_801AB09C (native)
    SET_TWO_WORDS_801AB0B8 = 0x801AB0B8,    // SetTwoWordsAndByte_801AB0B8 (native)
    CALL_801AB72C = 0x801AB72C,       // (in this batch)
    STORE_WORD_BYTE_801AB790 = 0x801AB790,  // StoreWordAndByte_801AB790 (native)
    COPY_WORD_BYTE_801AB7A4 = 0x801AB7A4,   // CopyWordAndByte_801AB7A4 (native)
    CALL_801AB7B8 = 0x801AB7B8,       // not native
    UNLINK_801DB7E4 = 0x801DB7E4,     // (node, header) -> node, not native (a guess)
    UNLOCK_801DC300 = 0x801DC300,     // UnlockMutexIfSet_801DC300 (p) (native)
    LOCK_801DC32C = 0x801DC32C,       // LockMutexIfSet_801DC32C (p) (native)
    CALL_801992C0 = 0x801992C0,       // (in this batch)

    TREE_END = 0x80238FC8,            // the end node of every tree here
    EMPTY_STRING_805D83A8 = 0x805D83A8,  // a word: the address of an empty string (a guess)
    COUNTER_805D97D0 = 0x805D97D0,    // a running number given to each record (+4)
};

// ---------------------------------------------------------------------------------
// Frames (as calls_r11d.c)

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
    for (int n = first; n <= 31; n++) g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++) g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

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

// stfs of a register that holds a double: the bits are picked out, not rounded. As
// store_single_bits in float_matrix_vector.c.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874) return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// stfd / lfd of a float register: 8 bytes, high word first.
static void store_double(uint32_t addr, double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, (uint32_t)(bits >> 32));
    g_write32(addr + 4, (uint32_t)bits);
}
static double load_double(uint32_t addr) {
    uint64_t bits = ((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// ---------------------------------------------------------------------------------
// 80197650 (file) -> 0: the word at file + 0x3C = -1, DVDClose (file); then, when the
// word at 805D9714 is not 0, 80010688 (that word) and the word = 0; then the word at
// 805D9718 = 0. By DVDClose, closing a disc file and what goes with it (a guess).
// Frame 0x10, no saved register. Callers: 80188194 (in 80188044), 80195640 (in
// 8019555C), 80195894 (in 8019577C). Time: 6, the call, 3, [1, the call, 2], 8.
void CloseFile_80197650(void) {
    uint32_t file = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write32(file + 0x3C, 0xFFFFFFFFu);
    g_call(DVD_CLOSE_800B16A0);
    g_charge(3);
    uint32_t other = g_read32(0x805D9714);
    if (other != 0) {
        g_charge(1);
        g_set_gpr(3, other);
        g_call(CALL_80010688);
        g_charge(2);
        g_write32(0x805D9714, 0);
    }
    g_charge(8);
    g_write32(0x805D9718, 0);
    G_RETURN(0);
    g_set_gpr(1, sp);
}

// 801980C4 (p, q): with the word at q + 8 and q in a two-word temporary at frame + 0x18,
// 80198144 (frame + 0x10, p + 4, frame + 0x18) with r6 = p, then 80198130 (frame + 8,
// frame + 0x10), then 8019811C (frame + 0x20, frame + 8, frame + 0xC). By the shape an
// insertion into the tree at p + 4 whose result is dropped (a guess). r3 is left as
// 8019811C leaves it. Frame 0x30, no saved register. No direct caller. Time: 11, 3, 4, 5.
void Insert_801980C4(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    uint32_t w = g_read32(q + 8);
    g_write32(fr + 0x1C, q);
    g_write32(fr + 0x18, w);
    g_set_gpr(6, p);
    g_set_gpr(3, fr + 0x10);
    g_set_gpr(5, fr + 0x18);
    g_set_gpr(4, p + 4);
    g_call(CALL_80198144);
    g_charge(3);
    g_set_gpr(3, fr + 8);
    g_set_gpr(4, fr + 0x10);
    g_call(COPY_WORD_BYTE_80198130);
    g_charge(4);
    g_set_gpr(3, fr + 0x20);
    g_set_gpr(4, fr + 8);
    g_set_gpr(5, fr + 0xC);
    g_call(BUILD_WORD_BYTE_8019811C);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8019917C (p) -> p: InitHandle (p), then the word at p = 80236F90 and the byte at
// p + 0xC = 0, then 8019AB68 (8019ABA8 (), p), which enters p in a static registry by
// the look of it (a guess). Frame 0x10, r31 saved at frame + 0xC and = p during the
// calls. Callers: 801AC50C, 801C8730, 801C879C. Time: 6, 6, 2, 7.
void ConstructAndRegister_8019917C(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    g_call(INIT_HANDLE_80198CA4);
    g_charge(6);
    g_write32(p, 0x80236F90);
    g_write8(p + 0xC, 0);
    g_set_gpr(3, 0x80236F90);
    g_call(REGISTRY_8019ABA8);
    g_charge(2);
    g_set_gpr(4, p);
    g_call(REGISTER_8019AB68);
    g_charge(7);
    load_reg(31, fr + 0xC);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 801992C0 (a, b) -> r: r = 80199320 (a, b); unless the words at r + 4 and r + 8 are
// the pair at 805D9730 and 805D9734, the word at r goes up by 1. Returns r. Frame 0x10,
// no saved register. Callers: 801A7510, 801AEFDC, 801AF148, 801B520C, 801C0FCC,
// 801C1120. Time: 4, the call, 5, [5, [1]], 2, [3], 5.
void FindAndCount_801992C0(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80199320);
    uint32_t r = g_gpr(3);
    g_charge(5);
    int same = 0;
    uint32_t a = g_read32(0x805D9730);
    if (a == g_read32(r + 4)) {
        g_charge(5);
        uint32_t b = g_read32(0x805D9734);
        if (b == g_read32(r + 8)) {
            g_charge(1);
            same = 1;
        }
    }
    g_charge(2);
    if (!same) {
        g_charge(3);
        g_write32(r, g_read32(r) + 1);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8019A670 and 801A2928 (out, header, &node): the node after *node in order is found
// (down the right child's left side, or up while coming from the right) and stored at
// &node where the original stores it; then 801DB7E4 (header, node) takes the node out
// of the tree and 801967E0 frees what it returns; the word at out = the word at &node
// (the next node). r3 is left as 801967E0 leaves it. Frame 0x10, r31 (= &node) at
// frame + 0xC, r30 (= out) at frame + 8. Time: 13; from a right child 1, 3, 1 a pass
// down, 2; else 2, 4, 3 a pass up, 3, [1]; then 3, the call, 1, the call, 9.
static void tree_erase(void) {
    uint32_t out = G_ARG(0), header = G_ARG(1), pp = G_ARG(2);
    g_charge(13);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, pp);
    save_reg(30, fr + 8);
    g_set_gpr(30, out);
    uint32_t node = g_read32(pp);
    uint32_t n = g_read32(node + 8);
    uint32_t r5;  // what the original leaves in r5 at the call
    if (n != TREE_END) {
        g_charge(1 + 3);
        uint32_t next = g_read32(n);
        while (next != TREE_END) {
            g_charge(1);
            n = next;
            next = g_read32(n);
        }
        r5 = next;
        g_charge(2);
        g_write32(pp, n);
    } else {
        g_charge(2 + 4);
        n = g_read32(node + 4);
        for (;;) {
            r5 = g_read32(pp);
            uint32_t right = g_read32(n + 8);
            if (r5 != right) break;
            g_charge(3);
            g_write32(pp, n);
            n = g_read32(g_read32(pp) + 4);
        }
        g_charge(3);
        if (g_read32(r5 + 8) != n) {
            g_charge(1);
            g_write32(pp, n);
        }
    }
    g_charge(3);
    g_set_gpr(5, r5);
    g_set_gpr(6, node);
    g_set_gpr(3, header);
    g_set_gpr(4, node);
    g_call(UNLINK_801DB7E4);
    g_charge(1);
    g_call(FREE_801967E0);
    g_charge(9);
    g_write32(out, g_read32(pp));
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 8019A670: tree_erase. Callers: 8019A3C0 (in 8019A224), 8019B468 (in 8019B3C4).
void TreeErase_8019A670(void) { tree_erase(); }

// 801A2928: tree_erase. Callers: 801A2678 (in 801A24DC), 801A3254 (in 801A31B0).
void TreeErase_801A2928(void) { tree_erase(); }

// 8019AB68 (registry, p): when the byte at registry + 0x20 is not 0, the word at
// 80199320 (registry, p + 4) + 0xC = p. r3 is left as it is (registry) or as 80199320
// leaves it. Frame 0x10, r31 (= p) at frame + 0xC. Callers: 801990DC (in 801990A0),
// 801991B0 (in 8019917C). Time: 8, [2, the call, 1], 6.
void RegisterIfOpen_8019AB68(void) {
    uint32_t reg = G_ARG(0), p = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    if (g_read8(reg + 0x20) != 0) {
        g_charge(2);
        g_set_gpr(4, p + 4);
        g_call(CALL_80199320);
        g_charge(1);
        g_write32(g_gpr(3) + 0xC, p);
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 8019B650 (tree, object): puts object in the tree unless an equal key is there: the
// key is the string whose address is the word at object + 0x14, compared with
// StringLess (tree + 0x24, a, b); the search goes down from the root (8019B974 (tree)
// then the word there) with the last node in r29 and the last comparison in r30; then
// the iterator at frame + 8 is that node, stepped back with 8019B7B8 when the last
// step went left and the node is not the first (8019B940 (frame + 0x10, tree),
// WordsEqual), and its key compared again; a new node is linked with 8019B854
// (frame + 0x14 or + 0x18, tree, parent, last node, object + 4) and the result pair
// written by 8019B840 at frame + 0x1C with the flag byte at 805D7D28 / 805D7D29, or the
// existing one with the byte at 805D7D2A. The usual insert-unique of a sorted tree, by
// the shape (a guess). r3 is left as 8019B840 leaves it. Frame 0x40, r26-r31 saved with
// stmw at frame + 0x28: r26 = tree, r27 = object, r28 = the node, r29 = the parent,
// r30 = the last comparison, r31 = 80238FC8. Caller: 8019BD08 (in 8019BCCC).
// Time: 17, 3, 5, then 2 a test and 3, 4, 3, 2 or 1 a pass down; 3, 3, 2; when the last
// step went left 3, 3, 2 and (equal: 6, 4, 1) or 2; then 2, 1, 4, 2 and (6, 4, 1) or 4;
// 16 at the end.
void TreeInsertUnique_8019B650(void) {
    uint32_t tree = G_ARG(0), object = G_ARG(1);
    g_charge(17);
    uint32_t sp = enter_frame(0x40), fr = sp - 0x40;
    save_regs_from(26, fr + 0x28);
    g_set_gpr(26, tree);
    g_set_gpr(27, object);
    g_call(READ_WORD_PLUS4_8019B974);
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(28, node);
    g_set_gpr(3, tree);
    g_call(READ_WORD_8019B96C);
    g_charge(5);
    uint32_t parent = g_gpr(3);
    uint32_t less = 1;
    g_set_gpr(4, 0x80240000);
    g_set_gpr(29, parent);
    g_set_gpr(30, less);
    g_set_gpr(31, TREE_END);
    for (;;) {
        g_charge(2);
        if (node == TREE_END) break;
        g_charge(3);
        parent = node;
        g_set_gpr(29, parent);
        g_set_gpr(3, node);
        g_call_from(PLUS10_8019B964, 0x8019B694);
        g_charge(4);
        uint32_t key = g_read32(g_gpr(3));
        g_set_gpr(5, key);
        g_set_gpr(3, tree + 0x24);
        g_set_gpr(4, g_read32(object + 0x14));
        g_call_from(LOOKUP_8018FD28, 0x8019B6A4);
        g_charge(3);
        less = g_gpr(3);
        g_set_gpr(30, less);
        if ((less & 0xFF) != 0) {
            g_charge(2);
            node = g_read32(node);
        } else {
            g_charge(1);
            node = g_read32(node + 8);
        }
        g_set_gpr(28, node);
    }
    g_charge(3);
    g_set_gpr(4, parent);
    g_set_gpr(3, fr + 0xC);
    g_call(STORE_WORD_8019B95C);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, fr + 8);
    g_call(COPY_WORD_8019B950);
    g_charge(2);
    if ((less & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, fr + 0x10);
        g_call(COPY_WORD_BEHIND_8019B940);
        g_charge(3);
        g_set_gpr(3, fr + 8);
        g_set_gpr(4, fr + 0x10);
        g_call(WORDS_EQUAL_80187678);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(6);
            g_set_gpr(4, tree);
            g_set_gpr(5, node);
            g_set_gpr(6, parent);
            g_set_gpr(3, fr + 0x14);
            g_set_gpr(7, object + 4);
            g_call_from(LINK_NODE_8019B854, 0x8019B71C);
            g_charge(4);
            g_set_gpr(3, fr + 0x1C);
            g_set_gpr(4, fr + 0x14);
            g_set_gpr(5, 0x805D7D28);
            g_call_from(COPY_WORD_BYTE_8019B840, 0x8019B72C);
            g_charge(1);
            goto done;
        }
        g_charge(2);
        g_set_gpr(3, fr + 8);
        g_call(DECREMENT_8019B7B8);
    }
    g_charge(2);
    g_set_gpr(3, fr + 8);
    g_call(READ_WORD_8019B7B0);
    g_charge(1);
    g_call_from(PLUS10_8019B964, 0x8019B744);
    g_charge(4);
    g_set_gpr(4, g_read32(g_gpr(3)));
    g_set_gpr(3, tree + 0x24);
    g_set_gpr(5, g_read32(object + 0x14));
    g_call_from(LOOKUP_8018FD28, 0x8019B754);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(6);
        g_set_gpr(4, tree);
        g_set_gpr(5, node);
        g_set_gpr(6, parent);
        g_set_gpr(3, fr + 0x18);
        g_set_gpr(7, object + 4);
        g_call_from(LINK_NODE_8019B854, 0x8019B774);
        g_charge(4);
        g_set_gpr(3, fr + 0x1C);
        g_set_gpr(4, fr + 0x18);
        g_set_gpr(5, 0x805D7D29);
        g_call_from(COPY_WORD_BYTE_8019B840, 0x8019B784);
        g_charge(1);
    } else {
        g_charge(4);
        g_set_gpr(3, fr + 0x1C);
        g_set_gpr(4, fr + 8);
        g_set_gpr(5, 0x805D7D2A);
        g_call_from(COPY_WORD_BYTE_8019B840, 0x8019B798);
    }
done:
    g_charge(16);
    load_regs_from(26, fr + 0x28);
    g_set_gpr(1, sp);
}

// 8019BD30 (p, flags) -> p: when p is not 0, the word at p = 80236FB0, and when flags
// (a short, signed) is above 0, 801968E4 (p, flags) (frees p, a guess). A destructor by
// the shape (a guess). Frame 0x10, r31 (= p) at frame + 0xC. Callers: 80198BD0,
// 8019914C. Time: 6, [5, [1, the call]], 7.
void Destroy_8019BD30(void) {
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(5);
        g_set_gpr(5, 0x80230000);
        g_write32(p, 0x80236FB0);
        if ((int16_t)flags > 0) {
            g_charge(1);
            g_call(DELETE_801968E4);
        }
    }
    g_charge(7);
    load_reg(31, fr + 0xC);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 8019E0CC (p, flags) -> p: when p is not 0, the word at p + 0x30 = 80236FEC, 8019E138
// (p + 0x34, -1) unless p + 0x34 is 0, and when flags (a short, signed) is above 0,
// 801968E4 (p). A destructor by the shape (a guess). Frame 0x10, r31 (= flags) at
// frame + 0xC, r30 (= p) at frame + 8. No direct caller. Time: 8, [5, [3, the call], 2,
// [2, the call]], 8.
void Destroy_8019E0CC(void) {
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, flags);
    save_reg(30, fr + 8);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(5);
        g_set_gpr(3, 0x80230000);
        g_write32(p + 0x30, 0x80236FEC);
        if (p + 0x34 != 0) {
            g_charge(3);
            g_set_gpr(3, p + 0x34);
            g_set_gpr(4, 0xFFFFFFFFu);
            g_call(CALL_8019E138);
        }
        g_charge(2);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(DELETE_801968E4);
        }
    }
    g_charge(8);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 8019E2B8 (p) -> p: the singles at p + 0 to p + 0x2C = 0.0 (805DBF60) but + 0x20 and
// + 0x28 = 1.0 (805DBF64) (a 3x4 matrix, identity by the shape: a guess); the word at
// p + 0x30 = 80236FEC; the byte at + 0x38 = 0, at + 0x40 = the byte at 805D9760 (also
// written at frame + 8), at + 0x41 = the byte at frame + 0xC (whatever the stack holds
// there: the original reads it so); then a 0x14-byte node from 80196798 (0x14) at
// p + 0x34, its words +4 = 80238FC8, +0xC = 0, +0 and +8 = itself (an empty tree), and
// the word at p + 0x3C = 0. f1 = 0.0 and f0 = 1.0 (lfs, both halves) before the call;
// after it, as 80196798 leaves them. Frame 0x20, r31 (= p) at frame + 0x1C. Caller:
// 8019C8F8 (in 8019C8C8). Time: 31, the call, 18.
void Construct_8019E2B8(void) {
    uint32_t p = G_ARG(0);
    double zero = load_single(0x805DBF60);
    uint32_t zero_bits = g_read32(0x805DBF60);
    g_charge(31);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    double one = load_single(0x805DBF64);
    uint32_t one_bits = g_read32(0x805DBF64);
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, p);
    uint8_t stale = g_read8(fr + 0xC);
    for (uint32_t at = 0; at <= 0x1C; at += 4) g_write32(p + at, zero_bits);
    g_write32(p + 0x20, one_bits);
    g_write32(p + 0x24, zero_bits);
    g_write32(p + 0x28, one_bits);
    g_write32(p + 0x2C, zero_bits);
    g_write32(p + 0x30, 0x80236FEC);
    uint8_t b = g_read8(0x805D9760);
    g_write8(p + 0x38, 0);
    g_write8(p + 0x40, b);
    g_write8(fr + 8, b);
    g_write8(p + 0x41, stale);
    g_set_fpr_single(1, zero);
    g_set_fpr_single(0, one);
    g_set_gpr(4, 0);
    g_set_gpr(5, b);
    g_set_gpr(3, 0x14);
    g_call(ALLOCATE_80196798);
    g_charge(18);
    uint32_t n = g_gpr(3);
    g_write32(n + 4, TREE_END);
    g_write32(n + 0xC, 0);
    g_write32(p + 0x34, n);
    g_write32(p + 0x3C, 0);
    uint32_t h = g_read32(p + 0x34);
    g_write32(h, h);
    h = g_read32(p + 0x34);
    g_write32(h + 8, h);
    load_reg(31, fr + 0x1C);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 801A09D4 (p, v): the word at p + 0x1C = v, then 801A2FB8 (p, v). r3 is left as the
// callee leaves it. Frame 0x10, no saved register. Caller: 801B2E04 (in 801B2DD0).
// Time: 5, 5.
void SetWord1CAndCall_801A09D4(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_write32(G_ARG(0) + 0x1C, G_ARG(1));
    g_call(CALL_801A2FB8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801A09F8 (p) -> the word at p + 0x1C after 801A2EEC (p). Frame 0x10, r31 (= p) at
// frame + 0xC. Callers: 801B0160, 801B01E8, 801B0274. Time: 6, 7.
void CallAndGetWord1C_801A09F8(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    g_call(CALL_801A2EEC);
    g_charge(7);
    G_RETURN(g_read32(p + 0x1C));
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 801A0A28, 801A22B8 (p) -> p: 801A3330 (p) (a base constructor, a guess), then the word
// at p = table and the word at p + 0x1C = word1c (801A22B8: read from 805D83A8 after the
// first store). Frame 0x10, r31 (= p) at frame + 0xC. Time: 6, 12.
static void construct_801a3330(uint32_t table, int word1c_from_805d83a8) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    g_call(BASE_INIT_801A3330);
    g_charge(12);
    g_write32(p, table);
    g_write32(p + 0x1C, word1c_from_805d83a8 ? g_read32(EMPTY_STRING_805D83A8) : 0);
    load_reg(31, fr + 0xC);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 801A0A28: table 80237584, word +0x1C = 0. Caller: 801A0D1C (in 801A0CE0).
void Construct_801A0A28(void) { construct_801a3330(0x80237584, 0); }

// 801A22B8: table 80237668, word +0x1C = the word at 805D83A8. Caller: 801A1FB4 (in
// 801A1F78).
void Construct_801A22B8(void) { construct_801a3330(0x80237668, 1); }

// 801A0D80 (_, p, v): 80198FBC (p + 8, v); r3 as the callee leaves it. Frame 0x10, no
// saved register. No direct caller. Time: 6, 5.
void CallOnPlus8_801A0D80(void) {
    uint32_t p = G_ARG(1), v = G_ARG(2);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, p + 8);
    g_set_gpr(4, v);
    g_call(CALL_80198FBC);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801A0DF4, 801A1D18 (arg) -> object or 0: object = 80196878 (size); when not 0, init
// (object, arg). Allocate-and-construct (a guess). Frame 0x10, r31 (= object, after the
// first call) at frame + 0xC, r30 (= arg) at frame + 8. Time: 8, the call, 2, [2, the
// call], 8.
static void allocate_and_init(uint32_t size, int which) {
    uint32_t arg = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    save_reg(30, fr + 8);
    g_set_gpr(30, arg);
    g_set_gpr(3, size);
    g_call(ALLOCATE_80196878);
    g_charge(2);
    uint32_t object = g_gpr(3);
    g_set_gpr(31, object);
    if (object != 0) {
        g_charge(2);
        g_set_gpr(4, arg);
        if (which == 0)
            g_call(INIT_WITH_PAIR_801A0ACC);
        else
            g_call(INIT_WITH_WORD_801A2140);
    }
    g_charge(8);
    G_RETURN(object);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 801A0DF4: 0x10 bytes, InitWithPair805D9730_801A0ACC. No direct caller.
void AllocateAndInit_801A0DF4(void) { allocate_and_init(0x10, 0); }

// 801A1D18: 0xC bytes, InitWithWord805D83A8_801A2140. Caller: 801A1BE4 (in 801A1BD0).
void AllocateAndInit_801A1D18(void) { allocate_and_init(0xC, 1); }

// 801A0E40 (p, s) -> p: SetWords0To8 (p, 3, 805DBFD8), the word at p = 802375BC, then
// a copy of the string s: when strlen (s) is 0 the word at p + 0xC = the word at
// 805D83A8, else the word = 80196798 (len + 1) and 8019699C (it, s, len + 1) copies the
// string with its end. Frame 0x20, r31 (= len, from the strlen call on), r30 (= s),
// r29 (= p) at frame + 0x1C, + 0x18, + 0x14. Caller: 801A0FBC (in 801A0ED0). Time: 11,
// 5, 2, then 3 or (2, the call, 5, the call), 9.
void ConstructWithString_801A0E40(void) {
    uint32_t p = G_ARG(0), s = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    g_set_gpr(5, 0x805DBFD8);
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, s);
    g_set_gpr(4, 3);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, p);
    g_call(SET_WORDS_801A1BB8);
    g_charge(5);
    g_set_gpr(3, s);
    g_write32(p, 0x802375BC);
    g_call(STRLEN_800187A0);
    g_charge(2);
    uint32_t len = g_gpr(3);
    g_set_gpr(31, len);
    if (len == 0) {
        g_charge(3);
        g_write32(p + 0xC, g_read32(EMPTY_STRING_805D83A8));
    } else {
        g_charge(2);
        g_set_gpr(3, len + 1);
        g_call(ALLOCATE_80196798);
        g_charge(5);
        g_write32(p + 0xC, g_gpr(3));
        g_set_gpr(4, s);
        g_set_gpr(5, len + 1);
        g_set_gpr(3, g_read32(p + 0xC));
        g_call(MEMMOVE_8019699C);
    }
    g_charge(9);
    G_RETURN(p);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 801A2184 (p, q): a copy of the string at the word q + 8 into the word at p: the length
// is strlen of it (0 when the word is 0), cut to 16 bits; when 0 the word at p = the
// word at 805D83A8, else the word = 80196798 (len + 1) and 8019699C (it, s, len + 1).
// r3 is left as the last callee leaves it. Frame 0x20, r31 (= len), r30 (= s), r29
// (= p) at frame + 0x1C, + 0x18, + 0x14. Callers: 801A1D90 (in 801A1D64), 801A1FCC (in
// 801A1F78). Time: 10, (2, the call, 2) or 1, 2, then 3 or (2, the call, 5, the call),
// 8.
void CopyString_801A2184(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, p);
    uint32_t s = g_read32(q + 8);
    g_set_gpr(30, s);
    uint32_t len;
    if (s != 0) {
        g_charge(2);
        g_set_gpr(3, s);
        g_call(STRLEN_800187A0);
        g_charge(2);
        len = g_gpr(3) & 0xFFFF;
    } else {
        g_charge(1);
        len = 0;
    }
    g_charge(2);
    g_set_gpr(31, len);
    if (len == 0) {
        g_charge(3);
        g_write32(p, g_read32(EMPTY_STRING_805D83A8));
    } else {
        g_charge(2);
        g_set_gpr(3, len + 1);
        g_call(ALLOCATE_80196798);
        g_charge(5);
        g_write32(p, g_gpr(3));
        g_set_gpr(4, s);
        g_set_gpr(5, len + 1);
        g_set_gpr(3, g_read32(p));
        g_call(MEMMOVE_8019699C);
    }
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 801A24B0 (p, v): 801A24DC (p + 8, frame + 8) with v written at frame + 8. r3 as the
// callee leaves it. Frame 0x10, no saved register. Callers: 801A4098 (in 801A4078),
// 801A460C (in 801A45BC). Time: 7, 5.
void CallWithWordOnStack_801A24B0(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_set_gpr(3, p + 8);
    g_write32(fr + 8, v);
    g_set_gpr(4, fr + 8);
    g_call(CALL_801A24DC);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801A2A78 (p, v): with v at frame + 8, 801A2AF0 (frame + 0x14, p + 8, frame + 8) with
// r6 = p, then CopyWordAndByte_801A2ADC (frame + 0xC, frame + 0x14), then
// SetWordAndByte_801A2AC8 (frame + 0x1C, frame + 0xC, frame + 0x10): as 801980C4, an
// insertion whose result is dropped (a guess). r3 as the last callee leaves it. Frame
// 0x30, no saved register. Callers: 8019081C (in 80190790), 801A40FC (in 801A40D0).
// Time: 9, 3, 4, 5.
void Insert_801A2A78(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    g_set_gpr(6, p);
    g_set_gpr(3, fr + 0x14);
    g_set_gpr(5, fr + 8);
    g_write32(fr + 8, v);
    g_set_gpr(4, p + 8);
    g_call(CALL_801A2AF0);
    g_charge(3);
    g_set_gpr(3, fr + 0xC);
    g_set_gpr(4, fr + 0x14);
    g_call(COPY_WORD_BYTE_801A2ADC);
    g_charge(4);
    g_set_gpr(3, fr + 0x1C);
    g_set_gpr(4, fr + 0xC);
    g_set_gpr(5, fr + 0x10);
    g_call(SET_WORD_BYTE_801A2AC8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801A4840 (p, v, f1 = x) -> p: the word at p = 80236E90 then 802376FC, + 4 = v, the
// byte at + 0xC = 0, + 0x14 = the byte at 805D97B0 (also at frame + 8), + 0x15 = the
// byte at frame + 0xC (whatever the stack holds); then an empty tree header from
// 80196798 (0x1C) at p + 8 (words +4 = 80238FC8, +0xC = 0, +0 and +8 = itself), the word
// at p + 0x10 = 0, the singles at p + 0x18 and + 0x1C = x (stfs of f1 as it came), the
// byte at p + 0x20 = 0. f31 is saved with stfd at frame + 0x18, holds x (its first half,
// fmr) during the call and is loaded back after; no other float register is written.
// Frame 0x20, r31 (= p) at frame + 0x14. Callers: 801A9794 (in 801A977C), 801A9E18 (in
// 801A9E00). Time: 23, the call, 22.
void Construct_801A4840(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    double x = g_fpr(1);
    g_charge(23);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    store_double(fr + 0x18, g_fpr(31));
    g_set_fpr(31, x);
    save_reg(31, fr + 0x14);
    g_set_gpr(31, p);
    g_write32(p, 0x80236E90);
    uint8_t stale = g_read8(fr + 0xC);
    g_write32(p, 0x802376FC);
    g_write32(p + 4, v);
    uint8_t b = g_read8(0x805D97B0);
    g_write8(p + 0xC, 0);
    g_write8(p + 0x14, b);
    g_write8(fr + 8, b);
    g_write8(p + 0x15, stale);
    g_set_gpr(5, 0);
    g_set_gpr(4, b);
    g_set_gpr(3, 0x1C);
    g_call(ALLOCATE_80196798);
    g_charge(22);
    uint32_t n = g_gpr(3);
    g_write32(n + 4, TREE_END);
    g_write32(n + 0xC, 0);
    g_write32(p + 8, n);
    g_write32(p + 0x10, 0);
    uint32_t h = g_read32(p + 8);
    g_write32(h, h);
    h = g_read32(p + 8);
    g_write32(h + 8, h);
    uint32_t xbits = store_single_bits(g_fpr(31));
    g_write32(p + 0x18, xbits);
    g_write32(p + 0x1C, xbits);
    g_write8(p + 0x20, 0);
    g_set_fpr(31, load_double(fr + 0x18));
    load_reg(31, fr + 0x14);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 801A48F0 (list, n): n times, a 0x28-byte record from 80196878, InitRecord_801A9CC4 on
// it when not 0, its word + 0x18 = the word at list and the word at list = it (pushed on
// a free list). r3 is left as the last callee leaves it (list when n is 0). Frame 0x20,
// r31 (= the record), r30 (= the count), r29 (= n), r28 (= list) at frame + 0x1C,
// + 0x18, + 0x14, + 0x10. Caller: 80194718 (in 8019468C). Time: 11, then 2 a test and
// 2, the call, 2, [1, the call], 4 a pass, 9.
void FillFreeList_801A48F0(void) {
    uint32_t list = G_ARG(0), n = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    uint32_t count = 0;
    g_set_gpr(30, count);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, n);
    save_reg(28, fr + 0x10);
    g_set_gpr(28, list);
    for (;;) {
        g_charge(2);
        if (!(count < n)) break;
        g_charge(2);
        g_set_gpr(3, 0x28);
        g_call_from(ALLOCATE_80196878, 0x801A4920);
        g_charge(2);
        uint32_t record = g_gpr(3);
        g_set_gpr(31, record);
        if (record != 0) {
            g_charge(1);
            g_call_from(INIT_RECORD_801A9CC4, 0x801A492C);
        }
        g_charge(4);
        uint32_t head = g_read32(list);
        count++;
        g_set_gpr(30, count);
        g_write32(record + 0x18, head);
        g_write32(list, record);
    }
    g_charge(9);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    load_reg(28, fr + 0x10);
    g_set_gpr(1, sp);
}

// 801A49F0 (list) -> record: the first record of the free list at list, taken off it
// (the word at list = its word + 0x18, its words + 0x18 and + 0x1C = 0), or when the
// list is empty a new one from 80196878 (0x28), InitRecord_801A9CC4 on it when not 0.
// Frame 0x10 on both paths, r31 at frame + 0xC (= the new record on the second).
// Callers: 801AA858 (in 801AA778), 801AAA54 (in 801AA998). Time: 7, then 6, or 2, the
// call, 2, [1, the call], 1; then 7.
void TakeRecord_801A49F0(void) {
    uint32_t list = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    uint32_t record = g_read32(list);
    if (record != 0) {
        g_charge(6);
        uint32_t next = g_read32(record + 0x18);
        g_write32(list, next);
        g_write32(record + 0x18, 0);
        g_write32(record + 0x1C, 0);
    } else {
        g_charge(2);
        g_set_gpr(3, 0x28);
        g_set_gpr(5, 0);  // the list word the original loaded into r5
        g_call(ALLOCATE_80196878);
        g_charge(2);
        record = g_gpr(3);
        g_set_gpr(31, record);
        if (record != 0) {
            g_charge(1);
            g_call(INIT_RECORD_801A9CC4);
        }
        g_charge(1);
    }
    g_charge(7);
    G_RETURN(record);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 801A74EC (p, q) -> p: the word at p = FindAndCount_801992C0 (8019ABA8 (p, q), q).
// Frame 0x10, r31 (= q) at frame + 0xC, r30 (= p) at frame + 8. Caller: 801A63F8 (in
// 801A63E0). Time: 8, 2, 9.
void StoreFound_801A74EC(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, q);
    save_reg(30, fr + 8);
    g_set_gpr(30, p);
    g_call(REGISTRY_8019ABA8);
    g_charge(2);
    g_set_gpr(4, q);
    g_call(CALL_801992C0);
    g_charge(9);
    g_write32(p, g_gpr(3));
    G_RETURN(p);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 801A7D10 (p): 801AA598 (p + 0xAC); then when the byte at p + 0x7D is not 0: the byte
// at p + 0x84 = 0, 801AA1E4 (p + 0xAC), the bytes at p + 0x5C, + 0xA8, + 0x7C = 0.
// r3 is left as the last callee leaves it. Frame 0x10, r31 (= p) at frame + 0xC.
// Caller: 80191078 (in 80190F24). Time: 7, the call, 3, [4, the call, 4], 6.
void Update_801A7D10(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(3, p + 0xAC);
    g_call(CALL_801AA598);
    g_charge(3);
    if (g_read8(p + 0x7D) != 0) {
        g_charge(4);
        g_write8(p + 0x84, 0);
        g_set_gpr(3, p + 0xAC);
        g_call(CALL_801AA1E4);
        g_charge(4);
        g_write8(p + 0x5C, 0);
        g_write8(p + 0xA8, 0);
        g_write8(p + 0x7C, 0);
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 801A8AD8 (_, p): 801967E0 (p); r3 as it leaves it. Frame 0x10, no saved register.
// Callers: 801A89D4, 801A9188, 801A9330, 801AE008. Time: 5, 5.
void FreeSecond_801A8AD8(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, G_ARG(1));
    g_call(FREE_801967E0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801A8FA0 (_, p): the same as 801A8AD8. Callers: 801A8E9C, 801A9474, 801A961C,
// 801ADF44, 801ADFA8. Time: 5, 5.
void FreeSecond_801A8FA0(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, G_ARG(1));
    g_call(FREE_801967E0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801A977C, 801A9E00 (p, v) -> p: 801A4840 (p, v, f1 = the single at `scale`, lfs),
// then the word at p = table. f1 is left as 801A4840 leaves it. Frame 0x10, r31 (= p)
// at frame + 0xC. Time: 7, 10.
static void construct_801a4840(uint32_t scale, uint32_t table) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_set_fpr_single(1, load_single(scale));
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    g_call(INIT_801A4840);
    g_charge(10);
    g_write32(p, table);
    G_RETURN(p);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 801A977C: f1 = 1.0 (805DC030), table 80237808. Caller: 801A83A4 (in 801A8320).
void Construct_801A977C(void) { construct_801a4840(0x805DC030, 0x80237808); }

// 801A9E00: f1 = 0.0 (805DC040), table 80237848. Caller: 801A8400 (in 801A8320).
void Construct_801A9E00(void) { construct_801a4840(0x805DC040, 0x80237848); }

// 801A97BC (record, a, src): the record's words +0x24 = 0, +0 = a, +0x20 = the word at
// src, +4 = the running number at 805D97D0 (which goes up by 1), the byte at +0xE = 0;
// then 801A9824 (record, src word +0x10, src word +0x14, 1, 0) and 801A9A04 (record).
// r3 as the last callee leaves it. Frame 0x10, r31 (= record) at frame + 0xC. Caller:
// 801AA868 (in 801AA778). Time: 19, 2, 6.
void InitRecordFrom_801A97BC(void) {
    uint32_t record = G_ARG(0), a = G_ARG(1), src = G_ARG(2);
    g_charge(19);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_set_gpr(7, 0);
    g_set_gpr(6, 1);
    save_reg(31, fr + 0xC);
    g_set_gpr(31, record);
    g_write32(record + 0x24, 0);
    g_write32(record, a);
    g_write32(record + 0x20, g_read32(src));
    uint32_t number = g_read32(COUNTER_805D97D0);
    g_write32(COUNTER_805D97D0, number + 1);
    g_write32(record + 4, number);
    g_write8(record + 0xE, 0);
    g_set_gpr(4, g_read32(src + 0x10));
    g_set_gpr(5, g_read32(src + 0x14));
    g_call(CALL_801A9824);
    g_charge(2);
    g_set_gpr(3, record);
    g_call(CALL_801A9A04);
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 801A9934 (record, a, b, c, d): the record's words +0x24 = 0, +0 = a, +0x20 = d, +4 =
// the running number at 805D97D0 (which goes up by 1), the byte at +0xE = 0; then
// 801A9824 (record, b, c, 0, the number) with r8 = 0, and 801A9A04 (record). r3 as the
// last callee leaves it. Frame 0x10, r31 (= record) at frame + 0xC. Caller: 801AAA6C (in
// 801AA998). Time: 19, 2, 6.
void InitRecord_801A9934(void) {
    uint32_t record = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3), d = G_ARG(4);
    g_charge(19);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_set_gpr(8, 0);
    g_set_gpr(6, 0);
    save_reg(31, fr + 0xC);
    g_set_gpr(31, record);
    g_write32(record + 0x24, 0);
    g_write32(record, a);
    g_set_gpr(4, b);
    g_set_gpr(5, c);
    g_write32(record + 0x20, d);
    uint32_t number = g_read32(COUNTER_805D97D0);
    g_write32(COUNTER_805D97D0, number + 1);
    g_write32(record + 4, number);
    g_write8(record + 0xE, 0);
    g_set_gpr(7, number);
    g_call(CALL_801A9824);
    g_charge(2);
    g_set_gpr(3, record);
    g_call(CALL_801A9A04);
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 801A9F34 (owner, key, type, out, max) -> count: under the owner's mutex (owner +
// 0x4C, its address kept at frame + 8), over the records linked from the word at
// owner + 0x28 by their word + 0x18: a record matches when its word + 0x14 is type and
// its word + 0x10 is key (compared as a word when type is 0 or below, signed, else with
// 801969BC (its word, key) == 0, a string compare by the look of it); for each match the
// count goes up and, while it is below max (unsigned), the record's first word is
// stored at out[count]. Frame 0x30, r26-r31 saved with stmw at frame + 0x18: r26 = key,
// r27 = type, r28 = max, r29 = the count (out during the first call), r30 = the record
// (owner during the first call), r31 = the place in out. No direct caller. Time: 22,
// the call, 4; a pass: 2, 3, then 2 or (2, 5 or (3, the call, 2)), 2, [2, [2], 2], 1;
// then 2, 2, the call, 17.
void FindRecords_801A9F34(void) {
    uint32_t owner = G_ARG(0), key = G_ARG(1), type = G_ARG(2), out = G_ARG(3);
    uint32_t max = G_ARG(4);
    g_charge(22);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_regs_from(26, fr + 0x18);
    g_set_gpr(30, owner);
    g_set_gpr(3, owner + 0x4C);
    g_set_gpr(26, key);
    g_write32(fr + 8, owner + 0x4C);
    g_set_gpr(27, type);
    g_set_gpr(29, out);
    g_set_gpr(28, max);
    g_call(LOCK_801DC32C);
    g_charge(4);
    uint32_t record = g_read32(owner + 0x28);
    uint32_t place = out, count = 0;
    g_set_gpr(30, record);
    g_set_gpr(31, place);
    g_set_gpr(29, count);
    for (;;) {
        g_charge(2);
        if (record == 0) break;
        g_charge(3);
        uint32_t t = g_read32(record + 0x14);
        int match;
        if (t != type) {
            g_charge(2);
            match = 0;
        } else {
            g_charge(2);
            if ((int32_t)t > 0) {
                g_charge(3);
                g_set_gpr(3, g_read32(record + 0x10));
                g_set_gpr(4, key);
                g_call_from(COMPARE_801969BC, 0x801A9FAC);
                g_charge(2);
                match = g_gpr(3) == 0;
            } else {
                g_charge(5);
                match = g_read32(record + 0x10) == key;
            }
        }
        g_charge(2);
        if (match) {
            g_charge(2);
            if (count < max) {
                g_charge(2);
                g_write32(place, g_read32(record));
            }
            g_charge(2);
            place += 4;
            count++;
            g_set_gpr(31, place);
            g_set_gpr(29, count);
        }
        g_charge(1);
        record = g_read32(record + 0x18);
        g_set_gpr(30, record);
    }
    g_charge(2);
    g_set_gpr(3, g_read32(fr + 8));
    g_call(UNLOCK_801DC300);
    g_charge(17);
    G_RETURN(count);
    load_regs_from(26, fr + 0x18);
    g_set_gpr(1, sp);
}

// 801AA1E4 (owner): under the owner's mutex (owner + 0x4C, its address kept at frame +
// 8), 801A77DC (the word at owner + 0x38, record, 0) for each record linked from the
// word at owner + 0x28 by their word + 0x18. r3 as UnlockMutexIfSet leaves it. Frame
// 0x20, r31 (= the record) at frame + 0x1C, r30 (= owner) at + 0x18. Caller: 801A7D44
// (in 801A7D10). Time: 9, the call, 2, then 2 a test and 4, the call, 1 a pass; 2, the
// call, 7.
void ForEachRecord_801AA1E4(void) {
    uint32_t owner = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, owner);
    g_set_gpr(3, owner + 0x4C);
    g_write32(fr + 8, owner + 0x4C);
    g_call(LOCK_801DC32C);
    g_charge(2);
    uint32_t record = g_read32(owner + 0x28);
    g_set_gpr(31, record);
    for (;;) {
        g_charge(2);
        if (record == 0) break;
        g_charge(4);
        g_set_gpr(3, g_read32(owner + 0x38));
        g_set_gpr(4, record);
        g_set_gpr(5, 0);
        g_call_from(CALL_801A77DC, 0x801AA21C);
        g_charge(1);
        record = g_read32(record + 0x18);
        g_set_gpr(31, record);
    }
    g_charge(2);
    g_set_gpr(3, g_read32(fr + 8));
    g_call(UNLOCK_801DC300);
    g_charge(7);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    g_set_gpr(1, sp);
}

// 801AA24C and 801AA2C0 (owner, key): under the owner's mutex (owner + 0x4C, its address
// kept at frame + 8), the first record linked from the word at owner + 0x28 (by their
// word + 0x18) whose first word is key gets its word + 0x24 changed by step (-1 or 1);
// with no such record the null record's word is used, as the original does. r4 = the
// old value when the mutex is unlocked; r3 as UnlockMutexIfSet leaves it. Frame 0x20,
// r31 (= key) at frame + 0x1C, r30 (= owner) at + 0x18. Time: 10, the call, 2, then 2 a
// test and 3, 1 a pass on; 5, the call, 7.
static void step_record_count(int32_t step) {
    uint32_t owner = G_ARG(0), key = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, key);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, owner);
    g_set_gpr(3, owner + 0x4C);
    g_write32(fr + 8, owner + 0x4C);
    g_call(LOCK_801DC32C);
    g_charge(2);
    uint32_t record = g_read32(owner + 0x28);
    for (;;) {
        g_charge(2);
        if (record == 0) break;
        g_charge(3);
        if (g_read32(record) == key) break;
        g_charge(1);
        record = g_read32(record + 0x18);
    }
    g_charge(5);
    uint32_t old = g_read32(record + 0x24);
    g_set_gpr(4, old);
    g_set_gpr(5, record);
    g_set_gpr(3, g_read32(fr + 8));
    g_write32(record + 0x24, old + (uint32_t)step);
    g_call(UNLOCK_801DC300);
    g_charge(7);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    g_set_gpr(1, sp);
}

// 801AA24C: step -1 (a release, by the shape: a guess). No direct caller.
void ReleaseRecord_801AA24C(void) { step_record_count(-1); }

// 801AA2C0: step +1 (a reference taken, a guess). No direct caller.
void RetainRecord_801AA2C0(void) { step_record_count(1); }

// 801AB72C (p, &v): with v at frame + 0x20, CopyTwoWordsAndByte_801AB09C (frame + 0x24,
// r4 as it came), 801AB7B8 (frame + 0x10, p, frame + 0x20), CopyWordAndByte_801AB7A4
// (frame + 8, frame + 0x10), StoreWordAndByte_801AB790 (frame + 0x18, frame + 8,
// frame + 0xC): as 801980C4, an insertion whose result is dropped (a guess). r3 as the
// last callee leaves it. Frame 0x40, r31 (= p) at frame + 0x3C. Callers: 801ABC80 (in
// 801ABC14), 801AC21C (in 801AC1F8). Time: 9, 4, 3, 4, 6.
void Insert_801AB72C(void) {
    uint32_t p = G_ARG(0), pv = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x40), fr = sp - 0x40;
    save_reg(31, fr + 0x3C);
    g_set_gpr(31, p);
    g_set_gpr(3, fr + 0x24);
    g_write32(fr + 0x20, g_read32(pv));
    g_call(COPY_TWO_WORDS_801AB09C);
    g_charge(4);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0x10);
    g_set_gpr(5, fr + 0x20);
    g_call(CALL_801AB7B8);
    g_charge(3);
    g_set_gpr(3, fr + 8);
    g_set_gpr(4, fr + 0x10);
    g_call(COPY_WORD_BYTE_801AB7A4);
    g_charge(4);
    g_set_gpr(3, fr + 0x18);
    g_set_gpr(4, fr + 8);
    g_set_gpr(5, fr + 0xC);
    g_call(STORE_WORD_BYTE_801AB790);
    g_charge(6);
    load_reg(31, fr + 0x3C);
    g_set_gpr(1, sp);
}

// 801AC1F8 (p, ...): SetTwoWordsAndByte_801AB0B8 (frame + 8, r4.. as they came), then
// Insert_801AB72C (p, frame + 8). r3 as the last callee leaves it. Frame 0x20, r31
// (= p) at frame + 0x1C. Callers: 46, in 801A8590, 801AE254, 801AF288, 801BB028,
// 801C09A8. Time: 7, 3, 6.
void InsertNew_801AC1F8(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, fr + 8);
    g_call(SET_TWO_WORDS_801AB0B8);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, fr + 8);
    g_call(CALL_801AB72C);
    g_charge(6);
    load_reg(31, fr + 0x1C);
    g_set_gpr(1, sp);
}

// 801AC478 (p, flags) -> p: when p is not 0, the word at p = 80237944; unless p + 0x14
// is 0, the word at p + 0x14 is freed with 801967E0 when it is not the word at 805D83A8
// (the shared empty string, a guess); then 801990F8 (p, 0) (the base destructor, a
// guess) and, when flags (a short, signed) is above 0, 801968E4 (p). Frame 0x10, r31
// (= flags) at frame + 0xC, r30 (= p) at + 8. Callers: 80194B00, 801A6A94, 801B4914,
// 801BF4A4, 801CF378, 801CFC88. Time: 8, [5, [4, [1, the call]], 3, the call, 2, [2,
// the call]], 8.
void Destroy_801AC478(void) {
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, flags);
    save_reg(30, fr + 8);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(5);
        g_set_gpr(3, 0x80230000);
        g_write32(p, 0x80237944);
        if (p + 0x14 != 0) {
            g_charge(4);
            uint32_t s = g_read32(p + 0x14);
            g_set_gpr(3, s);
            if (s != g_read32(EMPTY_STRING_805D83A8)) {
                g_charge(1);
                g_call(FREE_801967E0);
            }
        }
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, 0);
        g_call(CALL_801990F8);
        g_charge(2);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(DELETE_801968E4);
        }
    }
    g_charge(8);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    G_RETURN(p);
    g_set_gpr(1, sp);
}
