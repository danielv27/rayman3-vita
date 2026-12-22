// Round 13 batch o: short functions of 801AC4F8-801C7A00 that call other game functions,
// some of whose callees can make the thread sleep or switch to another (tools/
// g_call_check.py: `switch`), or call through a pointer (`pointer`). Most set up or tear
// down small objects: they store a table address (a vtable, by the look of it: a word
// at +0 that the constructors here overwrite with one 8023xxxx address after another,
// as derived-class constructors do; a guess) and fill fields, allocate with 80196798 /
// 80196878 (they take a size in r3 and return an address: allocators, a guess), free
// with 801967E0 / 80010508 (destructors with a "delete" flag in r4, tested as a signed
// halfword > 0, as compilers write them; a guess). A few build a static object on first
// use behind a guard byte and register it with 8001DF18 (__register_global_object, by
// its symbol). Three set fields of a small record through one of two pointers chosen by
// its first byte. Two count something under a lock (801DC32C / 801DC300 take a mutex
// when one is set: their names in natives.def).
// What the objects are is not known; the names say what the code does.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block with a
// call is charged before it, the callee passes its own time; `mtlr` counts 2,
// `lmw`/`stmw` 11. Callers named are the direct `bl` sites in the binary
// (tools/blocks.py --callers).
//
// Frames: each function builds its original's stack frame on every path, the prologue
// before anything else as the original does: the back chain at sp - size, the return
// address g_lr() at sp + 4, each register the original saves written to its slot, r1
// at the frame during the calls, each callee-saved register holding during a call what
// the original has in it then, any other word the original writes into its frame at
// its address; at the end the saved registers are loaded back from their slots and r1
// is put back. Argument registers the original sets before a call are set the same;
// the others are left as the previous callee left them. r3 is left exactly as the
// original leaves it (every function is declared INT), so no caller's reading of it
// had to be checked.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    FREE_80010508 = 0x80010508,         // (p): not native; the "delete" of the destructors
    CALL_8001EB04 = 0x8001EB04,         // not reached (an exception landing pad's call)
    SET_BYTE4_80187698 = 0x80187698,    // SetByte4_80187698 (p, b) (native)
    CALL_8018E7A0 = 0x8018E7A0,         // (p, word): not native
    CALL_8018EBBC = 0x8018EBBC,         // (p, f1): not native
    CALL_801968E4 = 0x801968E4,         // (p): not native
    ALLOC_80196798 = 0x80196798,        // (size) -> address: not native
    FREE_801967E0 = 0x801967E0,         // Call8006D374OnLocalCopy_801967E0 (p) (native)
    ALLOC_80196878 = 0x80196878,        // (size) -> address: not native
    CALL_80198FBC = 0x80198FBC,         // (temporary, x): not native
    NOTHING_80199078 = 0x80199078,      // Nothing_80199078 (native)
    CALL_8019917C = 0x8019917C,         // (p): not native
    CALL_801992C0 = 0x801992C0,         // (x, y) -> word: not native
    CALL_8019ABA8 = 0x8019ABA8,         // (x, ...) -> x': not native
    CALL_8019ED7C = 0x8019ED7C,         // (p, flag): not native
    COPY_801AB09C = 0x801AB09C,         // CopyTwoWordsAndByte_801AB09C (to, from) (native)
    INIT_801AC4F8 = 0x801AC4F8,         // (p) -> p (in this batch)
    INIT_WORD_801AC72C = 0x801AC72C,    // InitWord80237970_801AC72C (p, q, r) (native)
    COPY_801AD0A4 = 0x801AD0A4,         // (to, from) -> to (in this batch)
    COPY_801ACEC0 = 0x801ACEC0,         // (to, from) -> to (in this batch)
    MAKE_TREE18_801AD048 = 0x801AD048,  // (p) (in this batch)
    CALL_801ACF24 = 0x801ACF24,         // (to, from): not native
    MAKE_TREE20_801AD5E4 = 0x801AD5E4,  // (p) (in this batch)
    CALL_801AD108 = 0x801AD108,         // (to, from): not native
    CALL_801AD8B8 = 0x801AD8B8,         // (to, from): not native
    CALL_801AD758 = 0x801AD758,         // (to, from): not native
    BUILD_801AE254 = 0x801AE254,        // (object) -> object': not native
    SET_801AEFA0 = 0x801AEFA0,          // (to, x) -> to (in this batch)
    CALL_801AF088 = 0x801AF088,         // (to, temporary): not native
    CALL_801B2DD0 = 0x801B2DD0,         // (temporary, word): not native
    CALL_801B2EB4 = 0x801B2EB4,         // (temporary) -> byte: not native
    INIT_RECORD64_801B73C8 = 0x801B73C8,  // InitRecord64_801B73C8 (p, q) (native)
    CALL_801BB028 = 0x801BB028,         // not native, not read here
    RELEASE_801BBA10 = 0x801BBA10,      // (counter, x) (in this batch)
    COUNTER_801BBB08 = 0x801BBB08,      // () -> 803B5E34 (in this batch)
    CALL_801BD024 = 0x801BD024,         // (p, -1): not native
    CALL_801BE120 = 0x801BE120,         // (p): not native
    CALL_801BF654 = 0x801BF654,         // (p): not native
    STATIC_801C08E8 = 0x801C08E8,       // () -> 803B5E94 (in this batch)
    BUILD_801C09A8 = 0x801C09A8,        // (object) -> object': not native
    CALL_801C1060 = 0x801C1060,         // (p, q): not native
    UNLOCK_801DC300 = 0x801DC300,       // UnlockMutexIfSet_801DC300 (p) (native)
    LOCK_801DC32C = 0x801DC32C,         // LockMutexIfSet_801DC32C (p) (native)
    STORE_FREE_WORD_801DC3B4 = 0x801DC3B4,  // StoreFreeWord_801DC3B4 (p) (native)

    TREE_END = 0x80238FC8,              // the end node of the trees (as in calls_r11k.c)
    WORD_805D83A8 = 0x805D83A8,         // a word (r13 - 0x6BD8); an "empty" marker, a guess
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

