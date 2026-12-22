// Round 14 batch b: functions of 80033F1C-8003803C that call other game functions (one,
// 80037B54, calls nothing). Most walk the game's object lists: a list node has a kind
// word at +0 (2 for the nodes walked here), an object at +4, the first child at +8 and
// the next sibling at +0x14; the object's word +4 is a record whose byte +0x29 holds
// flags (bit 0, 1, 2 and 7 are tested here) and byte +0x28 a mode. Lists that a node
// moves between (80037B54, 8003803C) have their first node at +8, last at +0xC and a
// count at +0x10; the node's +0x14, +0x18, +0x1C are then next, previous and list. What
// the records are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block with a
// call is charged before the call, the callee passes its own time; `mtlr` counts 2,
// `lmw`/`stmw` 11, `divwu` 40. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Stack frames: every function here that calls others builds its original's frame
// around its calls, on every path: the back chain at sp - size, the return address
// g_lr() at sp + 4, each register the original saves written to its slot, r1 at the
// frame during the calls, each callee-saved register holding during a call what the
// original has in it then, words the original writes into its frame (arguments a
// callee reads there, a callee's output) at the original's address; at the end the
// saved registers are loaded back from their slots, as the original does, and r1 is
// put back. Argument registers are set as the original sets them, also ones a callee
// may not read; r3 is left exactly as the original leaves it (all are declared INT).
// Where a callee is called from more than one place, every call names its site.
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_8018F790 = 0x8018F790,             // (0): not native
    GET_FIELD0C_OR_ZERO_8004ED44 = 0x8004ED44,  // GetField0COrZero (native)
    CALL_8018F17C = 0x8018F17C,             // (r3, -1, word, &pair, 0, 0): not native
    CALL_8009EE04 = 0x8009EE04,             // (short): not native
    CALL_8009E9D0 = 0x8009E9D0,             // (short): not native
    CALL_8009EC24 = 0x8009EC24,             // (short, &two words out): not native
    CALL_80034814 = 0x80034814,             // (word, word, ...) -> word: not native
    CALL_8002C5E8 = 0x8002C5E8,             // seven arguments -> byte: not native
    GET_WORD0_800711BC = 0x800711BC,        // GetWord0_800711BC (native)
    READ_FIELD4_8008E860 = 0x8008E860,      // ReadField4_8008E860 (native)
    READ_FIELDC_8008E564 = 0x8008E564,      // ReadFieldC_8008E564 (native)
    FILL_PARAMS_8002CA7C = 0x8002CA7C,      // FillParams803DC4F4_8002CA7C (native), nine
                                            // arguments, the ninth at the caller's sp + 8
    TABLE5D8_ENTRY_80043CD0 = 0x80043CD0,   // Table5D8_EntryWord0_80043CD0 (native)
    GET_FIELD68_80048BEC = 0x80048BEC,      // GetField68_80048BEC (native)
    PUSH_800969BC = 0x800969BC,             // PushOrCopyThenPush_800969BC (native)
    FIELD14_OR_NULL_8009681C = 0x8009681C,  // Field14OrNull_8009681C (native)
    CALL_80036A7C = 0x80036A7C,             // (node): not native
    CALL_800366F0 = 0x800366F0,             // (node): not native
    PTR_STACK_POP_80095118 = 0x80095118,    // PtrStack_Pop (native)
    SELF_80035794 = 0x80035794,
    SELF_80036F44 = 0x80036F44,
    CALL_800577B8 = 0x800577B8,             // (node, object): not native
    CALL_80190170 = 0x80190170,             // (node, word): not native
    CALL_8003CE2C = 0x8003CE2C,             // () -> first entry: not native
    CALL_8003CE24 = 0x8003CE24,             // (entry) -> node: not native
    CALL_8003CE3C = 0x8003CE3C,             // (entry) -> next entry: not native
    CALL_8004E07C = 0x8004E07C,             // (word) -> word: not native
    BYTE_805D877C_8005E9D0 = 0x8005E9D0,    // GetByte805D877C (native)
    CALL_8003776C = 0x8003776C,             // (0): not native
    CALL_80037F08 = 0x80037F08,             // (old entry): not native
    CALL_80037F6C = 0x80037F6C,             // (entry): not native
    CALL_80038000 = 0x80038000,             // (flag): not native
    CALL_80037FD0 = 0x80037FD0,             // (): not native
    CALL_80043EC4 = 0x80043EC4,             // (node) -> byte: not native
    CALL_800924DC = 0x800924DC,             // (word) -> word: not native
    CALL_80096628 = 0x80096628,             // (node): not native

    STATE_803E7C0C = 0x803E7C0C,            // a large block of game state
    TABLE_803E7BFC = 0x803E7BFC,            // words, one per entry of 8003CE2C's list
    WORD_805D70B4 = 0x805D70B4,             // r13 - 0x7ECC
    WORD_805D70B8 = 0x805D70B8,             // r13 - 0x7EC8
    WORD_805D70C0 = 0x805D70C0,             // r13 - 0x7EC0
    WORD_805D70C4 = 0x805D70C4,             // r13 - 0x7EBC
    LIST_805D8594 = 0x805D8594,             // r13 - 0x69EC: the address of a list
    LIST_805D859C = 0x805D859C,             // r13 - 0x69E4: the address of a list
};

#define R8 g_read8
#define R32 g_read32
#define W8 g_write8
#define W32 g_write32

// ---------------------------------------------------------------------------------
// Frames

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    W32(sp - size, sp);
    W32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz rN back, as the epilogue does.
static void save_reg(int n, uint32_t slot) { W32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, R32(slot)); }

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++) W32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++) g_set_gpr(n, R32(slot + 4 * (uint32_t)(n - first)));
}

