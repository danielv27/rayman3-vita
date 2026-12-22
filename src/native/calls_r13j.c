// Round 13 batch j: functions of 80189964-8018C2B8 that call other game functions. Most
// of them work on the game's small containers (doubly linked lists with a sentinel node,
// trees whose end node is 80238FC8) and on their nodes: they allocate a node through
// 80196798 (r3 = a size; that it allocates is a guess from the sizes passed, 0xC, 0x18,
// 0x1C), free one through 801967E0 (native, Call8006D374OnLocalCopy_801967E0) or
// 80010508, construct, insert and erase. What the containers hold is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2. Callers named are every
// direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds the original's stack frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, the registers
// the original saves in their slots, r1 at the frame during the calls, the callee-saved
// registers holding during each call what the original has in them, the frame words the
// original writes itself (a byte or a word copied into a temporary whose address goes
// to a callee) at its addresses; r1 and the saved registers are put back on return.
// Registers the original does not set before a call are left as they are. Several
// callees can make the thread sleep or switch to another (tools/g_call_check.py).
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    DELETE_80010508 = 0x80010508,        // (p): frees p, by the callers' shape (not read)
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    STORE_FIELD0C_80187690 = 0x80187690,  // StoreField0C_80187690 (native)
    SET_BYTE4_80187698 = 0x80187698,     // SetByte4_80187698 (native)
    CALL_80188CCC = 0x80188CCC,
    STORE_WORD_80189454 = 0x80189454,    // StoreWord_80189454 (native)
    READ_WORD_80189484 = 0x80189484,     // ReadWord_80189484 (native)
    READ_WORD_PLUS8_801895E0 = 0x801895E0,  // native
    READ_VIA_80189484_80189604 = 0x80189604,  // native
    CALL_80189900 = 0x80189900,
    CALL_8018A4B4 = 0x8018A4B4,
    CONSTRUCT_COPY_8018A960 = 0x8018A960,  // ConstructCopyInPlace_8018A960 (native)
    NOTHING_8018AA00 = 0x8018AA00,       // Nothing_8018AA00 (native)
    INIT_RECORD_8018AA74 = 0x8018AA74,   // InitRecordWithZero_8018AA74 (native)
    CLEAR_WORDS_8018AEFC = 0x8018AEFC,   // ClearWords0And38_8018AEFC (native)
    CALL_8018AF88 = 0x8018AF88,
    CALL_8018AFA8 = 0x8018AFA8,
    COPY_8018B0C4 = 0x8018B0C4,          // CopyViaStoreAndByte_8018B0C4 (native)
    COPY_8018B108 = 0x8018B108,          // CopyViaStoreAndByte4_8018B108 (native)
    STORE_SELF_8018B354 = 0x8018B354,    // StoreWordReturnSelf_8018B354 (native)
    READ_WORD_8018B3F8 = 0x8018B3F8,     // ReadWord_8018B3F8 (native)
    STORE_WORD4_8018B400 = 0x8018B400,   // StoreWord4ReturnSelf_8018B400 (native)
    COPY_SELF_8018B580 = 0x8018B580,     // CopyWordReturnSelf_8018B580 (native)
    WORDS_DIFFER_8018B5BC = 0x8018B5BC,  // WordsDiffer_8018B5BC (native)
    POST_STEP_8018B6B0 = 0x8018B6B0,     // PostStep_8018B6B0 (native)
    CALL_8018BC84 = 0x8018BC84,
    STORE_WORD_8018BD24 = 0x8018BD24,    // native
    READ_WORD_8018BD54 = 0x8018BD54,     // native
    READ_WORD_PLUS8_8018BEB0 = 0x8018BEB0,  // native
    READ_VIA_8018BD54_8018BED4 = 0x8018BED4,  // native
    RETURN_SECOND_8018BF7C = 0x8018BF7C,  // native
    COPY_SELF_8018BFC8 = 0x8018BFC8,     // native
    READ_WORD_8018C094 = 0x8018C094,     // native
    COPY_STEP_8018C09C = 0x8018C09C,     // CopyWordThenStep_8018C09C (native)
    CALL_8018C2B8 = 0x8018C2B8,
    CALL_8018C9A0 = 0x8018C9A0,
    CALL_8018C9E8 = 0x8018C9E8,
    ALLOCATE_80196798 = 0x80196798,      // (size) -> p, by the sizes passed (a guess)
    FREE_801967E0 = 0x801967E0,          // Call8006D374OnLocalCopy_801967E0 (native)
    CALL_80196878 = 0x80196878,
    CALL_801968E4 = 0x801968E4,
    CALL_801DB7E4 = 0x801DB7E4,

    // Functions of this batch that others here call.
    SETUP_801899E8 = 0x801899E8,
    FREE_VIA_8018A918 = 0x8018A918,
    DESTROY_80189EBC = 0x80189EBC,
    DESTROY_80189E98 = 0x80189E98,
    ALLOCATE_VIA_8018A8F4 = 0x8018A8F4,
    ALLOCATE_VIA_8018A93C = 0x8018A93C,
    ALLOCATE_VIA_8018A9B8 = 0x8018A9B8,
    FREE_VIA_8018A9DC = 0x8018A9DC,
    INIT_8018AA3C = 0x8018AA3C,
    BUILD_8018AC88 = 0x8018AC88,         // not native: its one call sleeps (not comparable)
    DESTROY_8018AF20 = 0x8018AF20,
    DESTROY_8018B064 = 0x8018B064,
    INSERT_8018B2B4 = 0x8018B2B4,
    NEW_NODE_8018B38C = 0x8018B38C,
    FREE_NODE_8018B4C4 = 0x8018B4C4,
    ERASE_8018B600 = 0x8018B600,
    FREE_NODE_8018BD2C = 0x8018BD2C,
    RESET_8018C234 = 0x8018C234,

    TREE_END = 0x80238FC8,               // the end node of the trees (as in calls_r11k.c)
};

