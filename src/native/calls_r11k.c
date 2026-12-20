// Round 11 batch k: functions of 801991CC-801B8C14 that call other game functions.
// Most work on one kind of tree, a sorted container whose nodes have the word at +0 to
// the left, +4 up, +8 to the right, +0xC a colour or flag, +0x10 a key (the address of a
// string, compared with 80018504) and +0x14 the value; the end node is 80238FC8 and the
// container's first word is its header node. That it is a red-black map of strings is a
// guess from the code here (8019B854 inserts, 8019B980 and its neighbours find), not
// checked. The others build static objects at start-up: each is run once, at frame 4,
// through a pointer (no direct caller), sets up an object with 8019BCCC and registers
// it with 8001DF18 (__register_global_object, by its symbol), or gets a static object
// built once behind a guard byte. What the objects are is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2 and `lmw`/`stmw` 11.
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames (since round 11): each function builds the original's stack frame around its
// calls, on every path as the original does: the back chain at sp - size, the return
// address at sp + 4, each register the original saves in its slot, r1 at the frame
// during the calls, the callee-saved registers holding what the original has in them
// during each call, temporaries whose address goes to a callee at the original's
// address; r1 and the saved registers are put back before returning.
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRCMP_80018504 = 0x80018504,       // (a, b) -> <0, 0, >0: compares two strings
                                        // byte by byte (strcmp, by what it does)
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    LESS_8018FD28 = 0x8018FD28,         // (_, a, b) -> 1 when strcmp (a, b) < 0, else 0
    FIND_8018FC40 = 0x8018FC40,         // (tree, &key) -> node: lower bound, not native
    STORE_WORD_RETURN_SELF_8018FA9C = 0x8018FA9C,  // (p, v) -> p, v at p (native)
    LOOKUP_8019B650 = 0x8019B650,       // (tree, object): not native, not read here
    STATIC_TREE_8019BB68 = 0x8019BB68,  // () -> 803B5914 (in this batch)
    INIT_OBJECT_8019BCCC = 0x8019BCCC,  // (p, ...) -> p (in this batch)
    INIT_TABLE_8019F3A4 = 0x8019F3A4,   // InitRecordTable80237438_8019F3A4 (native)
    READ_WORD_8019F6A8 = 0x8019F6A8,    // ReadWord_8019F6A8 (p) -> the word at p (native)
    ADDRESS_PLUS10_801A0454 = 0x801A0454,  // (p) -> p + 0x10 (native)
    GET_WORD_PLUS4_801A045C = 0x801A045C,  // (p) -> the word at p, plus 4 (native)
    INIT_TABLE_801A1CBC = 0x801A1CBC,   // InitRecordTable80237690_801A1CBC (native)
    SET_TABLE_AND_WORD4_801A3724 = 0x801A3724,  // SetTableAndWord4_801A3724 (p) (native)
    COPY_PAIR_80199064 = 0x80199064,    // CopyPair_80199064 (dst, src) (native)
    STORE_WORD_801ACD7C = 0x801ACD7C,   // StoreWord_801ACD7C (p, v) (native)
    LOWER_BOUND_801ADAD0 = 0x801ADAD0,  // (tree, &key) -> node (in this batch)
    STATIC_WORD_801B1974 = 0x801B1974,  // () -> 805D9854 (in this batch)
    STEP_801B0A40 = 0x801B0A40,         // (p, &out): not native; reads a word at p + 0x24
                                        // indexed by the word at p + 0x10
    STEP_801AF96C = 0x801AF96C,         // (p, &out): not native, alike
    REBALANCE_801DBE24 = 0x801DBE24,    // (tree, hint, parent, node): not native

    TREE_END = 0x80238FC8,              // the end node of every tree here
    HI_80240000 = 0x80240000,           // the `lis` half of TREE_END, left in a register
};

// ---------------------------------------------------------------------------------
// Frames

typedef struct {
    uint32_t sp;        // the caller's r1
    uint32_t frame;     // sp - size
    int first;          // first saved register (r14-r31), 32 when none
    uint32_t saved[18]; // their values on entry
} Frame;

// stwu r1, -size(r1); the return address at sp + 4; registers first..31 saved at
// frame + at, upwards (as stmw or a run of stw leaves them); r1 = the frame.
static void open_frame(Frame *f, uint32_t size, int first, uint32_t at) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->first = first;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int r = first; r < 32; r++) {
        f->saved[r - first] = g_gpr(r);
        g_write32(f->frame + at + 4 * (uint32_t)(r - first), f->saved[r - first]);
    }
    g_set_gpr(1, f->frame);
}