static void set_r3(uint32_t v) { g_set_gpr(3, v); }

// ---------------------------------------------------------------------------------
// Moving a node between lists (80037B54, 8003803C)

// Takes `node` out of the list it is in: its next node at node + 0x14, previous at
// + 0x18, list at + 0x1C; the list's first node at + 8, last at + 0xC, count at + 0x10.
// The list the node goes to is read from `global` after the node's next pointer, as the
// originals do. Time: `first` (4 in both), 2 when there is a next node, 3, 2 when there
// is a previous one, 3; with a list 7, 2 when the node is its first, 4, 2 when it is its
// last. Returns the list read from `global`.
static uint32_t unlink_node(uint32_t node, uint32_t global, unsigned first) {
    g_charge(first);
    uint32_t next = R32(node + 0x14);
    uint32_t to = R32(global);
    if (next != 0) {
        g_charge(2);
        W32(next + 0x18, R32(node + 0x18));
    }
    g_charge(3);
    uint32_t prev = R32(node + 0x18);
    if (prev != 0) {
        g_charge(2);
        W32(prev + 0x14, R32(node + 0x14));
    }
    g_charge(3);
    uint32_t list = R32(node + 0x1C);
    if (list != 0) {
        g_charge(7);
        W32(list + 0x10, R32(list + 0x10) - 1);
        uint32_t l = R32(node + 0x1C);
        if (R32(l + 8) == node) {
            g_charge(2);
            W32(l + 8, R32(node + 0x14));
        }
        g_charge(4);
        l = R32(node + 0x1C);
        if (R32(l + 0xC) == node) {
            g_charge(2);
            W32(l + 0xC, R32(node + 0x18));
        }
    }
    return to;
}

// Puts `node` (just unlinked) into `list`: at its head when `front`, else at its tail;
// the count goes up by one. Time: 11, 2 on either side of the empty-list test, then 5
// (head) or 4 (tail). Returns the count before (what the originals leave in r3).
static uint32_t link_node(uint32_t node, uint32_t list, int front) {
    g_charge(11);
    W32(node + 0x14, 0);
    W32(node + 0x18, 0);
    W32(node + 0x1C, 0);
    if (front) {
        W32(node + 0x18, 0);
        W32(node + 0x14, R32(list + 8));
        W32(node + 0x1C, list);
        g_charge(2);
        if (R32(list + 0xC) == 0)
            W32(list + 0xC, node);
        else
            W32(R32(list + 8) + 0x18, node);
        g_charge(5);
        W32(list + 8, node);
    } else {
        W32(node + 0x14, 0);
        W32(node + 0x18, R32(list + 0xC));
        W32(node + 0x1C, list);
        g_charge(2);
        if (R32(list + 8) == 0)
            W32(list + 8, node);
        else
            W32(R32(list + 0xC) + 0x14, node);
        g_charge(4);
        W32(list + 0xC, node);
    }
    uint32_t count = R32(list + 0x10);
    W32(list + 0x10, count + 1);
    return count;
}

// ---------------------------------------------------------------------------------

// 80033F1C (p): 8018F790 (0), then r = GetField0COrZero (the word at (the word at
// p + 0x114) + 4); then for each of four flag bytes of p that is set, with its word
// not 0, 8018F17C (first, -1, a global word, &pair, 0, 0), pair being two words of
// this function's frame that both hold the word: byte +0x154 / word +0x158 (first =
// whatever r3 holds: r, as 8004ED44 left it; global 805D70B4; pair at +0x20, the word
// written at +0x24 first), +0x156 / +0x160 (first -1; 805D70C0; pair at +0x1C, the
// word at +8 first), +0x155 / +0x15C (first r; 805D70B8; pair at +0x18, +0xC first),
// +0x157 / +0x164 (first -1; 805D70C4; pair at +0x14, +0x10 first). By the shape, four
// optional sounds or effects started at once; a guess. Caller: 8003440C (in 80034050).
// Frame 0x30: r31 at +0x2C (= r during the 8018F17C calls), r30 at +0x28 (= p during
// every call). r3 as the last callee leaves it. Time: 8, 3, then per byte 4 (the first)
// or 3, 3 when the byte is set, 8 (the first) or 9 before the call; 7 at the end.
void FourFlaggedCalls_80033F1C(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x30);
    uint32_t f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    g_set_gpr(30, p);
    set_r3(0);
    g_call(CALL_8018F790);
    g_charge(3);
    set_r3(R32(R32(p + 0x114) + 4));
    g_call(GET_FIELD0C_OR_ZERO_8004ED44);
    uint32_t r = g_gpr(3);

    g_charge(4);
    uint8_t b = R8(p + 0x154);
    g_set_gpr(31, r);
    if (b != 0) {
        g_charge(3);
        uint32_t w = R32(p + 0x158);
        if (w != 0) {
            g_charge(8);
            W32(f + 0x24, w);
            g_set_gpr(6, f + 0x20);
            g_set_gpr(5, R32(WORD_805D70B4));
            g_set_gpr(4, 0xFFFFFFFFu);
            W32(f + 0x20, w);
            g_set_gpr(7, 0);
            g_set_gpr(8, 0);
            g_call_from(CALL_8018F17C, 0x80033F80);
        }
    }
    g_charge(3);
    if (R8(p + 0x156) != 0) {
        g_charge(3);
        uint32_t w = R32(p + 0x160);
        if (w != 0) {
            g_charge(9);
            W32(f + 8, w);
            g_set_gpr(6, f + 0x1C);
            g_set_gpr(5, R32(WORD_805D70C0));
            set_r3(0xFFFFFFFFu);
            W32(f + 0x1C, w);
            g_set_gpr(4, 0xFFFFFFFFu);
            g_set_gpr(7, 0);
            g_set_gpr(8, 0);
            g_call_from(CALL_8018F17C, 0x80033FBC);
        }
    }
    g_charge(3);
    if (R8(p + 0x155) != 0) {
        g_charge(3);
        uint32_t w = R32(p + 0x15C);
        if (w != 0) {
            g_charge(9);
            W32(f + 0xC, w);
            set_r3(r);
            g_set_gpr(5, R32(WORD_805D70B8));
            g_set_gpr(6, f + 0x18);
            W32(f + 0x18, w);
            g_set_gpr(4, 0xFFFFFFFFu);
            g_set_gpr(7, 0);
            g_set_gpr(8, 0);
            g_call_from(CALL_8018F17C, 0x80033FF8);
        }
    }
    g_charge(3);
    if (R8(p + 0x157) != 0) {
        g_charge(3);
        uint32_t w = R32(p + 0x164);
        if (w != 0) {
            g_charge(9);
            W32(f + 0x10, w);
            g_set_gpr(6, f + 0x14);
            g_set_gpr(5, R32(WORD_805D70C4));
            set_r3(0xFFFFFFFFu);
            W32(f + 0x14, w);
            g_set_gpr(4, 0xFFFFFFFFu);
            g_set_gpr(7, 0);
            g_set_gpr(8, 0);
            g_call_from(CALL_8018F17C, 0x80034034);
        }
    }
    g_charge(7);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    g_set_gpr(1, sp);
}

