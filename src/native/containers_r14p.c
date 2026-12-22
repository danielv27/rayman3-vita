// Round 14 batch p, part 1: functions of 801C93D0-801D14A4 that call other game
// functions. Most work on containers: sorted trees whose nodes link through +0 and +8
// and end at the node 80238FC8 (the same end node as in calls_r11k.c), arrays of string
// pointers (each element the address of a copy made with 80196798, or the shared empty
// string whose address is the word at 805D83A8), and objects with a table address at +0
// that are torn down. What the containers hold is not known; that they are C++
// standard-library containers (a map, a vector of strings) is a guess from the shape
// of the code (the end node, a frame pointer kept for exception handling in 801CC27C
// and 801CC33C), not checked.
//
// Callees named by what they do here, by their arguments: 80196798 (n) -> a new block
// of n bytes; 801967E0 and 801968E4 (p) give a block back; 8019699C (to, from, n)
// copies; 800187A0 is strlen (its symbol). The others are named by address.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `lmw`/`stmw` 11.
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds the original's stack frame on every path (the back
// chain at sp - size, the return address g_lr() at sp + 4, the saved registers in their
// slots, r1 at the frame during the calls); the callee-saved registers hold during each
// call what the original has in them; temporaries whose address goes to a callee are
// written where the original writes them; at the end the saved registers are loaded back
// from their slots, as the original does, and r1 is put back. Every call names its site
// (g_call_from): many callees here are called from more than one place, or in a loop.
// Argument registers the original does not set before a call are left as the previous
// callee left them. Functions whose r3 is whatever the last callee or load leaves are
// declared INT and leave it so.
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRLEN_800187A0 = 0x800187A0,       // strlen (its symbol)
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    TREE_CALL_80187598 = 0x80187598,    // (tree) -> the address of its first word's target
    ITER_NOT_EQUAL_8018764C = 0x8018764C,  // (&a, &b) -> byte: nonzero when a != b
                                        // (a guess from its use as a loop test)
    TREE_CALL_80188EE4 = 0x80188EE4,
    TREE_CALL_80189040 = 0x80189040,
    TREE_CALL_80189064 = 0x80189064,
    TREE_CALL_80189084 = 0x80189084,
    TREE_CALL_80189134 = 0x80189134,
    TREE_CALL_80189158 = 0x80189158,
    TREE_CALL_8018918C = 0x8018918C,
    TREE_CALL_8018922C = 0x8018922C,
    TREE_CALL_801892AC = 0x801892AC,
    TREE_CALL_801892B4 = 0x801892B4,
    TREE_CALL_80189320 = 0x80189320,
    TREE_CALL_80189484 = 0x80189484,
    TREE_CALL_801895E0 = 0x801895E0,
    TREE_CALL_80189604 = 0x80189604,
    TREE_CALL_80189624 = 0x80189624,
    TREE_CALL_801896D4 = 0x801896D4,
    TREE_CALL_801896F8 = 0x801896F8,
    TREE_CALL_8018972C = 0x8018972C,
    TREE_CALL_801897CC = 0x801897CC,
    TREE_CALL_8018984C = 0x8018984C,
    TREE_CALL_80189854 = 0x80189854,
    TREE_CALL_801898C0 = 0x801898C0,
    CALL_8018AFA8 = 0x8018AFA8,
    CALL_8018B010 = 0x8018B010,
    DESTROY_80194B70 = 0x80194B70,      // (p, -1): called on each element in 801CF2F4
    NEW_80196798 = 0x80196798,          // (n) -> a new block of n bytes
    FREE_801967E0 = 0x801967E0,         // (p): gives a block back
    DELETE_801968E4 = 0x801968E4,       // (p): gives a block back
    COPY_8019699C = 0x8019699C,         // (to, from, n)
    CALL_801976A8 = 0x801976A8,
    CALL_801ABC14 = 0x801ABC14,
    BASE_DESTROY_801AC478 = 0x801AC478, // (p, 0): run at the end of 801CF2F4
    CALL_801AC744 = 0x801AC744,
    CALL_801ADA18 = 0x801ADA18,
    CALL_801ADB58 = 0x801ADB58,
    CALL_801B4D50 = 0x801B4D50,
    TREE_DESTROY_801CDC00 = 0x801CDC00, // in this batch (recursive)
    TREE_CALL_801CDBE4 = 0x801CDBE4,
    TREE_CALL_801CDBF0 = 0x801CDBF0,
    TREE_CALL_801CDBF8 = 0x801CDBF8,
    CALL_801CDD7C = 0x801CDD7C,
    CALL_801CDD80 = 0x801CDD80,
    CALL_801CDDA4 = 0x801CDDA4,
    TREE_CALL_801CDDA8 = 0x801CDDA8,
    TREE_CALL_801CDDB4 = 0x801CDDB4,
    TREE_CALL_801CDE68 = 0x801CDE68,
    TREE_CALL_801CDED8 = 0x801CDED8,
    TREE_CALL_801CDEE4 = 0x801CDEE4,
    TREE_CALL_801CDEF4 = 0x801CDEF4,
    TREE_CALL_801CDEFC = 0x801CDEFC,
    CALL_801D1290 = 0x801D1290,

    TREE_END = 0x80238FC8,              // the end node of the trees here
    HI_80240000 = 0x80240000,           // the `lis` half of TREE_END, left in r4
    EMPTY_STRING_805D83A8 = 0x805D83A8, // .sbss word: the shared empty string's address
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

// stw rN to its slot / lwz rN from it.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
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

// The callee-saved registers first..31 as the original has them at a call.
static void put_regs(const uint32_t *r, int first) {
    for (int n = first; n <= 31; n++) g_set_gpr(n, r[n]);
}