// ---------------------------------------------------------------------------------
// Frames (as in calls_r11k.c)

typedef struct {
    uint32_t sp;        // the caller's r1
    uint32_t frame;     // sp - size
    int first;          // first saved register (r14-r31), 32 when none
    uint32_t saved[18]; // their values on entry
} Frame;

// stwu r1, -size(r1); the return address at sp + 4; registers first..31 saved at
// frame + at, upwards (as a run of stw leaves them); r1 = the frame.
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
// One-call wrappers: a 0x10-byte frame with no saved register, one call, 5 + 5 (or
// 4 + 5, 6 + 5) instructions. r3 is left as the callee leaves it (INT).

// 8018A8AC (_, size) -> 80196798 (size). Caller: 80188DD8 (in 80188DB4).
void AllocateSecond_8018A8AC(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(ALLOCATE_80196798);
    close_frame(&f);
    g_charge(5);
}

// 8018A8D0 (_, p) -> 801967E0 (p). Caller: 80189470 (in 8018945C).
void FreeSecond_8018A8D0(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(FREE_801967E0);
    close_frame(&f);
    g_charge(5);
}

// 8018A8F4 (_, size) -> 80196798 (size). Caller: 80189A0C (in 801899E8).
void AllocateSecond_8018A8F4(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(ALLOCATE_80196798);
    close_frame(&f);
    g_charge(5);
}

// 8018A918 (_, p) -> 801967E0 (p). Caller: 80189C38 (in 80189C24).
void FreeSecond_8018A918(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(FREE_801967E0);
    close_frame(&f);
    g_charge(5);
}

// 8018A93C (_, size) -> 80196798 (size). Caller: 8018A248 (in 8018A224).
void AllocateSecond_8018A93C(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(ALLOCATE_80196798);
    close_frame(&f);
    g_charge(5);
}

// 8018A9B8 (_, size) -> 80196798 (size). Caller: 8018B3AC (in 8018B38C).
void AllocateSecond_8018A9B8(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(ALLOCATE_80196798);
    close_frame(&f);
    g_charge(5);
}

// 8018A9DC (_, p) -> 801967E0 (p). Caller: 8018B4D4 (in 8018B4C4).
void FreeSecond_8018A9DC(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(FREE_801967E0);
    close_frame(&f);
    g_charge(5);
}

// 80189C24 (p, q) -> 8018A918 (p + 0xC, q, 1). Callers: 80189BD8, 80189E44, 80189FD0.
void FreeVia8018A918_80189C24(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(5, 1);
    g_set_gpr(3, G_ARG(0) + 0xC);
    g_call(FREE_VIA_8018A918);
    close_frame(&f);
    g_charge(5);
}

// 8018BD2C (p, q) -> 8018C9A0 (p + 0xC, q, 1). Callers: 8018BCE0, 8018BF4C, 8018C064.
void FreeVia8018C9A0_8018BD2C(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(5, 1);
    g_set_gpr(3, G_ARG(0) + 0xC);
    g_call(CALL_8018C9A0);
    close_frame(&f);
    g_charge(5);
}

// 8018B4C4 (p, q) -> 8018A9DC (p, q, 1). Callers: 8018B488 (in 8018B424), 8018B674
// (in 8018B600).
void FreeNode_8018B4C4(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(5, 1);
    g_call(FREE_VIA_8018A9DC);
    close_frame(&f);
    g_charge(5);
}