// 80034AB0 (): with s = 803E7C0C and k the signed half-word at s + 0x68: 8009EE04 (k),
// 8009E9D0 (k), 8009EC24 (k, &two words in this function's frame at +8); then
// s + 0xC0 = the first word a, s + 0xC4 = the second b, s + 0x6C = a / (the word at
// s + 0xD0) (unsigned, 0 when that is 0), in that order; s + 0xB4 = 80034814 (b, a, s);
// s + 0x64 = 1, s + 0x74 = 1 and the words s + 0x78 to s + 0xB0 = 0. A reset of some
// timed state; what the words are is not known. Callers: 800359D0 (in 8003598C),
// 8003B788 (in 8003B750), 8003BC0C (in 8003BA34). Frame 0x20: r31 at +0x1C (= s during
// the calls). r3 as 80034814 leaves it. Time: 8, 2, 3, 49 (divwu 40), 28.
void ResetTimedState803E7C0C_80034AB0(void) {
    const uint32_t s = STATE_803E7C0C;
    g_charge(8);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    g_set_gpr(31, s);
    set_r3((uint32_t)(int32_t)(int16_t)g_read16(s + 0x68));
    g_call(CALL_8009EE04);
    g_charge(2);
    set_r3((uint32_t)(int32_t)(int16_t)g_read16(s + 0x68));
    g_call(CALL_8009E9D0);
    g_charge(3);
    set_r3((uint32_t)(int32_t)(int16_t)g_read16(s + 0x68));
    g_set_gpr(4, f + 8);
    g_call(CALL_8009EC24);
    g_charge(49);
    uint32_t a = R32(f + 8);
    uint32_t b = R32(f + 0xC);
    uint32_t d = R32(s + 0xD0);
    W32(s + 0xC0, a);
    uint32_t q = d == 0 ? 0u : a / d;
    W32(s + 0xC4, b);
    W32(s + 0x6C, q);
    set_r3(b);
    g_set_gpr(4, a);
    g_set_gpr(5, s);
    g_call(CALL_80034814);
    g_charge(28);
    W32(s + 0xB4, g_gpr(3));
    W32(s + 0x64, 1);
    W32(s + 0x74, 1);
    for (uint32_t at = 0x78; at <= 0xB0; at += 4) W32(s + at, 0);
    g_set_gpr(4, 1);
    g_set_gpr(5, s);
    load_reg(31, f + 0x1C);
    g_set_gpr(1, sp);
}

