// Round 13 batch i: short functions of 8017C34C-80189964 that call other game functions,
// some of which can make the thread sleep or give way to another (tools/g_call_check.py:
// `switch`), or call through a pointer (`pointer`); since 2026-12-20 the runtime lets
// that happen inside a native function's calls (docs/NATIVE.md, "A callee that makes the
// thread sleep, or switches to another").
//
// Most of them belong to three families of records, known only by what the code here
// shows:
// - nodes of a doubly linked list whose links are at +0x74/+0x78 (Unlink7478_801857A8,
//   LinkAfter7478_801857E0), with a word key at +4, created 0x7C bytes at a time through
//   80185BBC (which passes the size to 80196808, an allocator by the look of it, a guess)
//   and set up by InitRecord80236A6C_8018565C; a free list of them hangs at 805D6BE4
//   (+0x74 its first node);
// - trees whose end node is 80238FC8 (as in calls_r11k.c), built by 80186E04, 80188CCC
//   and 80189900 and their helpers, and taken apart by 80189624;
// - two static objects built on first use behind a guard byte (801866E8: 803B44DC,
//   801886D4: 803B4508) and registered with 8001DF18 (__register_global_object).
// What the records hold beyond the words named is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); each block's time
// is charged before the call that ends it; `mtlr` counts 2 and `lmw`/`stmw` 11. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds its original's frame around its calls, on every path:
// the back chain at sp - size, the return address g_lr() at sp + 4, each register the
// original saves (with stw or stmw) in its slot, r1 at the frame during the calls, the
// callee-saved registers set when the original sets them (so they hold during each call
// what the original has in them), temporaries whose address goes to a callee written
// where the original writes them; r1 and the saved registers are put back before
// returning. Each callee gets the argument registers the original sets; the others are
// left as the previous callee left them. A function whose r3 is what its last callee
// leaves is declared INT and leaves it so. Where a callee is called from more than one
// place, or from inside a loop, every call of it names its site (g_call_from).
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    RELEASE_80010688 = 0x80010688,          // (p): not native; a release, by its use here
                                            // (the pointer is cleared after it), a guess
    CALL_8017B998 = 0x8017B998,             // not native
    FREE_TWO_801821F4 = 0x801821F4,         // in this batch
    INIT_RECORD_8018565C = 0x8018565C,      // InitRecord80236A6C_8018565C (p) -> p (native)
    TAKE_NODE_80185718 = 0x80185718,        // in this batch
    UNLINK_801857A8 = 0x801857A8,           // Unlink7478_801857A8 (node) (native)
    LINK_AFTER_801857E0 = 0x801857E0,       // LinkAfter7478_801857E0 (node, at) (native)
    CALL_8018584C = 0x8018584C,             // (node, -1, 0): not native
    ANY_TEST_801859FC = 0x801859FC,         // ListAnyTest80190F24_801859FC (native)
    MATCH_ALL_80185930 = 0x80185930,        // in this batch
    GET_NODE_80185A74 = 0x80185A74,         // in this batch
    LINK_FREE_80185AD0 = 0x80185AD0,        // LinkAfter805D6BE4_80185AD0 (node) (native)
    NEW_7C_80185BBC = 0x80185BBC,           // in this batch
    TEST_80185C18 = 0x80185C18,             // (node, key) -> byte: not native
    ALLOC_80186184 = 0x80186184,            // in this batch
    CLEAR17_80186794 = 0x80186794,          // Clear17Words_80186794 (p) (native)
    STORE_WORD_80186958 = 0x80186958,       // StoreWord_80186958 (native)
    CALL_80186960 = 0x80186960,             // in this batch
    READ_WORD_80186988 = 0x80186988,        // ReadWord_80186988 (native)
    READ_WORD_PLUS8_80186AE4 = 0x80186AE4,  // ReadWordPlus8_80186AE4 (native)
    READ_VIA_80186B08 = 0x80186B08,         // ReadWordVia80186988_80186B08 (native)
    RETURN_SECOND_80186BB0 = 0x80186BB0,    // ReturnSecond_80186BB0 (native)
    COPY_WORD_80186BFC = 0x80186BFC,        // CopyWordReturnP_80186BFC (native)
    CALL_80186C30 = 0x80186C30,             // in this batch
    READ_WORD_80186CC8 = 0x80186CC8,        // ReadWord_80186CC8 (native)
    COPY_STEP_80186CD0 = 0x80186CD0,        // CopyWordThenStep_80186CD0 (native)
    BUILD_80186E04 = 0x80186E04,            // in this batch
    TREE_INIT_80186E68 = 0x80186E68,        // in this batch
    NEW_NODE_80186EEC = 0x80186EEC,         // in this batch
    CALL_80186F40 = 0x80186F40,             // (&out): not native
    CALL_80187550 = 0x80187550,             // in this batch
    CALL_80187574 = 0x80187574,             // in this batch
    STORE_FIELD0C_80187690 = 0x80187690,    // StoreField0C_80187690 (native)
    SET_BYTE4_80187698 = 0x80187698,        // SetByte4_80187698 (native)
    BUILD_80187770 = 0x80187770,            // in this batch
    COPY_BYTE4_8018790C = 0x8018790C,       // CopyWordAndByte4_8018790C (native)
    COPY_BYTE_80187950 = 0x80187950,        // CopyWordAndByte_80187950 (native)
    CALL_80187A18 = 0x80187A18,             // in this batch
    FIND_80187B28 = 0x80187B28,             // FindNodeByField4_80187B28 (native)
    FIND_OR_NEW_80187B50 = 0x80187B50,      // in this batch
    COPY_WORDS15_80187DC4 = 0x80187DC4,     // CopyWords15_80187DC4 (native)
    BUILD_80187FA0 = 0x80187FA0,            // in this batch
    CALL_80188348 = 0x80188348,             // not native; calls 80188494 again
    STORE_WORD_80188820 = 0x80188820,       // StoreWord_80188820 (native)
    READ_WORD_80188850 = 0x80188850,        // ReadWord (native)
    READ_WORD_PLUS8_801889AC = 0x801889AC,  // ReadWordPlus8_801889AC (native)
    READ_VIA_801889D0 = 0x801889D0,         // ReadWordVia80188850_801889D0 (native)
    TREE_INIT_80188D30 = 0x80188D30,        // in this batch
    NEW_NODE_80188DB4 = 0x80188DB4,         // in this batch
    CALL_8018945C = 0x8018945C,             // in this batch
    TAKE_APART_80189624 = 0x80189624,       // in this batch (calls itself)
    CALL_EMPTY_801896AC = 0x801896AC,       // CallEmptyWithSecond_801896AC (native)
    TREE_INIT_80189964 = 0x80189964,        // not native
    CALL_8018A8AC = 0x8018A8AC,             // not native
    CALL_8018A8D0 = 0x8018A8D0,             // not native
    BUILD_8018AA04 = 0x8018AA04,            // not native
    PREV_8018B400 = 0x8018B400,             // StoreWord4ReturnSelf_8018B400 (native)
    STEP_8018B6B0 = 0x8018B6B0,             // PostStep_8018B6B0 (native)
    STORE_AT4_8018B710 = 0x8018B710,        // StoreWordAtWord4ReturnSelf_8018B710 (native)
    READ_PLUS8_8018B784 = 0x8018B784,       // ReadWordPlus8_8018B784 (native)
    COPY_WORD_8018B790 = 0x8018B790,        // CopyWordReturnSelf_8018B790 (native)
    NOTHING_8018B7CC = 0x8018B7CC,          // NothingReturnSelf_8018B7CC (native)
    WORD8_ZERO_8018B800 = 0x8018B800,       // Word8IsZero_8018B800 (native)
    WORDS_DIFFER_8018B5BC = 0x8018B5BC,     // WordsDiffer_8018B5BC (native)
    ALLOC_80196798 = 0x80196798,            // (size): not native
    LOCAL_COPY_801967E0 = 0x801967E0,       // Call8006D374OnLocalCopy_801967E0 (native)
    ALLOC_80196808 = 0x80196808,            // (size): not native
    CALL_80196878 = 0x80196878,             // not native
    CALL_801968E4 = 0x801968E4,             // not native
    CALL_801861DC = 0x801861DC,             // not native; calls through a pointer
    CALL_801DB7E4 = 0x801DB7E4,             // not native
    LIST_80190674 = 0x80190674,             // DListUnlink_80190674 (native)
    CALL_80190B20 = 0x80190B20,             // not native
    ADD_TO_LIST_80191ABC = 0x80191ABC,      // AddToListByField1C_80191ABC (native)

    FREE_LIST_805D6BE4 = 0x805D6BE4,        // the free list of 0x7C-byte nodes
    TREE_END = 0x80238FC8,                  // the end node of the trees here
    TAG_ANY = -2,                           // the tag 80185930 and 80187C34 take as "every"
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

