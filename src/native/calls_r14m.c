// Round 14 batch m: functions of 80194AC0-801A22B8 that call other game functions,
// whose callees can make the thread sleep or give way to another (tools/g_call_check.py:
// `switch`; the runtime handles that since decision 0005). Most are small: functions that
// by their shape are C++ destructors (a word set at +0, members and the base torn down,
// the object handed to a release function when the short second argument is > 0; the
// compiler's usual shape for a destructor with a "delete me" flag, a guess), static
// objects built once behind a guard byte and registered with 8001DF18
// (__register_global_object, by its symbol), string copies through 80196798 (by its use,
// an allocation of r3 bytes) and 8019699C (MemmoveVia800031EC, native), and a disc
// helper around the OS's DVD functions (named by their symbols). What the objects are
// is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block that ends
// in a call is charged before the call, the callee passes its own time; `mtlr` counts 2
// and `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Frames: each function builds the original's stack frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there, and
// the bytes the original writes into its own frame at the original's address. The saved
// registers are loaded back from their slots at the end, as the epilogue does, and r1 is
// put back. Each callee gets the argument registers as the original leaves them;
// registers the original does not set before a call are left as the previous callee
// left them. Where a callee is called from more than one place, or in a loop, every
// call of it names its site (g_call_from).
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRLEN_800187A0 = 0x800187A0,         // strlen, by its symbol
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    INIT_ONCE_800101AC = 0x800101AC,      // () with no result read; run once from 80196878
    IS_THREAD_80010CCC = 0x80010CCC,      // IsThread803D0DB8_80010CCC (native)
    ALLOC_800105E4 = 0x800105E4,          // (size) -> address, by its use here
    ALLOC_8006D264 = 0x8006D264,          // (size) -> address, by its use here
    DVD_PATH_TO_ENTRYNUM_800B1270 = 0x800B1270,    // DVDConvertPathToEntrynum, by its symbol
    DVD_FAST_OPEN_800B1564 = 0x800B1564,  // (entry number, file info) -> 0 on failure;
                                          // DVDFastOpen by the arguments, a guess
    CALL_8018B064 = 0x8018B064,
    STRING_LENGTH16_80192180 = 0x80192180,  // StringLength16_80192180 (native)
    CALL_801935C4 = 0x801935C4,
    CALL_80194B30 = 0x80194B30,           // (p): the release at the end of 80194AC0
    CALL_80194B70 = 0x80194B70,
    CALL_80195028 = 0x80195028,           // (p): the release at the end of 80194FC4
    SET_STRING_80195234 = 0x80195234,     // (object, new text), by its use in 801951B0
    ALLOC_80196798 = 0x80196798,          // (size) -> address, by its use here
    FREE_801967E0 = 0x801967E0,           // Call8006D374OnLocalCopy_801967E0 (native)
    ALLOC_80196878 = 0x80196878,          // (size) -> address (in this batch)
    RELEASE_801968E4 = 0x801968E4,        // (p): the release at the end of 801990F8
    MEMMOVE_8019699C = 0x8019699C,        // MemmoveVia800031EC_8019699C (to, from, size)
    RESET_8019758C = 0x8019758C,          // SetWord805D6F58MinusOne_8019758C (native)
    CALL_80198A5C = 0x80198A5C,
    COPY_PAIR_80198C0C = 0x80198C0C,      // CopyPairToField4_80198C0C (native)
    CALL_8019A99C = 0x8019A99C,
    CALL_8019AB68 = 0x8019AB68,
    STATIC_803B58E4_8019ABA8 = 0x8019ABA8,  // () -> 803B58E4 (in this batch)
    CALL_8019BD30 = 0x8019BD30,
    CALL_801A1D18 = 0x801A1D18,
    SET_STRING_801A220C = 0x801A220C,     // (object, &text) (in this batch)
    CALL_801A2184 = 0x801A2184,
    CALL_801A22B8 = 0x801A22B8,
    CALL_801A22FC = 0x801A22FC,
    CALL_801AC478 = 0x801AC478,
    CALL_801C1A6C = 0x801C1A6C,
    CALL_801C93AC = 0x801C93AC,
    CALL_801C9518 = 0x801C9518,
    CALL_801D14A4 = 0x801D14A4,

    TREE_END = 0x80238FC8,                // the end node of the trees built here
    EMPTY_STRING_WORD_805D83A8 = 0x805D83A8,  // a word compared with string addresses:
                                          // by its use, the address of a shared empty
                                          // string that is never freed (a guess)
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
// Destructors

// The shape of 80194AC0, 80194FC4 and 801990F8: frame 0x10, r31 saved at +0xC and = the
// flag (second argument), r30 saved at +8 and = p; r3 = p at the end on every path.
static uint32_t open_destructor(uint32_t *frame) {
    uint32_t sp = enter_frame(0x10);
    *frame = sp - 0x10;
    save_reg(31, *frame + 0xC);
    g_set_gpr(31, G_ARG(1));
    save_reg(30, *frame + 8);
    g_set_gpr(30, G_ARG(0));
    return sp;
}