// 80035794 (a, node, c, d, e): with w the word at node + 0x30: nothing when bit 0 of w
// is set. Else, when the words at a + 0x38 and node + 0x38 are both not 0, 8002C5E8
// (those two words... as r3 and r5, e as r4, the word at node + 0x24, w & 4, (the word
// at a + 0x30) & 8, w & 0x10) and, when its byte result is 0: when bit 0x200 of the
// word at node + 0x30 is set, this function for each child of node (first at +8, next
// at +0x14) with a, c, d, e; done. In every other case (a word 0, or the byte not 0):
// when the word at node has a bit of 0x60 set, 800711BC (the word at node + 4), then
// 8008E860 () and, when that is not 0, 8008E564 () and FillParams803DC4F4_8002CA7C (c,
// d, e, that result, the word at node + 0x24, node, 0, (the word at node + 0x30) & 4,
// and (the word at a + 0x30) & 8 as the ninth, at this function's frame + 8); then this
// function for each child of node. A walk of a tree of nodes (the children list as in
// the object tree), drawing or collecting something per node; a guess. Callers:
// 800356D8, 80035724 (in 80035434), and itself twice. Frame 0x30: r27-r31 by stmw at
// +0x1C, = a, node (then each child during the calls for it), c, d, e. r3 as the
// original leaves it (a when bit 0 is set; else the last word loaded into it or the last
// callee's result). Time: 22; 3, then 2 or 1; 2, 2 to the call: 6; 2, 3, 2; per child 2
// (the test), 6 and 1; 2 at the end of the list, 1 more for the first walk; the other
// branch 3, 2, 1, 2, 1, 13 and 2; 16 at the end.
void WalkNodeTree_80035794(void) {
    uint32_t a = G_ARG(0), node = G_ARG(1), c = G_ARG(2), d = G_ARG(3), e = G_ARG(4);
    g_charge(22);
    uint32_t sp = enter_frame(0x30);
    uint32_t f = sp - 0x30;
    save_regs_from(27, f + 0x1C);
    g_set_gpr(28, node);
    g_set_gpr(27, a);
    g_set_gpr(29, c);
    g_set_gpr(30, d);
    g_set_gpr(31, e);
    uint32_t w = R32(node + 0x30);
    g_set_gpr(4, w);
    if ((w & 1) == 0) {
        g_charge(3);
        uint32_t r9 = w & 0x10;
        g_set_gpr(9, r9);
        uint32_t x = R32(a + 0x38);
        set_r3(x);
        if (r9 == 0)
            g_charge(1);
        else
            g_charge(2);
        uint32_t y = R32(node + 0x38);
        g_set_gpr(5, y);
        int other = 1;
        g_charge(2);
        if (x != 0) {
            g_charge(2);
            if (y != 0) {
                g_charge(6);
                uint32_t r0 = R32(a + 0x30);
                g_set_gpr(7, w & 4);
                g_set_gpr(6, R32(node + 0x24));
                g_set_gpr(4, e);
                g_set_gpr(8, r0 & 8);
                g_call(CALL_8002C5E8);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) == 0) {
                    other = 0;
                    g_charge(3);
                    if (R32(node + 0x30) & 0x200) {
                        g_charge(2);
                        uint32_t child = R32(node + 8);
                        g_set_gpr(28, child);
                        for (;;) {
                            g_charge(2);
                            if (child == 0) break;
                            g_charge(6);
                            set_r3(a);
                            g_set_gpr(4, child);
                            g_set_gpr(5, c);
                            g_set_gpr(6, d);
                            g_set_gpr(7, e);
                            g_call_from(SELF_80035794, 0x80035834);
                            g_charge(1);
                            child = R32(child + 0x14);
                            g_set_gpr(28, child);
                        }
                        g_charge(1);
                    }
                }
            }
        }
        if (other) {
            g_charge(3);
            if (R32(node) & 0x60) {
                g_charge(2);
                set_r3(R32(node + 4));
                g_call(GET_WORD0_800711BC);
                g_charge(1);
                g_call(READ_FIELD4_8008E860);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(1);
                    g_call(READ_FIELDC_8008E564);
                    g_charge(13);
                    uint32_t r0 = R32(a + 0x30);
                    g_set_gpr(6, g_gpr(3));
                    set_r3(c);
                    g_set_gpr(4, d);
                    g_set_gpr(5, e);
                    W32(f + 8, r0 & 8);
                    g_set_gpr(8, node);
                    g_set_gpr(9, 0);
                    uint32_t r0b = R32(node + 0x30);
                    g_set_gpr(7, R32(node + 0x24));
                    g_set_gpr(10, r0b & 4);
                    g_call(FILL_PARAMS_8002CA7C);
                }
            }
            g_charge(2);
            uint32_t child = R32(node + 8);
            g_set_gpr(28, child);
            for (;;) {
                g_charge(2);
                if (child == 0) break;
                g_charge(6);
                set_r3(a);
                g_set_gpr(4, child);
                g_set_gpr(5, c);
                g_set_gpr(6, d);
                g_set_gpr(7, e);
                g_call_from(SELF_80035794, 0x800358C0);
                g_charge(1);
                child = R32(child + 0x14);
                g_set_gpr(28, child);
            }
        }
    }
    g_charge(16);
    load_regs_from(27, f + 0x1C);
    g_set_gpr(1, sp);
}