static uint32_t low_byte(uint32_t v) { return v & 0xFF; }

// ---------------------------------------------------------------------------------
// One call in a 0x10-byte frame with no saved register

// 8017C34C (): 8017B998 (805D95C0); r3 as it leaves it. Caller: 8003C958 (in 8003C624).
// Time: 5, 5.
void Call8017B998On805D95C0_8017C34C(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, 0x805D95C0);
    g_call(CALL_8017B998);
    close_frame(&f);
    g_charge(5);
}

// 80185BBC (size) -> 80196808 (size), as it comes. Callers: 80185AA8 (in 80185A74),
// 80185B20 (in 80185AF8), both with size 0x7C. Time: 4, 5.
void Alloc80196808_80185BBC(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(ALLOC_80196808);
    close_frame(&f);
    g_charge(5);
}

// 80186184 (_, size) -> 80196798 (size). Caller: 80185EB4 (in 80185E94). Time: 5, 5.
void Alloc80196798Second_80186184(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(ALLOC_80196798);
    close_frame(&f);
    g_charge(5);
}

// 80187574 (_, size) -> 80196798 (size): the same as 80186184. Caller: 80186F10 (in
// 80186EEC). Time: 5, 5.
void Alloc80196798Second_80187574(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(ALLOC_80196798);
    close_frame(&f);
    g_charge(5);
}

// 80187550 (_, value) -> Call8006D374OnLocalCopy_801967E0 (value). Caller: 80186974 (in
// 80186960). Time: 5, 5.
void LocalCopyOfSecond_80187550(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(LOCAL_COPY_801967E0);
    close_frame(&f);
    g_charge(5);
}

// 80187A18 (args as they come) -> 801968E4 (them). Caller: 80187A78 (in 80187A58).
// Time: 4, 5.
void Call801968E4_80187A18(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(CALL_801968E4);
    close_frame(&f);
    g_charge(5);
}

// 80187A38 (args as they come) -> 80196878 (them). Caller: 8018644C (in 801863FC).
// Time: 4, 5.
void Call80196878_80187A38(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(CALL_80196878);
    close_frame(&f);
    g_charge(5);
}

// 80186960 (p, x) -> 80187550 (p + 0xC, x, 1). Callers: 80186914 (in 801868B8),
// 80186B80 (in 80186B28), 80186C98 (in 80186C30). Time: 6, 5.
void Call80187550At0C_80186960(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(5, 1);
    g_set_gpr(3, p + 0xC);
    g_call(CALL_80187550);
    close_frame(&f);
    g_charge(5);
}

// 8018945C (p, x) -> 8018A8D0 (p + 0xC, x, 1). Callers: 80189410 (in 801893B4),
// 8018967C (in 80189624), 80189794 (in 8018972C). Time: 6, 5.
void Call8018A8D0At0C_8018945C(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(5, 1);
    g_set_gpr(3, p + 0xC);
    g_call(CALL_8018A8D0);
    close_frame(&f);
    g_charge(5);
}

// 80185718 (node, a, b): the words at node + 0 = a and node + 4 = b, then 8018584C
// (node, -1, 0); r3 as that leaves it. Caller: 80187B90 (in 80187B50). Time: 8, 5.
void SetPairThen8018584C_80185718(void) {
    Frame f;
    uint32_t node = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(8);
    open_frame(&f, 0x10, 32, 0);
    g_write32(node, a);
    g_set_gpr(4, 0xFFFFFFFFu);
    g_write32(node + 4, b);
    g_set_gpr(5, 0);
    g_call(CALL_8018584C);
    close_frame(&f);
    g_charge(5);
}

// ---------------------------------------------------------------------------------
// The 805D95F8 / 805D7BF8 pointers