static void close_destructor(uint32_t sp, uint32_t frame, uint32_t p) {
    G_RETURN(p);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80194AC0 (p, flag) -> p: when p is not 0, the word at p = 802379E0, then
// 80194B70 (p + 0x2C, -1), 801AC478 (p, 0), and when (short) flag > 0, 80194B30 (p).
// A destructor by its shape (a guess): 802379E0 its class's table, 80194B70 a member's
// destructor, 801AC478 the base's, 80194B30 the release. Caller: 80194A9C (in 80194A24),
// the only direct one. Time: 8; 6, 3, 2 (and 2) when p is not 0; 8 at the end.
void Destructor802379E0_80194AC0(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1), frame;
    g_charge(8);
    uint32_t sp = open_destructor(&frame);
    if (p != 0) {
        g_charge(6);
        g_write32(p, 0x802379E0);
        g_set_gpr(3, p + 0x2C);
        g_set_gpr(4, 0xFFFFFFFFu);
        g_call(CALL_80194B70);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, 0);
        g_call(CALL_801AC478);
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(CALL_80194B30);
        }
    }
    g_charge(8);
    close_destructor(sp, frame, p);
}

// 80194FC4 (p, flag) -> p: when p is not 0, 8018B064 (p + 0x20, -1), 801D14A4 (p, -1),
// and when (short) flag > 0, 80195028 (p). A destructor by its shape (a guess), with no
// table word of its own. Caller: 80196678 (in 80196654), the only direct one. Time: 8;
// 3, 3, 2 (and 2) when p is not 0; 8 at the end.
void Destructor_80194FC4(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1), frame;
    g_charge(8);
    uint32_t sp = open_destructor(&frame);
    if (p != 0) {
        g_charge(3);
        g_set_gpr(3, p + 0x20);
        g_set_gpr(4, 0xFFFFFFFFu);
        g_call(CALL_8018B064);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, 0xFFFFFFFFu);
        g_call(CALL_801D14A4);
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(CALL_80195028);
        }
    }
    g_charge(8);
    close_destructor(sp, frame, p);
}

// 801990F8 (p, flag) -> p: when p is not 0, the word at p = 80236F90, 8019A99C
// (8019ABA8 (), p), then (p tested again) the word at p = 80236F54 and 8019BD30 (p, 0),
// and when (short) flag > 0, 801968E4 (p). A destructor by its shape (a guess):
// 8019A99C takes p out of the static container 8019ABA8 returns, 8019BD30 the base's
// destructor. 8019ABA8 is called with r3 = 80230000 (a `lis` half the original leaves
// there; it reads no argument). Callers: 801AC4C8 (in 801AC478), 801C86EC (in 801C868C).
// Time: 8; 4, 2, 2, 6, 2 (and 2) when p is not 0; 8 at the end.
void Destructor80236F90_801990F8(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(1), frame;
    g_charge(8);
    uint32_t sp = open_destructor(&frame);
    if (p != 0) {
        g_charge(4);
        g_write32(p, 0x80236F90);
        g_set_gpr(3, 0x80230000);
        g_call(STATIC_803B58E4_8019ABA8);
        g_charge(2);
        g_set_gpr(4, p);
        g_call(CALL_8019A99C);
        g_charge(2);
        if (p != 0) {
            g_charge(6);
            g_set_gpr(4, 0x80230000);
            g_set_gpr(3, p);
            g_write32(p, 0x80236F54);
            g_set_gpr(4, 0);
            g_call(CALL_8019BD30);
        }
        g_charge(2);
        if ((int16_t)flag > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(RELEASE_801968E4);
        }
    }
    g_charge(8);
    close_destructor(sp, frame, p);
}

// ---------------------------------------------------------------------------------
// Others of 801951B0-801990A0