// 80036DF8 (list): t = 0, or, when Table5D8_EntryWord0 (0) gives an entry, GetField68
// (the word at (the word at (the word at entry + 4) + 0x10) + 4); PushOrCopyThenPush
// (list); then for each node n from the word at list + 8 (the next being taken with
// Field14OrNull before n is handled): when n is of kind 2, its record r (the word at
// (the word at n + 4) + 4) is not 0, bit 2 of r's byte +0x29 is set, and (the byte at
// 803E7C0C + 0x1B3C is 0, or r's word +0x20 is exactly 0x100000): when r's byte +0x28 is
// 0 the walk stops; else, when r's word +0x14 differs from the word at 803E7C0C + 0x64:
// when n is t, bit 7 of r's byte +0x29 is cleared, else 80036A7C (n) when r's word
// +0x20 has a bit of 0x4C0000; then PushOrCopyThenPush (n), 800366F0 (n), PtrStack_Pop.
// At the end PtrStack_Pop. Caller: 80037164 (in 80037078). Frame 0x20: r31 at +0x1C
// (= n), r30 at +0x18 (= the next node), r29 at +0x14 (= t), r28 at +0x10 (= list,
// then 803E7C0C). r3 as PtrStack_Pop leaves it. Time: 11, 2, 4 and 1 when there is an
// entry, 2, 3, 4; per node 2 (the test), 3, 4, 4, 3, 4 when the byte is set, 3, 4, 2,
// then 4 (clear) or 3 and 2 (80036A7C), 2, 2, 1; to the next 3 and 1; 1 and 9 at the end.
void WalkListTop_80036DF8(void) {
    uint32_t list = G_ARG(0);
    const uint32_t s = STATE_803E7C0C;
    g_charge(11);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    save_reg(29, f + 0x14);
    uint32_t t = 0;
    g_set_gpr(29, 0);
    save_reg(28, f + 0x10);
    g_set_gpr(28, list);
    set_r3(0);
    g_call(TABLE5D8_ENTRY_80043CD0);
    g_charge(2);
    uint32_t entry = g_gpr(3);
    if (entry != 0) {
        g_charge(4);
        set_r3(R32(R32(R32(entry + 4) + 0x10) + 4));
        g_call(GET_FIELD68_80048BEC);
        g_charge(1);
        t = g_gpr(3);
        g_set_gpr(29, t);
    }
    g_charge(2);
    set_r3(list);
    g_call_from(PUSH_800969BC, 0x80036E44);
    g_charge(3);
    uint32_t n = R32(list + 8);
    set_r3(n);
    g_set_gpr(31, n);
    g_call_from(FIELD14_OR_NULL_8009681C, 0x80036E50);
    g_charge(4);
    g_set_gpr(4, 0x803E0000);
    uint32_t next = g_gpr(3);
    g_set_gpr(30, next);
    g_set_gpr(28, s);
    for (;;) {
        g_charge(2);
        if (n == 0) break;
        g_charge(3);
        int stop = 0;
        if (R32(n) == 2) {
            g_charge(4);
            uint32_t o = R32(n + 4);
            set_r3(o);
            uint32_t r = R32(o + 4);
            g_set_gpr(4, r);
            if (r != 0) {
                g_charge(4);
                if (((R8(r + 0x29) >> 2) & 1) == 1) {
                    g_charge(3);
                    int ok = 1;
                    if (R8(s + 0x1B3C) != 0) {
                        g_charge(4);
                        if ((R32(r + 0x20) ^ 0x00100000u) != 0) ok = 0;
                    }
                    if (ok) {
                        g_charge(3);
                        if (R8(r + 0x28) == 0) {
                            stop = 1;
                        } else {
                            g_charge(4);
                            uint32_t cur = R32(s + 0x64);
                            set_r3(cur);
                            if (cur != R32(r + 0x14)) {
                                g_charge(2);
                                if (n == t) {
                                    g_charge(4);
                                    W8(r + 0x29, R8(r + 0x29) & 0x7F);
                                } else {
                                    g_charge(3);
                                    if (R32(r + 0x20) & 0x004C0000u) {
                                        g_charge(2);
                                        set_r3(n);
                                        g_call(CALL_80036A7C);
                                    }
                                }
                                g_charge(2);
                                set_r3(n);
                                g_call_from(PUSH_800969BC, 0x80036EF8);
                                g_charge(2);
                                set_r3(n);
                                g_call(CALL_800366F0);
                                g_charge(1);
                                g_call_from(PTR_STACK_POP_80095118, 0x80036F04);
                            }
                        }
                    }
                }
            }
        }
        if (stop) break;
        g_charge(3);
        n = next;
        g_set_gpr(31, n);
        set_r3(next);
        g_call_from(FIELD14_OR_NULL_8009681C, 0x80036F10);
        g_charge(1);
        next = g_gpr(3);
        g_set_gpr(30, next);
    }
    g_charge(1);
    g_call_from(PTR_STACK_POP_80095118, 0x80036F20);
    g_charge(9);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    load_reg(28, f + 0x10);
    g_set_gpr(1, sp);
}