// 80189E74 (_, p) -> 80189E98 (p). Callers: 80189E38 (in 80189DEC), 80189FC4 (in
// 80189F68).
void DestroySecond_80189E74(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(DESTROY_80189E98);
    close_frame(&f);
    g_charge(5);
}

// 80189E98 (p) -> 80189EBC (p, -1). Caller: 80189E84 (in 80189E74).
void Destroy_80189E98(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(4, 0xFFFFFFFFu);
    g_call(DESTROY_80189EBC);
    close_frame(&f);
    g_charge(5);
}

// 8018B010 (...) -> 801968E4 with the arguments as they come. Callers: 8018AFF0 (in
// 8018AFA8), 801CBB54 (in 801CBB0C). Time: 4, 5.
void Call801968E4_8018B010(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(CALL_801968E4);
    close_frame(&f);
    g_charge(5);
}

// 8018B174 (...) -> 80196878 with the arguments as they come. Caller: 801882D4 (in
// 8018823C). Time: 4, 5.
void Call80196878_8018B174(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(CALL_80196878);
    close_frame(&f);
    g_charge(5);
}

// ---------------------------------------------------------------------------------
// Construct with a zero third argument and return the object

// 8018AA04 (p, a, b) -> p: 80188CCC (p, a, 0, b). r31 = p during the call (saved at
// frame + 0xC). Caller: 80187FC4 (in 80187FA0). Time: 8, 7.
void Init80188CCC_8018AA04(void) {
    uint32_t p = G_ARG(0), b = G_ARG(2);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(6, b);
    g_set_gpr(5, 0);
    g_set_gpr(31, p);
    g_call(CALL_80188CCC);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// 8018AA3C (p, a, b) -> p: 80189900 (p, a, 0, b). Caller: 8018AE28 (in 8018ADD0).
// Time: 8, 7.
void Init80189900_8018AA3C(void) {
    uint32_t p = G_ARG(0), b = G_ARG(2);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(6, b);
    g_set_gpr(5, 0);
    g_set_gpr(31, p);
    g_call(CALL_80189900);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// ---------------------------------------------------------------------------------
// Containers set up empty: a header at p (its byte +4 set by 80187698), bytes +0xC and
// +0xD copied from two arguments, then a sentinel node allocated and linked to itself.

// 8018C1D0 (p, a, b, c) -> p: 80187698 (p, b) (r5 = b, r6 = c as they come), the byte
// at c to p + 0xC, the byte at a to p + 0xD, then 8018C234 (p). Frame 0x20, r29-r31
// at +0x14 (= p, a, c during the calls). 8018A13C is the same with 8018A1A0 last; it
// is not written (its one call, at start-up, sleeps: not comparable). Caller: 8018CA04 (in
// 8018C9E8). Time: 11, 6, 9.
void InitContainer_8018C1D0(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, c);
    g_set_gpr(30, a);
    g_set_gpr(4, b);
    g_set_gpr(29, p);
    g_call(SET_BYTE4_80187698);
    g_charge(6);
    g_write8(p + 0xC, g_read8(c));
    g_write8(p + 0xD, g_read8(a));
    g_set_gpr(3, p);
    g_call(RESET_8018C234);
    close_frame(&f);
    g_charge(9);
    G_RETURN(p);
}

// 801899E8 (p, a, b) -> node: node = 8018A8F4 (p + 0xC, 0x1C) (allocated, by the
// look), a to node + 4, then 80187690 (node, b). Frame 0x10, r30-r31 at +8 (r30 = a;
// r31 = b, then node). Caller: 80189988 (in 80189964). Time: 10, 4, 8.
void NewNode1C_801899E8(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(3, p + 0xC);
    g_set_gpr(31, b);
    g_set_gpr(30, a);
    g_set_gpr(4, 0x1C);
    g_call(ALLOCATE_VIA_8018A8F4);
    g_charge(4);
    uint32_t node = g_gpr(3);
    g_write32(node + 4, a);
    g_set_gpr(4, b);
    g_set_gpr(31, node);
    g_call(STORE_FIELD0C_80187690);
    close_frame(&f);
    g_charge(8);
    G_RETURN(node);
}

// 8018A224 (p, a, b) -> node: as 801899E8 with 8018A93C and a size of 0x18. Callers:
// 8018A1C4 (in 8018A1A0), 80193E8C (in 80193E5C). Time: 10, 4, 8.
void NewNode18_8018A224(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(3, p + 0xC);
    g_set_gpr(31, b);
    g_set_gpr(30, a);
    g_set_gpr(4, 0x18);
    g_call(ALLOCATE_VIA_8018A93C);
    g_charge(4);
    uint32_t node = g_gpr(3);
    g_write32(node + 4, a);
    g_set_gpr(4, b);
    g_set_gpr(31, node);
    g_call(STORE_FIELD0C_80187690);
    close_frame(&f);
    g_charge(8);
    G_RETURN(node);
}

// 80189964 (p): the root node 801899E8 (p, 80238FC8, 0) stored by 80189454 (p, it),
// the word at p + 8 cleared, then twice: x = 80189484 (p) and x stored at the address
// 80189604 (p), then at the address 801895E0 (p) (the root's links to itself, by the
// look). Frame 0x10, r30-r31 at +8 (r30 = p; r31 = each x after its read). r3 is left
// as 801895E0 leaves it. Caller: 80189940 (in 80189900). Time: 10, 3, 4, 3, 3, 3, 8.
void ResetTree_80189964(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(4, TREE_END);
    g_set_gpr(5, 0);
    g_set_gpr(30, p);
    g_call(SETUP_801899E8);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(STORE_WORD_80189454);
    g_charge(4);
    g_set_gpr(3, p);
    g_write32(p + 8, 0);
    g_call_from(READ_WORD_80189484, 0x801899A4);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call(READ_VIA_80189484_80189604);
    g_charge(3);
    g_write32(g_gpr(3), g_gpr(31));
    g_set_gpr(3, p);
    g_call_from(READ_WORD_80189484, 0x801899BC);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call(READ_WORD_PLUS8_801895E0);
    g_write32(g_gpr(3), g_gpr(31));
    close_frame(&f);
    g_charge(8);
}

// 8018C234 (p): as 80189964 with 8018C2B8, 8018BD24, 8018BD54 (twice), 8018BED4 and
// 8018BEB0. Caller: 8018C210 (in 8018C1D0). Time: 10, 3, 4, 3, 3, 3, 8.
void ResetTree_8018C234(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(4, TREE_END);
    g_set_gpr(5, 0);
    g_set_gpr(30, p);
    g_call(CALL_8018C2B8);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(STORE_WORD_8018BD24);
    g_charge(4);
    g_set_gpr(3, p);
    g_write32(p + 8, 0);
    g_call_from(READ_WORD_8018BD54, 0x8018C274);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call(READ_VIA_8018BD54_8018BED4);
    g_charge(3);
    g_write32(g_gpr(3), g_gpr(31));
    g_set_gpr(3, p);
    g_call_from(READ_WORD_8018BD54, 0x8018C28C);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call(READ_WORD_PLUS8_8018BEB0);
    g_write32(g_gpr(3), g_gpr(31));
    close_frame(&f);
    g_charge(8);
}

// ---------------------------------------------------------------------------------
// Destructors: (p, flags) -> p. Nothing when p is 0; otherwise the contents are
// released, and p itself freed with 80010508 when the low half of flags, signed, is
// above 0. Frame 0x10, r30-r31 at +8 (r30 = p, r31 = flags during the calls).

// 80189EBC (p, flags) -> p: 8018B064 (p, -1), then the free. Callers: 80189EA8 (in
// 80189E98), 80193578 (in 80193508). Time: 8, then 2 + call + 2, then 2 + call when
// freed, then 8 (8 + 8 for p = 0).
void Destroy_80189EBC(void) {
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, flags);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(2);
        g_set_gpr(4, 0xFFFFFFFFu);
        g_call(DESTROY_8018B064);
        g_charge(2);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(DELETE_80010508);
        }
    }
    close_frame(&f);
    g_charge(8);
    G_RETURN(p);
}