// The usual 0x10-byte frame with r31 saved at +0xC and r30 at +8.
static uint32_t enter_frame10_r31_r30(void) {
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    return sp;
}

static void leave_frame10_r31_r30(uint32_t sp) {
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    g_set_gpr(1, sp);
}

// stfs of a register that holds a double: the bits are picked out, not rounded. As
// store_single_bits in float_matrix_vector.c.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// ---------------------------------------------------------------------------------
// Constructors and copies

// 801AC4F8 (p) -> p: 8019917C (p), then p+0 = 80237944, p+0x10 = 0, p+0x14 = the word
// at 805D83A8. Frame 0x10, r31 saved at +0xC and = p during the call. Callers: 11
// (801AEEC0 in this batch among them). Time: 6, the call, 14.
void Init80237944_801AC4F8(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    g_call(CALL_8019917C);
    g_charge(14);
    g_set_gpr(4, 0x80237944);
    g_write32(p, 0x80237944);
    g_write32(p + 0x10, 0);
    g_write32(p + 0x14, g_read32(WORD_805D83A8));
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801AC6E4 (p, n) -> p: a destructor by its shape. When p is not 0: p+0 = 80237970, and
// when n (a signed halfword) > 0, 801968E4 (p). Frame 0x10, r31 saved at +0xC and = p.
// r5 = 80230000 at the call, as the original leaves it. Callers: 801A82F0, 801AF1FC,
// 801BCB38, 801C07FC. Time: 6 + 7 when p is 0; 6 + 5 + 7 when n <= 0; 6 + 5 + 1, the
// call, 7.
void Deinit80237970_801AC6E4(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(5);
        g_set_gpr(5, 0x80230000);
        g_write32(p, 0x80237970);
        if ((int16_t)n > 0) {
            g_charge(1);
            g_call(CALL_801968E4);
        }
    }
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801ACE48 (to, from) -> to: to+0 = from+0, 801AD0A4 (to+4, from+4), 801ACEC0 (to+0x14,
// from+0x14), 801ACEC0 (to+0x24, from+0x24), to+0x34 = from+0x34: a copy of a record
// with three parts that have copy functions of their own. Frame 0x20: r31 at +0x1C
// (= from), r30 at +0x18 (= to+4), r29 at +0x14 (= to). Caller: 801ACDFC. Time: 14, 3,
// 3, 11.
void CopyRecord_801ACE48(void) {
    uint32_t to = G_ARG(0), from = G_ARG(1);
    g_charge(14);
    uint32_t sp = enter_frame(0x20);
    save_reg(31, sp - 4);
    g_set_gpr(31, from);
    save_reg(30, sp - 8);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, to);
    g_set_gpr(30, to + 4);
    uint32_t w = g_read32(from);
    g_set_gpr(3, to + 4);
    g_set_gpr(4, from + 4);
    g_write32(to, w);
    g_call(COPY_801AD0A4);
    g_charge(3);
    g_set_gpr(3, to + 0x14);
    g_set_gpr(4, from + 0x14);
    g_call_from(COPY_801ACEC0, 0x801ACE88);
    g_charge(3);
    g_set_gpr(3, to + 0x24);
    g_set_gpr(4, from + 0x24);
    g_call_from(COPY_801ACEC0, 0x801ACE94);
    g_charge(11);
    g_write32(to + 0x34, g_read32(from + 0x34));
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    g_set_gpr(1, sp);
    G_RETURN(to);
}

// The shape of 801ACEC0 and 801AD0A4: (to, from) -> to: SetByte4 (to, from's byte +4),
// to's bytes +0xC and +0xD from from's, `make` (to) (a new empty tree for `to`), then
// `copy` (to, from). Frame 0x10: r31 at +0xC (= from), r30 at +8 (= to). r4 is left as
// SetByte4 leaves it for `make`. Time: 9, 6, 3, 8.
static void copy_tree_record(uint32_t make, uint32_t copy) {
    uint32_t to = G_ARG(0), from = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, from);
    save_reg(30, sp - 8);
    g_set_gpr(30, to);
    g_set_gpr(4, g_read8(from + 4));
    g_call(SET_BYTE4_80187698);
    g_charge(6);
    g_set_gpr(3, to);
    g_write8(to + 0xC, g_read8(from + 0xC));
    g_write8(to + 0xD, g_read8(from + 0xD));
    g_call(make);
    g_charge(3);
    g_set_gpr(3, to);
    g_set_gpr(4, from);
    g_call(copy);
    g_charge(8);
    leave_frame10_r31_r30(sp);
    G_RETURN(to);
}

// 801ACEC0 (to, from) -> to: as above with 801AD048 and 801ACF24. Callers: 801ACE88 and
// 801ACE94, both in 801ACE48.
void CopyTreeRecord18_801ACEC0(void) {
    copy_tree_record(MAKE_TREE18_801AD048, CALL_801ACF24);
}

// 801AD0A4 (to, from) -> to: as above with 801AD5E4 and 801AD108. Caller: 801ACE7C (in
// 801ACE48).
void CopyTreeRecord20_801AD0A4(void) {
    copy_tree_record(MAKE_TREE20_801AD5E4, CALL_801AD108);
}