// The saved registers and r1 back as they came.
static void close_frame(const Frame *f) {
    for (int r = f->first; r < 32; r++) g_set_gpr(r, f->saved[r - f->first]);
    g_set_gpr(1, f->sp);
}

// ---------------------------------------------------------------------------------
// Static objects built at start-up

// The start-up functions below: 8019BCCC (p, r4, size, r6, r7, r8, r9) with the
// original's arguments, then 8001DF18 (its result p, 8019BC90, record), in a 0x10-byte
// frame with no saved register. r3 is left as 8001DF18 leaves it (declared INT; the
// caller is the start-up loop, through a pointer). Time: `before` up to the first call,
// 5 up to the second, 5 after.
static void build_and_register(uint32_t before, uint32_t p, uint32_t r4, uint32_t size,
                               uint32_t r6, uint32_t r7, uint32_t r8, uint32_t r9,
                               uint32_t record) {
    Frame f;
    g_charge(before);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, p);
    g_set_gpr(4, r4);
    g_set_gpr(5, size);
    g_set_gpr(6, r6);
    g_set_gpr(7, r7);
    g_set_gpr(8, r8);
    g_set_gpr(9, r9);
    g_call(INIT_OBJECT_8019BCCC);
    g_charge(5);
    g_set_gpr(4, 0x8019BC90);
    g_set_gpr(5, record);
    g_call(REGISTER_OBJECT_8001DF18);
    close_frame(&f);
    g_charge(5);
}

// 801991CC (): 8019BCCC (803B5894, 801F5BD4, 0x10, 1, 803B5854, 0, 0), then registers
// 803B5894 with the record at 803B5888. No direct caller. Time: 14, 5, 5.
void BuildStatic803B5894_801991CC(void) {
    build_and_register(14, 0x803B5894, 0x801F5BD4, 0x10, 1, 0x803B5854, 0, 0, 0x803B5888);
}

// 8019BD88 (): 8019BCCC (803B594C, 805DBF30 (r2 - 0x5AB0), 0, 0, 0, 0, 0), then
// registers 803B594C with the record at 803B5940. No direct caller. Time: 12, 5, 5.
void BuildStatic803B594C_8019BD88(void) {
    build_and_register(12, 0x803B594C, 0x805DBF30, 0, 0, 0, 0, 0, 0x803B5940);
}

// 801A76B8 (): 8019BCCC (803B5A6C, 801F6118, 0x4C, 2, 803B5C94, 801A73CC, 0), then
// registers 803B5A6C with the record at 803B5A60. No direct caller. Time: 15, 5, 5.
void BuildStatic803B5A6C_801A76B8(void) {
    build_and_register(15, 0x803B5A6C, 0x801F6118, 0x4C, 2, 0x803B5C94, 0x801A73CC, 0,
                       0x803B5A60);
}

// 801AC550 (): 8019BCCC (803B5C94, 801F62E4, 0x18, 2, 803B5894, 0, 0), then registers
// 803B5C94 with the record at 803B5C88. No direct caller. Time: 14, 5, 5.
void BuildStatic803B5C94_801AC550(void) {
    build_and_register(14, 0x803B5C94, 0x801F62E4, 0x18, 2, 0x803B5894, 0, 0, 0x803B5C88);
}

// 801AF16C (): 8019BCCC (803B5CF4, 801F66C8, 0x30, 2, 803B5C94, 801AEF24, 0), then
// registers 803B5CF4 with the record at 803B5CE8. No direct caller. Time: 15, 5, 5.
void BuildStatic803B5CF4_801AF16C(void) {
    build_and_register(15, 0x803B5CF4, 0x801F66C8, 0x30, 2, 0x803B5C94, 0x801AEF24, 0,
                       0x803B5CE8);
}

// 801B5280 (): 8019BCCC (803B5D9C, 801F6824, 0x12C, 9, 803B5C94, 801B5144, 0), then
// registers 803B5D9C with the record at 803B5D90. No direct caller. Time: 15, 5, 5.
void BuildStatic803B5D9C_801B5280(void) {
    build_and_register(15, 0x803B5D9C, 0x801F6824, 0x12C, 9, 0x803B5C94, 0x801B5144, 0,
                       0x803B5D90);
}