// 801821F4 (): for each of the two words at 805D7BF8 and 805D7BFC: when it is not 0,
// 80010688 (it); then the word = 0. r3 is left as the last step leaves it: 80010688's
// result when the second word was not 0, else 0 (the word read). Caller: 80181638 (in
// 80181614). Frame 0x20: r29 at +0x14 (the count), r30 at +0x18 (the word's address),
// r31 at +0x1C (0, the value stored). Time: 9; per word 3, and 1 before the call when
// it is made, then 5; 8 at the end.
void ReleaseTwo805D7BF8_801821F4(void) {
    Frame f;
    g_charge(9);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, 0);
    uint32_t at = 0x805D7BF8;
    g_set_gpr(30, at);
    g_set_gpr(29, 0);
    for (int i = 0; i < 2;) {
        g_charge(3);
        uint32_t word = g_read32(at);
        g_set_gpr(3, word);
        if (word != 0) {
            g_charge(1);
            g_call_from(RELEASE_80010688, 0x80182224u);
        }
        g_charge(5);
        i++;
        g_set_gpr(29, (uint32_t)i);
        g_write32(at, 0);
        at += 4;
        g_set_gpr(30, at);
    }
    close_frame(&f);
    g_charge(8);
}

// 80181614 (): when the word at 805D95F8 is not 0, 80010688 (it) and the word = 0; then
// ReleaseTwo805D7BF8_801821F4 (), whose r3 it leaves. Caller: 8003C9D0 (in 8003C624).
// Frame 0x10. Time: 6; 1 + 2 when the word is not 0; 1; 5.
void Release805D95F8_80181614(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    uint32_t word = g_read32(0x805D95F8);
    g_set_gpr(3, word);
    if (word != 0) {
        g_charge(1);
        g_call(RELEASE_80010688);
        g_charge(2);
        g_write32(0x805D95F8, 0);
    }
    g_charge(1);
    g_call(FREE_TWO_801821F4);
    close_frame(&f);
    g_charge(5);
}

// ---------------------------------------------------------------------------------
// Nodes of the +0x74/+0x78 list

// 80185748 (p): while the word at p + 0xC (the first of a list, by its use) is not 0,
// takes that node n out with DListUnlink_80190674 (n), 80190B20 (n) and
// AddToListByField1C_80191ABC (n) (what the last two do to n is not read here); then the
// word at p = 0. r3 is left as the last callee leaves it (p when the list was empty).
// Callers: 801856DC (in 801856B0), 80187C00 (in 80187BC0), 80190110 (in 80190070).
// Frame 0x10: r30 at +8 (p), r31 at +0xC (the node). Time: 7; per node 3 + 2 + 2 + 2;
// 3 for the last test; 9.
void EmptyList0C_80185748(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(7);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(30, p);
    for (;;) {
        g_charge(3);
        uint32_t n = g_read32(p + 0xC);
        g_set_gpr(31, n);
        if (n == 0) break;
        g_charge(2);
        g_set_gpr(3, n);
        g_call_from(LIST_80190674, 0x80185768u);
        g_charge(2);
        g_set_gpr(3, n);
        g_call_from(CALL_80190B20, 0x80185770u);
        g_charge(2);
        g_set_gpr(3, n);
        g_call_from(ADD_TO_LIST_80191ABC, 0x80185778u);
    }
    g_charge(9);
    g_write32(p, 0);
    close_frame(&f);
}

// 80185930 (list, key, tag) -> 1 or 0: walks the nodes from the word at list + 0xC
// along each node's word +0 and calls 80185C18 (node, key) on them, starting with a
// result of 1; a call that gives a low byte of 0, or any call after the result became
// 0, makes the result 0. With tag -2 every node is tested, and the walk stops at the
// first 0; otherwise only nodes whose word +0x20 equals tag (signed) are tested, and the
// walk goes on to the end. Callers: 80187C74, 80187C94 (in 80187C34). Frame 0x20:
// stmw r27-r31 at +0xC (r27 = key, r28 = tag, r29 = the node, r30 = the result so far,
// r31 = 0 during the calls). Time: 19, then
// tag != -2: 2; per node 2 + 3, and when it matches 4, the call, 2 (+ 2 when its byte
// is not 0, + 1 when the result was still 1 too), 1; then 1; 2 + 1 at the end;
// tag == -2: 2; per node 2 + 4, the call, 2 (+ 2, + 1 as above), 3, and 1 when the
// result is still 1; 2 for the last test when the walk reached the end; 17.
void AllNodesPass80185C18_80185930(void) {
    Frame f;
    uint32_t list = G_ARG(0), key = G_ARG(1), tag = G_ARG(2);
    g_charge(19);
    open_frame(&f, 0x20, 27, 0xC);
    g_set_gpr(28, tag);
    g_set_gpr(27, key);
    uint32_t result = 1;
    g_set_gpr(30, result);
    if ((int32_t)tag != TAG_ANY) {
        g_charge(2);
        uint32_t node = g_read32(list + 0xC);
        g_set_gpr(29, node);
        for (;;) {
            g_charge(2);
            if (node == 0) break;
            g_charge(3);
            if ((int32_t)g_read32(node + 0x20) == (int32_t)tag) {
                g_charge(4);
                g_set_gpr(3, node);
                g_set_gpr(4, key);
                g_set_gpr(31, 0);
                g_call_from(TEST_80185C18, 0x80185974u);
                uint32_t r31 = 0;
                g_charge(2);
                if (low_byte(g_gpr(3)) != 0) {
                    g_charge(2);
                    if (low_byte(result) != 0) {
                        g_charge(1);
                        r31 = 1;
                    }
                }
                g_set_gpr(31, r31);
                g_charge(1);
                result = r31;
                g_set_gpr(30, result);
            }
            g_charge(1);
            node = g_read32(node);
            g_set_gpr(29, node);
        }
        g_charge(1);
    } else {
        g_charge(2);
        uint32_t node = g_read32(list + 0xC);
        g_set_gpr(29, node);
        for (;;) {
            g_charge(2);
            if (node == 0) break;
            g_charge(4);
            g_set_gpr(3, node);
            g_set_gpr(4, key);
            g_set_gpr(31, 0);
            g_call_from(TEST_80185C18, 0x801859B4u);
            uint32_t r31 = 0;
            g_charge(2);
            if (low_byte(g_gpr(3)) != 0) {
                g_charge(2);
                if (low_byte(result) != 0) {
                    g_charge(1);
                    r31 = 1;
                }
            }
            g_set_gpr(31, r31);
            g_charge(3);
            result = r31;
            g_set_gpr(30, result);
            if (low_byte(r31) == 0) break;
            g_charge(1);
            node = g_read32(node);
            g_set_gpr(29, node);
        }
    }
    g_charge(17);
    close_frame(&f);
    G_RETURN(result);
}