// 8018B8CC (p, flags) -> p: as 80189EBC with 8018BC84 (p, -1). Caller: 8018B9B4 (in
// 8018B920). Time as 80189EBC.
void Destroy_8018B8CC(void) {
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, flags);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(2);
        g_set_gpr(4, 0xFFFFFFFFu);
        g_call(CALL_8018BC84);
        g_charge(2);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(DELETE_80010508);
        }
    }
    close_frame(&f);
    g_charge(8);
    G_RETURN(p);
}

// 8018B064 (p, flags) -> p: the word at p is freed with 801967E0 (that word, flags)
// unless it is the word at 805D83A8 (compared unsigned for equality; a shared empty
// value, by the look); then p itself as above. Callers: 14 (80189EE0 and 13 in
// 80191BAC-801C90D8). Time: 8, then 4, 1 + call when freed, 2, 2 + call, 8.
void Destroy_8018B064(void) {
    enum { SHARED_805D83A8 = 0x805D83A8 };
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, flags);
    g_set_gpr(30, p);
    if (p != 0) {
        uint32_t word = g_read32(p);
        uint32_t shared = g_read32(SHARED_805D83A8);
        g_set_gpr(3, word);
        g_charge(4);
        if (word != shared) {
            g_charge(1);
            g_call(FREE_801967E0);
        }
        g_charge(2);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(DELETE_80010508);
        }
    }
    close_frame(&f);
    g_charge(8);
    G_RETURN(p);
}