// 80036F44 GAM_UpdateObjectTree (node, flag): PushOrCopyThenPush (node); when node is
// of kind 2 and (the byte at 803E7C0C + 0x1B3C is 0, or bit 0x100000 of the word +0x20
// of its record r = the word at (the word at node + 4) + 4 is set): f = flag's low
// byte != 0; when bit 1 of r's byte +0x29 is set and r's word +0x14 differs from the
// word at 803E7C0C + 0x64: Table5D8_EntryWord0 (0) and, with an entry, GetField68 (as in
// 80036DF8); 80036A7C (node) when r (read again) is not 0 and its word +0x20 has a bit
// of 0x4C0000; 800366F0 (node); f = 1. Then PtrStack_Pop and PushOrCopyThenPush (node).
// Then itself for each child (first at node + 8, next at + 0x14) with f (0 when node
// was not handled), and PtrStack_Pop. By its name (from the binary's symbols) the
// update of the object tree. Callers: 80044268, 80044274 (in 800441D0), and itself.
// Frame 0x20: r31 at +0x1C (= f, 0 at first), r30 at +0x18 (= node, then each child),
// r29 at +0x14 (= flag). r3 as PtrStack_Pop leaves it. Time: 10, 3, 5, 5 when the byte
// is set, 3, 1 when flag, 5, 6, 2, 2, 4 with an entry, 4, 3 when r is not 0, 2, 2, 1;
// 1, 2; 2, per child 2 (the test), 3, 1; 2, 1, 8.
void GAM_UpdateObjectTree(void) {
    uint32_t node = G_ARG(0), flag = G_ARG(1);
    const uint32_t s = STATE_803E7C0C;
    g_charge(10);
    uint32_t sp = enter_frame(0x20);
    uint32_t fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    uint32_t f = 0;
    g_set_gpr(31, 0);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, node);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, flag);
    g_call_from(PUSH_800969BC, 0x80036F68);
    g_charge(3);
    if (R32(node) == 2) {
        g_charge(5);
        set_r3(s);
        int go = 1;
        if (R8(s + 0x1B3C) != 0) {
            g_charge(5);
            uint32_t r = R32(R32(node + 4) + 4);
            set_r3(r);
            if ((R32(r + 0x20) & 0x00100000u) == 0) go = 0;
        }
        if (go) {
            g_charge(3);
            set_r3(R32(node + 4));
            if ((flag & 0xFF) != 0) {
                g_charge(1);
                f = 1;
                g_set_gpr(31, 1);
            }
            g_charge(5);
            uint32_t r = R32(g_gpr(3) + 4);
            g_set_gpr(4, r);
            if (((R8(r + 0x29) >> 1) & 1) == 1) {
                g_charge(6);
                uint32_t w14 = R32(r + 0x14);
                uint32_t cur = R32(s + 0x64);
                set_r3(cur);
                if (cur != w14) {
                    g_charge(2);
                    set_r3(0);
                    g_call(TABLE5D8_ENTRY_80043CD0);
                    g_charge(2);
                    uint32_t entry = g_gpr(3);
                    if (entry != 0) {
                        g_charge(4);
                        set_r3(R32(R32(R32(entry + 4) + 0x10) + 4));
                        g_call(GET_FIELD68_80048BEC);
                    }
                    g_charge(4);
                    uint32_t r2 = R32(R32(node + 4) + 4);
                    set_r3(r2);
                    if (r2 != 0) {
                        g_charge(3);
                        if (R32(r2 + 0x20) & 0x004C0000u) {
                            g_charge(2);
                            set_r3(node);
                            g_call(CALL_80036A7C);
                        }
                    }
                    g_charge(2);
                    set_r3(node);
                    g_call(CALL_800366F0);
                    g_charge(1);
                    f = 1;
                    g_set_gpr(31, 1);
                }
            }
            g_charge(1);
            g_call_from(PTR_STACK_POP_80095118, 0x8003702C);
            g_charge(2);
            set_r3(node);
            g_call_from(PUSH_800969BC, 0x80037034);
        }
    }
    g_charge(2);
    uint32_t child = R32(node + 8);
    g_set_gpr(30, child);
    for (;;) {
        g_charge(2);
        if (child == 0) break;
        g_charge(3);
        set_r3(child);
        g_set_gpr(4, f);
        g_call_from(SELF_80036F44, 0x80037048);
        g_charge(1);
        child = R32(child + 0x14);
        g_set_gpr(30, child);
    }
    g_charge(1);
    g_call_from(PTR_STACK_POP_80095118, 0x80037058);
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 80037A74 (): for each node n of the list whose address is at 805D8594 (first at its
// +8, next at n + 0x14) whose record r (the word at (the word at n + 4) + 4) has bit 2
// of its byte +0x29 set: when r's byte +0x28 is not 0, first for each child c of n
// (first at n + 8, next at + 0x14) of kind 2: 800577B8 (c, the word at c + 4), bit 2
// of byte +0x29 of c's record cleared, 80190170 (c, the word at 805D70B4); then the same
// for n itself. Caller: 80038024 (in 80038000). Frame 0x10: r31 at +0xC (= n), r30 at +8
// (= c). r3 as the original leaves it. Time: 8; per node 2 (the test), 6, 3, 2 and per
// child 2, 3, 3, 8, 1; 3, 8, 1; 7 at the end.
void ClearFlag4InList805D8594_80037A74(void) {
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    save_reg(30, f + 8);
    uint32_t list = R32(LIST_805D8594);
    set_r3(list);
    uint32_t n = R32(list + 8);
    g_set_gpr(31, n);
    for (;;) {
        g_charge(2);
        if (n == 0) break;
        g_charge(6);
        uint32_t r = R32(R32(n + 4) + 4);
        set_r3(r);
        if (((R8(r + 0x29) >> 2) & 1) == 1) {
            g_charge(3);
            if (R8(r + 0x28) != 0) {
                g_charge(2);
                uint32_t c = R32(n + 8);
                g_set_gpr(30, c);
                for (;;) {
                    g_charge(2);
                    if (c == 0) break;
                    g_charge(3);
                    if (R32(c) == 2) {
                        g_charge(3);
                        g_set_gpr(4, R32(c + 4));
                        set_r3(c);
                        g_call_from(CALL_800577B8, 0x80037AD4);
                        g_charge(8);
                        uint32_t o = R32(R32(c + 4) + 4);
                        set_r3(c);
                        W8(o + 0x29, R8(o + 0x29) & 0xFB);
                        g_set_gpr(4, R32(WORD_805D70B4));
                        g_call_from(CALL_80190170, 0x80037AF4);
                    }
                    g_charge(1);
                    c = R32(c + 0x14);
                    g_set_gpr(30, c);
                }
            }
            g_charge(3);
            g_set_gpr(4, R32(n + 4));
            set_r3(n);
            g_call_from(CALL_800577B8, 0x80037B0C);
            g_charge(8);
            uint32_t o = R32(R32(n + 4) + 4);
            set_r3(n);
            W8(o + 0x29, R8(o + 0x29) & 0xFB);
            g_set_gpr(4, R32(WORD_805D70B4));
            g_call_from(CALL_80190170, 0x80037B2C);
        }
        g_charge(1);
        n = R32(n + 0x14);
        g_set_gpr(31, n);
    }
    g_charge(7);
    load_reg(31, f + 0xC);
    load_reg(30, f + 8);
    g_set_gpr(1, sp);
}

// 80037B54 (node, flag): with v = the word at node + 4 and r the word at v + 4: nothing
// unless bit 1 of r's byte +0x29 is set, r's byte +0x38 is at most the byte at
// 803E7C0C + 0x1B3F, the node may go (flag's low byte 0: bit 0 of the byte +0x29 clear;
// flag set: bit 0 clear, or set with r's byte +0x11 below 2) and the node's list (its
// word +0x1C) is the one at 805D8594. Then the node moves to the list at 805D859C: at
// its head when r's byte +0x28 (r read again) is not 0, else at its tail; and bit 2 of
// the byte +0x29 of the record at v + 4 (v not read again) is set. Calls nothing, no
// frame. Callers: 800382C4 (in 80038280), 8003833C, 800383F4, 80038420 (in 80038300).
// r3: node when nothing is done, else the record. Time: 6, 6, 2, then 2 and 3 when flag
// is set, 2 when it is not or after both tests passed, 4; 4 and the move (head 4, 2, 3,
// 2, 3, 7, 2, 4, 2, 11, 2, 5 / tail the same with 4 at its end); 5.
void MoveNodeToList805D859C_80037B54(void) {
    uint32_t node = G_ARG(0), flag = G_ARG(1);
    g_charge(6);
    uint32_t v = R32(node + 4);
    uint32_t r = R32(v + 4);
    uint8_t b29 = R8(r + 0x29);
    if (((b29 >> 1) & 1) != 1) return;
    g_charge(6);
    if (R8(r + 0x38) > R8(STATE_803E7C0C + 0x1B3F)) return;
    g_charge(2);
    int check = 1;
    if ((flag & 0xFF) != 0) {
        g_charge(2);
        if ((b29 & 1) == 0) {
            check = 0;
        } else {
            g_charge(3);
            if (R8(r + 0x11) < 2) check = 0;
        }
    }
    if (check) {
        g_charge(2);
        if (b29 & 1) return;
    }
    g_charge(4);
    if (R32(node + 0x1C) != R32(LIST_805D8594)) return;
    g_charge(4);
    int front = R8(R32(v + 4) + 0x28) != 0;
    uint32_t to = unlink_node(node, LIST_805D859C, 4);
    link_node(node, to, front);
    g_charge(5);
    uint32_t rec = R32(v + 4);
    W8(rec + 0x29, R8(rec + 0x29) | 4);
    set_r3(rec);
}

// 80037D60 (): with the entries of 8003CE2C's list (8003CE2C () the first, 8003CE3C
// (e) the next) and the word table at 803E7BFC (one per entry, by position): nothing
// when GetByte805D877C is set. Else a first pass compares, for each entry e, 8004E07C
// (the word at (the word at 8003CE24 (e) + 4) + 0x20) with the table's word: d (any
// differs) and z (any table word is 0). When z and GetByte805D877C is 0, 8003776C (0).
// When z or d: a second pass stores each entry's value in the table, calling 80037F08
// (the old word) first when it differs and the old word is not 0; a third pass calls
// 80037F6C (the table's word) for each entry whose record (the word at (the word at
// 8003CE24 (e) + 4) + 4) has bit 0 of its byte +0x29 clear; then 80038000 (z) and
// 80037FD0 (). What the entries are is not known. Caller: 800370F4 (in 80037078).
// Frame 0x20: r26-r31 by stmw at +8; r29 = d, r31 = z, r30 = the entry (first pass),
// then 803E7BFC; r28 = 803E7BFC, then the value, then the third pass's position; r27 =
// the position; r26 = the entry (second pass), r27 (third). r3 as the last callee leaves
// it. Time: 17, 2, 2, 4; per entry 2 (the test), 2, 3, 4, 1 when it differs, 2, 1 when
// 0, 2, 2; 2, 1, 2, 2 when z; 2, 2 when not z; 1, 5, per entry 2, 2, 3, 5, 2, 1, 1, 2,
// 2; 1, 3, per entry 2, 2, 5, then 2 and 3, or 5, 2, 2; 2, 2, 1; 16.
void UpdateEntryTable803E7BFC_80037D60(void) {
    g_charge(17);
    uint32_t sp = enter_frame(0x20);
    uint32_t f = sp - 0x20;
    save_regs_from(26, f + 8);
    uint32_t d = 0, z = 0;
    g_set_gpr(29, 0);
    g_set_gpr(31, 0);
    g_call_from(CALL_8003CE2C, 0x80037D78);
    g_charge(2);
    uint32_t e = g_gpr(3);
    g_set_gpr(30, e);
    g_call_from(BYTE_805D877C_8005E9D0, 0x80037D80);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(4);
        set_r3(0x803E0000);
        uint32_t k = 0;
        g_set_gpr(27, 0);
        g_set_gpr(28, TABLE_803E7BFC);
        for (;;) {
            g_charge(2);
            if (e == 0) break;
            g_charge(2);
            set_r3(e);
            g_call_from(CALL_8003CE24, 0x80037DA0);
            g_charge(3);
            set_r3(R32(R32(g_gpr(3) + 4) + 0x20));
            g_call_from(CALL_8004E07C, 0x80037DAC);
            g_charge(4);
            uint32_t old = R32(TABLE_803E7BFC + ((k << 2) & 0x3FC));
            if (g_gpr(3) != old) {
                g_charge(1);
                d = 1;
                g_set_gpr(29, 1);
            }
            g_charge(2);
            if (old == 0) {
                g_charge(1);
                z = 1;
                g_set_gpr(31, 1);
            }
            g_charge(2);
            set_r3(e);
            g_call_from(CALL_8003CE3C, 0x80037DD4);
            g_charge(2);
            e = g_gpr(3);
            g_set_gpr(30, e);
            k++;
            g_set_gpr(27, k);
        }
        g_charge(2);
        if ((z & 0xFF) != 0) {
            g_charge(1);
            g_call_from(BYTE_805D877C_8005E9D0, 0x80037DF0);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) {
                g_charge(2);
                set_r3(0);
                g_call(CALL_8003776C);
            }
        }
        g_charge(2);
        int go = 1;
        if ((z & 0xFF) == 0) {
            g_charge(2);
            if ((d & 0xFF) == 0) go = 0;
        }
        if (go) {
            g_charge(1);
            g_call_from(CALL_8003CE2C, 0x80037E14);
            g_charge(5);
            g_set_gpr(4, 0x803E0000);
            uint32_t e2 = g_gpr(3);
            g_set_gpr(26, e2);
            k = 0;
            g_set_gpr(27, 0);
            g_set_gpr(30, TABLE_803E7BFC);
            for (;;) {
                g_charge(2);
                if (e2 == 0) break;
                g_charge(2);
                set_r3(e2);
                g_call_from(CALL_8003CE24, 0x80037E30);
                g_charge(3);
                set_r3(R32(R32(g_gpr(3) + 4) + 0x20));
                g_call_from(CALL_8004E07C, 0x80037E3C);
                g_charge(5);
                uint32_t off = (k << 2) & 0x3FC;
                g_set_gpr(29, off);
                uint32_t value = g_gpr(3);
                g_set_gpr(28, value);
                uint32_t old = R32(TABLE_803E7BFC + off);
                set_r3(old);
                if (value != old) {
                    g_charge(2);
                    if (old != 0) {
                        g_charge(1);
                        g_call(CALL_80037F08);
                    }
                    g_charge(1);
                    W32(TABLE_803E7BFC + off, value);
                }
                g_charge(2);
                set_r3(e2);
                g_call_from(CALL_8003CE3C, 0x80037E68);
                g_charge(2);
                e2 = g_gpr(3);
                g_set_gpr(26, e2);
                k++;
                g_set_gpr(27, k);
            }
            g_charge(1);
            g_call_from(CALL_8003CE2C, 0x80037E7C);
            g_charge(3);
            uint32_t pos = 0;
            g_set_gpr(28, 0);
            uint32_t e3 = g_gpr(3);
            g_set_gpr(27, e3);
            for (;;) {
                g_charge(2);
                if (e3 == 0) break;
                g_charge(2);
                set_r3(e3);
                g_call_from(CALL_8003CE24, 0x80037E90);
                g_charge(5);
                uint32_t rec = R32(R32(g_gpr(3) + 4) + 4);
                set_r3(rec);
                if (R8(rec + 0x29) & 1) {
                    g_charge(2);
                    set_r3(e3);
                    g_call_from(CALL_8003CE3C, 0x80037EAC);
                    g_charge(3);
                } else {
                    g_charge(5);
                    set_r3(R32(TABLE_803E7BFC + ((pos << 2) & 0x3FC)));
                    g_call(CALL_80037F6C);
                    g_charge(2);
                    set_r3(e3);
                    g_call_from(CALL_8003CE3C, 0x80037ED4);
                    g_charge(2);
                }
                e3 = g_gpr(3);
                g_set_gpr(27, e3);
                pos++;
                g_set_gpr(28, pos);
            }
            g_charge(2);
            set_r3(z);
            g_call(CALL_80038000);
            g_charge(1);
            g_call(CALL_80037FD0);
        }
    }
    g_charge(16);
    load_regs_from(26, f + 8);
    g_set_gpr(1, sp);
}