// 80185A74 () -> a node: the first node of the free list (the word at 805D6BE4 + 0x74),
// taken out with Unlink7478_801857A8; when the list is empty a new one, 80185BBC (0x7C),
// set up with InitRecord80236A6C_8018565C when that is not 0. Caller: 80187B80 (in
// 80187B50). Frame 0x10: r31 at +0xC (the node during the calls that have it). Time: 9;
// 2 + 1 with a free node; otherwise 2, 2, and 1 when the new node is not 0; 7.
void TakeFreeNode_80185A74(void) {
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(3, FREE_LIST_805D6BE4);
    uint32_t node = g_read32(FREE_LIST_805D6BE4 + 0x74);
    g_set_gpr(31, node);
    if (node != 0) {
        g_charge(2);
        g_set_gpr(3, node);
        g_call(UNLINK_801857A8);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, 0x7C);
        g_call(NEW_7C_80185BBC);
        g_charge(2);
        node = g_gpr(3);
        g_set_gpr(31, node);
        if (node != 0) {
            g_charge(1);
            g_call(INIT_RECORD_8018565C);
        }
    }
    g_charge(7);
    close_frame(&f);
    G_RETURN(node);
}

// 80185AF8 (n): n times (signed), a new node 80185BBC (0x7C), set up with
// InitRecord80236A6C_8018565C when not 0, and handed to LinkAfter805D6BE4_80185AD0 (it,
// 0 included): fills the free list. r3 as the last callee leaves it (n when none ran).
// Caller: 8019472C (in 8019468C). Frame 0x20: r29 at +0x14 (the node), r30 at +0x18 (n),
// r31 at +0x1C (the count). Time: 9; per pass 2 + 2 + 2 (+ 1 when the node is not 0)
// + 2 + 1; 2 for the last test; 8.
void FillFreeList_80185AF8(void) {
    Frame f;
    uint32_t n = G_ARG(0);
    g_charge(9);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, 0);
    g_set_gpr(30, n);
    for (int32_t i = 0;;) {
        g_charge(2);
        if (!(i < (int32_t)n)) break;
        g_charge(2);
        g_set_gpr(3, 0x7C);
        g_call_from(NEW_7C_80185BBC, 0x80185B20u);
        g_charge(2);
        uint32_t node = g_gpr(3);
        g_set_gpr(29, node);
        if (node != 0) {
            g_charge(1);
            g_call_from(INIT_RECORD_8018565C, 0x80185B2Cu);
        }
        g_charge(2);
        g_set_gpr(3, node);
        g_call_from(LINK_FREE_80185AD0, 0x80185B34u);
        g_charge(1);
        i++;
        g_set_gpr(31, (uint32_t)i);
    }
    close_frame(&f);
    g_charge(8);
}

// 80187B50 (owner, key) -> node: FindNodeByField4_80187B28 (owner, key) when that finds
// one; otherwise a node from TakeFreeNode_80185A74 (), given (owner, key) by
// SetPairThen8018584C_80185718 and linked in after owner by LinkAfter7478_801857E0, and
// that node. Callers: 80187B0C (in 80187AB4), 8018F2C8 (in 8018F17C). Frame 0x20: r29 at
// +0x14 (owner), r30 at +0x18 (key), r31 at +0x1C (the new node). Time: 9, 2; found: 1;
// otherwise 1, 4, 3, 1; 8.
void FindOrNewNode_80187B50(void) {
    Frame f;
    uint32_t owner = G_ARG(0), key = G_ARG(1);
    g_charge(9);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(30, key);
    g_set_gpr(29, owner);
    g_call(FIND_80187B28);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(1);
    } else {
        g_charge(1);
        g_call(GET_NODE_80185A74);
        g_charge(4);
        uint32_t node = g_gpr(3);
        g_set_gpr(4, owner);
        g_set_gpr(31, node);
        g_set_gpr(5, key);
        g_call(TAKE_NODE_80185718);
        g_charge(3);
        g_set_gpr(3, node);
        g_set_gpr(4, owner);
        g_call(LINK_AFTER_801857E0);
        g_charge(1);
        g_set_gpr(3, node);
    }
    g_charge(8);
    close_frame(&f);
}

// 80187AB4 (p, a, b, c, d) -> p: the word at p + 0xC4 = 80236A88, then
// InitRecord80236A6C_8018565C (p) (with r8 = 80230000, as the original leaves it), the
// words at p + 0x7C, 0x80, 0x84 = a, b, c, CopyWords15_80187DC4 (p + 0x88, d) and
// FindOrNewNode_80187B50 (p, -1, -1). A constructor by the look of it (a guess). Caller:
// 801882F0 (in 8018823C). Frame 0x20: stmw r27-r31 at +0xC (= p, a, b, c, d during the
// calls). Time: 23, 6, 4, 17.
void InitRecord80236A88_80187AB4(void) {
    Frame f;
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3), d = G_ARG(4);
    g_charge(23);
    open_frame(&f, 0x20, 27, 0xC);
    g_set_gpr(8, 0x80230000);
    g_set_gpr(27, p);
    g_set_gpr(28, a);
    g_set_gpr(29, b);
    g_set_gpr(30, c);
    g_set_gpr(31, d);
    g_write32(p + 0xC4, 0x80236A88);
    g_call(INIT_RECORD_8018565C);
    g_charge(6);
    g_write32(p + 0x7C, a);
    g_set_gpr(4, d);
    g_set_gpr(3, p + 0x88);
    g_write32(p + 0x80, b);
    g_write32(p + 0x84, c);
    g_call(COPY_WORDS15_80187DC4);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, 0xFFFFFFFFu);
    g_set_gpr(5, 0xFFFFFFFFu);
    g_call(FIND_OR_NEW_80187B50);
    g_charge(17);
    close_frame(&f);
    G_RETURN(p);
}