// ---------------------------------------------------------------------------------
// Clearing a tree (three copies of one shape, for three kinds of tree)

// 801C93D0 (tree): empties a tree. The words at frame + 0x18 and + 0x1C are two
// iterators (the tree's first word and the word it points to: by the look, the end and
// the first node). When 8018984C (tree) gives 0, or the range is found not to be the
// whole tree (8018764C on 801898C0's and 80189854's results), the nodes are taken out
// one by one: 801897CC (&tmp, &it, 0) steps, 8018972C (&tmp2, tree, &tmp) erases, until
// it reaches the end; 801896F8 (frame + 0x20, &it) at the end. Otherwise all at once:
// 80189624 (tree, the word at 801896D4 (tree)) frees the nodes, 80187598 (tree)'s
// target is set to the end node, word +8 = 0, then 80189604's and 801895E0's targets
// (tree) are set to 80189484 (tree) each, and 801898C0 (frame + 0x20, tree). Which is
// erase(begin, end) of a C++ map is a guess. r3 is left as the last callee leaves it.
// Frame 0x30: r31 at +0x2C, r30 at +0x28 (= tree during the calls; r31 = the end node,
// then 80189484's results, on the all-at-once path). Caller: 801C93BC (in 801C93AC).
// Time: 12; 2 (+ 3 + 3 + 2 (+ 3 + 3 + 2 (+ 1))); each step 4 + 4; each test 3 + 2;
// after the loop 3 + 1; all at once 2, 4, 4, 5, 3, 3, 3, 4; then 7.
void TreeClear_801C93D0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_reg(31, fr + 0x2C);
    save_reg(30, fr + 0x28);
    g_set_gpr(30, p);
    g_write32(fr + 0x18, g_read32(p));
    uint32_t first = g_read32(p);
    g_set_gpr(4, first);
    g_write32(fr + 0x1C, g_read32(first));
    g_charge(12);
    g_call_from(TREE_CALL_8018984C, 0x801C93FCu);
    g_charge(2);
    if (g_gpr(3) == 0) goto test;
    g_charge(3);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 8);
    g_call_from(TREE_CALL_801898C0, 0x801C9410u);
    g_charge(3);
    g_set_gpr(3, fr + 0x1C);
    g_set_gpr(4, fr + 8);
    g_call_from(ITER_NOT_EQUAL_8018764C, 0x801C941Cu);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) goto test;
    g_charge(3);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0xC);
    g_call_from(TREE_CALL_80189854, 0x801C9430u);
    g_charge(3);
    g_set_gpr(3, fr + 0x18);
    g_set_gpr(4, fr + 0xC);
    g_call_from(ITER_NOT_EQUAL_8018764C, 0x801C943Cu);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) goto all_at_once;
    g_charge(1);
    goto test;
step:
    g_charge(4);
    g_set_gpr(3, fr + 0x14);
    g_set_gpr(4, fr + 0x1C);
    g_set_gpr(5, 0);
    g_call_from(TREE_CALL_801897CC, 0x801C9458u);
    g_charge(4);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0x10);
    g_set_gpr(5, fr + 0x14);
    g_call_from(TREE_CALL_8018972C, 0x801C9468u);
test:
    g_charge(3);
    g_set_gpr(3, fr + 0x1C);
    g_set_gpr(4, fr + 0x18);
    g_call_from(ITER_NOT_EQUAL_8018764C, 0x801C9474u);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) goto step;
    g_charge(3);
    g_set_gpr(3, fr + 0x20);
    g_set_gpr(4, fr + 0x1C);
    g_call_from(TREE_CALL_801896F8, 0x801C9488u);
    g_charge(1);
    goto done;
all_at_once:
    g_charge(2);
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_801896D4, 0x801C9494u);
    g_charge(4);
    {
        uint32_t at = g_gpr(3);
        g_set_gpr(3, p);
        g_set_gpr(4, g_read32(at));
    }
    g_call_from(TREE_CALL_80189624, 0x801C94A4u);
    g_charge(4);
    g_set_gpr(4, HI_80240000);
    g_set_gpr(3, p);
    g_set_gpr(31, TREE_END);
    g_call_from(TREE_CALL_80187598, 0x801C94B4u);
    g_charge(5);
    g_write32(g_gpr(3), TREE_END);
    g_set_gpr(3, p);
    g_write32(p + 8, 0);
    g_call_from(TREE_CALL_80189484, 0x801C94C8u);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_80189604, 0x801C94D4u);
    g_charge(3);
    g_write32(g_gpr(3), g_gpr(31));
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_80189484, 0x801C94E0u);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_801895E0, 0x801C94ECu);
    g_charge(4);
    g_write32(g_gpr(3), g_gpr(31));
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0x20);
    g_call_from(TREE_CALL_801898C0, 0x801C94FCu);
done:
    g_charge(7);
    load_reg(31, fr + 0x2C);
    load_reg(30, fr + 0x28);
    g_set_gpr(1, sp);
}