// The shape of 801AD048 and 801AD5E4: (p): a header node of `size` bytes from 80196798:
// its +4 = 80238FC8, +0xC = 0; then p+0 = it, p+8 = 0, and with p+0 read again each
// time, the node's +0 and +8 = itself: an empty tree (calls_r11k.c's 8019BB68 builds one
// so). r3 is left as the node, r4 as 80238FC8. Frame 0x10, r31 at +0xC (= p). Time: 7,
// the call, 17.
static void make_empty_tree(uint32_t size) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    g_set_gpr(3, size);
    g_call(ALLOC_80196798);
    g_charge(17);
    uint32_t node = g_gpr(3);
    g_set_gpr(4, TREE_END);
    g_write32(node + 4, TREE_END);
    g_write32(node + 0xC, 0);
    g_write32(p, node);
    g_write32(p + 8, 0);
    uint32_t a = g_read32(p);
    g_write32(a, a);
    uint32_t b = g_read32(p);
    g_write32(b + 8, b);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(b);
}

// 801AD048 (p): an empty tree with a 0x18-byte header node. Caller: 801ACEF8 (in
// 801ACEC0).
void MakeEmptyTree18_801AD048(void) { make_empty_tree(0x18); }

// 801AD5E4 (p): an empty tree with a 0x20-byte header node. Caller: 801AD0DC (in
// 801AD0A4).
void MakeEmptyTree20_801AD5E4(void) { make_empty_tree(0x20); }

// The shape of 801AD22C and 801AD518: when `to` is not 0: to+0 = from+0, then
// CopyTwoWordsAndByte (to+4, from+4). The frame is 0x30 bytes, r31 saved at +0x2C and
// = the frame (a frame pointer), and the frame's word +0x1C = the frame, written before
// to+0 (by its place, the mark of an exception-handling region, a guess); a call of
// 8001EB04 after it is never reached (a landing pad). r6 = to (set on every path), r5
// and r3 as given. r3 is left as the callee leaves it, or as it came. Time: 7 + 8 when
// to is 0; 7 + 6, the call, 1 + 8.
static void copy_into_if_set(uint32_t to, uint32_t from) {
    g_charge(7);
    uint32_t sp = enter_frame(0x30);
    uint32_t frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, frame);
    if (to != 0) {
        g_charge(6);
        uint32_t w = g_read32(from);
        g_set_gpr(3, to + 4);
        g_write32(frame + 0x1C, frame);
        g_set_gpr(4, from + 4);
        g_write32(to, w);
        g_call(COPY_801AB09C);
        g_charge(1);
    }
    g_charge(8);
    load_reg(31, frame + 0x2C);
    g_set_gpr(1, sp);
}

// 801AD22C (_, to, from): as above. Callers: 801AD188 (in 801AD108), 801AD3A4 (in
// 801AD290).
void CopyIntoIfSet_801AD22C(void) {
    uint32_t to = G_ARG(1), from = G_ARG(2);
    g_set_gpr(6, to);
    copy_into_if_set(to, from);
}

// 801AD518 (to, from): as above. Caller: 801AD4BC (one direct call).
void CopyIntoIfSet_801AD518(void) {
    uint32_t to = G_ARG(0), from = G_ARG(1);
    g_set_gpr(5, to);
    copy_into_if_set(to, from);
}

// 801AD57C (_, size) -> 80196798 (size). Frame 0x10, nothing saved. Time: 5, the call,
// 5.
void Alloc_801AD57C(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, g_gpr(4));
    g_call(ALLOC_80196798);
    g_charge(5);
    g_set_gpr(1, sp);
}

// The shape of 801AD5A0 and 801AD640: (_, a, b) -> node: a node of `size` bytes from
// 80196798 with +4 = a and +0xC = b. Frame 0x10: r31 at +0xC (= b), r30 at +8 (= a).
// Time: 9, the call, 9.
static void new_node(uint32_t size) {
    uint32_t a = G_ARG(1), b = G_ARG(2);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, size);
    save_reg(31, sp - 4);
    g_set_gpr(31, b);
    save_reg(30, sp - 8);
    g_set_gpr(30, a);
    g_call(ALLOC_80196798);
    g_charge(9);
    uint32_t node = g_gpr(3);
    g_write32(node + 4, a);
    g_write32(node + 0xC, b);
    leave_frame10_r31_r30(sp);
}

// 801AD5A0 (_, a, b) -> a 0x20-byte node. Callers: 2.
void NewNode20_801AD5A0(void) { new_node(0x20); }

// 801AD640 (_, a, b) -> a 0x48-byte node. Callers: 3.
void NewNode48_801AD640(void) { new_node(0x48); }

// 801AD6FC (to, from) -> to: 801AD8B8 (to, from), 801AD758 (to+0x10, from+0x10),
// 801AD758 (to+0x20, from+0x20), to+0x30 = from+0x30. Frame 0x10: r31 at +0xC (= from),
// r30 at +8 (= to). Caller: one. Time: 8, 3, 3, 10.
void CopyRecord_801AD6FC(void) {
    uint32_t to = G_ARG(0), from = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, from);
    save_reg(30, sp - 8);
    g_set_gpr(30, to);
    g_call(CALL_801AD8B8);
    g_charge(3);
    g_set_gpr(3, to + 0x10);
    g_set_gpr(4, from + 0x10);
    g_call_from(CALL_801AD758, 0x801AD724);
    g_charge(3);
    g_set_gpr(3, to + 0x20);
    g_set_gpr(4, from + 0x20);
    g_call_from(CALL_801AD758, 0x801AD730);
    g_charge(10);
    g_write32(to + 0x30, g_read32(from + 0x30));
    leave_frame10_r31_r30(sp);
    G_RETURN(to);
}

// ---------------------------------------------------------------------------------
// Static objects built on first use