// 8019BCCC (p, a, b, c, d, e, f) -> p: the words of p at +0 = b, +0x14 = a, +0x18 = p,
// +0x1C = a, +0x20 = c, +0x24 = e, +0x28 = f, +0x2C = d, in that order; then
// 8019BB68 () (the static tree at 803B5914, built on first use) and 8019B650 (that tree,
// p), which by the look of the start-up functions enters p in it (not checked). Frame
// 0x10, r31 saved at sp - 4 and = p during both calls. Callers: 13, all in start-up
// functions of 80198CF0-801CFD6C. Time: 14 before the first call, 2 before the second,
// 7 after.
void InitAndEnterObject_8019BCCC(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    uint32_t d = G_ARG(4), e = G_ARG(5), fw = G_ARG(6);
    Frame f;
    g_charge(14);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_write32(p, b);
    g_write32(p + 0x14, a);
    g_write32(p + 0x18, p);
    g_write32(p + 0x1C, a);
    g_write32(p + 0x20, c);
    g_write32(p + 0x24, e);
    g_write32(p + 0x28, fw);
    g_write32(p + 0x2C, d);
    g_call(STATIC_TREE_8019BB68);
    g_charge(2);
    g_set_gpr(4, p);
    g_call(LOOKUP_8019B650);
    g_charge(7);
    close_frame(&f);
    G_RETURN(p);
}

// 8019BB68 () -> 803B5914: a static tree, set up on the first call (the byte at
// 805D9748 is the guard, tested signed against 0): byte +4 = 0, words +0x1C, +0x20 = 0,
// +0x10 = 80238FC8, +0x18 = 0, +0 = 803B5920 (its header node, at +0xC), +8 = 0, the
// header's word +0 = itself and +8 = itself, in that order; then registered with 8001DF18
// (803B5914, 8019BBF4, 803B5908) and the guard set to 1. Frame 0x10 on every path, no
// saved register. Callers: 8018815C (in 80188044), 8019BD00 (in 8019BCCC), 801CBA4C (in
// 801CB778), 801CC48C (in 801CC454). Time: 6 + 7 when built already; 6 + 21, the call,
// 2 + 7 the first time.
void StaticTree803B5914_8019BB68(void) {
    enum { GUARD = 0x805D9748, TREE = 0x803B5914 };
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(21);
        uint32_t header = TREE + 0xC;
        g_write8(TREE + 4, 0);
        g_write32(TREE + 0x1C, 0);
        g_write32(TREE + 0x20, 0);
        g_write32(TREE + 0x10, TREE_END);
        g_write32(TREE + 0x18, 0);
        g_write32(TREE, header);
        g_write32(TREE + 8, 0);
        g_write32(header, header);
        uint32_t h = g_read32(TREE);
        g_write32(h + 8, h);
        g_set_gpr(3, TREE);
        g_set_gpr(4, 0x8019BBF4);
        g_set_gpr(5, 0x803B5908);
        g_set_gpr(6, h);
        g_set_gpr(7, header);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    g_charge(7);
    close_frame(&f);
    G_RETURN(TREE);
}

// The two guarded tables (8019F348, 801A1C60): on the first call (the byte at guard,
// signed, is 0) init (table, count, r2 constant), then the guard = 1 and the table's
// first word = vtable; returns the table. Frame 0x10 on every path, no saved register.
// Time: 6 + 7 when built already; 6 + 5, the call, 6 + 7 the first time.
static void guarded_table(uint32_t guard, uint32_t table, uint32_t count, uint32_t constant,
                          uint32_t init, uint32_t vtable) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    if ((int8_t)g_read8(guard) == 0) {
        g_charge(5);
        g_set_gpr(3, table);
        g_set_gpr(4, count);
        g_set_gpr(5, constant);
        if (init == INIT_TABLE_8019F3A4)
            g_call(INIT_TABLE_8019F3A4);
        else
            g_call(INIT_TABLE_801A1CBC);
        g_charge(6);
        g_set_gpr(4, vtable);
        g_write8(guard, 1);
        g_write32(table, vtable);
    }
    g_charge(7);
    close_frame(&f);
    G_RETURN(table);
}

// 8019F348 () -> 803B59E0: built once (guard 805D9778) by InitRecordTable80237438_8019F3A4
// (803B59E0, 1, 805DBFC4 (r2 - 0x5A1C)), its first word then 802373E4. Callers:
// 8018E870 (in 8018E848), 80190994 (in 80190834), 801A3880 (in 801A3738).
void StaticTable803B59E0_8019F348(void) {
    guarded_table(0x805D9778, 0x803B59E0, 1, 0x805DBFC4, INIT_TABLE_8019F3A4, 0x802373E4);
}

// 801A1C60 () -> 803B5A40: built once (guard 805D9798) by InitRecordTable80237690_801A1CBC
// (803B5A40, 2, 805DBFE4 (r2 - 0x59FC)), its first word then 8023763C. Caller:
// 801A38A8 (in 801A3738).
void StaticTable803B5A40_801A1C60(void) {
    guarded_table(0x805D9798, 0x803B5A40, 2, 0x805DBFE4, INIT_TABLE_801A1CBC, 0x8023763C);
}