// 80187BC0 (p): walks the list from the word at p + 0x74 along each node's word +0x74;
// each node for which ListAnyTest80190F24_801859FC gives a low byte of 0 is taken out
// (Unlink7478_801857A8), emptied (EmptyList0C_80185748) and put on the free list
// (LinkAfter805D6BE4_80185AD0), the next node read before that. r3 as the last callee
// leaves it (p when the list is empty). Caller: 801885C4 (in 80188580). Frame 0x10: r30
// at +8 (the node being freed), r31 at +0xC (the walk). Time: 7; per node 2 + 2 and
// then 1 (kept) or 4 + 2 + 2 + 1 (freed); 2 for the last test; 7.
void FreeIdleNodes_80187BC0(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(7);
    open_frame(&f, 0x10, 30, 8);
    uint32_t node = g_read32(p + 0x74);
    g_set_gpr(31, node);
    for (;;) {
        g_charge(2);
        if (node == 0) break;
        g_charge(2);
        g_set_gpr(3, node);
        g_call_from(ANY_TEST_801859FC, 0x80187BE0u);
        g_charge(2);
        if (low_byte(g_gpr(3)) != 0) {
            g_charge(1);
            node = g_read32(node + 0x74);
            g_set_gpr(31, node);
        } else {
            g_charge(4);
            uint32_t freed = node;
            g_set_gpr(30, freed);
            node = g_read32(node + 0x74);
            g_set_gpr(31, node);
            g_set_gpr(3, freed);
            g_call_from(UNLINK_801857A8, 0x80187BF8u);
            g_charge(2);
            g_set_gpr(3, freed);
            g_call_from(0x80185748, 0x80187C00u);
            g_charge(2);
            g_set_gpr(3, freed);
            g_call_from(LINK_FREE_80185AD0, 0x80187C08u);
            g_charge(1);
        }
    }
    g_charge(7);
    close_frame(&f);
}

// 80187C34 (owner, key, tag) -> 1 or 0. With tag != -2: AllNodesPass80185C18_80185930
// (node, key, -2) for the node FindNodeByField4_80187B28 (owner, tag) finds, 0 when it
// finds none. With tag -2: the same for every node of owner's +0x74 list, stopping at
// the first that gives a low byte of 0; 0 for an empty list. Callers: 801883C8 (in
// 80188348), 801901A8 (in 80190170). Frame 0x20: r29 at +0x14 (key), r30 at +0x18 (the
// node of the walk), r31 at +0x1C (the result). Time: 10, then
// tag != -2: 2, 2, and when found 3, 2; tag == -2: 2; per node 2 + 4, 3, and 1 when
// it passed; 2 for the last test when the walk reached the end; 9.
void NodesPass_80187C34(void) {
    Frame f;
    uint32_t owner = G_ARG(0), key = G_ARG(1), tag = G_ARG(2);
    g_charge(10);
    open_frame(&f, 0x20, 29, 0x14);
    uint32_t result = 0;
    g_set_gpr(31, result);
    g_set_gpr(29, key);
    if ((int32_t)tag != TAG_ANY) {
        g_charge(2);
        g_set_gpr(4, tag);
        g_call(FIND_80187B28);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(3);
            g_set_gpr(4, key);
            g_set_gpr(5, (uint32_t)TAG_ANY);
            g_call_from(MATCH_ALL_80185930, 0x80187C74u);
            g_charge(2);
            result = g_gpr(3);
        }
    } else {
        g_charge(2);
        uint32_t node = g_read32(owner + 0x74);
        g_set_gpr(30, node);
        for (;;) {
            g_charge(2);
            if (node == 0) break;
            g_charge(4);
            g_set_gpr(3, node);
            g_set_gpr(4, key);
            g_set_gpr(5, (uint32_t)TAG_ANY);
            g_call_from(MATCH_ALL_80185930, 0x80187C94u);
            g_charge(3);
            result = g_gpr(3);
            g_set_gpr(31, result);
            if (low_byte(result) == 0) break;
            g_charge(1);
            node = g_read32(node + 0x74);
            g_set_gpr(30, node);
        }
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(result);
}

// ---------------------------------------------------------------------------------
// Two allocations of a record of three words

// 80185E94 (_, a, b) -> q: q = 80186184 (_, 0xC) (r3 as it comes); the word at q + 4 =
// b, or q itself when b is 0; the word at q = a, or q when a is 0 (a ring of one when
// both are 0: links of a list node, by the look of it, a guess). Caller: 8018FFD8 (in
// 8018FFB4). Frame 0x10: r30 at +8 (a), r31 at +0xC (b). Time: 9; 2 + 2 or 2 + 1; 3,
// then 2 or 1; 8.
void NewLinkPair_80185E94(void) {
    Frame f;
    uint32_t a = G_ARG(1), b = G_ARG(2);
    g_charge(9);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, b);
    g_set_gpr(30, a);
    g_set_gpr(4, 0xC);
    g_call(ALLOC_80186184);
    uint32_t q = g_gpr(3);
    uint32_t v;
    g_charge(2);
    if (b != 0) {
        g_charge(2);
        v = b;
    } else {
        g_charge(1);
        v = q;
    }
    g_charge(3);
    g_write32(q + 4, v);
    if (a != 0) {
        g_charge(2);
        v = a;
    } else {
        g_charge(1);
        v = q;
    }
    g_write32(q, v);
    g_charge(8);
    close_frame(&f);
}

// ---------------------------------------------------------------------------------
// Static objects built on first use

// 801863B0 (p) -> p: BuildTree_80187770 (p, frame + 0xC, frame + 8) with the byte at
// 805D9638 copied into frame + 8 first, then Clear17Words_80186794 (805D6C6C). Caller:
// 80186708 (in 801866E8). Frame 0x20: r31 at +0x1C (p); the byte at +8. Time: 10, 3, 7.
void BuildStatic803B44DC_801863B0(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(10);
    open_frame(&f, 0x20, 31, 0x1C);
    g_set_gpr(5, f.frame + 8);
    g_set_gpr(4, f.frame + 0xC);
    g_set_gpr(31, p);
    g_write8(f.frame + 8, g_read8(0x805D9638));
    g_call(BUILD_80187770);
    g_charge(3);
    g_set_gpr(3, 0x805D6C6C);
    g_call(CLEAR17_80186794);
    g_charge(7);
    close_frame(&f);
    G_RETURN(p);
}

// 80187FA0 (p) -> p: 8018AA04 (p, frame + 0xC, frame + 8) with the byte at 805D9650
// copied into frame + 8 first, then the words at p + 0x10, 0x14, 0x18 = 0. Caller:
// 801886F4 (in 801886D4). Frame 0x20: r31 at +0x1C (p); the byte at +8. Time: 10, 11.
void BuildStatic803B4508_80187FA0(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(10);
    open_frame(&f, 0x20, 31, 0x1C);
    g_set_gpr(5, f.frame + 8);
    g_set_gpr(4, f.frame + 0xC);
    g_set_gpr(31, p);
    g_write8(f.frame + 8, g_read8(0x805D9650));
    g_call(BUILD_8018AA04);
    g_charge(11);
    g_write32(p + 0x10, 0);
    g_write32(p + 0x14, 0);
    g_write32(p + 0x18, 0);
    close_frame(&f);
    G_RETURN(p);
}