// The shape of 801ADB58 and 801C08E8: () -> object: when the guard byte (signed) is 0,
// `build` (object), then 8001DF18 (r3 as `build` leaves it, fn, record) and the guard =
// 1. Frame 0x10, nothing saved. Time: 6 + 7 when built already; 6 + 3, the call, 5, the
// call, 2 + 7 the first time. `build` is chosen by a flag, so that each call names its
// target (tools/g_call_check.py follows only those).
static void static_object(uint32_t guard, uint32_t object, int build_801c09a8, uint32_t fn,
                          uint32_t record) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if ((int8_t)g_read8(guard) == 0) {
        g_charge(3);
        g_set_gpr(3, object);
        if (build_801c09a8)
            g_call(BUILD_801C09A8);
        else
            g_call(BUILD_801AE254);
        g_charge(5);
        g_set_gpr(4, fn);
        g_set_gpr(5, record);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(guard, 1);
    }
    g_charge(7);
    g_set_gpr(1, sp);
    G_RETURN(object);
}

// 801ADB58 () -> 803B5CD4, built by 801AE254 and registered with 801ADBB0 and the record
// at 803B5CC8; guard 805D9841. Callers: 11.
void Static803B5CD4_801ADB58(void) {
    static_object(0x805D9841, 0x803B5CD4, 0, 0x801ADBB0, 0x803B5CC8);
}

// 801C08E8 () -> 803B5E94, built by 801C09A8 and registered with 801C0940 and the record
// at 803B5E88; guard 805D98E0. Callers: 801BF43C, 801C0848 (both in this batch) and one
// more.
void Static803B5E94_801C08E8(void) {
    static_object(0x805D98E0, 0x803B5E94, 1, 0x801C0940, 0x803B5E88);
}

// 801AEEC0 (p) -> p: 801AC4F8 (p), then p+0 = 802379E0, the singles at +0x18, +0x1C,
// +0x20, +0x24 = 1.0 (from 805DC058, through f0), p+0x28 = 0, and 801AEFA0 (p+0x2C, 0).
// Leaves f0 = 1.0 (a single: both halves). Frame 0x10, r31 at +0xC (= p). Callers: 2.
// Time: 6, the call, 13, the call, 7.
void Init802379E0_801AEEC0(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    g_call(INIT_801AC4F8);
    g_charge(13);
    g_set_fpr_single(0, 1.0);
    g_set_gpr(0, 0);
    g_write32(p, 0x802379E0);
    g_set_gpr(3, p + 0x2C);
    g_set_gpr(4, 0);
    g_write32(p + 0x18, 0x3F800000);
    g_write32(p + 0x1C, 0x3F800000);
    g_write32(p + 0x20, 0x3F800000);
    g_write32(p + 0x24, 0x3F800000);
    g_write32(p + 0x28, 0);
    g_call(SET_801AEFA0);
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// 801AEFA0 (to, x) -> to: when x is 0, to+0 = 803B58C8; otherwise to+0 = 801992C0 (
// 8019ABA8 (8019ABA8 (to, x)), x + 4), r4 being x at the first call and as the first
// leaves it at the second. Frame 0x10: r31 at +0xC (= x), r30 at +8 (= to). Callers:
// 801AEF08 (in 801AEEC0) and one more. Time: 8 + 4 + 8 when x is 0; 8 + 1, the call, 1,
// the call, 2, the call, 1 + 8.
void SetFromChain_801AEFA0(void) {
    uint32_t to = G_ARG(0), x = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, x);
    save_reg(30, sp - 8);
    g_set_gpr(30, to);
    if (x == 0) {
        g_charge(4);
        g_write32(to, 0x803B58C8);
    } else {
        g_charge(1);
        g_call_from(CALL_8019ABA8, 0x801AEFD0);
        g_charge(1);
        g_call_from(CALL_8019ABA8, 0x801AEFD4);
        g_charge(2);
        g_set_gpr(4, x + 4);
        g_call(CALL_801992C0);
        g_charge(1);
        g_write32(to, g_gpr(3));
    }
    g_charge(8);
    leave_frame10_r31_r30(sp);
    G_RETURN(to);
}

// 801AF00C (to, x): with an 0x18-byte temporary at frame + 8: Nothing_80199078 (it),
// 80198FBC (it, x), 801AF088 (to, it). r3 is left as 801AF088 leaves it. Frame 0x20:
// r31 at +0x1C (= x), r30 at +0x18 (= to). Caller: one. Time: 9, 3, 3, 7.
void ThroughTemporary_801AF00C(void) {
    uint32_t to = G_ARG(0), x = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, x);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, to);
    g_set_gpr(3, frame + 8);
    g_call(NOTHING_80199078);
    g_charge(3);
    g_set_gpr(4, x);
    g_set_gpr(3, frame + 8);
    g_call(CALL_80198FBC);
    g_charge(3);
    g_set_gpr(3, to);
    g_set_gpr(4, frame + 8);
    g_call(CALL_801AF088);
    g_charge(7);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Records that hold a value or the object that holds it

// The three functions below take (record, value). When the record's byte +0 is not 0,
// its word +8 is an object and `call` (object, value) sets the value there (when the
// word is not 0); otherwise its word +0xC is an address and the value is stored there
// (when not 0). Frame 0x10, nothing saved. r3 is left as the path leaves it: the word
// read, or the callee's result. Time: 6 + 3 + 5 when the object is 0; 6 + 3 + 1, the
// call, 1 + 5; 6 + 3 + 5 when the address is 0; 6 + 3 + 1 + 5 (+ 4 more for the flag of
// 801B0DC8) when it is stored.