// 8018AF20 (p, flags) -> p: when the word at p is not 0, 8018AFA8 (that word, 1); the
// word at p cleared; 8018AF88 (p) when the low half of flags, signed, is above 0 (no
// free here). Callers: 80188E84 (in 80188E08), 8018AE10 (in 8018ADD0). Time: 8, then
// 3, 2 + call when the word is set, 4, 2 + call, 8 (8 + 8 for p = 0).
// NOT LISTED in natives.def: its one compared call (in the start-up chain at frame 0)
// takes the path with neither call, writes a 0 over a 0 and returns an argument its
// caller drops (round 13; the other paths read against the original).
void Destroy_8018AF20(void) {
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, flags);
    g_set_gpr(30, p);
    if (p != 0) {
        uint32_t word = g_read32(p);
        g_set_gpr(3, word);
        g_charge(3);
        if (word != 0) {
            g_charge(2);
            g_set_gpr(4, 1);
            g_call(CALL_8018AFA8);
        }
        g_charge(4);
        g_set_gpr(3, 0);
        g_write32(p, 0);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(CALL_8018AF88);
        }
    }
    close_frame(&f);
    g_charge(8);
    G_RETURN(p);
}

// ---------------------------------------------------------------------------------
// Static objects and their set-up

// 8018AC30 () -> 805D6CB0: a static object, built on the first call (the byte at
// 805D9649, tested signed against 0, is the guard): 8018AC88 (805D6CB0), then
// registered with 8001DF18 (r3 as 8018AC88 leaves it, 80193434, 803B44F0) and the
// guard set to 1. Frame 0x10 on every path. Callers: 80188088 (in 80188044), 801966D4
// (in 801966C8). Time: 6 + 7 when built already; 6, 3, the call, 5, the call, 2 + 7
// the first time.
// NOT LISTED in natives.def: its compared call takes the "already built" exit (the
// frame and a constant result); the building call, once at frame 0, sleeps under
// 8018AC88 and is not compared (round 13; the build path read against the original).
void StaticObject805D6CB0_8018AC30(void) {
    enum { GUARD = 0x805D9649, OBJECT = 0x805D6CB0 };
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(3);
        g_set_gpr(3, OBJECT);
        g_call(BUILD_8018AC88);
        g_charge(5);
        g_set_gpr(4, 0x80193434);
        g_set_gpr(5, 0x803B44F0);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    close_frame(&f);
    g_charge(7);
    G_RETURN(OBJECT);
}

// 8018ADD0 (p) -> p: 80238940 to the word at p (a table's address; a vtable, a
// guess), 8018AEFC (frame + 0x14) clears a temporary, 8018AA74 (p + 4, frame + 0x10,
// frame + 0x14), 8018AF20 (frame + 0x14, -1), then the byte at 805D9648 to frame + 8
// and 8018AA3C (p + 0x50, frame + 0xC, frame + 8). r4 is 80240000 (the `lis` half of
// 80238940) at the first call, as the original leaves it. Frame 0x60, r31 at +0x5C
// (= p). Caller: 8018ACB4 (in 8018AC88). Time: 10, 4, 3, 6, 7.
void Init_8018ADD0(void) {
    enum { BYTE_805D9648 = 0x805D9648 };
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x60, 31, 0x5C);
    g_set_gpr(4, 0x80240000);
    g_set_gpr(31, p);
    g_set_gpr(3, f.frame + 0x14);
    g_write32(p, 0x80238940);
    g_call(CLEAR_WORDS_8018AEFC);
    g_charge(4);
    g_set_gpr(3, p + 4);
    g_set_gpr(4, f.frame + 0x10);
    g_set_gpr(5, f.frame + 0x14);
    g_call(INIT_RECORD_8018AA74);
    g_charge(3);
    g_set_gpr(3, f.frame + 0x14);
    g_set_gpr(4, 0xFFFFFFFFu);
    g_call(DESTROY_8018AF20);
    g_charge(6);
    uint8_t byte = g_read8(BYTE_805D9648);
    g_set_gpr(5, f.frame + 8);
    g_set_gpr(3, p + 0x50);
    g_set_gpr(4, f.frame + 0xC);
    g_write8(f.frame + 8, byte);
    g_call(INIT_8018AA3C);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// 8018B868 (p, a, b) -> p: the byte at 805D9660 copied to frame + 8, 8018C9E8 (p,