// 8003803C (): for each node n of the list whose address is at 805D859C (first at its
// +8; the next node taken with Field14OrNull before n is handled): when n is of kind 2,
// 80043EC4 (n) gives byte 0 and 800924DC (8004E07C (the word at (the word at n + 4) +
// 0x20)) is not 0: 80096628 (n), then n moves to the list at 805D8594, at its head when
// the byte +0x28 of its record (the word at (the word at n + 4) + 4) is not 0, else at
// its tail, and bit 2 of the record's byte +0x29 (n + 4 and the record read again) is
// cleared. The reverse of 80037B54's move. Caller: 80038014 (in 80038000). Frame 0x10:
// r31 at +0xC (= n), r30 at +8 (= the next node). r3 as the last callee leaves it.
// Time: 9, 2; per node 2 (the test), 3, 2, 2, 3, 1, 2, 2, 5, the move, 5; 3, 1; 7.
void MoveNodesToList805D8594_8003803C(void) {
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    uint32_t f = sp - 0x10;
    save_reg(31, f + 0xC);
    save_reg(30, f + 8);
    uint32_t n = R32(R32(LIST_805D859C) + 8);
    set_r3(n);
    g_set_gpr(31, n);
    g_call_from(FIELD14_OR_NULL_8009681C, 0x8003805C);
    g_charge(2);
    uint32_t next = g_gpr(3);
    g_set_gpr(30, next);
    for (;;) {
        g_charge(2);
        if (n == 0) break;
        g_charge(3);
        if (R32(n) == 2) {
            g_charge(2);
            set_r3(n);
            g_call(CALL_80043EC4);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) {
                g_charge(3);
                set_r3(R32(R32(n + 4) + 0x20));
                g_call(CALL_8004E07C);
                g_charge(1);
                g_call(CALL_800924DC);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(2);
                    set_r3(n);
                    g_call(CALL_80096628);
                    g_charge(5);
                    int front = R8(R32(R32(n + 4) + 4) + 0x28) != 0;
                    uint32_t to = unlink_node(n, LIST_805D8594, 4);
                    link_node(n, to, front);
                    g_charge(5);
                    uint32_t rec = R32(R32(n + 4) + 4);
                    W8(rec + 0x29, R8(rec + 0x29) & 0xFB);
                }
            }
        }
        g_charge(3);
        n = next;
        g_set_gpr(31, n);
        set_r3(next);
        g_call_from(FIELD14_OR_NULL_8009681C, 0x80038258);
        g_charge(1);
        next = g_gpr(3);
        g_set_gpr(30, next);
    }
    g_charge(7);
    load_reg(31, f + 0xC);
    load_reg(30, f + 8);
    g_set_gpr(1, sp);
}