// 801B0DC8 (record, flag): the stored value is 1 when the flag's low byte is not 0,
// else 0; r3 is then left as that low byte. Callers: 43.
void SetFlagThroughRecord_801B0DC8(void) {
    uint32_t rec = G_ARG(0), flag = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read8(rec) != 0) {
        g_charge(3);
        uint32_t obj = g_read32(rec + 8);
        g_set_gpr(3, obj);
        if (obj != 0) {
            g_charge(1);
            g_call(CALL_8019ED7C);
            g_charge(1);
        }
    } else {
        g_charge(3);
        uint32_t at = g_read32(rec + 0xC);
        g_set_gpr(5, at);
        if (at != 0) {
            g_charge(5);
            uint32_t low = flag & 0xFF;
            g_set_gpr(3, low);
            g_write32(at, low != 0 ? 1 : 0);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801B1BC8 (record, f1): the value is f1, stored as a single (stfs). Callers: 25.
void SetSingleThroughRecord_801B1BC8(void) {
    uint32_t rec = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read8(rec) != 0) {
        g_charge(3);
        uint32_t obj = g_read32(rec + 8);
        g_set_gpr(3, obj);
        if (obj != 0) {
            g_charge(1);
            g_call(CALL_8018EBBC);
            g_charge(1);
        }
    } else {
        g_charge(3);
        uint32_t at = g_read32(rec + 0xC);
        g_set_gpr(3, at);
        if (at != 0) {
            g_charge(1);
            g_write32(at, store_single_bits(g_fpr(1)));
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801B2680 (record, word): the value is the word. Callers: 22.
void SetWordThroughRecord_801B2680(void) {
    uint32_t rec = G_ARG(0), v = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read8(rec) != 0) {
        g_charge(3);
        uint32_t obj = g_read32(rec + 8);
        g_set_gpr(3, obj);
        if (obj != 0) {
            g_charge(1);
            g_call(CALL_8018E7A0);
            g_charge(1);
        }
    } else {
        g_charge(3);
        uint32_t at = g_read32(rec + 0xC);
        g_set_gpr(3, at);
        if (at != 0) {
            g_charge(1);
            g_write32(at, v);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801B2344 (a, b, c, d) -> 1: a+8 = b; unless b's word +0x40 is -1 or b's word +0x14 (a
// count n) is 0, a+4 = 80196878 (n * 0x10), an array of n 0x10-byte entries, and each
// entry i not at address 0 is set: word +0 = 80236E68, then 80236EDC, then 80237D30 (a
// chain of constructors' table addresses, by the look), +4 = d, +0 = 802382FC, +8 = the
// address of entry i of the 0x10-byte records at c + (b's word +0x40), +0xC = (b's word
// +0x20) + c + (that record's word +0xC); the frame's word +0x1C = the frame (an
// exception region's mark, a guess) before +0xC, each time. Frame 0x40, r25-r31 saved
// (stmw) at +0x24, r31 = the frame; during the call r25 = c + b's word +0x40, r26 = a,
// r27 = b, r28 = c, r29 = d, r30 = n. Caller: 801BB008. Time: 24 + 2 + 18 when the word
// is -1; 24 + 4 + 2 + 18 when n is 0; else 24 + 4 + 2, the call, 5 + 2, per entry 7
// (+ 16 when set) + 3 + 2, then 1 + 18.
void InitEntries_801B2344(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3);
    g_charge(24);
    uint32_t sp = enter_frame(0x40);
    uint32_t frame = sp - 0x40;
    for (int n = 25; n <= 31; n++) save_reg(n, frame + 0x24 + 4 * (uint32_t)(n - 25));
    g_set_gpr(27, b);
    g_set_gpr(26, a);
    g_set_gpr(31, frame);
    g_set_gpr(28, c);
    g_set_gpr(29, d);
    g_write32(a + 8, b);
    uint32_t w40 = g_read32(b + 0x40);
    if (w40 + 0x10000u == 0xFFFFu) {
        g_charge(2);
    } else {
        g_charge(4);
        uint32_t count = g_read32(b + 0x14);
        g_set_gpr(30, count);
        uint32_t base = c + w40;
        g_set_gpr(25, base);
        if (count == 0) {
            g_charge(2);
        } else {
            g_charge(2);
            g_set_gpr(3, count << 4);
            g_call(ALLOC_80196878);
            g_charge(5);
            g_write32(a + 4, g_gpr(3));
            uint32_t src = base, off = 0;
            uint32_t i = 0;
            g_charge(2);
            while (i < count) {
                g_charge(7);
                uint32_t arr = g_read32(a + 4);
                uint32_t wc = g_read32(src + 0xC);
                uint32_t e = arr + off;
                uint32_t w20 = g_read32(b + 0x20);
                uint32_t v = w20 + (wc + c);
                if (e != 0) {
                    g_charge(16);
                    g_write32(e, 0x80236E68);
                    g_write32(e, 0x80236EDC);
                    g_write32(e, 0x80237D30);
                    g_write32(e + 4, d);
                    g_write32(e, 0x802382FC);
                    g_write32(e + 8, src);
                    g_write32(frame + 0x1C, frame);
                    g_write32(e + 0xC, v);
                }
                g_charge(3);
                src += 0x10;
                off += 0x10;
                i++;
                g_charge(2);
            }
            g_charge(1);
        }
    }
    g_charge(18);
    for (int n = 25; n <= 31; n++) load_reg(n, frame + 0x24 + 4 * (uint32_t)(n - 25));
    g_set_gpr(1, sp);
    G_RETURN(1);
}

// 801B2624 (p, n) -> p: a destructor by its shape. When p is not 0: p+0 = 802382FC, then
// 80237D30, and when n (a signed halfword) > 0, 801968E4 (p). Frame 0x10, r31 at +0xC
// (= p). No direct caller (through a table, by the look). Time: 6 + 7 when p is 0; 6 +
// 4 + 3 + 2 + 7 when n <= 0; 6 + 4 + 3 + 2 + 2, the call, 7.
void Deinit80237D30_801B2624(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(4 + 3 + 2);
        g_write32(p, 0x802382FC);
        g_write32(p, 0x80237D30);
        if ((int16_t)n > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(CALL_801968E4);
        }
    }
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// ---------------------------------------------------------------------------------
// Calls passed on

// The shape of 801B47E8, 801BF430, 801B49F8 and 801B4D50: one call, in a 0x10-byte
// frame with nothing saved; r3 is left as the callee leaves it. Time: `before`, the
// call, 5.
static void pass_on(uint32_t before, uint32_t target) {
    g_charge(before);
    uint32_t sp = enter_frame(0x10);
    g_call(target);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 801B47E8 (...): 801BB028 with the arguments as they came. No direct caller.
void Call801BB028_801B47E8(void) { pass_on(4, CALL_801BB028); }

// 801BF430 (...): 801C08E8 () -> 803B5E94. No direct caller.
void Static803B5E94_801BF430(void) { pass_on(4, STATIC_801C08E8); }

// 801B49F8 (_, p): 801967E0 (p). Callers: 3.
void FreeSecond_801B49F8(void) {
    g_set_gpr(3, G_ARG(1));
    pass_on(5, FREE_801967E0);
}

// 801B4D50 (_, p): 801967E0 (p). Callers: 3.
void FreeSecond_801B4D50(void) {
    g_set_gpr(3, G_ARG(1));
    pass_on(5, FREE_801967E0);
}

// 801B51E8 (to, x) -> to: to+0 = 801992C0 (8019ABA8 (to, x), x). Frame 0x10: r31 at
// +0xC (= x), r30 at +8 (= to). Callers: 3. Time: 8, 2, 9.
void SetFromChain_801B51E8(void) {
    uint32_t to = G_ARG(0), x = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, x);
    save_reg(30, sp - 8);
    g_set_gpr(30, to);
    g_call(CALL_8019ABA8);
    g_charge(2);
    g_set_gpr(4, x);
    g_call(CALL_801992C0);
    g_charge(9);
    g_write32(to, g_gpr(3));
    leave_frame10_r31_r30(sp);
    G_RETURN(to);
}

// 801B56CC (p): a temporary at frame + 8, 0x10 bytes or more (byte +0 = 0, word +4 = p,
// word +0xC = 0, written in that order: frame + 8, + 0xC, + 0x14); when 801B2EB4 (it) gives a
// low byte not 0, 801B2DD0 (it, p's word +0x38). r3 is left as the last callee leaves
// it. Frame 0x30, r31 at +0x2C (= p). No direct caller. Time: 11, the call, 2 (+ 3, the
// call), 6.
void TestThenCall_801B56CC(void) {
    uint32_t p = G_ARG(0);
    g_charge(11);
    uint32_t sp = enter_frame(0x30);
    uint32_t frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, p);
    g_set_gpr(3, frame + 8);
    g_write8(frame + 8, 0);
    g_write32(frame + 0xC, p);
    g_write32(frame + 0x14, 0);
    g_call(CALL_801B2EB4);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(3);
        g_set_gpr(4, g_read32(p + 0x38));
        g_set_gpr(3, frame + 8);
        g_call(CALL_801B2DD0);
    }
    g_charge(6);
    load_reg(31, frame + 0x2C);
    g_set_gpr(1, sp);
}

// 801B6298 (p): when p's word +0x18 (x) is not 0: 801BBA10 (801BBB08 (), x) (r3 = p at
// the first call, as it came) and p+0x18 = 0; then the words +0x10, +0xC, +0x30, +0x2C,
// +0x28, +0x24, +0x20, +0x1C, +0x18 = 0, in that order. r3 is left as p, or as 801BBA10
// leaves it. Frame 0x10: r31 at +0xC (= x), r30 at +8 (= p). Callers: 15. Time: 9 + 17
// when x is 0; 9 + 1, the call, 2, the call, 2 + 17.
void ReleaseAndClear_801B6298(void) {
    uint32_t p = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame10_r31_r30();
    g_set_gpr(30, p);
    uint32_t x = g_read32(p + 0x18);
    g_set_gpr(31, x);
    if (x != 0) {
        g_charge(1);
        g_call(COUNTER_801BBB08);
        g_charge(2);
        g_set_gpr(4, x);
        g_call(RELEASE_801BBA10);
        g_charge(2);
        g_write32(p + 0x18, 0);
    }
    g_charge(17);
    g_write32(p + 0x10, 0);
    g_write32(p + 0xC, 0);
    g_write32(p + 0x30, 0);
    g_write32(p + 0x2C, 0);
    g_write32(p + 0x28, 0);
    g_write32(p + 0x24, 0);
    g_write32(p + 0x20, 0);
    g_write32(p + 0x1C, 0);
    g_write32(p + 0x18, 0);
    leave_frame10_r31_r30(sp);
}

// 801B7440 (p) -> p: p's byte +0x68 = 0, +0x70 = the byte at 805D9868 (also written to
// the frame's byte +8), +0x71 = the frame's byte +0xC as it is (a byte the function
// never sets: what an earlier frame left there); then an empty tree with a 0x18-byte
// header node from 80196798 at p+0x64 (as 801AD048 builds one, p+0x6C = 0), and
// InitRecord64 (p, the node). Frame 0x20, r31 at +0x1C (= p). Callers: 2. Time: 14, 13,
// 7.
void InitTreeRecord_801B7440(void) {
    uint32_t p = G_ARG(0);
    g_charge(14);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    uint8_t left = g_read8(frame + 0xC);
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    uint8_t b = g_read8(0x805D9868);
    g_write8(p + 0x68, 0);
    g_set_gpr(3, 0x18);
    g_write8(p + 0x70, b);
    g_write8(frame + 8, b);
    g_write8(p + 0x71, left);
    g_set_gpr(4, b);
    g_call(ALLOC_80196798);
    g_charge(13);
    uint32_t node = g_gpr(3);
    g_write32(node + 4, TREE_END);
    g_write32(node + 0xC, 0);
    g_write32(p + 0x64, node);
    g_write32(p + 0x6C, 0);
    uint32_t x = g_read32(p + 0x64);
    g_write32(x, x);
    uint32_t y = g_read32(p + 0x64);
    g_write32(y + 8, y);
    g_set_gpr(3, p);
    g_set_gpr(4, y);
    g_call(INIT_RECORD64_801B73C8);
    g_charge(7);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
    G_RETURN(p);
}

// ---------------------------------------------------------------------------------
// A counter under a lock (the object at 803B5E34, built by 801BBB08)

// 801BBA10 (counter): under its lock (LockMutexIfSet / UnlockMutexIfSet (counter)), the
// word +0x10 is decreased, and when it reaches 0 (read again) the word +0xC = the word
// +8. r3 is left as UnlockMutexIfSet leaves it. Frame 0x10, r31 at +0xC (= counter).
// Callers: 7 (801B62C4 in 801B6298 among them). Time: 6, the call, 6 (+ 2), 2, the
// call, 6.
void Release_801BBA10(void) {
    uint32_t c = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, c);
    g_call(LOCK_801DC32C);
    g_charge(6);
    g_write32(c + 0x10, g_read32(c + 0x10) - 1);
    if (g_read32(c + 0x10) == 0) {
        g_charge(2);
        g_write32(c + 0xC, g_read32(c + 8));
    }
    g_charge(2);
    g_set_gpr(3, c);
    g_call(UNLOCK_801DC300);
    g_charge(6);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
}

// 801BBA64 (counter, n) -> the word +0xC before: under the lock, the word +0xC grows by
// n and +0x10 by 1; the largest +0x10 seen is kept at 805D98C4, the largest (+0xC - +8)
// at 805D98C8 and the largest n at 805D98CC (all compared unsigned). r4 = the word +8 at
// the unlock, as the original leaves it. Frame 0x20: r31 at +0x1C (= the old +0xC
// during the unlock), r30 at +0x18 (= n), r29 at +0x14 (= counter). Callers: 5. Time:
// 9, the call, 10 (+ 1), 6 (+ 1), 3 (+ 1), 2, the call, 9.
void Acquire_801BBA64(void) {
    enum { MAX_COUNT = 0x805D98C4, MAX_SPAN = 0x805D98C8, MAX_SIZE = 0x805D98CC };
    uint32_t c = G_ARG(0), n = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x20);
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    g_set_gpr(30, n);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, c);
    g_call(LOCK_801DC32C);
    g_charge(10);
    uint32_t old = g_read32(c + 0xC);
    g_set_gpr(31, old);
    g_write32(c + 0xC, old + n);
    g_write32(c + 0x10, g_read32(c + 0x10) + 1);
    uint32_t most = g_read32(MAX_COUNT);
    uint32_t count = g_read32(c + 0x10);
    if (most < count) {
        g_charge(1);
        g_write32(MAX_COUNT, count);
    }
    g_charge(6);
    uint32_t w8 = g_read32(c + 8);
    uint32_t wc = g_read32(c + 0xC);
    uint32_t span_most = g_read32(MAX_SPAN);
    uint32_t span = wc - w8;
    if (span > span_most) {
        g_charge(1);
        g_write32(MAX_SPAN, span);
    }
    g_charge(3);
    if (g_read32(MAX_SIZE) < n) {
        g_charge(1);
        g_write32(MAX_SIZE, n);
    }
    g_charge(2);
    g_set_gpr(4, w8);
    g_set_gpr(3, c);
    g_call(UNLOCK_801DC300);
    g_charge(9);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    g_set_gpr(1, sp);
    G_RETURN(old);
}

// 801BBB08 () -> 803B5E34, built on the first call (guard byte 805D98C0, signed):
// StoreFreeWord (it), its words +4, +8, +0xC, +0x10 = 0 and +4 = 5000, then 80196878
// (5000) (r4 = 0) whose result goes to +8 and +0xC, and 8001DF18 (it, 801BBB9C, the
// record at 803B5E28); the guard = 1. Frame 0x10, r31 at +0xC (= the object while it is
// built). Callers: 13. Time: 7 + 8 when built already; 7 + 4, the call, 9, the call, 8,
// the call, 2 + 8 the first time.
void Counter803B5E34_801BBB08(void) {
    enum { GUARD = 0x805D98C0, OBJECT = 0x803B5E34 };
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(4);
        g_set_gpr(3, OBJECT);
        g_set_gpr(31, OBJECT);
        g_call(STORE_FREE_WORD_801DC3B4);
        g_charge(9);
        g_set_gpr(4, 0);
        g_write32(OBJECT + 4, 0);
        g_write32(OBJECT + 8, 0);
        g_write32(OBJECT + 0xC, 0);
        g_write32(OBJECT + 0x10, 0);
        g_write32(OBJECT + 4, 0x1388);
        g_set_gpr(3, 0x1388);
        g_call(ALLOC_80196878);
        g_charge(8);
        uint32_t block = g_gpr(3);
        g_set_gpr(4, 0x801BBB9C);
        g_set_gpr(5, 0x803B5E28);
        g_write32(OBJECT + 8, block);
        g_write32(OBJECT + 0xC, block);
        g_set_gpr(3, OBJECT);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    g_charge(8);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(OBJECT);
}

// ---------------------------------------------------------------------------------
// Destructors with a "delete" flag

// 801BDBB0 (p, n) -> p: when p is not 0: 801BD024 (p+4, -1) unless p+4 is 0, then when
// n (a signed halfword) > 0, 80010508 (p). Frame 0x10: r31 at +0xC (= n), r30 at +8
// (= p). Caller: one. Time: 8 + 8 when p is 0; 8 + 2 (+ 3, the call) + 2 (+ 2, the
// call) + 8.
void Deinit_801BDBB0(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame10_r31_r30();
    g_set_gpr(31, n);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(2);
        if (p + 4 != 0) {
            g_charge(3);
            g_set_gpr(3, p + 4);
            g_set_gpr(4, 0xFFFFFFFFu);
            g_call(CALL_801BD024);
        }
        g_charge(2);
        if ((int16_t)n > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(FREE_80010508);
        }
    }
    g_charge(8);
    leave_frame10_r31_r30(sp);
    G_RETURN(p);
}