// frame + 0xC, frame + 8), then a to p + 0x10 and b to p + 0x14. Frame 0x20, r29-r31
// at +0x14 (= p, a, b). Caller: 8018CFC0 (in 8018CF40). Time: 15, 11.
void InitWithPair_8018B868(void) {
    enum { BYTE_805D9660 = 0x805D9660 };
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    Frame f;
    g_charge(15);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, b);
    g_set_gpr(30, a);
    g_set_gpr(5, f.frame + 8);
    g_set_gpr(29, p);
    g_set_gpr(4, f.frame + 0xC);
    g_write8(f.frame + 8, g_read8(BYTE_805D9660));
    g_call(CALL_8018C9E8);
    g_write32(p + 0x10, a);
    g_write32(p + 0x14, b);
    close_frame(&f);
    g_charge(11);
    G_RETURN(p);
}

// 8018AB74 (p): 8018A4B4 (frame + 8), 8018B108 (frame + 0x10, frame + 8), then
// 8018B0C4 (p, frame + 0x10, frame + 0x14); r3 as that leaves it. Frame 0x20, r31 at
// +0x1C (= p). Caller: 8018831C (in 8018823C). Time: 7, 3, 4, 6.
void Call8018B0C4ViaTemporaries_8018AB74(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x20, 31, 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, f.frame + 8);
    g_call(CALL_8018A4B4);
    g_charge(3);
    g_set_gpr(3, f.frame + 0x10);
    g_set_gpr(4, f.frame + 8);
    g_call(COPY_8018B108);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, f.frame + 0x10);
    g_set_gpr(5, f.frame + 0x14);
    g_call(COPY_8018B0C4);
    close_frame(&f);
    g_charge(6);
}

// ---------------------------------------------------------------------------------
// A doubly linked list: a header with the sentinel node at +4 and the count at +8;
// nodes with the next node at +0, the previous at +4 and the value from +8.

// 8018B38C (list, next, prev) -> node: node = 8018A9B8 (list, 0xC) (allocated, by the
// look); node + 4 = prev, or node itself when prev is 0; node + 0 = next, or node
// itself when next is 0. Frame 0x10, r30-r31 at +8 (= next, prev). Callers: 8018B2F8
// (in 8018B2B4), 8018B75C (in 8018B738). Time: 9, then 2 + (2 or 1) + 3 + (2 or 1) + 8.
void NewListNode_8018B38C(void) {
    uint32_t next = G_ARG(1), prev = G_ARG(2);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, prev);
    g_set_gpr(30, next);
    g_set_gpr(4, 0xC);
    g_call(ALLOCATE_VIA_8018A9B8);
    uint32_t node = g_gpr(3);
    unsigned charge = 2 + 3 + 8;
    charge += prev != 0 ? 2 : 1;
    g_write32(node + 4, prev != 0 ? prev : node);
    charge += next != 0 ? 2 : 1;
    g_write32(node, next != 0 ? next : node);
    close_frame(&f);
    g_charge(charge);
}

// 8018B738 (list, &byte) -> list: the byte copied to list + 0, the sentinel
// 8018B38C (list, 0, 0) (linked to itself) to list + 4, the count at list + 8 cleared.
// Frame 0x10, r31 at +0xC (= list). Caller: 801883EC (in 80188348). Time: 10, 10.
void InitList_8018B738(void) {
    uint32_t list = G_ARG(0), src = G_ARG(1);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(5, 0);
    g_set_gpr(31, list);
    uint8_t byte = g_read8(src);
    g_set_gpr(4, 0);
    g_write8(list, byte);
    g_call(NEW_NODE_8018B38C);
    g_write32(list + 4, g_gpr(3));
    g_write32(list + 8, 0);
    close_frame(&f);
    g_charge(10);
    G_RETURN(list);
}