// The two guarded statics: when the byte at guard (signed) is 0, build (object), then
// 8001DF18 (its result, fn, record) and the guard = 1; returns object. Frame 0x10.
// Time: 6; 3, 5, 2 the first time; 7.
static void guarded_static(uint32_t guard, uint32_t object, uint32_t fn, uint32_t record,
                           int which) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    if ((int8_t)g_read8(guard) == 0) {
        g_charge(3);
        g_set_gpr(3, object);
        if (which == 0)
            g_call(0x801863B0);
        else
            g_call(0x80187FA0);
        g_charge(5);
        g_set_gpr(4, fn);
        g_set_gpr(5, record);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(guard, 1);
    }
    g_charge(7);
    close_frame(&f);
    G_RETURN(object);
}

// 801866E8 () -> 803B44DC, built on first use (guard byte 805D9641) by
// BuildStatic803B44DC_801863B0 and registered with 80186740 and the record 803B44D0.
// Callers: 8 (8018E154, 8018E180, 8018E1B4, 8018F614, 80190DC8, 80190E38, 80190E5C,
// 80190E6C).
void Static803B44DC_801866E8(void) {
    guarded_static(0x805D9641, 0x803B44DC, 0x80186740, 0x803B44D0, 0);
}

// 801886D4 () -> 803B4508, built on first use (guard byte 805D965D) by
// BuildStatic803B4508_80187FA0 and registered with 8018872C and the record 803B44FC.
// 22 direct callers in 8018ECEC-801947D4.
void Static803B4508_801886D4(void) {
    guarded_static(0x805D965D, 0x803B4508, 0x8018872C, 0x803B44FC, 1);
}

// ---------------------------------------------------------------------------------
// Trees

// 80187770 (p, a, b) -> p: 80186E04 (p, a, 0, b). Caller: 801863D4 (in 801863B0).
// Frame 0x10: r31 at +0xC (p). Time: 8, 7.
void BuildTree_80187770(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(8);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(6, G_ARG(2));
    g_set_gpr(5, 0);
    g_set_gpr(31, p);
    g_call(BUILD_80186E04);
    g_charge(7);
    close_frame(&f);
    G_RETURN(p);
}

// The three tree builders (80186E04, 80188CCC, 80189900): (p, a, b, c) -> p:
// SetByte4_80187698 (p, b), the byte at p + 0xC = the byte at c, the byte at p + 0xD =
// the byte at a, then init (p). Frame 0x20: r29 at +0x14 (p), r30 at +0x18 (a), r31 at
// +0x1C (c). Time: 11, 6, 9.
static void build_tree(int which) {
    Frame f;
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    g_charge(11);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, c);
    g_set_gpr(30, a);
    g_set_gpr(4, b);
    g_set_gpr(29, p);
    g_call(SET_BYTE4_80187698);
    g_charge(6);
    uint8_t byte = g_read8(c);
    g_set_gpr(3, p);
    g_write8(p + 0xC, byte);
    byte = g_read8(a);
    g_write8(p + 0xD, byte);
    if (which == 0)
        g_call(TREE_INIT_80186E68);
    else if (which == 1)
        g_call(TREE_INIT_80188D30);
    else
        g_call(TREE_INIT_80189964);
    g_charge(9);
    close_frame(&f);
    G_RETURN(p);
}

// 80186E04: build_tree with TreeInit_80186E68. Caller: 8018778C (in 80187770).
void BuildTree_80186E04(void) { build_tree(0); }

// 80188CCC: build_tree with TreeInit_80188D30. Caller: 8018AA20 (in 8018AA04).
void BuildTree_80188CCC(void) { build_tree(1); }

// 80189900: build_tree with 80189964 (not native). Caller: 8018AA58 (in 8018AA3C).
void BuildTree_80189900(void) { build_tree(2); }

// The two tree inits (80186E68, 80188D30) (t): n = new_node (t, 80238FC8, 0);
// store (t, n); the word at t + 8 = 0; then the word that read_via (t) points at =
// read (t), and the word that read_plus8 (t) points at = read (t) again: the header node
// made to point at itself, by the look of it (a guess). r3 as the last callee leaves it.
// Frame 0x10: r30 at +8 (t), r31 at +0xC (the word read). Time: 10, 3, 4, 3, 3, 3, 8.
typedef struct {
    uint32_t new_node, store, read, read_via, read_plus8;
    uint32_t read_site1, read_site2;
} TreeInit;

static void tree_init(const TreeInit *k) {
    Frame f;
    uint32_t t = G_ARG(0);
    g_charge(10);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(4, TREE_END);
    g_set_gpr(5, 0);
    g_set_gpr(30, t);
    if (k->new_node == NEW_NODE_80186EEC)
        g_call(NEW_NODE_80186EEC);
    else
        g_call(NEW_NODE_80188DB4);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, t);
    if (k->store == STORE_WORD_80186958)
        g_call(STORE_WORD_80186958);
    else
        g_call(STORE_WORD_80188820);
    g_charge(4);
    g_set_gpr(3, t);
    g_write32(t + 8, 0);
    if (k->read == READ_WORD_80186988)
        g_call_from(READ_WORD_80186988, 0x80186EA8u);
    else
        g_call_from(READ_WORD_80188850, 0x80188D70u);
    g_charge(3);
    uint32_t w = g_gpr(3);
    g_set_gpr(31, w);
    g_set_gpr(3, t);
    if (k->read_via == READ_VIA_80186B08)
        g_call(READ_VIA_80186B08);
    else
        g_call(READ_VIA_801889D0);
    g_charge(3);
    g_write32(g_gpr(3), w);
    g_set_gpr(3, t);
    if (k->read == READ_WORD_80186988)
        g_call_from(READ_WORD_80186988, 0x80186EC0u);
    else
        g_call_from(READ_WORD_80188850, 0x80188D88u);
    g_charge(3);
    w = g_gpr(3);
    g_set_gpr(31, w);
    g_set_gpr(3, t);
    if (k->read_plus8 == READ_WORD_PLUS8_80186AE4)
        g_call(READ_WORD_PLUS8_80186AE4);
    else
        g_call(READ_WORD_PLUS8_801889AC);
    g_charge(8);
    g_write32(g_gpr(3), w);
    close_frame(&f);
}

// 80186E68 (t). Caller: 80186E44 (in 80186E04).
void TreeInit_80186E68(void) {
    static const TreeInit k = {NEW_NODE_80186EEC, STORE_WORD_80186958, READ_WORD_80186988,
                               READ_VIA_80186B08, READ_WORD_PLUS8_80186AE4, 0, 0};
    tree_init(&k);
}