// The shape of 801C74D8 and 801C7A00: (p, n) -> p: when p is not 0: when p's word at
// `at` is not the word at 805D83A8, 801967E0 (that word) (unless p + at is 0, for at =
// 4); then when n (a signed halfword) > 0, 80010508 (p). Frame 0x10: r31 at +0xC (= n),
// r30 at +8 (= p). Time: 8 + 8 when p is 0; 8 + first, then 4 (+ 1, the call), then 2
// (+ 2, the call), 8; `first` is the block of the second null test (1 for at = 0, which
// tests p again; 2 for at = 4, which tests p + 4).
static void deinit_free_word(uint32_t at, uint32_t first) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame10_r31_r30();
    g_set_gpr(31, n);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(first);
        if (p + at != 0) {
            g_charge(4);
            uint32_t w = g_read32(p + at);
            g_set_gpr(3, w);
            if (w != g_read32(WORD_805D83A8)) {
                g_charge(1);
                g_call(FREE_801967E0);
            }
        }
        g_charge(2);
        if ((int16_t)n > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(FREE_80010508);
        }
    }
    g_charge(8);
    leave_frame10_r31_r30(sp);
    G_RETURN(p);
}

// 801C74D8 (p, n) -> p: frees p's word +0 (as above). Callers: 4.
void DeinitFreeWord0_801C74D8(void) { deinit_free_word(0, 1); }