// 8018B2B4 (out, list, &pos, value): inserts before the node at pos: node = 8018B3F8
// (pos); a new node 8018B38C (list, node, node's previous) becomes node's previous and
// its previous's next; 8018A960 (list, new + 8, value, its previous) constructs the
// value; the count at list + 8 goes up by one; 8018B354 (out, new, old count) stores
// the new node at out. r3 as that leaves it. Frame 0x20, r28-r31 at +0x10 (r28 = out,
// r29 = list, r30 = value; r31 = node, then the new node). Caller: 8018B298 (in
// 8018B258). Time: 12, 6, 8, 6, 9.
void ListInsert_8018B2B4(void) {
    uint32_t out = G_ARG(0), list = G_ARG(1), pos = G_ARG(2), value = G_ARG(3);
    Frame f;
    g_charge(12);
    open_frame(&f, 0x20, 28, 0x10);
    g_set_gpr(30, value);
    g_set_gpr(29, list);
    g_set_gpr(28, out);
    g_set_gpr(3, pos);
    g_call(READ_WORD_8018B3F8);
    g_charge(6);
    uint32_t node = g_gpr(3);
    g_set_gpr(3, list);
    g_set_gpr(31, node);
    g_set_gpr(5, g_read32(node + 4));
    g_set_gpr(4, node);
    g_call(NEW_NODE_8018B38C);
    g_charge(8);
    g_write32(node + 4, g_gpr(3));
    g_set_gpr(3, list);
    g_set_gpr(5, value);
    uint32_t added = g_read32(node + 4);
    g_set_gpr(31, added);
    uint32_t before = g_read32(added + 4);
    g_set_gpr(6, before);
    g_set_gpr(4, added + 8);
    g_write32(before, added);
    g_call(CONSTRUCT_COPY_8018A960);
    g_charge(6);
    uint32_t count = g_read32(list + 8);
    g_set_gpr(5, count);
    g_set_gpr(3, out);
    g_set_gpr(4, added);
    g_write32(list + 8, count + 1);
    g_call(STORE_SELF_8018B354);
    close_frame(&f);
    g_charge(9);
}

// 8018B258 (list, value): 8018B400 (frame + 8, list) (the sentinel, by the look) copied
// to frame + 0xC, then 8018B2B4 (frame + 0x10, list, frame + 0xC, value): an insert at
// the end. r3 as that leaves it. Frame 0x20, r30-r31 at +0x18 (= list, value).
// Caller: 8018841C (in 80188348). Time: 10, 7, 7.
void ListPushBack_8018B258(void) {
    uint32_t list = G_ARG(0), value = G_ARG(1);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x20, 30, 0x18);
    g_set_gpr(31, value);
    g_set_gpr(30, list);
    g_set_gpr(4, list);
    g_set_gpr(3, f.frame + 8);
    g_call(STORE_WORD4_8018B400);
    g_charge(7);
    uint32_t it = g_read32(f.frame + 8);
    g_set_gpr(4, list);
    g_set_gpr(6, value);
    g_set_gpr(3, f.frame + 0x10);
    g_write32(f.frame + 0xC, it);
    g_set_gpr(5, f.frame + 0xC);
    g_call(INSERT_8018B2B4);
    close_frame(&f);
    g_charge(7);
}

// 8018B600 (out, list, &it): erases the node at it and moves it on: 8018B6B0 (frame +
// 8, it, 0) (a post-increment, by its name), node = 8018B3F8 (frame + 8); node's
// next's previous = node's previous and its previous's next = node's next (each word
// read again before its use, as the original does); 8018AA00 (list, node + 8, node's
// next) (does nothing); 8018B4C4 (list, node) frees it; the count at list + 8 goes down
// by one; 8018B580 (out, it, old count). r3 as that leaves it. Frame 0x20, r28-r31 at
// +0x10 (r28 = out, r29 = list, r30 = it; r31 = node). Caller: 8018B53C (in 8018B4E8).
// Time: 14, 2, 11, 3, 6, 9.
void ListErase_8018B600(void) {
    uint32_t out = G_ARG(0), list = G_ARG(1), it = G_ARG(2);
    Frame f;
    g_charge(14);
    open_frame(&f, 0x20, 28, 0x10);
    g_set_gpr(30, it);
    g_set_gpr(5, 0);
    g_set_gpr(29, list);
    g_set_gpr(4, it);
    g_set_gpr(28, out);
    g_set_gpr(3, f.frame + 8);
    g_call(POST_STEP_8018B6B0);
    g_charge(2);
    g_set_gpr(3, f.frame + 8);
    g_call(READ_WORD_8018B3F8);
    g_charge(11);
    uint32_t node = g_gpr(3);
    g_set_gpr(3, list);
    g_set_gpr(31, node);
    uint32_t next = g_read32(node);
    g_set_gpr(4, node + 8);
    uint32_t prev = g_read32(node + 4);
    g_write32(prev, next);
    uint32_t prev2 = g_read32(node + 4);
    uint32_t next2 = g_read32(node);
    g_set_gpr(5, next2);
    g_write32(next2 + 4, prev2);
    g_call(NOTHING_8018AA00);
    g_charge(3);
    g_set_gpr(3, list);
    g_set_gpr(4, node);
    g_call(FREE_NODE_8018B4C4);
    g_charge(6);
    uint32_t count = g_read32(list + 8);
    g_set_gpr(5, count);
    g_set_gpr(3, out);
    g_set_gpr(4, it);
    g_write32(list + 8, count - 1);
    g_call(COPY_SELF_8018B580);
    close_frame(&f);
    g_charge(9);
}