// 801A4A54 () -> 805D97BC: on the first call (guard byte 805D97B8, signed, 0) the word
// at 805D97BC = 0, then registered with 8001DF18 (805D97BC, 801A4AA8, 803B5A50) and the
// guard = 1. Frame 0x10 on every path. Callers: 9, in 8018F864-801D0B60. Time: 6 + 6
// when built already; 6 + 8, the call, 2 + 6 the first time.
void StaticWord805D97BC_801A4A54(void) {
    enum { GUARD = 0x805D97B8, WORD = 0x805D97BC };
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(8);
        g_write32(WORD, 0);
        g_set_gpr(3, WORD);
        g_set_gpr(4, 0x801A4AA8);
        g_set_gpr(5, 0x803B5A50);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    g_charge(6);
    close_frame(&f);
    G_RETURN(WORD);
}

// 801B1974 () -> 805D9854: on the first call (guard byte 805D9850, signed, 0) the word at
// 805D9854 = 80237DE0 and then 80237C94 (two stores, as the original), registered with
// 8001DF18 (805D9854, 801B19E8, 803B5D80), the guard = 1. Frame 0x10 on every path.
// Caller: 801B31D4 (in 801B31BC). Time: 6 + 6 when built already; 6 + 12, the call,
// 2 + 6 the first time.
void StaticWord805D9854_801B1974(void) {
    enum { GUARD = 0x805D9850, WORD = 0x805D9854 };
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(12);
        g_write32(WORD, 0x80237DE0);
        g_write32(WORD, 0x80237C94);
        g_set_gpr(3, WORD);
        g_set_gpr(4, 0x801B19E8);
        g_set_gpr(5, 0x803B5D80);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    g_charge(6);
    close_frame(&f);
    G_RETURN(WORD);
}

// 801B31BC () -> 805D985C: on the first call (guard byte 805D9858, signed, 0) the word at
// 805D985C = 801B1974 () (805D9854), then the guard = 1. Frame 0x10 on every path.
// Callers: 801B5F88, 801B5FAC (in 801B5F64), 801BC008 (in 801BBF14), 801BCC80 (in
// 801BCB68). Time: 6 + 6 when built already; 6 + 1, the call, 3 + 6 the first time.
void StaticWord805D985C_801B31BC(void) {
    enum { GUARD = 0x805D9858, WORD = 0x805D985C };
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(1);
        g_call(STATIC_WORD_801B1974);
        g_charge(3);
        g_write32(WORD, g_gpr(3));
        g_write8(GUARD, 1);
    }
    g_charge(6);
    close_frame(&f);
    G_RETURN(WORD);
}

// 801A0ACC (p) -> p: SetTableAndWord4_801A3724 (p), then the word at p = 8023759C and
// CopyPair_80199064 (p + 8, 805D9730). Frame 0x10, r31 saved at sp - 4 and = p during
// both calls. Caller: 801A0E20 (in 801A0DF4). Time: 6, 6, 7.
void InitWithPair805D9730_801A0ACC(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(SET_TABLE_AND_WORD4_801A3724);
    g_charge(6);
    g_set_gpr(3, p + 8);
    g_set_gpr(4, 0x805D9730);
    g_write32(p, 0x8023759C);
    g_call(COPY_PAIR_80199064);
    g_charge(7);
    close_frame(&f);
    G_RETURN(p);
}

// 801A2140 (p) -> p: SetTableAndWord4_801A3724 (p), then the word at p = 80237680 and
// the word at p + 8 = the word at 805D83A8. Frame 0x10, r31 saved at sp - 4 and = p
// during the call. Caller: 801A1D44 (in 801A1D18). Time: 6, 12.
void InitWithWord805D83A8_801A2140(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(SET_TABLE_AND_WORD4_801A3724);
    g_charge(12);
    g_write32(p, 0x80237680);
    g_write32(p + 8, g_read32(0x805D83A8));
    close_frame(&f);
    G_RETURN(p);
}

// ---------------------------------------------------------------------------------
// The trees