// 801C9550 (tree): 801C93D0's shape for another kind of tree, with its own callees
// (801892AC, 80189320, 801892B4, 8018922C, 8018918C, 80189158; 80189134, 80189084,
// 80187598, 80188EE4, 80189064, 80189040) and 8018764C as the test. Frame, registers and
// time as there. Caller: 801C9530 (in 801C9518).
void TreeClear_801C9550(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_reg(31, fr + 0x2C);
    save_reg(30, fr + 0x28);
    g_set_gpr(30, p);
    g_write32(fr + 0x18, g_read32(p));
    uint32_t first = g_read32(p);
    g_set_gpr(4, first);
    g_write32(fr + 0x1C, g_read32(first));
    g_charge(12);
    g_call_from(TREE_CALL_801892AC, 0x801C957Cu);
    g_charge(2);
    if (g_gpr(3) == 0) goto test;
    g_charge(3);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 8);
    g_call_from(TREE_CALL_80189320, 0x801C9590u);
    g_charge(3);
    g_set_gpr(3, fr + 0x1C);
    g_set_gpr(4, fr + 8);
    g_call_from(ITER_NOT_EQUAL_8018764C, 0x801C959Cu);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) goto test;
    g_charge(3);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0xC);
    g_call_from(TREE_CALL_801892B4, 0x801C95B0u);
    g_charge(3);
    g_set_gpr(3, fr + 0x18);
    g_set_gpr(4, fr + 0xC);
    g_call_from(ITER_NOT_EQUAL_8018764C, 0x801C95BCu);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) goto all_at_once;
    g_charge(1);
    goto test;
step:
    g_charge(4);
    g_set_gpr(3, fr + 0x14);
    g_set_gpr(4, fr + 0x1C);
    g_set_gpr(5, 0);
    g_call_from(TREE_CALL_8018922C, 0x801C95D8u);
    g_charge(4);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0x10);
    g_set_gpr(5, fr + 0x14);
    g_call_from(TREE_CALL_8018918C, 0x801C95E8u);
test:
    g_charge(3);
    g_set_gpr(3, fr + 0x1C);
    g_set_gpr(4, fr + 0x18);
    g_call_from(ITER_NOT_EQUAL_8018764C, 0x801C95F4u);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) goto step;
    g_charge(3);
    g_set_gpr(3, fr + 0x20);
    g_set_gpr(4, fr + 0x1C);
    g_call_from(TREE_CALL_80189158, 0x801C9608u);
    g_charge(1);
    goto done;
all_at_once:
    g_charge(2);
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_80189134, 0x801C9614u);
    g_charge(4);
    {
        uint32_t at = g_gpr(3);
        g_set_gpr(3, p);
        g_set_gpr(4, g_read32(at));
    }
    g_call_from(TREE_CALL_80189084, 0x801C9624u);
    g_charge(4);
    g_set_gpr(4, HI_80240000);
    g_set_gpr(3, p);
    g_set_gpr(31, TREE_END);
    g_call_from(TREE_CALL_80187598, 0x801C9634u);
    g_charge(5);
    g_write32(g_gpr(3), TREE_END);
    g_set_gpr(3, p);
    g_write32(p + 8, 0);
    g_call_from(TREE_CALL_80188EE4, 0x801C9648u);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_80189064, 0x801C9654u);
    g_charge(3);
    g_write32(g_gpr(3), g_gpr(31));
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_80188EE4, 0x801C9660u);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_80189040, 0x801C966Cu);
    g_charge(4);
    g_write32(g_gpr(3), g_gpr(31));
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0x20);
    g_call_from(TREE_CALL_80189320, 0x801C967Cu);
done:
    g_charge(7);
    load_reg(31, fr + 0x2C);
    load_reg(30, fr + 0x28);
    g_set_gpr(1, sp);
}

// 801CDA9C (tree): 801C93D0's shape for a third kind of tree, with its own callees
// (801CDEF4, 801CDEE4, 801CDED8, 801CDE68, 801CDDB4, 801CDEFC; 801CDDA8, then
// 801CDC00 (tree, the word at 801CDDA8 (tree)) to free the nodes, 80187598, 801CDBF0,
// 801CDBF8, 801CDBE4) and 8018764C as the test. Frame, registers and time as there.
// Callers: none direct (reached through a pointer).
void TreeClear_801CDA9C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_reg(31, fr + 0x2C);
    save_reg(30, fr + 0x28);
    g_set_gpr(30, p);
    g_write32(fr + 0x18, g_read32(p));
    uint32_t first = g_read32(p);
    g_set_gpr(4, first);
    g_write32(fr + 0x1C, g_read32(first));
    g_charge(12);
    g_call_from(TREE_CALL_801CDEF4, 0x801CDAC8u);
    g_charge(2);
    if (g_gpr(3) == 0) goto test;
    g_charge(3);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 8);
    g_call_from(TREE_CALL_801CDEE4, 0x801CDADCu);
    g_charge(3);
    g_set_gpr(3, fr + 0x1C);
    g_set_gpr(4, fr + 8);
    g_call_from(ITER_NOT_EQUAL_8018764C, 0x801CDAE8u);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) goto test;
    g_charge(3);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0xC);
    g_call_from(TREE_CALL_801CDED8, 0x801CDAFCu);
    g_charge(3);
    g_set_gpr(3, fr + 0x18);
    g_set_gpr(4, fr + 0xC);
    g_call_from(ITER_NOT_EQUAL_8018764C, 0x801CDB08u);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) goto all_at_once;
    g_charge(1);
    goto test;
step:
    g_charge(4);
    g_set_gpr(3, fr + 0x14);
    g_set_gpr(4, fr + 0x1C);
    g_set_gpr(5, 0);
    g_call_from(TREE_CALL_801CDE68, 0x801CDB24u);
    g_charge(4);
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0x10);
    g_set_gpr(5, fr + 0x14);
    g_call_from(TREE_CALL_801CDDB4, 0x801CDB34u);