// 80188D30 (t). Caller: 80188D0C (in 80188CCC).
void TreeInit_80188D30(void) {
    static const TreeInit k = {NEW_NODE_80188DB4, STORE_WORD_80188820, READ_WORD_80188850,
                               READ_VIA_801889D0, READ_WORD_PLUS8_801889AC, 0, 0};
    tree_init(&k);
}

// The two node makers (80186EEC, 80188DB4) (t, a, b) -> q: q = alloc (t + 0xC, 0x18)
// (r5 as it comes), the word at q + 4 = a, StoreField0C_80187690 (q, b); returns q.
// Frame 0x10: r30 at +8 (a), r31 at +0xC (b, then q). Time: 10, 4, 8.
static void new_node(int which) {
    Frame f;
    uint32_t t = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(10);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(3, t + 0xC);
    g_set_gpr(31, b);
    g_set_gpr(30, a);
    g_set_gpr(4, 0x18);
    if (which == 0)
        g_call(CALL_80187574);
    else
        g_call(CALL_8018A8AC);
    g_charge(4);
    uint32_t q = g_gpr(3);
    g_write32(q + 4, a);
    g_set_gpr(4, b);
    g_set_gpr(31, q);
    g_call(STORE_FIELD0C_80187690);
    g_charge(8);
    close_frame(&f);
    G_RETURN(q);
}

// 80186EEC: new_node with Alloc80196798Second_80187574. Callers: 80186E8C (in 80186E68),
// 80187160 (in 80187130).
void NewTreeNode_80186EEC(void) { new_node(0); }

// 80188DB4: new_node with 8018A8AC (not native). Callers: 80188D54 (in 80188D30),
// 8018A6D4 (in 8018A6A4).
void NewTreeNode_80188DB4(void) { new_node(1); }

// 80189624 (t, node): takes apart the subtree under node: while node is not the end node
// 80238FC8, itself on node's word +8 (one side), then the next node is node's word +0,
// CallEmptyWithSecond_801896AC (t, node + 0x10) and Call8018A8D0At0C_8018945C (t,
// node), and on with the next. r3 as the last callee leaves it. Callers: 80189564 (in
// 8018948C), 80189660 (itself), 801C94A4 (in 801C93D0). Frame 0x20: r28 at +0x10 (t),
// r29 at +0x14 (node), r30 at +0x18 (the next node), r31 at +0x1C (80238FC8). Time:
// 13; per node 2 + 3, 4, 3, 1; 2 for the last test; 9.
void TakeApartTree_80189624(void) {
    Frame f;
    uint32_t t = G_ARG(0), node = G_ARG(1);
    g_charge(13);
    open_frame(&f, 0x20, 28, 0x10);
    g_set_gpr(29, node);
    g_set_gpr(4, 0x80240000);
    g_set_gpr(28, t);
    uint32_t next = node;
    g_set_gpr(30, next);
    g_set_gpr(31, TREE_END);
    for (;;) {
        g_charge(2);
        if (next == TREE_END) break;
        g_charge(3);
        g_set_gpr(4, g_read32(next + 8));
        g_set_gpr(3, t);
        g_call_from(TAKE_APART_80189624, 0x80189660u);
        g_charge(4);
        next = g_read32(next);
        g_set_gpr(30, next);
        g_set_gpr(3, t);
        g_set_gpr(4, node + 0x10);
        g_call_from(CALL_EMPTY_801896AC, 0x80189670u);
        g_charge(3);
        g_set_gpr(3, t);
        g_set_gpr(4, node);
        g_call_from(CALL_8018945C, 0x8018967Cu);
        g_charge(1);
        node = next;
        g_set_gpr(29, node);
    }
    g_charge(9);
    close_frame(&f);
}

// ---------------------------------------------------------------------------------
// Others

// 80186C30 (a, b, c): CopyWordThenStep_80186CD0 (frame + 8, c, 0), then n =
// 801DB7E4 (b, ReadWord_80186CC8 (frame + 8)), ReturnSecond_80186BB0 (b, n + 0x10),
// Call80187550At0C_80186960 (b, n) and CopyWordReturnP_80186BFC (a, c), whose r3 it
// leaves. What 801DB7E4 does is not read here. Callers: 80186A2C (in 80186990),
// 801878C4 (in 80187890). Frame 0x20: r28 at +0x10 (a), r29 at +0x14 (b), r30 at +0x18
// (c), r31 at +0x1C (n); a temporary word at +8. Time: 14, 2, 4, 4, 3, 3, 9.
void Remove_80186C30(void) {
    Frame f;
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    g_charge(14);
    open_frame(&f, 0x20, 28, 0x10);
    g_set_gpr(30, c);
    g_set_gpr(5, 0);
    g_set_gpr(29, b);
    g_set_gpr(4, c);
    g_set_gpr(28, a);
    g_set_gpr(3, f.frame + 8);
    g_call(COPY_STEP_80186CD0);
    g_charge(2);
    g_set_gpr(3, f.frame + 8);
    g_call(READ_WORD_80186CC8);
    g_charge(4);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, b);
    g_call(CALL_801DB7E4);
    g_charge(4);
    uint32_t n = g_gpr(3);
    g_set_gpr(31, n);
    g_set_gpr(3, b);
    g_set_gpr(4, n + 0x10);
    g_call(RETURN_SECOND_80186BB0);
    g_charge(3);
    g_set_gpr(3, b);
    g_set_gpr(4, n);
    g_call(CALL_80186960);
    g_charge(3);
    g_set_gpr(3, a);
    g_set_gpr(4, c);
    g_call(COPY_WORD_80186BFC);
    g_charge(9);
    close_frame(&f);
}

// 80187890 (p, a, b): Remove_80186C30 (p, a, CopyWordReturnP_80186BFC (frame + 8, b)),
// whose r3 it leaves. Caller: 801865B0 (in 80186564). Frame 0x20: r30 at +0x18 (p),
// r31 at +0x1C (a); the temporary at +8. Time: 10, 4, 7.
void RemoveVia80186BFC_80187890(void) {
    Frame f;
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(10);
    open_frame(&f, 0x20, 30, 0x18);
    g_set_gpr(31, a);
    g_set_gpr(4, b);
    g_set_gpr(30, p);
    g_set_gpr(3, f.frame + 8);
    g_call(COPY_WORD_80186BFC);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, p);
    g_set_gpr(4, a);
    g_call(CALL_80186C30);
    g_charge(7);
    close_frame(&f);
}