// 8019B854 (out, tree, hint, parent, node): links node under parent and counts it.
// The node's words +0xC = 0, +4 = parent, +0 and +8 = the end node; the tree's count
// (+8) goes up by one. The node goes to the left of parent (parent's +0) when parent is
// the header (the tree's first word), when hint is not the end node, or when
// strcmp (node's key, parent's key) < 0; then the header's +4 and +8 become node when
// parent is the header, or the header's +0 becomes node when it was parent. Otherwise
// to the right (parent's +8), and the header's +8 becomes node when it was parent.
// Then 801DBE24 (tree, hint, parent, node), and the word at out = node. r3 is left as
// 801DBE24 leaves it (declared INT). Frame 0x20, r27-r31 saved at +0xC (stmw) and =
// out, tree, hint, parent, node during both calls. Callers: 8019B71C, 8019B774 (in
// 8019B650). Time: 32; + 2 when parent is not the header; + 3, the call, 2 when hint is
// the end node; left: 4, then 4 (parent the header) or 3 (+ 2 when the header's +0 was
// parent); right: 5 (+ 1 when the header's +8 was parent); then 5, the call, 17.
void TreeLinkNode_8019B854(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), hint = G_ARG(2);
    uint32_t parent = G_ARG(3), node = G_ARG(4);
    Frame f;
    g_charge(32);
    open_frame(&f, 0x20, 27, 0xC);
    g_set_gpr(27, out);
    g_set_gpr(28, tree);
    g_set_gpr(29, hint);
    g_set_gpr(30, parent);
    g_set_gpr(31, node);
    g_write32(node + 0xC, 0);
    g_write32(node + 4, parent);
    g_write32(node, TREE_END);
    g_write32(node + 8, TREE_END);
    uint32_t count = g_read32(tree + 8);
    g_write32(tree + 8, count + 1);
    int right = 0;
    if (parent != g_read32(tree)) {
        g_charge(2);
        if (hint == TREE_END) {
            g_charge(3);
            g_set_gpr(3, g_read32(node + 0x10));
            g_set_gpr(4, g_read32(parent + 0x10));
            g_set_gpr(6, HI_80240000);
            g_call(STRCMP_80018504);
            g_charge(2);
            right = (int32_t)g_gpr(3) >= 0;
        }
    }
    if (!right) {
        g_charge(4);
        g_write32(parent, node);
        uint32_t header = g_read32(tree);
        if (parent == header) {
            g_charge(4);
            g_write32(header + 4, node);
            header = g_read32(tree);
            g_write32(header + 8, node);
        } else {
            g_charge(3);
            if (parent == g_read32(header)) {
                g_charge(2);
                g_write32(header, node);
            }
        }
    } else {
        g_charge(5);
        g_write32(parent + 8, node);
        uint32_t header = g_read32(tree);
        if (parent == g_read32(header + 8)) {
            g_charge(1);
            g_write32(header + 8, node);
        }
    }
    g_charge(5);
    g_set_gpr(3, tree);
    g_set_gpr(4, hint);
    g_set_gpr(5, parent);
    g_set_gpr(6, node);
    g_call(REBALANCE_801DBE24);
    g_charge(17);
    g_write32(out, node);
    close_frame(&f);
}

// The end of the finds below (8019B980, 801A0360, 801AA364, after their lower-bound
// walk): best is the node found, end the tree's header (re-read from end_at each time,
// as the original). The original keeps best at frame + 8; when best is the header, or
// strcmp (key, best's key) is negative, it stores the header at frame + 0xC and
// reads that back instead, so the result is 0 then; otherwise the word at best + 0x14.
// During the strcmp the registers r27-r31 are as regs_at_cmp sets them. Time: 7; + 3,
// the call, 2 (+ 1 when not negative) when best is not the header; 2; 4 or 1; 4; 2 or 1;
// 16 (the epilogue with lmw).
static uint32_t find_tail(uint32_t frame, uint32_t end_at, uint32_t best, uint32_t key,
                          int flag_reg) {
    g_charge(7);
    g_write32(frame + 8, best);
    g_set_gpr(flag_reg, 1);
    int keep = 1;
    if (best != g_read32(end_at)) {
        g_charge(3);
        g_set_gpr(3, key);
        g_set_gpr(4, g_read32(best + 0x10));
        g_call(STRCMP_80018504);
        g_charge(2);
        if ((g_gpr(3) >> 31) == 0) {
            g_charge(1);
            keep = 0;
            g_set_gpr(flag_reg, 0);
        }
    }
    g_charge(2);
    uint32_t at;
    if (keep) {
        g_charge(4);
        g_write32(frame + 0xC, g_read32(end_at));
        at = frame + 0xC;
    } else {
        g_charge(1);
        at = frame + 8;
    }
    uint32_t found = g_read32(at);
    g_charge(4);
    uint32_t result;
    if (found == g_read32(end_at)) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(1);
        result = g_read32(found + 0x14);
    }
    g_charge(16);
    return result;
}