// 8018B4E8 (out, list, &first, last): while 8018B5BC (first, last) (the two iterators
// differ, tested on the low byte) erases the node at first with 8018B600 (frame + 0x10,
// list, frame + 0xC), first being moved on by 8018B6B0 (frame + 8, first, 0) and the
// old position copied to frame + 0xC; then 8018B580 (out, first). r3 as that leaves
// it. Frame 0x30, r28-r31 at +0x20 (= out, list, first, last). Caller: 8018B47C (in
// 8018B424). Time: 12, then per pass 3 + call + 2, 4 + call, 6 + call; at the end
// 3 + call + 2, 3 + call, 9.
void ListEraseRange_8018B4E8(void) {
    uint32_t out = G_ARG(0), list = G_ARG(1), first = G_ARG(2), last = G_ARG(3);
    Frame f;
    g_charge(12);
    open_frame(&f, 0x30, 28, 0x20);
    g_set_gpr(31, last);
    g_set_gpr(30, first);
    g_set_gpr(29, list);
    g_set_gpr(28, out);
    for (;;) {
        g_charge(3);
        g_set_gpr(3, first);
        g_set_gpr(4, last);
        g_call_from(WORDS_DIFFER_8018B5BC, 0x8018B548);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) break;
        g_charge(4);
        g_set_gpr(4, first);
        g_set_gpr(3, f.frame + 8);
        g_set_gpr(5, 0);
        g_call_from(POST_STEP_8018B6B0, 0x8018B524);
        g_charge(6);
        uint32_t at = g_read32(f.frame + 8);
        g_set_gpr(4, list);
        g_set_gpr(3, f.frame + 0x10);
        g_set_gpr(5, f.frame + 0xC);
        g_write32(f.frame + 0xC, at);
        g_call_from(ERASE_8018B600, 0x8018B53C);
    }
    g_charge(3);
    g_set_gpr(3, out);
    g_set_gpr(4, first);
    g_call(COPY_SELF_8018B580);
    close_frame(&f);
    g_charge(9);
}

// ---------------------------------------------------------------------------------
// A tree

// 8018BFFC (out, tree, &it): erases the node at it and moves it on: 8018C09C (frame +
// 8, it, 0) (copies the position, then steps it), x = 8018C094 (frame + 8), node =
// 801DB7E4 (tree, x) (unlinks it, by the look), 8018BF7C (tree, node + 0x10) (returns
// its second argument), 8018BD2C (tree, node) frees it, then 8018BFC8 (out, it). r3 as
// that leaves it. Frame 0x20, r28-r31 at +0x10 (r28 = out, r29 = tree, r30 = it; r31 =
// node). Callers: 8018BDF8 (in 8018BD5C), 8018CB6C (in 8018CB38). Time: 14, 2, 4, 4,
// 3, 3, 9.
void TreeErase_8018BFFC(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), it = G_ARG(2);
    Frame f;
    g_charge(14);
    open_frame(&f, 0x20, 28, 0x10);
    g_set_gpr(30, it);
    g_set_gpr(5, 0);
    g_set_gpr(29, tree);
    g_set_gpr(4, it);
    g_set_gpr(28, out);
    g_set_gpr(3, f.frame + 8);
    g_call(COPY_STEP_8018C09C);
    g_charge(2);
    g_set_gpr(3, f.frame + 8);
    g_call(READ_WORD_8018C094);
    g_charge(4);
    uint32_t x = g_gpr(3);
    g_set_gpr(3, tree);
    g_set_gpr(4, x);
    g_call(CALL_801DB7E4);
    g_charge(4);
    uint32_t node = g_gpr(3);
    g_set_gpr(31, node);
    g_set_gpr(3, tree);
    g_set_gpr(4, node + 0x10);
    g_call(RETURN_SECOND_8018BF7C);
    g_charge(3);
    g_set_gpr(3, tree);
    g_set_gpr(4, node);
    g_call(FREE_NODE_8018BD2C);
    g_charge(3);
    g_set_gpr(3, out);
    g_set_gpr(4, it);
    g_call(COPY_SELF_8018BFC8);
    close_frame(&f);
    g_charge(9);
}