// 801951B0 (a, s) -> a: appends the string s to a's text, the word at a + 0 (by the
// calls, a guess): when strlen (s) = n is not 0, m = 80192180 (a) & 0xFFFF (its length),
// b = 80196798 (m + n + 1), 8019699C (b, the word at a, m), 8019699C (b + m, s, n + 1),
// 80195234 (a, b). Frame 0x20, r27-r31 saved by stmw at +0xC; r27 = a, r28 = s, r31 = n,
// r30 = m, r29 = b. Caller: 80195194 (in 80195170), the only direct one. Time: 18, 2;
// 2, 4, 4, 4, 3 when n is not 0; 17 at the end.
void AppendString_801951B0(void) {
    uint32_t a = G_ARG(0), s = G_ARG(1);
    g_charge(18);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(27, frame + 0xC);
    g_set_gpr(28, s);
    g_set_gpr(27, a);
    g_set_gpr(3, s);
    g_call(STRLEN_800187A0);
    uint32_t n = g_gpr(3);
    g_set_gpr(31, n);
    g_charge(2);
    if (n != 0) {
        g_charge(2);
        g_set_gpr(3, a);
        g_call(STRING_LENGTH16_80192180);
        uint32_t m = g_gpr(3) & 0xFFFF;
        g_set_gpr(30, m);
        g_charge(4);
        g_set_gpr(3, m + n + 1);
        g_call(ALLOC_80196798);
        uint32_t b = g_gpr(3);
        g_charge(4);
        g_set_gpr(4, g_read32(a));
        g_set_gpr(29, b);
        g_set_gpr(5, m);
        g_call_from(MEMMOVE_8019699C, 0x801951FC);
        g_charge(4);
        g_set_gpr(4, s);
        g_set_gpr(3, b + m);
        g_set_gpr(5, n + 1);
        g_call_from(MEMMOVE_8019699C, 0x8019520C);
        g_charge(3);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_call(SET_STRING_80195234);
    }
    g_charge(17);
    G_RETURN(a);
    load_regs_from(27, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80195504 (x) -> 1 when 801935C4 (the word at 805D96D0, x) returns a low byte not 0,
// else 0; then 801C93AC (the word at 805D96D4), 801C9518 (the word at 805D96D4, read
// again) and 801C1A6C () (r3 as 801C9518 leaves it), whatever the first result. Frame
// 0x10, r31 saved at +0xC and = the result (0 during the first call). Callers: 800EE340
// (in 800EE310), 800EE3D4 and 800EE3E4 (in 800EE3AC), 800EE458 (in 800EE440), 800EFDC4
// (in 800EFCA0). Time: 8, 2 (and 1), 2, 2, 1, 7.
void Check801935C4ThenUpdate_80195504(void) {
    uint32_t x = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    g_set_gpr(4, x);
    save_reg(31, frame + 0xC);
    g_set_gpr(31, 0);
    g_set_gpr(3, g_read32(0x805D96D0));
    g_call(CALL_801935C4);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        g_set_gpr(31, 1);
    }
    g_charge(2);
    g_set_gpr(3, g_read32(0x805D96D4));
    g_call(CALL_801C93AC);
    g_charge(2);
    g_set_gpr(3, g_read32(0x805D96D4));
    g_call(CALL_801C9518);
    g_charge(1);
    g_call(CALL_801C1A6C);
    g_charge(7);
    G_RETURN(g_gpr(31));
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80196878 (size) -> address: on the first call (the byte at 805D96E8 is 0) sets that
// byte to 1 and runs 800101AC (); then, when the word at 805D96EC is not 0 and
// 80010CCC () returns a low byte not 0, 800105E4 (size), else 8006D264 (size); the
// result is the callee's. By its use (101 direct callers pass a size and keep the
// result) an allocation that picks one of two heaps by the running thread (a guess).
// Frame 0x10, r31 saved at +0xC and = size during the calls. Time: 8 (and 3), 3, then
// 1 and 2 when the word is not 0; 2 + 1 to 800105E4, or 2 to 8006D264; 6 at the end.
void Allocate_80196878(void) {
    uint32_t size = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, size);
    if (g_read8(0x805D96E8) == 0) {
        g_charge(3);
        g_write8(0x805D96E8, 1);
        g_call(INIT_ONCE_800101AC);
    }
    g_charge(3);
    int other = 0;
    if ((int32_t)g_read32(0x805D96EC) != 0) {
        g_charge(1);
        g_call(IS_THREAD_80010CCC);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            g_set_gpr(3, size);
            g_call(ALLOC_800105E4);
            g_charge(1);
            other = 1;
        }
    }
    if (!other) {
        g_charge(2);
        g_set_gpr(3, size);
        g_call(ALLOC_8006D264);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 801975A0 (path) -> 805D6F1C or 0: opens a file into the file info at 805D6F1C. On the
// first call (the byte at 805D9724 is 0) 8019758C () and the byte set to 1. Then
// e = DVDConvertPathToEntrynum (path), kept at 805D6F58 (805D6F1C + 0x3C); 0 when e is
// -1, or when 800B1564 (e, 805D6F1C) returns 0; else the words at 805D6F1C + 0x44 = 0,
// + 0x40 and 805D9710 = (the word at + 0x34, its length) rounded up to 32, and 805D9714
// = 800105E4 (that size), the result 805D6F1C. Frame 0x10, r31 saved at +0xC and = path
// during 8019758C, 805D6F1C after. Callers: 80188094 (in 80188044), 80195598 and
// 80195668 (in 8019555C). Time: 8 (and 1, 2), 5, 5; 2 when e is -1; else 2, 2; 2 when
// the open fails; else 8, 2; 6 at the end.
void OpenFile805D6F1C_801975A0(void) {
    enum { INFO = 0x805D6F1C };
    uint32_t path = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, path);
    if (g_read8(0x805D9724) == 0) {
        g_charge(1);
        g_call(RESET_8019758C);
        g_charge(2);
        g_write8(0x805D9724, 1);
    }
    g_charge(5);
    g_set_gpr(4, 0x805D0000);
    g_set_gpr(3, path);
    g_set_gpr(31, INFO);
    g_call(DVD_PATH_TO_ENTRYNUM_800B1270);
    g_charge(5);
    uint32_t e = g_gpr(3);
    g_set_gpr(4, INFO);
    g_write32(INFO + 0x3C, e);
    if ((int32_t)e == -1) {
        g_charge(2);
        G_RETURN(0);
    } else {
        g_charge(2);
        g_set_gpr(4, INFO);
        g_call(DVD_FAST_OPEN_800B1564);
        g_charge(2);
        if ((int32_t)g_gpr(3) == 0) {
            g_charge(2);
            G_RETURN(0);
        } else {
            g_charge(8);
            uint32_t length = g_read32(INFO + 0x34);
            g_write32(INFO + 0x44, 0);
            uint32_t size = (length + 0x1F) & ~0x1Fu;
            g_write32(INFO + 0x40, size);
            g_write32(0x805D9710, size);
            g_set_gpr(3, size);
            g_call(ALLOC_800105E4);
            g_charge(2);
            g_write32(0x805D9714, g_gpr(3));
            G_RETURN(INFO);
        }
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 801990A0 (a, b): 8019A99C (8019ABA8 (), a), 80198C0C (a, b), 8019AB68 (8019ABA8 (), a).
// By the calls, a takes itself out of the static container 8019ABA8 returns, copies a
// pair from b, and goes back in (a guess). r3 is left as 8019AB68 leaves it (INT; no
// direct caller). Frame 0x10, r31 saved at +0xC and = b, r30 saved at +8 and = a.
// Time: 8, 2, 3, 1, 2, 7.
void Reenter_801990A0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    g_call_from(STATIC_803B58E4_8019ABA8, 0x801990BC);
    g_charge(2);
    g_set_gpr(4, a);
    g_call(CALL_8019A99C);
    g_charge(3);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_call(COPY_PAIR_80198C0C);
    g_charge(1);
    g_call_from(STATIC_803B58E4_8019ABA8, 0x801990D4);
    g_charge(2);
    g_set_gpr(4, a);
    g_call(CALL_8019AB68);
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Static objects built on first use, behind a guard byte (tested signed against 0).
// Each reads a byte of its own frame that it never wrote (frame + 8, and frame + 0x10
// in the two-tree ones: whatever an earlier call left there) and copies it into the
// object, as the original does; the frame words are read at the original's point.

// 80197B20 () -> 803B5824: built once (guard byte 805D9729): its word +0 = 80236F28,
// byte +8 = 0, byte +0x10 = the byte at 805D9728 (also written to frame + 0xC), byte
// +0x11 = the byte at frame + 8; a header node of 0x18 bytes (80196798) at +4 with the
// count +0xC = 0; then bytes +0x14 = 0, word +0x18 = 0, byte +0x1C = 0; registered with
// 8001DF18 (803B5824, 801989F0, 803B5818). Frame 0x20, r31 saved at +0x1C and = 803B5824.
// 181 direct callers (80197994 ... 801CFA7C). Time: 7 + 8 when built already;
// 7, 14, the call, 21, the call, 2, 8 the first time.
void Static803B5824_80197B20(void) {
    enum { OBJ = 0x803B5824 };
    g_charge(7);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    if ((int8_t)g_read8(0x805D9729) == 0) {
        g_charge(14);
        uint8_t b5 = g_read8(0x805D9728);
        uint8_t b0 = g_read8(frame + 8);
        g_set_gpr(31, OBJ);
        g_write32(OBJ, 0x80236F28);
        g_write8(frame + 0xC, b5);
        g_write8(OBJ + 8, 0);
        g_write8(OBJ + 0x10, b5);
        g_write8(OBJ + 0x11, b0);
        g_set_gpr(3, 0x18);
        g_set_gpr(4, 0);
        g_set_gpr(5, b5);
        g_call(ALLOC_80196798);
        g_charge(21);
        uint32_t n = g_gpr(3);
        g_write32(n + 4, TREE_END);
        g_write32(n + 0xC, 0);
        g_write32(OBJ + 4, n);
        g_write32(OBJ + 0xC, 0);
        g_write32(n, n);
        uint32_t h = g_read32(OBJ + 4);
        g_write32(h + 8, h);
        g_write8(OBJ + 0x14, 0);
        g_write32(OBJ + 0x18, 0);
        g_write8(OBJ + 0x1C, 0);
        g_set_gpr(3, OBJ);
        g_set_gpr(4, 0x801989F0);
        g_set_gpr(5, 0x803B5818);
        g_set_gpr(6, OBJ);
        g_set_gpr(7, h);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(0x805D9729, 1);
    }
    g_charge(8);
    G_RETURN(OBJ);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}

// The two-tree objects 8019ABA8 and 8019D71C: byte +4 = 0, +0xC = a flag byte (also
// written to frame + 0xC), +0xD = the byte at frame + 8; a header node of 0x14 bytes at
// +0 with +8 = 0; byte +0x14 = 0, +0x1C = a second flag byte (also to frame + 0x14),
// +0x1D = the byte at frame + 0x10; a second header node at +0x10 with +0x18 = 0. Each
// header's words: +4 = 80238FC8 (the end node), +0xC = 0, +0 and +8 = itself.

// 8019ABA8 () -> 803B58E4: built once (guard byte 805D9745): two trees (above), the
// first flagged by the byte at 805D9740, the second (0x20-byte header) by the byte at
// 805D9744, then byte +0x20 = 1 and registered with 8001DF18 (803B58E4, 8019B544,
// 803B58D8). Frame 0x20, r31 saved at +0x1C and = 803B58E4. 23 direct callers. Time:
// 7 + 8 when built already; 7, 11, the call, 18, the call, 18, the call, 2, 8 the
// first time.
void Static803B58E4_8019ABA8(void) {
    enum { OBJ = 0x803B58E4 };
    g_charge(7);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    if ((int8_t)g_read8(0x805D9745) == 0) {
        g_charge(11);
        uint8_t b5 = g_read8(0x805D9740);
        g_set_gpr(31, OBJ);
        uint8_t b0 = g_read8(frame + 8);
        g_write8(frame + 0xC, b5);
        g_write8(OBJ + 4, 0);
        g_write8(OBJ + 0xC, b5);
        g_write8(OBJ + 0xD, b0);
        g_set_gpr(3, 0x14);
        g_set_gpr(4, 0);
        g_set_gpr(5, b5);
        g_call_from(ALLOC_80196798, 0x8019ABEC);
        g_charge(18);
        uint32_t n = g_gpr(3);
        uint8_t c0 = g_read8(frame + 0x10);
        g_write32(n + 4, TREE_END);
        g_write32(n + 0xC, 0);
        g_write32(OBJ, n);
        g_write32(OBJ + 8, 0);
        g_write32(n, n);
        uint32_t h = g_read32(OBJ);
        g_write32(h + 8, h);
        uint8_t c4 = g_read8(0x805D9744);
        g_write8(OBJ + 0x14, 0);
        g_write8(frame + 0x14, c4);
        g_write8(OBJ + 0x1C, c4);
        g_write8(OBJ + 0x1D, c0);
        g_set_gpr(3, 0x20);
        g_set_gpr(4, c4);
        g_set_gpr(5, 0);
        g_call_from(ALLOC_80196798, 0x8019AC34);
        g_charge(18);
        uint32_t n2 = g_gpr(3);
        g_write32(n2 + 4, TREE_END);
        g_write32(n2 + 0xC, 0);
        g_write32(OBJ + 0x10, n2);
        g_write32(OBJ + 0x18, 0);
        g_write32(n2, n2);
        uint32_t h2 = g_read32(OBJ + 0x10);
        g_write32(h2 + 8, h2);
        g_write8(OBJ + 0x20, 1);
        g_set_gpr(3, OBJ);
        g_set_gpr(4, 0x8019B544);
        g_set_gpr(5, 0x803B58D8);
        g_set_gpr(6, h2);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(0x805D9745, 1);
    }
    g_charge(8);
    G_RETURN(OBJ);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}

// 8019D71C () -> 803B598C: built once (guard byte 805D975D): two trees as 8019ABA8's,
// flagged by the bytes at 805D9758 and 805D975C, both headers 0x14 bytes; then the word
// +0x20 = 80236FCC and registered with 8001DF18 (803B598C, 8019DA84, 803B5980). Frame
// 0x20, r31 saved at +0x1C and = 803B598C. Callers: 6 direct ones. Time: 7 + 8 when built
// already; 7, 11, the call, 18, the call, 21, the call, 2, 8 the first time.
void Static803B598C_8019D71C(void) {
    enum { OBJ = 0x803B598C };
    g_charge(7);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    if ((int8_t)g_read8(0x805D975D) == 0) {
        g_charge(11);
        uint8_t b5 = g_read8(0x805D9758);
        g_set_gpr(31, OBJ);
        uint8_t b0 = g_read8(frame + 8);
        g_write8(frame + 0xC, b5);
        g_write8(OBJ + 4, 0);
        g_write8(OBJ + 0xC, b5);
        g_write8(OBJ + 0xD, b0);
        g_set_gpr(3, 0x14);
        g_set_gpr(4, 0);
        g_set_gpr(5, b5);
        g_call_from(ALLOC_80196798, 0x8019D760);
        g_charge(18);
        uint32_t n = g_gpr(3);
        uint8_t c0 = g_read8(frame + 0x10);
        g_write32(n + 4, TREE_END);
        g_write32(n + 0xC, 0);
        g_write32(OBJ, n);
        g_write32(OBJ + 8, 0);
        g_write32(n, n);
        uint32_t h = g_read32(OBJ);
        g_write32(h + 8, h);
        uint8_t c4 = g_read8(0x805D975C);
        g_write8(OBJ + 0x14, 0);
        g_write8(frame + 0x14, c4);
        g_write8(OBJ + 0x1C, c4);
        g_write8(OBJ + 0x1D, c0);
        g_set_gpr(3, 0x14);
        g_set_gpr(4, c4);
        g_set_gpr(5, 0);
        g_call_from(ALLOC_80196798, 0x8019D7A8);
        g_charge(21);
        uint32_t n2 = g_gpr(3);
        g_write32(n2 + 4, TREE_END);
        g_write32(n2 + 0xC, 0);
        g_write32(OBJ + 0x10, n2);
        g_write32(OBJ + 0x18, 0);
        g_write32(n2, n2);
        uint32_t h2 = g_read32(OBJ + 0x10);
        g_write32(h2 + 8, h2);
        g_write32(OBJ + 0x20, 0x80236FCC);
        g_set_gpr(3, OBJ);
        g_set_gpr(4, 0x8019DA84);
        g_set_gpr(5, 0x803B5980);
        g_set_gpr(6, OBJ);
        g_set_gpr(7, h2);
        g_set_gpr(8, 0);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(0x805D975D, 1);
    }
    g_charge(8);
    G_RETURN(OBJ);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}

// 8019F9E4 () -> 803B59FC: built once (guard byte 805D9781): its word +0 = 80237494 and
// then 80237484 (both stores are made), byte +8 = 0, +0x10 = the byte at 805D9780 (also
// to frame + 0xC), +0x11 = the byte at frame + 8; a header node of 0x18 bytes at +4 with
// +0xC = 0; registered with 8001DF18 (803B59FC, 801A0468, 803B59F0). Frame 0x20, r31
// saved at +0x1C and = 803B59FC. Callers: 7 direct ones. Time: 7 + 8 when built already;
// 7, 17, the call, 18, the call, 2, 8 the first time.
void Static803B59FC_8019F9E4(void) {
    enum { OBJ = 0x803B59FC };
    g_charge(7);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    if ((int8_t)g_read8(0x805D9781) == 0) {
        g_charge(17);
        uint8_t b5 = g_read8(0x805D9780);
        g_set_gpr(31, OBJ);
        uint8_t b0 = g_read8(frame + 8);
        g_write32(OBJ, 0x80237494);
        g_write32(OBJ, 0x80237484);
        g_write8(frame + 0xC, b5);
        g_write8(OBJ + 8, 0);
        g_write8(OBJ + 0x10, b5);
        g_write8(OBJ + 0x11, b0);
        g_set_gpr(3, 0x18);
        g_set_gpr(4, 0);
        g_set_gpr(5, b5);
        g_set_gpr(6, 0x80237484);
        g_call(ALLOC_80196798);
        g_charge(18);
        uint32_t n = g_gpr(3);
        g_write32(n + 4, TREE_END);
        g_write32(n + 0xC, 0);
        g_write32(OBJ + 4, n);
        g_write32(OBJ + 0xC, 0);
        g_write32(n, n);
        uint32_t h = g_read32(OBJ + 4);
        g_write32(h + 8, h);
        g_set_gpr(3, OBJ);
        g_set_gpr(4, 0x801A0468);
        g_set_gpr(5, 0x803B59F0);
        g_set_gpr(6, h);
        g_set_gpr(7, 0);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(0x805D9781, 1);
    }
    g_charge(8);
    G_RETURN(OBJ);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}

// 801A1498 () -> 803B5A2C: built once (guard byte 805D9791): byte +4 = 0, +0xC = the
// byte at 805D9790 (also to frame + 0xC), +0xD = the byte at frame + 8; a header node of
// 0x18 bytes at +0 with +8 = 0; registered with 8001DF18 (803B5A2C, 801A1A00, 803B5A20).
// Frame 0x10, no saved register. Caller: 1 direct one. Time: 6 + 7 when built already;
// 6, 11, the call, 17, the call, 2, 7 the first time.
void Static803B5A2C_801A1498(void) {
    enum { OBJ = 0x803B5A2C };
    g_charge(6);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    if ((int8_t)g_read8(0x805D9791) == 0) {
        g_charge(11);
        uint8_t b6 = g_read8(0x805D9790);
        uint8_t b0 = g_read8(frame + 8);
        g_write8(frame + 0xC, b6);
        g_write8(OBJ + 4, 0);
        g_write8(OBJ + 0xC, b6);
        g_write8(OBJ + 0xD, b0);
        g_set_gpr(3, 0x18);
        g_set_gpr(4, OBJ);
        g_set_gpr(5, 0);
        g_set_gpr(6, b6);
        g_call(ALLOC_80196798);
        g_charge(17);
        uint32_t n = g_gpr(3);
        g_write32(n + 4, TREE_END);
        g_write32(n + 0xC, 0);
        g_write32(OBJ, n);
        g_write32(OBJ + 8, 0);
        g_write32(n, n);
        uint32_t h = g_read32(OBJ);
        g_write32(h + 8, h);
        g_set_gpr(3, OBJ);
        g_set_gpr(4, 0x801A1A00);
        g_set_gpr(5, 0x803B5A20);
        g_set_gpr(6, h);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(0x805D9791, 1);
    }
    g_charge(7);
    G_RETURN(OBJ);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Strings held as an address at +8 of an object, with the word at 805D83A8 as the
// empty one (by its use: it is stored for an empty string and never handed to
// 801967E0; a guess)

// 801A220C (object, &s): n = strlen (s) & 0xFFFF (0 when s is 0); the old text t = the
// word at object + 8; the word at object + 8 = the word at 805D83A8 when n is 0, else a
// new copy: 80196798 (n + 1), stored there, then 8019699C (it, read back, s (read again
// from &s), n + 1); then 801967E0 (t) when t is not the word at 805D83A8. r3 as the last
// callee leaves it (INT). Frame 0x20, r28-r31 saved at +0x10 to +0x1C; r28 = object,
// r29 = &s then s, r30 = n, r31 = t. Callers: 801A1C2C (in 801A1BD0), 801A1F30 (in
// 801A1EAC). Time: 12, 1 + 2 or 1, 4; 3 or 2 + 5; 3 (and 2); 9.
void SetText8_801A220C(void) {
    uint32_t object = G_ARG(0), ps = G_ARG(1);
    g_charge(12);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, ps);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, object);
    uint32_t s = g_read32(ps);
    g_set_gpr(3, s);
    uint32_t n;
    if (s != 0) {
        g_charge(1);
        g_call(STRLEN_800187A0);
        g_charge(2);
        n = g_gpr(3) & 0xFFFF;
    } else {
        g_charge(1);
        n = 0;
    }
    g_charge(4);
    g_set_gpr(30, n);
    s = g_read32(ps);
    g_set_gpr(29, s);
    uint32_t t = g_read32(object + 8);
    g_set_gpr(31, t);
    if (n == 0) {
        g_charge(3);
        g_write32(object + 8, g_read32(EMPTY_STRING_WORD_805D83A8));
    } else {
        g_charge(2);
        g_set_gpr(3, n + 1);
        g_call(ALLOC_80196798);
        g_charge(5);
        g_write32(object + 8, g_gpr(3));
        g_set_gpr(4, s);
        g_set_gpr(5, n + 1);
        g_set_gpr(3, g_read32(object + 8));
        g_call(MEMMOVE_8019699C);
    }
    g_charge(3);
    if (t != g_read32(EMPTY_STRING_WORD_805D83A8)) {
        g_charge(2);
        g_set_gpr(3, t);
        g_call(FREE_801967E0);
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 801A1BD0 (x) -> the object 801A1D18 (x) returns: gives it a copy of the string at 805DBFE0
// (r2 - 0x5A00): the copy in a temporary at frame + 8 (the word at 805D83A8 when the
// string is empty, else 80196798 (n + 1) and 8019699C (it, 805DBFE0, n + 1)), then
// 801A220C (the object, frame + 8), and 801967E0 (the temporary, read back) when it is
// not the word at 805D83A8. Start-up code: no direct caller, run once at frame 126.
// Frame 0x20, r31 saved at +0x1C and = n, r30 saved at +0x18 and = the object. Time: 6,
// 4, 2; 3, or 2 + 4; 3, 4 (and 1), 8.
void BuildWithString805DBFE0_801A1BD0(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_call(CALL_801A1D18);
    g_charge(4);
    uint32_t object = g_gpr(3);
    g_set_gpr(3, 0x805DBFE0);
    g_set_gpr(30, object);
    g_call(STRLEN_800187A0);
    g_charge(2);
    uint32_t n = g_gpr(3);
    g_set_gpr(31, n);
    if (n == 0) {
        g_charge(3);
        g_write32(frame + 8, g_read32(EMPTY_STRING_WORD_805D83A8));
    } else {
        g_charge(2);
        g_set_gpr(3, n + 1);
        g_call(ALLOC_80196798);
        g_charge(4);
        g_write32(frame + 8, g_gpr(3));
        g_set_gpr(5, n + 1);
        g_set_gpr(4, 0x805DBFE0);
        g_call(MEMMOVE_8019699C);
    }
    g_charge(3);
    g_set_gpr(3, object);
    g_set_gpr(4, frame + 8);
    g_call(SET_STRING_801A220C);
    g_charge(4);
    uint32_t tmp = g_read32(frame + 8);
    g_set_gpr(3, tmp);
    if (tmp != g_read32(EMPTY_STRING_WORD_805D83A8)) {
        g_charge(1);
        g_call(FREE_801967E0);
    }
    g_charge(8);
    G_RETURN(object);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
}

// 801A1EAC (_, object, key): a temporary at frame + 0xC starts as the word at 805D83A8
// and is filled by 80198A5C (key, frame + 0xC) (by its use, a string looked up for key);
// its length n = strlen (it) & 0xFFFF (0 when it is 0); a copy in a second temporary at
// frame + 8 (the word at 805D83A8 when n is 0, else 80196798 (n + 1) and 8019699C (it,
// the first, n + 1)); 801A220C (object, frame + 8); then 801967E0 on each temporary,
// second then first (read back), that is not the word at 805D83A8. r3 as the last
// instruction or callee leaves it (INT). Start-up code: no direct caller, run once at
// frame 126. Frame 0x20, r29-r31 saved at +0x14 to +0x1C; r29 = object, r31 = n, r30 =
// the first temporary. Time: 12, 3, 1 + 2 or 1, 3; 3, or 2 + 4; 3, 4 (and 1), 4 (and
// 1), 8.
void SetTextFromKey_801A1EAC(void) {
    uint32_t object = G_ARG(1), key = G_ARG(2);
    g_charge(12);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    g_set_gpr(3, key);
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, object);
    g_set_gpr(4, frame + 0xC);
    g_write32(frame + 0xC, g_read32(EMPTY_STRING_WORD_805D83A8));
    g_call(CALL_80198A5C);
    g_charge(3);
    uint32_t first = g_read32(frame + 0xC);
    g_set_gpr(3, first);
    uint32_t n;
    if (first != 0) {
        g_charge(1);
        g_call(STRLEN_800187A0);
        g_charge(2);
        n = g_gpr(3) & 0xFFFF;
    } else {
        g_charge(1);
        n = 0;
    }
    g_charge(3);
    g_set_gpr(31, n);
    first = g_read32(frame + 0xC);
    g_set_gpr(30, first);
    if (n == 0) {
        g_charge(3);
        g_write32(frame + 8, g_read32(EMPTY_STRING_WORD_805D83A8));
    } else {
        g_charge(2);
        g_set_gpr(3, n + 1);
        g_call(ALLOC_80196798);
        g_charge(4);
        g_write32(frame + 8, g_gpr(3));
        g_set_gpr(4, first);
        g_set_gpr(5, n + 1);
        g_call(MEMMOVE_8019699C);
    }
    g_charge(3);
    g_set_gpr(3, object);
    g_set_gpr(4, frame + 8);
    g_call(SET_STRING_801A220C);
    g_charge(4);
    uint32_t tmp = g_read32(frame + 8);
    g_set_gpr(3, tmp);
    if (tmp != g_read32(EMPTY_STRING_WORD_805D83A8)) {
        g_charge(1);
        g_call_from(FREE_801967E0, 0x801A1F44);
    }
    g_charge(4);
    tmp = g_read32(frame + 0xC);
    g_set_gpr(3, tmp);
    if (tmp != g_read32(EMPTY_STRING_WORD_805D83A8)) {
        g_charge(1);
        g_call_from(FREE_801967E0, 0x801A1F58);
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 801A1F78 (a, b, s) -> p: p = 80196878 (0x20); when p is not 0, 801A22B8 (p, b); the
// word at p + 4 = a (written also when p is 0, as the original does); when s is not 0,
// 801A2184 (frame + 8, s) fills a temporary (a string, by 801A1BD0's likeness, a guess),
// 801A22FC (p, frame + 8), and 801967E0 (the temporary, read back) when it is not the
// word at 805D83A8. Start-up code: no direct caller, called 11 times at frame 126.
// Frame 0x20, r28-r31 saved at +0x10 to +0x1C; r28 = a, r29 = b, r30 = s, r31 = p.
// Time: 12, 2 (and 2), 3; when s is not 0, 3, 3, 4 (and 1); 10.
void NewObject20_801A1F78(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), s = G_ARG(2);
    g_charge(12);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, s);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, b);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, a);
    g_set_gpr(3, 0x20);
    g_call(ALLOC_80196878);
    g_charge(2);
    uint32_t p = g_gpr(3);
    g_set_gpr(31, p);
    if (p != 0) {
        g_charge(2);
        g_set_gpr(4, b);
        g_call(CALL_801A22B8);
    }
    g_charge(3);
    g_write32(p + 4, a);
    if (s != 0) {
        g_charge(3);
        g_set_gpr(4, s);
        g_set_gpr(3, frame + 8);
        g_call(CALL_801A2184);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, frame + 8);
        g_call(CALL_801A22FC);
        g_charge(4);
        uint32_t tmp = g_read32(frame + 8);
        g_set_gpr(3, tmp);
        if (tmp != g_read32(EMPTY_STRING_WORD_805D83A8)) {
            g_charge(1);
            g_call(FREE_801967E0);
        }
    }
    g_charge(10);
    G_RETURN(p);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}