// 8019B980 (tree, key) -> the value (+0x14) of the node whose key equals key, or 0:
// the lower bound of key (walking from the header's +4, left when strcmp (node's key,
// key) is not negative and remembering the node, right otherwise), then the check of
// find_tail. Frame 0x30, r27-r31 saved at +0x1C (stmw); r27 = tree, r28 = key, r29 =
// the node remembered, r30 = the node visited (1 at the last strcmp), r31 = 80238FC8.
// Caller: 801CC494 (in 801CC454). Time: 21; per node visited 2 (the test) + 3, the call,
// 2 + 2; 2 for the last test; then find_tail.
void TreeFindValue_8019B980(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    Frame f;
    g_charge(21);
    open_frame(&f, 0x30, 27, 0x1C);
    g_set_gpr(27, tree);
    g_set_gpr(28, key);
    g_set_gpr(31, TREE_END);
    uint32_t best = g_read32(tree);
    uint32_t node = g_read32(best + 4);
    g_set_gpr(29, best);
    g_set_gpr(30, node);
    while (node != TREE_END) {
        g_charge(2 + 3);
        g_set_gpr(3, g_read32(node + 0x10));
        g_set_gpr(4, key);
        g_call(STRCMP_80018504);
        g_charge(2 + 2);
        if ((int32_t)g_gpr(3) < 0) {
            node = g_read32(node + 8);
        } else {
            best = node;
            node = g_read32(node);
            g_set_gpr(29, best);
        }
        g_set_gpr(30, node);
    }
    g_charge(2);
    uint32_t result = find_tail(f.frame, tree, best, key, 30);
    close_frame(&f);
    G_RETURN(result);
}

// 801A0360 and 801AA364 (obj, key): the same find, on the tree at obj + at, its keys
// compared through 8018FD28 (obj + cmp, node's key, key) (1 when strcmp < 0), the node
// got through 801A0454 (node), the walk's start through 801A045C (obj + at) and the
// header through 8019F6A8 (obj + at). Frame 0x30, r27-r31 saved at +0x1C (stmw); r31 =
// obj and r27 = key from the start, r28 = the node visited (from the first call's
// result on; 1 at the last strcmp), r29 = the node remembered (from the second call on),
// r30 = 80238FC8 (after the second call). Time: 18, the call, 3, the call, 4; per node
// visited 2 (the test) + 2, the call, 4, the call, 2 + 2; 2 for the last test; then
// find_tail.
static void find_via_comparator(uint32_t at, uint32_t cmp) {
    uint32_t obj = G_ARG(0), key = G_ARG(1);
    Frame f;
    g_charge(18);
    open_frame(&f, 0x30, 27, 0x1C);
    g_set_gpr(31, obj);
    g_set_gpr(27, key);
    g_set_gpr(3, obj + at);
    g_call(GET_WORD_PLUS4_801A045C);
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(28, node);
    g_set_gpr(3, obj + at);
    g_call(READ_WORD_8019F6A8);
    g_charge(4);
    uint32_t best = g_gpr(3);
    g_set_gpr(4, HI_80240000);
    g_set_gpr(29, best);
    g_set_gpr(30, TREE_END);
    while (node != TREE_END) {
        g_charge(2 + 2);
        g_set_gpr(3, node);
        g_call(ADDRESS_PLUS10_801A0454);
        g_charge(4);
        g_set_gpr(4, g_read32(g_gpr(3)));
        g_set_gpr(5, key);
        g_set_gpr(3, obj + cmp);
        g_call(LESS_8018FD28);
        g_charge(2 + 2);
        if (g_gpr(3) & 0xFF) {
            node = g_read32(node + 8);
        } else {
            best = node;
            node = g_read32(node);
            g_set_gpr(29, best);
        }
        g_set_gpr(28, node);
    }
    g_charge(2);
    uint32_t result = find_tail(f.frame, obj + at, best, key, 28);
    close_frame(&f);
    G_RETURN(result);
}

// 801A0360 (obj, key): the find above on the tree at obj + 4, comparator at obj + 0x11.
// No direct caller (reached through a pointer).
void TreeFindValueAt4_801A0360(void) { find_via_comparator(4, 0x11); }

// 801AA364 (obj, key): the find above on the tree at obj + 0x3C, comparator at
// obj + 0x49. Caller: 801AAFC8 (in 801AAFC4, a jump at its end).
void TreeFindValueAt3C_801AA364(void) { find_via_comparator(0x3C, 0x49); }