// 801C7A00 (p, n) -> p: frees p's word +4 (as above). Callers: 4.
void DeinitFreeWord4_801C7A00(void) { deinit_free_word(4, 2); }

// ---------------------------------------------------------------------------------
// Others

// 801C082C (p, q) -> p: InitWord80237970 (p, q, 801C08E8 ()), then p+0 = 802383CC and
// the fields: singles +0xC = 0.5, +0x10 = 1.0, +0x14 = 0.0, +0x18 = 0.5, words +0x1C,
// +0x20 = 0, halfwords +0x30 = 1, +0x40 = 1, +0x42 = 0x101, singles +0x24 = 0.0, +0x34 =
// 1.0, +0x28 = 0.0, +0x38 = 1.0, +0x2C = 0.0, +0x3C = 1.0, and again +0xC = 0.5, +0x10 =
// 1.0, +0x14 = 0.0, +0x18 = 1.0 (in that order; 0x3F000000, 0x3F800000 and 0 from
// 805DC158, 805DC150 and 805DC154). Leaves f2 = 0.5, f1 = 1.0, f0 = 0.0 (singles: both
// halves). Frame 0x10: r31 at +0xC (= q), r30 at +8 (= p). Callers: 2. Time: 8, 4, 36.
void Init802383CC_801C082C(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, q);
    save_reg(30, sp - 8);
    g_set_gpr(30, p);
    g_call(STATIC_801C08E8);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, p);
    g_set_gpr(4, q);
    g_call(INIT_WORD_801AC72C);
    g_charge(36);
    g_set_fpr_single(2, 0.5);
    g_set_fpr_single(1, 1.0);
    g_set_fpr_single(0, 0.0);
    g_write32(p, 0x802383CC);
    g_write32(p + 0xC, 0x3F000000);
    g_write32(p + 0x10, 0x3F800000);
    g_write32(p + 0x14, 0);
    g_write32(p + 0x18, 0x3F000000);
    g_write32(p + 0x1C, 0);
    g_write32(p + 0x20, 0);
    g_write16(p + 0x30, 1);
    g_write16(p + 0x40, 1);
    g_write16(p + 0x42, 0x101);
    g_write32(p + 0x24, 0);
    g_write32(p + 0x34, 0x3F800000);
    g_write32(p + 0x28, 0);
    g_write32(p + 0x38, 0x3F800000);
    g_write32(p + 0x2C, 0);
    g_write32(p + 0x3C, 0x3F800000);
    g_write32(p + 0xC, 0x3F000000);
    g_write32(p + 0x10, 0x3F800000);
    g_write32(p + 0x14, 0);
    g_write32(p + 0x18, 0x3F800000);
    g_set_gpr(5, 0);
    g_set_gpr(4, 1);
    leave_frame10_r31_r30(sp);
    G_RETURN(p);
}