// 801877A8 (p): 80186F40 (frame + 8), CopyWordAndByte_80187950 (frame + 0x10, frame + 8),
// then CopyWordAndByte4_8018790C (p, frame + 0x10, frame + 0x14), whose r3 it leaves.
// Temporaries in the frame at +8 and +0x10..0x17, written by the callees. Caller:
// 8018649C (in 801863FC). Frame 0x20: r31 at +0x1C (p). Time: 7, 3, 4, 6.
void Copy80186F40Result_801877A8(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(7);
    open_frame(&f, 0x20, 31, 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, f.frame + 8);
    g_call(CALL_80186F40);
    g_charge(3);
    g_set_gpr(3, f.frame + 0x10);
    g_set_gpr(4, f.frame + 8);
    g_call(COPY_BYTE_80187950);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, f.frame + 0x10);
    g_set_gpr(5, f.frame + 0x14);
    g_call(COPY_BYTE4_8018790C);
    g_charge(6);
    close_frame(&f);
}

// 801879DC (p, a, b, c) -> p: the words at p + 0, 4, 8 = a, b, c, then 801861DC (p) (it
// calls through a pointer; not read further). Caller: 80186470 (in 801863FC). Frame
// 0x10: r31 at +0xC (p). Time: 9, 7.
void SetThreeThen801861DC_801879DC(void) {
    Frame f;
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    g_charge(9);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_write32(p, a);
    g_write32(p + 4, b);
    g_write32(p + 8, c);
    g_call(CALL_801861DC);
    g_charge(7);
    close_frame(&f);
    G_RETURN(p);
}

// 80187A58 (p, n) -> p: Call801968E4_80187A18 (p, n) when p is not 0 and n (a signed
// half) is above 0. Caller: 801865C8 (in 80186564). Frame 0x10: r31 at +0xC (p). Time:
// 6; 2 when p is not 0; 1 before the call; 7.
void Call80187A18IfPositive_80187A58(void) {
    Frame f;
    uint32_t p = G_ARG(0), n = G_ARG(1);
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(2);
        if ((int16_t)n > 0) {
            g_charge(1);
            g_call(CALL_80187A18);
        }
    }
    g_charge(7);
    close_frame(&f);
    G_RETURN(p);
}

// 80188494 (a, b, c) -> 1 or 0: 0 when Word8IsZero_8018B800 (c) gives a low byte not 0;
// otherwise walks c with an iterator of two words at frame + 0x14 (started by
// NothingReturnSelf_8018B7CC and CopyWordReturnSelf_8018B790 from
// StoreWordAtWord4ReturnSelf_8018B710 (frame + 0x10, c)) against an end made by
// StoreWord4ReturnSelf_8018B400 (frame + 8, c), while WordsDiffer_8018B5BC (iterator,
// end) gives a low byte not 0: for each element 80188348 (a, b, the word at
// ReadWordPlus8_8018B784 (iterator)) (which can call this function again), the result
// staying 1 only while every call gives a low byte not 0; the walk stops when the
// element's word is -2, and steps with PostStep_8018B6B0 (frame + 0xC, iterator, 0)
// otherwise. What the elements are is not known. Caller: 8018845C (in 80188348).
// Frame 0x30: stmw r27-r31 at +0x1C (r27 = a, r28 = b, r29 = c, r30 = the result,
// r31 = the step's result); temporaries at +8, +0xC, +0x10, +0x14. Time: 20, 2; then
// 2, 4, 3, 1; per pass 3, 3, 2 and 3, 5, 2 (+ 2, + 1), 3, 3, 4; 17.
void AllElementsPass80188348_80188494(void) {
    Frame f;
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    g_charge(20);
    open_frame(&f, 0x30, 27, 0x1C);
    uint32_t it = f.frame + 0x14;
    g_set_gpr(29, c);
    g_set_gpr(27, a);
    g_set_gpr(28, b);
    uint32_t result = 0;
    g_set_gpr(30, result);
    g_set_gpr(3, c);
    g_call(WORD8_ZERO_8018B800);
    g_charge(2);
    if (low_byte(g_gpr(3)) == 0) {
        g_charge(2);
        g_set_gpr(3, it);
        g_call(NOTHING_8018B7CC);
        g_charge(4);
        g_set_gpr(4, c);
        g_set_gpr(3, f.frame + 0x10);
        result = 1;
        g_set_gpr(30, result);
        g_call(STORE_AT4_8018B710);
        g_charge(3);
        g_set_gpr(3, it);
        g_set_gpr(4, f.frame + 0x10);
        g_call(COPY_WORD_8018B790);
        g_charge(1);
        for (;;) {
            g_charge(3);
            g_set_gpr(4, c);
            g_set_gpr(3, f.frame + 8);
            g_call_from(PREV_8018B400, 0x80188550u);
            g_charge(3);
            g_set_gpr(3, it);
            g_set_gpr(4, f.frame + 8);
            g_call_from(WORDS_DIFFER_8018B5BC, 0x8018855Cu);
            g_charge(2);
            if (low_byte(g_gpr(3)) == 0) break;
            g_charge(3);
            g_set_gpr(3, it);
            g_set_gpr(31, 0);
            g_call_from(READ_PLUS8_8018B784, 0x801884F4u);
            g_charge(5);
            uint32_t elem = g_gpr(3);
            g_set_gpr(4, elem);
            g_set_gpr(3, a);
            g_set_gpr(5, g_read32(elem));
            g_set_gpr(4, b);
            g_call_from(CALL_80188348, 0x80188508u);
            uint32_t r31 = 0;
            g_charge(2);
            if (low_byte(g_gpr(3)) != 0) {
                g_charge(2);
                if (low_byte(result) != 0) {
                    g_charge(1);
                    r31 = 1;
                }
            }
            g_set_gpr(31, r31);
            g_charge(3);
            result = r31;
            g_set_gpr(30, result);
            g_set_gpr(3, it);
            g_call_from(READ_PLUS8_8018B784, 0x80188528u);
            g_charge(3);
            if ((int32_t)g_read32(g_gpr(3)) == TAG_ANY) break;
            g_charge(4);
            g_set_gpr(3, f.frame + 0xC);
            g_set_gpr(4, it);
            g_set_gpr(5, 0);
            g_call_from(STEP_8018B6B0, 0x80188544u);
        }
    }
    g_charge(17);
    close_frame(&f);
    G_RETURN(result);
}