// 801ADAD0 (tree, &key) -> the lower bound of the key at &key (read again for every
// node): from the header's +4, left when strcmp (node's key, key) is not negative
// (remembering the node), right otherwise; the header when none. Frame 0x20, r28-r31
// saved at +0x10 (stw each); r28 = &key, r29 = the node remembered, r30 = the node
// visited, r31 = 80238FC8 during the calls. Caller: 801ADA38 (in 801ADA18). Time: 14;
// per node 3, the call, 2 + 2 and the test 2; the last test 2; 10.
void TreeLowerBound_801ADAD0(void) {
    uint32_t tree = G_ARG(0), pkey = G_ARG(1);
    Frame f;
    g_charge(14);
    open_frame(&f, 0x20, 28, 0x10);
    g_set_gpr(28, pkey);
    uint32_t header = g_read32(tree);
    g_set_gpr(5, header);
    g_set_gpr(3, HI_80240000);
    g_set_gpr(31, TREE_END);
    uint32_t node = g_read32(header + 4);
    uint32_t best = header;
    g_set_gpr(29, best);
    g_set_gpr(30, node);
    while (node != TREE_END) {
        g_charge(2 + 3);
        g_set_gpr(3, g_read32(node + 0x10));
        g_set_gpr(4, g_read32(pkey));
        g_call(STRCMP_80018504);
        g_charge(2 + 2);
        if ((int32_t)g_gpr(3) < 0) {
            node = g_read32(node + 8);
        } else {
            best = node;
            node = g_read32(node);
            g_set_gpr(29, best);
        }
        g_set_gpr(30, node);
    }
    g_charge(2 + 10);
    close_frame(&f);
    G_RETURN(best);
}

// 801ADA18 (tree, key) -> the address of the value (+0x14) of the node whose key equals
// key, or 0: key is put in a temporary at frame + 8 whose address goes to
// TreeLowerBound_801ADAD0 (tree, &key); its result is stored at frame + 0x10 by
// StoreWord_801ACD7C (frame + 0x10, node) and read back, kept at frame + 0xC; when it is
// the header, or strcmp (key read back from frame + 8, node's key) is negative, the
// header is stored at frame + 0x14 and read back instead (giving 0). Frame 0x20, r31 at
// +0x1C and r30 at +0x18; r30 = tree during the calls, r31 = 1 at the strcmp. Callers:
// 11, in 801A8590, 801BB028, 801C09A8 and 801CF4B4. Time: 9, the call, 3, the call, 8;
// + 3, the call, 2 (+ 1 when not negative) when not the header; 2; 4 or 1; 4; 2 or 1; 7.
void TreeFindValueAddress_801ADA18(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x20, 30, 0x18);
    uint32_t fr = f.frame;
    g_set_gpr(30, tree);
    g_write32(fr + 8, key);
    g_set_gpr(4, fr + 8);
    g_call(LOWER_BOUND_801ADAD0);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, fr + 0x10);
    g_call(STORE_WORD_801ACD7C);
    g_charge(8);
    uint32_t node = g_read32(fr + 0x10);
    g_set_gpr(31, 1);
    g_write32(fr + 0xC, node);
    int keep = 1;
    if (node != g_read32(tree)) {
        g_charge(3);
        g_set_gpr(3, g_read32(fr + 8));
        g_set_gpr(4, g_read32(node + 0x10));
        g_call(STRCMP_80018504);
        g_charge(2);
        if ((g_gpr(3) >> 31) == 0) {
            g_charge(1);
            keep = 0;
        }
    }
    g_charge(2);
    uint32_t at;
    if (keep) {
        g_charge(4);
        g_write32(fr + 0x14, g_read32(tree));
        at = fr + 0x14;
    } else {
        g_charge(1);
        at = fr + 0xC;
    }
    uint32_t found = g_read32(at);
    g_charge(4);
    uint32_t result;
    if (found == g_read32(tree)) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(1);
        result = found + 0x14;
    }
    g_charge(7);
    close_frame(&f);
    G_RETURN(result);
}