// 801C0B48 (p): 801BE120 (p), then 801C1060 (p+0x40, p+0x20). r3 is left as 801C1060
// leaves it. Frame 0x10, r31 at +0xC (= p). No direct caller. Time: 6, 3, 6.
void TwoCalls_801C0B48(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    g_call(CALL_801BE120);
    g_charge(3);
    g_set_gpr(3, p + 0x40);
    g_set_gpr(4, p + 0x20);
    g_call(CALL_801C1060);
    g_charge(6);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
}

// 801C0E6C () -> an object: 80196878 (0x4C); when not 0, 801BF654 (it), then its +0 =
// 802384F4, +0x44 = 0, +0x48 = 0. Frame 0x10, r31 at +0xC (= the object during the
// second call). No direct caller. Time: 6, the call, 2 (+ 1, the call, 6), 7.
void New802384F4_801C0E6C(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, 0x4C);
    save_reg(31, sp - 4);
    g_call(ALLOC_80196878);
    g_charge(2);
    uint32_t q = g_gpr(3);
    g_set_gpr(31, q);
    if (q != 0) {
        g_charge(1);
        g_call(CALL_801BF654);
        g_charge(6);
        g_set_gpr(3, 0x802384F4);
        g_write32(q, 0x802384F4);
        g_write32(q + 0x44, 0);
        g_write32(q + 0x48, 0);
    }
    g_charge(7);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
    G_RETURN(q);
}