test:
    g_charge(3);
    g_set_gpr(3, fr + 0x1C);
    g_set_gpr(4, fr + 0x18);
    g_call_from(ITER_NOT_EQUAL_8018764C, 0x801CDB40u);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) goto step;
    g_charge(3);
    g_set_gpr(3, fr + 0x20);
    g_set_gpr(4, fr + 0x1C);
    g_call_from(TREE_CALL_801CDEFC, 0x801CDB54u);
    g_charge(1);
    goto done;
all_at_once:
    g_charge(2);
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_801CDDA8, 0x801CDB60u);
    g_charge(4);
    {
        uint32_t at = g_gpr(3);
        g_set_gpr(3, p);
        g_set_gpr(4, g_read32(at));
    }
    g_call_from(TREE_DESTROY_801CDC00, 0x801CDB70u);
    g_charge(4);
    g_set_gpr(4, HI_80240000);
    g_set_gpr(3, p);
    g_set_gpr(31, TREE_END);
    g_call_from(TREE_CALL_80187598, 0x801CDB80u);
    g_charge(5);
    g_write32(g_gpr(3), TREE_END);
    g_set_gpr(3, p);
    g_write32(p + 8, 0);
    g_call_from(TREE_CALL_801CDBF0, 0x801CDB94u);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_801CDBF8, 0x801CDBA0u);
    g_charge(3);
    g_write32(g_gpr(3), g_gpr(31));
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_801CDBF0, 0x801CDBACu);
    g_charge(3);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, p);
    g_call_from(TREE_CALL_801CDBE4, 0x801CDBB8u);
    g_charge(4);
    g_write32(g_gpr(3), g_gpr(31));
    g_set_gpr(4, p);
    g_set_gpr(3, fr + 0x20);
    g_call_from(TREE_CALL_801CDEE4, 0x801CDBC8u);
done:
    g_charge(7);
    load_reg(31, fr + 0x2C);
    load_reg(30, fr + 0x28);
    g_set_gpr(1, sp);
}