// 801B2490 (obj, key) -> an address in the table at obj's +4, or 0: t = the word at
// obj + 8; key goes in a temporary at frame + 0x14 whose address goes with t + 0x64 to
// 8018FC40 (a lower bound on the tree at t + 0x64); the node is stored at frame + 0xC
// by StoreWordReturnSelf_8018FA9C and read back, kept at frame + 8; when it is the
// header (t's +0x64), or strcmp (key read back, node's key) is negative, the header
// is stored at frame + 0x10 and read back instead. i = t's +0x6C when the node read is
// the header, else the node's +0x14; the result is 0 when i equals the word at +0x6C of
// obj's +8 (read again), else obj's +4 + i * 16. Frame 0x30, r31 at +0x2C, r30 at +0x28,
// r29 at +0x24 (stw each); r31 = obj and r30 = t during the calls, r29 = 1 at the
// strcmp. No direct caller (reached through a pointer). Time: 12, the call, 3, the call,
// 8; + 3, the call, 2 (+ 1 when not negative) when not the header; 2; 4 or 1; 4; 2 or 1;
// 4; 2 (0) or 3; 8.
void TreeFindIndexedEntry_801B2490(void) {
    uint32_t obj = G_ARG(0), key = G_ARG(1);
    Frame f;
    g_charge(12);
    open_frame(&f, 0x30, 29, 0x24);
    uint32_t fr = f.frame;
    g_set_gpr(31, obj);
    g_write32(fr + 0x14, key);
    g_set_gpr(4, fr + 0x14);
    uint32_t t = g_read32(obj + 8);
    g_set_gpr(30, t);
    g_set_gpr(3, t + 0x64);
    g_call(FIND_8018FC40);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, fr + 0xC);
    g_call(STORE_WORD_RETURN_SELF_8018FA9C);
    g_charge(8);
    uint32_t node = g_read32(fr + 0xC);
    g_set_gpr(29, 1);
    g_write32(fr + 8, node);
    int keep = 1;
    if (node != g_read32(t + 0x64)) {
        g_charge(3);
        g_set_gpr(3, g_read32(fr + 0x14));
        g_set_gpr(4, g_read32(node + 0x10));
        g_call(STRCMP_80018504);
        g_charge(2);
        if ((g_gpr(3) >> 31) == 0) {
            g_charge(1);
            keep = 0;
        }
    }
    g_charge(2);
    uint32_t at;
    if (keep) {
        g_charge(4);
        g_write32(fr + 0x10, g_read32(t + 0x64));
        at = fr + 0x10;
    } else {
        g_charge(1);
        at = fr + 8;
    }
    uint32_t found = g_read32(at);
    g_charge(4);
    uint32_t index;
    if (found == g_read32(t + 0x64)) {
        g_charge(2);
        index = g_read32(t + 0x6C);
    } else {
        g_charge(1);
        index = g_read32(found + 0x14);
    }
    g_charge(4);
    uint32_t t2 = g_read32(obj + 8);
    uint32_t result;
    if (index == g_read32(t2 + 0x6C)) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(3);
        result = g_read32(obj + 4) + (index << 4);
    }
    g_charge(8);
    close_frame(&f);
    G_RETURN(result);
}

// ---------------------------------------------------------------------------------
// A cursor over a word stream (801B8B44, 801B8BAC, 801B8C14)

// (p): c = the word at p + 0x10 (a cursor, by its use), which goes up by 4; then
// 801B0A40 (p, &w) and, for the first two, 801AF96C (p, &b), with w and b temporaries in
// the frame (w at +0xC and b at +8; for 801B8C14 w at +8); then the cursor = c + w:
// for 801B8B44 when the byte b is not 0, for 801B8BAC when it is 0, for 801B8C14
// always. Frame 0x20, r31 at +0x1C and r30 at +0x18 (stw each); r30 = p and r31 = c
// during the calls. r3 is left as the last callee leaves it (declared INT). What the
// callees read (they switch on the word at p's +0x24 indexed by the cursor) is not
// known. No direct caller (reached through a pointer). Time: 11, the call, 3, the call,
// 3 (+ 3 when the cursor is set), 7; 801B8C14: 11, the call, 10.
static void cursor_step(int when_nonzero) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 30, 0x18);
    uint32_t fr = f.frame;
    g_set_gpr(4, fr + 0xC);
    g_set_gpr(30, p);
    uint32_t c = g_read32(p + 0x10);
    g_set_gpr(31, c);
    g_write32(p + 0x10, c + 4);
    g_call(STEP_801B0A40);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, fr + 8);
    g_call(STEP_801AF96C);
    g_charge(3);
    uint8_t b = g_read8(fr + 8);
    if ((b != 0) == when_nonzero) {
        g_charge(3);
        g_write32(p + 0x10, c + g_read32(fr + 0xC));
    }
    g_charge(7);
    close_frame(&f);
}

// 801B8B44 (p): the cursor = c + w when b is not 0.
void CursorStepIfSet_801B8B44(void) { cursor_step(1); }

// 801B8BAC (p): the cursor = c + w when b is 0.
void CursorStepIfClear_801B8BAC(void) { cursor_step(0); }

// 801B8C14 (p): the cursor = c + w, w got from 801B0A40 (p, frame + 8).
void CursorStep_801B8C14(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 30, 0x18);
    uint32_t fr = f.frame;
    g_set_gpr(4, fr + 8);
    g_set_gpr(30, p);
    uint32_t c = g_read32(p + 0x10);
    g_set_gpr(31, c);
    g_write32(p + 0x10, c + 4);
    g_call(STEP_801B0A40);
    g_charge(10);
    g_write32(p + 0x10, c + g_read32(fr + 8));
    close_frame(&f);
}