// 801CDC00 (tree, node): frees node and everything below it. Each node's word +8 leads
// down and word +0 along; every chain is walked to the end node 80238FC8. The original
// has its recursion unrolled eight levels deep, each level holding its node and the
// next in a pair of callee-saved registers (r30/r31 the outermost, then r26/r27, r24/r25,
// r22/r23, r20/r21, r18/r19, r16/r17, r14/r15 the innermost), and calls itself from the
// innermost level. What each level does with a node after its chain is done: the
// innermost calls 801CDDA4 (tree, node + 0x10) and 801CDD80 (tree, node); the next
// 801CDD7C (node + 0x10) and 801B4D50 (tree + 0xC, node, 1); the six outer ones give the
// node back with 801967E0. Why the levels differ is not known (the nodes at the bottom
// are another kind, perhaps). r3 is left as the last callee leaves it. Frame 0x50,
// r14-r31 saved by stmw at +8; r28 = the end node, r29 = tree during every call.
// Callers: 801CDB70 (in 801CDA9C), itself (801CDC84), 801CEBF0 (in 801CEAB0). Time:
// 20; each test 2; each level's start 3; innermost 3 + 4 + 3 + 1; next 3 + 4 + 1;
// the six outer 3 + 1 each after their chain; 16 at the end.
void TreeDestroy_801CDC00(void) {
    uint32_t r[32];
    for (int n = 14; n <= 31; n++) r[n] = g_gpr(n);
    uint32_t sp = enter_frame(0x50), fr = sp - 0x50;
    save_regs_from(14, fr + 8);
    r[30] = G_ARG(1);
    g_set_gpr(4, HI_80240000);
    r[29] = G_ARG(0);
    r[31] = r[30];
    r[28] = TREE_END;
    g_charge(20);
    for (;;) {
        g_charge(2);
        if (r[31] == TREE_END) break;
        g_charge(3);
        r[26] = g_read32(r[31] + 8);
        r[27] = r[26];
        for (;;) {
            g_charge(2);
            if (r[27] == TREE_END) break;
            g_charge(3);
            r[24] = g_read32(r[27] + 8);
            r[25] = r[24];
            for (;;) {
                g_charge(2);
                if (r[25] == TREE_END) break;
                g_charge(3);
                r[22] = g_read32(r[25] + 8);
                r[23] = r[22];
                for (;;) {
                    g_charge(2);
                    if (r[23] == TREE_END) break;
                    g_charge(3);
                    r[20] = g_read32(r[23] + 8);
                    r[21] = r[20];
                    for (;;) {
                        g_charge(2);
                        if (r[21] == TREE_END) break;
                        g_charge(3);
                        r[18] = g_read32(r[21] + 8);
                        r[19] = r[18];
                        for (;;) {
                            g_charge(2);
                            if (r[19] == TREE_END) break;
                            g_charge(3);
                            r[16] = g_read32(r[19] + 8);
                            r[17] = r[16];
                            for (;;) {
                                g_charge(2);
                                if (r[17] == TREE_END) break;
                                g_charge(3);
                                r[14] = g_read32(r[17] + 8);
                                r[15] = r[14];
                                for (;;) {
                                    g_charge(2);
                                    if (r[15] == TREE_END) break;
                                    g_charge(3);
                                    g_set_gpr(4, g_read32(r[15] + 8));
                                    g_set_gpr(3, r[29]);
                                    put_regs(r, 14);
                                    g_call_from(TREE_DESTROY_801CDC00, 0x801CDC84u);
                                    g_charge(4);
                                    r[15] = g_read32(r[15]);
                                    g_set_gpr(3, r[29]);
                                    g_set_gpr(4, r[14] + 0x10);
                                    put_regs(r, 14);
                                    g_call_from(CALL_801CDDA4, 0x801CDC94u);
                                    g_charge(3);
                                    g_set_gpr(3, r[29]);
                                    g_set_gpr(4, r[14]);
                                    g_call_from(CALL_801CDD80, 0x801CDCA0u);
                                    g_charge(1);
                                    r[14] = r[15];
                                }
                                g_charge(3);
                                r[17] = g_read32(r[17]);
                                g_set_gpr(3, r[16] + 0x10);
                                put_regs(r, 14);
                                g_call_from(CALL_801CDD7C, 0x801CDCB8u);
                                g_charge(4);
                                g_set_gpr(4, r[16]);
                                g_set_gpr(3, r[29] + 0xC);
                                g_set_gpr(5, 1);
                                g_call_from(CALL_801B4D50, 0x801CDCC8u);
                                g_charge(1);
                                r[16] = r[17];
                            }
                            g_charge(3);
                            r[19] = g_read32(r[19]);
                            g_set_gpr(3, r[18]);
                            put_regs(r, 14);
                            g_call_from(FREE_801967E0, 0x801CDCE0u);
                            g_charge(1);
                            r[18] = r[19];
                        }
                        g_charge(3);
                        r[21] = g_read32(r[21]);
                        g_set_gpr(3, r[20]);
                        put_regs(r, 14);
                        g_call_from(FREE_801967E0, 0x801CDCF8u);
                        g_charge(1);
                        r[20] = r[21];
                    }
                    g_charge(3);
                    r[23] = g_read32(r[23]);
                    g_set_gpr(3, r[22]);
                    put_regs(r, 14);
                    g_call_from(FREE_801967E0, 0x801CDD10u);
                    g_charge(1);
                    r[22] = r[23];
                }
                g_charge(3);
                r[25] = g_read32(r[25]);
                g_set_gpr(3, r[24]);
                put_regs(r, 14);
                g_call_from(FREE_801967E0, 0x801CDD28u);
                g_charge(1);
                r[24] = r[25];
            }
            g_charge(3);
            r[27] = g_read32(r[27]);
            g_set_gpr(3, r[26]);
            put_regs(r, 14);
            g_call_from(FREE_801967E0, 0x801CDD40u);
            g_charge(1);
            r[26] = r[27];
        }
        g_charge(3);
        r[31] = g_read32(r[31]);
        g_set_gpr(3, r[30]);
        put_regs(r, 14);
        g_call_from(FREE_801967E0, 0x801CDD58u);
        g_charge(1);
        r[30] = r[31];
    }
    g_charge(16);
    load_regs_from(14, fr + 8);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Owned blocks, string arrays

// 801CBB0C (&q): when q (the word at the argument) is not null, gives back q's block at
// +8 (801968E4), calls 8018AFA8 (q's word +0, 1) when that word is not null, and
// 8018B010 (q); then the word at the argument = 0 (on every path). r3 is left as it
// comes on the null path, as the last callee leaves it otherwise. Frame 0x10: r31 at
// +0xC (= q), r30 at +8 (= the argument). Caller: 801C9538 (in 801C9518). Time: 9;
// q not null: 1, 2, 3, (2,) 2; then 9.
void ReleaseOwned_801CBB0C(void) {
    uint32_t pq = G_ARG(0);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    save_reg(30, fr + 8);
    g_set_gpr(30, pq);
    uint32_t q = g_read32(pq);
    g_set_gpr(31, q);
    g_charge(9);
    if (q != 0) {
        g_charge(1);
        g_charge(2);
        g_set_gpr(3, g_read32(q + 8));
        g_call_from(DELETE_801968E4, 0x801CBB38u);
        g_charge(3);
        uint32_t w = g_read32(q);
        g_set_gpr(3, w);
        if (w != 0) {
            g_charge(2);
            g_set_gpr(4, 1);
            g_call_from(CALL_8018AFA8, 0x801CBB4Cu);
        }
        g_charge(2);
        g_set_gpr(3, q);
        g_call_from(CALL_8018B010, 0x801CBB54u);
    }
    g_charge(9);
    g_write32(pq, 0);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 801CC27C (_, to, n, &s): n elements from `to` on made copies of the string s (the word
// at the fourth argument), without giving anything back; a null element address is
// skipped (counted, not written). A construct-n-copies of an array of strings, by the
// look. Before each element's copy the frame's own address is written at frame + 0x1C
// (the original keeps r31 = the frame for exception handling; the handler, at 801CC300,
// is not reached by any normal path and is not written). r3 is left as the last load or
// callee leaves it. Frame 0x40: r26-r31 saved by stmw at +0x28; r26 = the element, r27
// = the count left, r28 = &s, r29 = s, r30 = the length, r31 = the frame. Callers:
// 801CBF9C, 801CC04C (in 801CBEEC). Time: 19; per element 2 (test), 2, (4, strlen
// 1 + 2 or 1, 3, empty 3 / copy 2 + 5 + 1,) 2; the last test 2; 18.
void FillNStrings_801CC27C(void) {
    uint32_t r[32];
    for (int n = 26; n <= 31; n++) r[n] = g_gpr(n);
    uint32_t sp = enter_frame(0x40), fr = sp - 0x40;
    save_regs_from(26, fr + 0x28);
    r[31] = fr;
    r[26] = G_ARG(1);
    r[27] = G_ARG(2);
    r[28] = G_ARG(3);
    g_charge(19);
    for (;;) {
        g_charge(2);
        if (r[27] == 0) break;
        g_charge(2);
        if (r[26] != 0) {
            g_charge(4);
            uint32_t s = g_read32(r[28]);
            g_set_gpr(3, s);
            g_write32(r[31] + 0x1C, fr);
            uint32_t len;
            if (s != 0) {
                g_charge(1);
                put_regs(r, 26);
                g_call_from(STRLEN_800187A0, 0x801CC2B8u);
                g_charge(2);
                len = g_gpr(3) & 0xFFFF;
            } else {
                g_charge(1);
                len = 0;
            }
            g_charge(3);
            r[30] = len;
            r[29] = g_read32(r[28]);
            if (len == 0) {
                g_charge(3);
                g_write32(r[26], g_read32(EMPTY_STRING_805D83A8));
            } else {
                g_charge(2);
                g_set_gpr(3, len + 1);
                put_regs(r, 26);
                g_call_from(NEW_80196798, 0x801CC2E4u);
                g_charge(5);
                g_write32(r[26], g_gpr(3));
                g_set_gpr(4, r[29]);
                g_set_gpr(5, len + 1);
                g_set_gpr(3, g_read32(r[26]));
                g_call_from(COPY_8019699C, 0x801CC2F8u);
                g_charge(1);
            }
        }
        g_charge(2);
        r[27] -= 1;
        r[26] += 4;
    }
    g_charge(18);
    load_regs_from(26, fr + 0x28);
    g_set_gpr(1, sp);
}

// 801CC33C (_, first, last, to) -> the address after the last element written: each
// string of [first, last) copied to the next element from `to` on (a null element
// address is skipped), as 801CC27C makes each copy. A copy-construct of an array of
// strings, by the look. Frame 0x40: r26-r31 saved by stmw at +0x28; r26 = the source
// element, r27 = last, r28 = the element written, r29 = the string, r30 = its length,
// r31 = the frame; the frame's address written at frame + 0x1C before each copy.
// Callers: 801CBF84, 801CBFB0, 801CC02C, 801CC078 (in 801CBEEC). Time: 19; per element
// 2 (test), 2, (4, strlen 1 + 2 or 1, 3, empty 3 / copy 2 + 5 + 1,) 2; the last test 2;
// 19.
void CopyStrings_801CC33C(void) {
    uint32_t r[32];
    for (int n = 26; n <= 31; n++) r[n] = g_gpr(n);
    uint32_t sp = enter_frame(0x40), fr = sp - 0x40;
    save_regs_from(26, fr + 0x28);
    r[31] = fr;
    r[26] = G_ARG(1);
    r[27] = G_ARG(2);
    r[28] = G_ARG(3);
    g_charge(19);
    for (;;) {
        g_charge(2);
        if (r[26] == r[27]) break;
        g_charge(2);
        if (r[28] != 0) {
            g_charge(4);
            uint32_t s = g_read32(r[26]);
            g_set_gpr(3, s);
            g_write32(r[31] + 0x1C, fr);
            uint32_t len;
            if (s != 0) {
                g_charge(1);
                put_regs(r, 26);
                g_call_from(STRLEN_800187A0, 0x801CC378u);
                g_charge(2);
                len = g_gpr(3) & 0xFFFF;
            } else {
                g_charge(1);
                len = 0;
            }
            g_charge(3);
            r[30] = len;
            r[29] = g_read32(r[26]);
            if (len == 0) {
                g_charge(3);
                g_write32(r[28], g_read32(EMPTY_STRING_805D83A8));
            } else {
                g_charge(2);
                g_set_gpr(3, len + 1);
                put_regs(r, 26);
                g_call_from(NEW_80196798, 0x801CC3A4u);
                g_charge(5);
                g_write32(r[28], g_gpr(3));
                g_set_gpr(4, r[29]);
                g_set_gpr(5, len + 1);
                g_set_gpr(3, g_read32(r[28]));
                g_call_from(COPY_8019699C, 0x801CC3B8u);
                g_charge(1);
            }
        }
        g_charge(2);
        r[28] += 4;
        r[26] += 4;
    }
    g_charge(19);
    G_RETURN(r[28]);
    load_regs_from(26, fr + 0x28);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Static objects, destructors

// 801CE8AC (): builds three static trees at 803B6008 + 0xC, + 0x28, + 0x44 and
// registers each with __register_global_object (8001DF18) with its destructor
// (801C8DE8, 801C8918, 801CEA04) and its record (803B6008, + 0x1C, + 0x38). Each: a
// flag byte (0, 0, 1 at +0x10, +0x2C, +0x48), two bytes after it (+8: the byte at
// 805D9910 / 805D9914 / 805D991C, also written in the frame; +9: a byte of the frame the
// original never wrote, whatever lies there), a new 0x18-byte header node from 80196798
// (its +4 = the end node 80238FC8, +0xC = 0, +0 and +8 = itself), the tree's first word
// = the header, its third word = 0. No direct caller: run once at start-up, through a
// pointer. r3 is left as 8001DF18 leaves it. Frame 0x30: r31 at +0x2C, r31 = 803B6008
// during the calls. Time: 15, 16, 9, 16, 9, 16, 6.
void BuildStaticTrees_801CE8AC(void) {
    enum { BASE = 0x803B6008 };
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_reg(31, fr + 0x2C);
    g_set_gpr(31, BASE);
    g_set_gpr(3, 0x18);
    uint8_t b = g_read8(0x805D9910);
    g_set_gpr(4, b);
    g_write8(BASE + 0x10, 0);
    uint8_t junk = g_read8(fr + 0x1C);
    g_write8(BASE + 0x18, b);
    g_write8(fr + 0x18, b);
    g_write8(BASE + 0x19, junk);
    g_charge(15);
    g_call_from(NEW_80196798, 0x801CE8E4u);
    g_charge(16);
    {
        uint32_t node = g_gpr(3);
        g_write32(node + 4, TREE_END);
        g_write32(node + 0xC, 0);
        g_write32(BASE + 0xC, node);
        g_write32(BASE + 0x14, 0);
        uint32_t h = g_read32(BASE + 0xC);
        g_write32(h, h);
        h = g_read32(BASE + 0xC);
        g_write32(h + 8, h);
        g_set_gpr(6, h);
        g_set_gpr(3, BASE + 0xC);
        g_set_gpr(4, 0x801C8DE8);
        g_set_gpr(5, BASE);
    }
    g_call_from(REGISTER_OBJECT_8001DF18, 0x801CE924u);
    g_charge(9);
    b = g_read8(0x805D9914);
    g_set_gpr(5, b);
    g_set_gpr(4, 0);
    junk = g_read8(fr + 0x14);
    g_set_gpr(3, 0x18);
    g_write8(BASE + 0x2C, 0);
    g_write8(BASE + 0x34, b);
    g_write8(fr + 0x10, b);
    g_write8(BASE + 0x35, junk);
    g_call_from(NEW_80196798, 0x801CE948u);
    g_charge(16);
    {
        uint32_t node = g_gpr(3);
        g_write32(node + 4, TREE_END);
        g_write32(node + 0xC, 0);
        g_write32(BASE + 0x28, node);
        g_write32(BASE + 0x30, 0);
        uint32_t h = g_read32(BASE + 0x28);
        g_write32(h, h);
        h = g_read32(BASE + 0x28);
        g_write32(h + 8, h);
        g_set_gpr(6, h);
        g_set_gpr(3, BASE + 0x28);
        g_set_gpr(4, 0x801C8918);
        g_set_gpr(5, BASE + 0x1C);
    }
    g_call_from(REGISTER_OBJECT_8001DF18, 0x801CE988u);
    g_charge(9);
    b = g_read8(0x805D991C);
    g_set_gpr(5, b);
    g_set_gpr(4, 1);
    junk = g_read8(fr + 0xC);
    g_set_gpr(3, 0x18);
    g_write8(BASE + 0x48, 1);
    g_write8(BASE + 0x50, b);
    g_write8(fr + 8, b);
    g_write8(BASE + 0x51, junk);
    g_call_from(NEW_80196798, 0x801CE9ACu);
    g_charge(16);
    {
        uint32_t node = g_gpr(3);
        g_write32(node + 4, TREE_END);
        g_write32(node + 0xC, 0);
        g_write32(BASE + 0x44, node);
        g_write32(BASE + 0x4C, 0);
        uint32_t h = g_read32(BASE + 0x44);
        g_write32(h, h);
        h = g_read32(BASE + 0x44);
        g_write32(h + 8, h);
        g_set_gpr(6, h);
        g_set_gpr(3, BASE + 0x44);
        g_set_gpr(4, 0x801CEA04);
        g_set_gpr(5, BASE + 0x38);
    }
    g_call_from(REGISTER_OBJECT_8001DF18, 0x801CE9ECu);
    g_charge(6);
    load_reg(31, fr + 0x2C);
    g_set_gpr(1, sp);
}

// 801CF2F4 (p, flags) -> p: a destructor. For p not null: word +0 = 80238A68 (by the
// look a table of virtual functions); when the array at word +0x24 is not null, each of
// its word +0x18 elements of 8 bytes gets 80194B70 (element + 4, -1) (a null element
// address skipped; it cannot be null after the first), then the array is given back
// (801968E4); then 801AC478 (p, 0) (the base part, a guess), and p is given back too when
// the low half of flags is above 0 (signed). Frame 0x20: r28 = p, r29 = flags, r30 = the
// index, r31 = the element during the calls, saved at +0x10..+0x1C. No direct caller
// (through a pointer). Time: 10; p not null: 6, (3, per element 3 + 2 (+ 3) + 2, the last
// test 3, 2,) 3, 2, (2); then 10.
void Destroy_801CF2F4(void) {
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, flags);
    save_reg(28, fr + 0x10);
    g_set_gpr(28, p);
    g_charge(10);
    if (p != 0) {
        g_charge(6);
        g_set_gpr(3, HI_80240000);
        g_write32(p, 0x80238A68);
        uint32_t array = g_read32(p + 0x24);
        if (array != 0) {
            g_charge(3);
            uint32_t at = array, i = 0;
            g_set_gpr(31, at);
            g_set_gpr(30, i);
            for (;;) {
                g_charge(3);
                if (!(i < g_read32(p + 0x18))) break;
                g_charge(2);
                if (at != 0) {
                    g_charge(3);
                    g_set_gpr(3, at + 4);
                    g_set_gpr(4, 0xFFFFFFFF);
                    g_call_from(DESTROY_80194B70, 0x801CF350u);
                }
                g_charge(2);
                at += 8;
                i += 1;
                g_set_gpr(31, at);
                g_set_gpr(30, i);
            }
            g_charge(2);
            g_set_gpr(3, g_read32(p + 0x24));
            g_call_from(DELETE_801968E4, 0x801CF36Cu);
        }
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, 0);
        g_call_from(BASE_DESTROY_801AC478, 0x801CF378u);
        g_charge(2);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call_from(DELETE_801968E4, 0x801CF388u);
        }
    }
    g_charge(10);
    G_RETURN(p);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    load_reg(28, fr + 0x10);
    g_set_gpr(1, sp);
}

// 801CF4B4 () -> 803B6204: a static object, built on the first call (the byte at
// 805D9928 is the guard, tested signed against 0): 801AC744 (803B6204, 801F7290,
// 801F72A0), then twice 801ABC14 (803B6208, 801ADA18 (801ADB58's result, a string
// address)), with 801F72AC and 805DC1B0 as the strings (both look like names; not
// checked); bytes +0 = 1, +1 = 0, +2 = 1; registered with 8001DF18 (803B6204, 801CF578,
// 803B61F8); the guard set to 1. 801ADB58 and 801ADA18 get r3 (and r4, r5) as the
// previous callee leaves them, as in the original. Frame 0x10: r31 at +0xC (= 801F7290),
// r30 at +8 (= 803B6204). Callers: 80191654 (in 801915DC), 801CFBE8 (in 801CFBDC). Time:
// 10, then 9 when built already; else 6, 1, 2, 3, 1, 2, 3, 11, 2, 9.
void StaticObject803B6204_801CF4B4(void) {
    enum { GUARD = 0x805D9928, OBJECT = 0x803B6204, NAMES = 0x801F7290 };
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_set_gpr(3, 0x801F0000);
    save_reg(31, fr + 0xC);
    g_set_gpr(31, NAMES);
    save_reg(30, fr + 8);
    g_charge(10);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(6);
        g_set_gpr(3, OBJECT);
        g_set_gpr(4, NAMES);
        g_set_gpr(5, NAMES + 0x10);
        g_set_gpr(30, OBJECT);
        g_call_from(CALL_801AC744, 0x801CF4F0u);
        g_charge(1);
        g_call_from(CALL_801ADB58, 0x801CF4F4u);
        g_charge(2);
        g_set_gpr(4, NAMES + 0x1C);
        g_call_from(CALL_801ADA18, 0x801CF4FCu);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, OBJECT + 4);
        g_call_from(CALL_801ABC14, 0x801CF508u);
        g_charge(1);
        g_call_from(CALL_801ADB58, 0x801CF50Cu);
        g_charge(2);
        g_set_gpr(4, 0x805DC1B0);
        g_call_from(CALL_801ADA18, 0x801CF514u);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, OBJECT + 4);
        g_call_from(CALL_801ABC14, 0x801CF520u);
        g_charge(11);
        g_set_gpr(6, 1);
        g_set_gpr(4, 0x801CF578);
        g_set_gpr(5, 0x803B61F8);
        g_write8(OBJECT, 1);
        g_set_gpr(3, OBJECT);
        g_write8(OBJECT + 1, 0);
        g_write8(OBJECT + 2, 1);
        g_call_from(REGISTER_OBJECT_8001DF18, 0x801CF54Cu);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    g_charge(9);
    G_RETURN(OBJECT);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}

// 801D14A4 (p, flags) -> p: a destructor of an object with two parts (at +0 a pointer
// to a block of two table addresses, at +0xC and +0x14 inner parts; by the look C++
// virtual-base bookkeeping, a guess). For p not null: word +4 = 80238C18; through the
// block at word +0: its +4 = 80238C48, its first word's target +0 = 80238C34 and +4 =
// (p + 0xC) - that target, the block's +8 = (p + 0x14) - the block (every address read
// again as the original does); when word +8 is not null, 801976A8 (word +8) and word +8
// = 0. When the low half of flags is not 0: the part at p + 0x14 (if its address is not
// 0) gets +4 = 80238884 at p + 0x18, its first word's target +0 = 80238898 and +4 =
// (p + 0x1C) - that target; then 801D1290 (p + 0xC, 0). p is given back (801968E4) when
// the low half of flags is above 0 (signed). Frame 0x10: r31 = flags at +0xC, r30 = p at
// +8. Callers: 80194FF8, 801C99A8, 801C9B40, 801CACCC, 801CB164, 801CB9E4, 801CBAF0, and
// jumps at the end of 801D1664 and 801D1678. Time: 8; p not null: 22, (1, 2,) 2, (2,
// (10,) 3,) 2, (2,); then 8.
void Destroy_801D14A4(void) {
    uint32_t p = G_ARG(0), flags = G_ARG(1);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, flags);
    save_reg(30, fr + 8);
    g_set_gpr(30, p);
    g_charge(8);
    if (p != 0) {
        g_charge(22);
        g_write32(p + 4, 0x80238C18);
        uint32_t blk = g_read32(p);
        g_write32(blk + 4, 0x80238C48);
        blk = g_read32(p);
        uint32_t t = g_read32(blk);
        g_write32(t, 0x80238C34);
        blk = g_read32(p);
        t = g_read32(blk);
        g_write32(t + 4, (p + 0xC) - t);
        blk = g_read32(p);
        g_write32(blk + 8, (p + 0x14) - blk);
        uint32_t w8 = g_read32(p + 8);
        g_set_gpr(3, w8);
        g_set_gpr(4, t);
        g_set_gpr(5, 0x80238C34);
        g_set_gpr(6, 0x80238C48);
        if (w8 != 0) {
            g_charge(1);
            g_call_from(CALL_801976A8, 0x801D151Cu);
            g_charge(2);
            g_write32(p + 8, 0);
        }
        g_charge(2);
        if ((int16_t)flags != 0) {
            g_charge(2);
            if (p + 0x14 != 0) {
                g_charge(10);
                g_write32(p + 0x18, 0x80238884);
                uint32_t u = g_read32(p + 0x14);
                g_write32(u, 0x80238898);
                u = g_read32(p + 0x14);
                g_write32(u + 4, (p + 0x1C) - u);
            }
            g_charge(3);
            g_set_gpr(3, p + 0xC);
            g_set_gpr(4, 0);
            g_call_from(CALL_801D1290, 0x801D1568u);
        }
        g_charge(2);
        if ((int16_t)flags > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call_from(DELETE_801968E4, 0x801D1578u);
        }
    }
    g_charge(8);
    G_RETURN(p);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
}
