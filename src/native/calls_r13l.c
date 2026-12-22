// Round 13 batch l: short functions of 8018F790-80194438 that call other game functions,
// some of which can make the thread sleep or give way to another (tools/g_call_check.py
// says `switch` or `pointer` for nearly all of them). Most are wrappers that pass their
// arguments on, constructors that set a few words and call another constructor, and
// small loops over linked records. What the records are is not known unless a comment
// says so; names of callees in comments are by what the code here does with them.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them, and each block's time charged before
// the call that ends it (other threads read the clock while this one is in a call); the
// callee passes its own time. `mtlr` counts 2, `lmw`/`stmw` 11. Callers named are every
// direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds its original's stack frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot (stmw: r27..r31 upwards), r1 at the frame during
// the calls, each callee-saved register holding during a call what the original has in it
// there, temporaries whose address goes to a callee written where the original writes
// them; at the end the saved registers are loaded back from their slots, as the original
// does, and r1 is put back. Each callee gets the argument registers as the original
// leaves them: those the original does not set before a call are left as they come (or
// as the previous callee left them). Every function is declared INT: r3 is left as the
// original leaves it (its argument, a constant, or what the last callee left).
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STRLEN_800187A0 = 0x800187A0,       // strlen (by its symbol), not native
    CALL_80010508 = 0x80010508,         // (p): by its use after a destructor, the free
                                        // of p (a guess), not native
    REGISTER_OBJECT_8001DF18 = 0x8001DF18,  // __register_global_object (object, fn, record)
    OS_GET_SOUND_MODE_800C4020 = 0x800C4020,  // OSGetSoundMode (by its symbol)
    ADDRESS_OF_FIELD_AC_80185D60 = 0x80185D60,  // AddressOfFieldAC (native)
    CALL_80185E94 = 0x80185E94,         // (p, 0, 0) -> a word, not native
    STORE_FIELD_0C_80187690 = 0x80187690,   // StoreField0C_80187690 (native)
    SET_BYTE4_80187698 = 0x80187698,    // SetByte4_80187698 (native)
    CALL_80187C34 = 0x80187C34,         // not native
    CALL_80187CD0 = 0x80187CD0,         // -> a byte, not native
    TREE_FIND_801881B0 = 0x801881B0,    // TreeFindValueOrNull_801881B0 (native)
    CALL_8018823C = 0x8018823C,         // not native
    CALL_80188348 = 0x80188348,         // (_, which, a): not native
    CALL_801886D4 = 0x801886D4,         // -> an object, not native
    COPY_80189F34 = 0x80189F34,         // CopyViaStoreWordReturnSelf_80189F34 (native)
    CALL_80189F68 = 0x80189F68,         // not native
    CALL_8018E378 = 0x8018E378,         // -> a byte, not native
    ADDRESS_PLUS4_8018E610 = 0x8018E610,  // AddressPlus4_8018E610 (native)
    WORD_PAIR_EQUAL_8018E618 = 0x8018E618,  // WordPairEqual_8018E618 (native)
    READ_WORD_8018E798 = 0x8018E798,    // ReadWord_8018E798 (native)
    CALL_8018F668 = 0x8018F668,         // not native
    CALL_8018FE40 = 0x8018FE40,         // in this batch
    CALL_8018FFB4 = 0x8018FFB4,         // in this batch
    SET_BYTE_80190008 = 0x80190008,     // SetByte805D7D40_80190008 (native)
    CALL_8019020C = 0x8019020C,         // in this batch
    CALL_80190244 = 0x80190244,         // in this batch
    OBJECT1C_START_80190428 = 0x80190428,  // Object1C_Start_80190428 (native)
    INSERT_AFTER_801905E4 = 0x801905E4,   // InsertAfter805D6D50_801905E4 (native)
    DLIST_UNLINK_80190674 = 0x80190674,   // DListUnlink_80190674 (native)
    CALL_80190724 = 0x80190724,         // in this batch
    CALL_80190790 = 0x80190790,         // not native
    ALLOC_80191D38 = 0x80191D38,        // in this batch
    ALLOC_80191DD8 = 0x80191DD8,        // in this batch
    STRING_LENGTH16_80192180 = 0x80192180,  // StringLength16_80192180 (native)
    CALL_80192114 = 0x80192114,         // in this batch
    CALL_801920B0 = 0x801920B0,         // in this batch
    CALL_801921C4 = 0x801921C4,         // in this batch
    CALL_80192234 = 0x80192234,         // not native
    RECORD_DATA_EQUALS_801922E8 = 0x801922E8,  // RecordDataEquals_801922E8 (native)
    COPY_WORD_RETURN_P_80192738 = 0x80192738,  // CopyWordReturnP_80192738 (native)
    CALL_8019276C = 0x8019276C,         // (&out): not native
    READ_WORD_8019292C = 0x8019292C,    // ReadWord_8019292C (native)
    READ_WORD_VIA_80192C7C_801929A4 = 0x801929A4,  // ReadWordVia80192C7C_801929A4 (native)
    READ_WORD_PLUS8_80192B54 = 0x80192B54,  // ReadWordPlus8_80192B54 (native)
    CALL_80192BFC = 0x80192BFC,         // in this batch
    READ_WORD_80192C7C = 0x80192C7C,    // ReadWord_80192C7C (native)
    CALL_80192EA0 = 0x80192EA0,         // (p, -1): not native
    STORE_WORD_80192F40 = 0x80192F40,   // StoreWord_80192F40 (native)
    CALL_80192F48 = 0x80192F48,         // in this batch
    SELF_801930C4 = 0x801930C4,         // in this batch (calls itself)
    NOTHING_RETURN_SECOND_8019314C = 0x8019314C,  // NothingReturnSecond_8019314C (native)
    POSTFIX_STEP_80193214 = 0x80193214,  // PostfixStep_80193214 (native)
    COPY_WORD_AND_BYTE_80193318 = 0x80193318,  // CopyWordAndByte_80193318 (native)
    CALL_8019335C = 0x8019335C,         // in this batch
    CALL_80193380 = 0x80193380,         // in this batch
    COPY_WORD_AND_BYTE_801926F4 = 0x801926F4,  // CopyWordAndByte_801926F4 (native)
    CALL_80193C6C = 0x80193C6C,         // (&out): not native
    CALL_80193FE4 = 0x80193FE4,         // not native
    CALL_801940D8 = 0x801940D8,         // in this batch
    COPY_WORD_AND_BYTE4_801943B0 = 0x801943B0,  // CopyWordAndByte4_801943B0 (native)
    COPY_WORD_AND_BYTE4_801943F4 = 0x801943F4,  // CopyWordAndByte4_801943F4 (native)
    ALLOC_80196798 = 0x80196798,        // (size) -> p, not native
    CALL_801967E0 = 0x801967E0,         // Call8006D374OnLocalCopy_801967E0 (native)
    ALLOC_80196808 = 0x80196808,        // not native
    CALL_80196878 = 0x80196878,         // not native
    CALL_801968E4 = 0x801968E4,         // not native
    MEMMOVE_8019699C = 0x8019699C,      // MemmoveVia800031EC_8019699C (native)
    CALL_8019D71C = 0x8019D71C,         // not native
    CALL_801A3330 = 0x801A3330,         // not native
    CALL_801DB7E4 = 0x801DB7E4,         // (tree, node) -> node: not native

    TREE_END = 0x80238FC8,              // the end node of the trees here
    HI_80240000 = 0x80240000,           // the `lis` half of TREE_END, left in r4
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
// Plain wrappers: a 0x10-byte frame with no saved register, the arguments passed on as
// they come (or moved down by one), r3 as the callee leaves it.

static void wrap(uint32_t before, uint32_t callee, uint32_t after) {
    uint32_t sp = enter_frame(0x10);
    g_charge(before);
    g_call(callee);
    g_charge(after);
    g_set_gpr(1, sp);
}

// 80191D38 (args as they come) -> 80196808 (the same). Callers: 801905A8 (in 80190574),
// 80190634 (in 8019060C, which passes 0x1C and uses the result as a new 0x1C-byte record:
// an allocation, a guess). Time: 4, 5.
void Call80196808_80191D38(void) { wrap(4, ALLOC_80196808, 5); }

// 80191DD8 (args as they come) -> 80196808 (the same). Callers: 80191A8C (in 80191A3C,
// with 0x68), 80191B30, 80191B64 (in 80191B00). Time: 4, 5.
void Call80196808_80191DD8(void) { wrap(4, ALLOC_80196808, 5); }

// 80191E30 (args as they come) -> 80196878 (the same). Caller: 8019237C (in 80192350).
// Time: 4, 5.
void Call80196878_80191E30(void) { wrap(4, CALL_80196878, 5); }

// 801933C0 (args as they come) -> 801968E4 (the same). Caller: 801925FC (in 8019253C).
// Time: 4, 5.
void Call801968E4_801933C0(void) { wrap(4, CALL_801968E4, 5); }

// 8019335C (_, n) -> 80196798 (n). Caller: 80192C20 (in 80192BFC). Time: 5, 5.
void Call80196798OnSecond_8019335C(void) {
    uint32_t n = G_ARG(1);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, n);
    g_charge(5);
    g_call(ALLOC_80196798);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80193380 (_, q, ...) -> 801967E0 (q, r4 and r5 as they come). Caller: 80192F5C (in
// 80192F48). Time: 5, 5.
void Call801967E0OnSecond_80193380(void) {
    uint32_t q = G_ARG(1);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, q);
    g_charge(5);
    g_call(CALL_801967E0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80193FBC (_, a, b) -> 80193FE4 (a, b). Caller: 80193EB0 (in 80193E5C). Time: 6, 5.
void Call80193FE4OnSecondThird_80193FBC(void) {
    uint32_t a = G_ARG(1), b = G_ARG(2);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_charge(6);
    g_call(CALL_80193FE4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80192F48 (p, q) -> 80193380 (p + 0xC, q, 1). Callers: 80192EFC (in 80192EA0),
// 8019311C (in 801930C4), 801931DC (in 80193174). Time: 6, 5.
void Call80193380At0C_80192F48(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(5, 1);
    g_set_gpr(3, p + 0xC);
    g_charge(6);
    g_call(CALL_80193380);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8018F7CC (): OSGetSoundMode (), then 8018F668 with its result in r3. Caller: 80194758
// (in 8019468C). Time: 4, 1, 5.
void SoundModeTo8018F668_8018F7CC(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(OS_GET_SOUND_MODE_800C4020);
    g_charge(1);
    g_call(CALL_8018F668);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Wrappers that keep an argument in r31 (and r30) across the calls

// 8018F790 (a): 8019D71C (a, the rest as they come), then 80190008 (a == 1), which
// stores that flag. Frame 0x10, r31 saved at +0xC (= a during both calls). Callers:
// 80033E10 (in 80033DE0), 80033F38 (in 80033F1C). Time: 6, 4, 6.
void CallThenSetFlagIfOne_8018F790(void) {
    uint32_t a = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, a);
    g_charge(6);
    g_call(CALL_8019D71C);
    g_charge(4);
    g_set_gpr(3, a == 1 ? 1u : 0u);
    g_call(SET_BYTE_80190008);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8018F81C (a) -> 1 when the byte 80187CD0 returns is not 0, else 0: 801886D4 (a, the
// rest as they come) gives an object, 801881B0 (it, a) finds a's value in it, and
// 80187CD0 (that) is asked. Frame 0x10, r31 saved at +0xC (= a during the calls).
// Caller: 800EF3FC (in 800EF3B4). Time: 6, 2, 1, 10.
void FoundAndSet_8018F81C(void) {
    uint32_t a = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, a);
    g_charge(6);
    g_call(CALL_801886D4);
    g_charge(2);
    g_set_gpr(4, a);
    g_call(TREE_FIND_801881B0);
    g_charge(1);
    g_call(CALL_80187CD0);
    g_charge(10);
    uint32_t b = g_gpr(3) & 0xFF;
    load_reg(31, frame + 0xC);
    G_RETURN(b != 0 ? 1u : 0u);
    g_set_gpr(1, sp);
}

// 8019002C (a, b): 801886D4 (a, b) gives an object o, then 8018823C (o, b, a). r3 as
// that leaves it. Frame 0x10: r31 at +0xC (= b), r30 at +8 (= a). Callers: five, all in
// 8003DB00. Time: 8, 3, 7.
void Call8018823C_8019002C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    g_charge(8);
    g_call(CALL_801886D4);
    g_charge(3);
    g_set_gpr(4, b);
    g_set_gpr(5, a);
    g_call(CALL_8018823C);
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80190170 (a, b): 801886D4 (a, b) gives an object o; v = 801881B0 (o, b), b's value in
// it; when v is not 0, 80187C34 (v, 1, a). r3 is 0, or as 80187C34 leaves it. Frame
// 0x10: r31 at +0xC (= b), r30 at +8 (= a). Callers: 800318EC, 80037AF4, 80037B2C,
// 8003FC28, 8003FD24. Time: 8, 2, 2, [3 with the call], 7.
void CallIfFound_80190170(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    g_charge(8);
    g_call(CALL_801886D4);
    g_charge(2);
    g_set_gpr(4, b);
    g_call(TREE_FIND_801881B0);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(3);
        g_set_gpr(5, a);
        g_set_gpr(4, 1);
        g_call(CALL_80187C34);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 801886D4 (a, the rest as they come), then 80188348 (its result, which, a), in a 0x10
// frame with r31 saved at +0xC (= a during the calls). Time: 6, 3, 6.
static void call_80188348(uint32_t which) {
    uint32_t a = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, a);
    g_charge(6);
    g_call(CALL_801886D4);
    g_charge(3);
    g_set_gpr(5, a);
    g_set_gpr(4, which);
    g_call(CALL_80188348);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8019020C (a): 80188348 (801886D4 (a), 2, a). Callers: 800EFBC4 (in 800EFB28),
// 80190298 (in 8019027C, with a = -2). Time: 6, 3, 6.
void Call80188348With2_8019020C(void) { call_80188348(2); }

// 80190244 (a): 80188348 (801886D4 (a), 3, a). Callers: 800EFC80 (in 800EFBE4),
// 801902E0 (in 801902B8, with a = -2). Time: 6, 3, 6.
void Call80188348With3_80190244(void) { call_80188348(3); }

// 801901C4 (a): 80188348 (801886D4 (a), 2, a), then 80188348 (801886D4 (what the first
// 80188348 left in r3), 1, a). Frame 0x10, r31 at +0xC (= a). Callers: 8003BA60,
// 80040340, 800EFB0C, 8018F3A8, 80190310, 80194780. Time: 6, 3, 1, 3, 6.
void Call80188348With2Then1_801901C4(void) {
    uint32_t a = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, a);
    g_charge(6);
    g_call_from(CALL_801886D4, 0x801901D8);
    g_charge(3);
    g_set_gpr(5, a);
    g_set_gpr(4, 2);
    g_call_from(CALL_80188348, 0x801901E4);
    g_charge(1);
    g_call_from(CALL_801886D4, 0x801901E8);
    g_charge(3);
    g_set_gpr(5, a);
    g_set_gpr(4, 1);
    g_call_from(CALL_80188348, 0x801901F4);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// A counter at 805D96A8 (r13 - 0x58D8)

enum { COUNTER_805D96A8 = 0x805D96A8 };

// 8019027C () -> the counter before: when it is 0, 8019020C (-2) first; then the counter
// is read again and increased by 1. Frame 0x10, no saved register. Callers: 80032EB0,
// 80035EA4, 8006A5B0, 800EFBBC, 80190308. Time: 6, [2 with the call], 8.
void CounterUp_8019027C(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if (g_read32(COUNTER_805D96A8) == 0) {
        g_charge(2);
        g_set_gpr(3, (uint32_t)-2);
        g_call(CALL_8019020C);
    }
    uint32_t v = g_read32(COUNTER_805D96A8);
    g_write32(COUNTER_805D96A8, v + 1);
    g_charge(8);
    G_RETURN(v);
    g_set_gpr(1, sp);
}

// 801902B8 (): the counter decreased by 1; when that makes it 0, it is stored as 0 again
// and 80190244 (-2) is called. r3 is the counter before, or as 80190244 leaves it. Frame
// 0x10, no saved register. Callers: 80032EEC, 80035ECC, 8006A610, 800EFC78. Time: 7,
// [4 with the call], 5.
void CounterDown_801902B8(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(7);
    uint32_t v = g_read32(COUNTER_805D96A8);
    uint32_t down = v - 1;
    g_write32(COUNTER_805D96A8, down);
    G_RETURN(v);
    if (down == 0) {
        g_charge(4);
        g_write32(COUNTER_805D96A8, 0);
        g_set_gpr(3, (uint32_t)-2);
        g_call(CALL_80190244);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Static objects

// 8018FD74 () -> 805D6C60: a static object built on the first call (the byte at
// 805D9630 is the guard, tested signed against 0): 8018FE40 (805D6C60), then registered
// with 8001DF18 (its result, 8018FDCC, 803B4610) and the guard set to 1. Frame 0x10, no
// saved register. Caller: 8018F60C (in 8018F5E8). Time: 6 + 7 when built already;
// 6, 3, 5, 2 + 7 the first time.
void StaticObject805D6C60_8018FD74(void) {
    enum { GUARD = 0x805D9630, OBJECT = 0x805D6C60 };
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if ((int8_t)g_read8(GUARD) == 0) {
        g_charge(3);
        g_set_gpr(3, OBJECT);
        g_call(CALL_8018FE40);
        g_charge(5);
        g_set_gpr(4, 0x8018FDCC);
        g_set_gpr(5, 0x803B4610);
        g_call(REGISTER_OBJECT_8001DF18);
        g_charge(2);
        g_write8(GUARD, 1);
    }
    g_charge(7);
    G_RETURN(OBJECT);
    g_set_gpr(1, sp);
}

// 8018FE40 (p) -> p: the byte at 805D9690 copied into this function's frame (+8) and
// 8018FFB4 (p, frame + 8) called. Frame 0x20: r31 at +0x1C (= p), the byte at +8.
// Caller: 8018FD94 (in 8018FD74). Time: 9, 7.
void InitWithByte805D9690_8018FE40(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    g_set_gpr(4, frame + 8);
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    g_write8(frame + 8, g_read8(0x805D9690));
    g_charge(9);
    g_call(CALL_8018FFB4);
    g_charge(7);
    load_reg(31, frame + 0x1C);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 8018FFB4 (p, q) -> p: byte p+0 = the byte at q, then the word at p + 4 = 80185E94 (p,
// 0, 0) and the word at p + 8 = 0. Frame 0x10, r31 at +0xC (= p). Caller: 8018FE60 (in
// 8018FE40). Time: 10, 10.
void InitByteAndWord_8018FFB4(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_set_gpr(5, 0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    uint8_t b = g_read8(q);
    g_set_gpr(4, 0);
    g_write8(p, b);
    g_charge(10);
    g_call(CALL_80185E94);
    g_charge(10);
    g_write32(p + 4, g_gpr(3));
    g_write32(p + 8, 0);
    load_reg(31, frame + 0xC);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Records of 0x1C and 0x68 bytes

// 8019060C (n): n times, a 0x1C-byte record from 80191D38 (0x1C); when it is not 0,
// 80190428 (it) sets it up; then 801905E4 (it, or 0) enters it in a list (by their
// names). r3 is n when n <= 0, else as the last 801905E4 leaves it. Frame 0x20: r31 at
// +0x1C (= the count done), r30 at +0x18 (= n), r29 at +0x14 (= the last record, the
// caller's r29 before the first). Caller: 80194740 (in 8019468C). Time: 9; each pass
// 2 (the test), 2, 2, [1 with the call], 2, 1; the last test 2; 8.
void MakeRecords1C_8019060C(void) {
    uint32_t n = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, 0);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, n);
    save_reg(29, frame + 0x14);
    g_charge(9);
    for (int32_t i = 0;;) {
        g_charge(2);
        if (!(i < (int32_t)n)) break;
        g_charge(2);
        g_set_gpr(3, 0x1C);
        g_call_from(ALLOC_80191D38, 0x80190634);
        uint32_t r = g_gpr(3);
        g_set_gpr(29, r);
        g_charge(2);
        if (r != 0) {
            g_charge(1);
            g_call_from(OBJECT1C_START_80190428, 0x80190640);
        }
        g_charge(2);
        g_set_gpr(3, r);
        g_call_from(INSERT_AFTER_801905E4, 0x80190648);
        g_charge(1);
        i++;
        g_set_gpr(31, (uint32_t)i);
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 80190724 (p, b) -> p: the words at p + 0 .. p + 0x18 = 0 (in that order), 80190428
// (p + 0x4C), then 80190790 (p, b). Frame 0x10: r31 at +0xC (= b), r30 at +8 (= p).
// Callers: 80191A9C (in 80191A3C), 80191B40, 80191B74 (in 80191B00). Time: 17, 3, 8.
void InitRecord68_80190724(void) {
    uint32_t p = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    for (uint32_t off = 0; off <= 0x18; off += 4) g_write32(p + off, 0);
    g_set_gpr(3, p + 0x4C);
    g_charge(17);
    g_call(OBJECT1C_START_80190428);
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, b);
    g_call(CALL_80190790);
    g_charge(8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 80191A3C (k) -> a record: the word at 805D6E3C, or when k is -1 the word at 805D6EA4
// (both are read then); when it is not 0, 80190674 (it) takes it out of its list and it
// is the result; else a new one: 80191DD8 (0x68), and when that is not 0, 80190724 (it,
// k) sets it up. Frame 0x10: r31 at +0xC (= the record), r30 at +8 (= k). Caller:
// 801858B0 (in 8018584C). Time: 11, [3 when k is -1], 3, then 1, 1 (taken from the
// list) or 2, 2, [2 with the call] (new); 8.
void TakeOrMakeRecord68_80191A3C(void) {
    uint32_t k = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, k);
    g_charge(11);
    uint32_t r = g_read32(0x805D6E3C);
    if ((int32_t)k == -1) {
        g_charge(3);
        r = g_read32(0x805D6EA4);
    }
    g_charge(3);
    g_set_gpr(3, r);
    g_set_gpr(31, r);
    if (r != 0) {
        g_charge(1);
        g_call(DLIST_UNLINK_80190674);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, 0x68);
        g_call(ALLOC_80191DD8);
        r = g_gpr(3);
        g_set_gpr(31, r);
        g_charge(2);
        if (r != 0) {
            g_charge(2);
            g_set_gpr(4, k);
            g_call(CALL_80190724);
        }
    }
    g_charge(8);
    G_RETURN(r);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Loops over linked records

// 801919A4 (a, b, c) -> byte: for each record r of the list from the word at a + 0x50,
// linked by +4: when 8018E618 (8018E610 (the word at r + 0x14), c) says yes, 801921C4
// (80185D60 (the word at a + 0xC), b, 0, r, -1) and the result's flag is set; at the
// end the result is that flag ORed with 8018E378 (b, c, a), low byte. Frame 0x20:
// r27..r31 saved at +0xC by stmw; during the calls r27 = a, r28 = c, r29 = the record,
// r30 = the flag, r31 = b. Callers: 8018E2B4, 8018F390, 8019189C. Time: 20; each pass
// 2 (the test), 2, 2, 2, [2, 5, 1 with the calls], 1; the last test 2; 4, 18.
void ForMatchingRecords_801919A4(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(27, frame + 0xC);
    g_set_gpr(27, a);
    g_set_gpr(31, b);
    g_set_gpr(28, c);
    uint32_t flag = 0;
    g_set_gpr(30, flag);
    uint32_t r = g_read32(a + 0x50);
    g_set_gpr(29, r);
    g_charge(20);
    for (;;) {
        g_charge(2);
        if (r == 0) break;
        g_charge(2);
        g_set_gpr(3, g_read32(r + 0x14));
        g_call_from(ADDRESS_PLUS4_8018E610, 0x801919D0);
        g_charge(2);
        g_set_gpr(4, c);
        g_call_from(WORD_PAIR_EQUAL_8018E618, 0x801919D8);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            g_set_gpr(3, g_read32(a + 0xC));
            g_call_from(ADDRESS_OF_FIELD_AC_80185D60, 0x801919E8);
            g_charge(5);
            g_set_gpr(4, b);
            g_set_gpr(6, r);
            g_set_gpr(5, 0);
            g_set_gpr(7, (uint32_t)-1);
            g_call_from(CALL_801921C4, 0x801919FC);
            g_charge(1);
            flag = 1;
            g_set_gpr(30, flag);
        }
        g_charge(1);
        r = g_read32(r + 4);
        g_set_gpr(29, r);
    }
    g_charge(4);
    g_set_gpr(3, b);
    g_set_gpr(4, c);
    g_set_gpr(5, a);
    g_call(CALL_8018E378);
    g_charge(18);
    uint32_t result = (flag | g_gpr(3)) & 0xFF;
    load_regs_from(27, frame + 0xC);
    G_RETURN(result);
    g_set_gpr(1, sp);
}

// 801921C4 (a, b, c, d, e): for each record r of the list from the word at a + 0x28,
// linked by +0x18: when 801922E8 (r, d, e) says yes (low byte), 80192234 (r, b, c).
// r3 is a when the list is empty, else as the last callee leaves it. Frame 0x20:
// r27..r31 saved at +0xC by stmw; during the calls r27 = b, r28 = c, r29 = d, r30 = e,
// r31 = the record. Callers: 801919FC (in 801919A4), 801938BC, 801938D4 (in 801935C4).
// Time: 20; each pass 2 (the test), 4, 2, [4 with the call], 1; the last test 2; 16.
void ForMatchingRecords_801921C4(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2), d = G_ARG(3), e = G_ARG(4);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(27, frame + 0xC);
    g_set_gpr(27, b);
    g_set_gpr(28, c);
    g_set_gpr(29, d);
    g_set_gpr(30, e);
    uint32_t r = g_read32(a + 0x28);
    g_set_gpr(31, r);
    g_charge(20);
    for (;;) {
        g_charge(2);
        if (r == 0) break;
        g_charge(4);
        g_set_gpr(3, r);
        g_set_gpr(4, d);
        g_set_gpr(5, e);
        g_call_from(RECORD_DATA_EQUALS_801922E8, 0x801921F8);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(4);
            g_set_gpr(3, r);
            g_set_gpr(4, b);
            g_set_gpr(5, c);
            g_call_from(CALL_80192234, 0x80192210);
        }
        g_charge(1);
        r = g_read32(r + 0x18);
        g_set_gpr(31, r);
    }
    g_charge(16);
    load_regs_from(27, frame + 0xC);
    g_set_gpr(1, sp);
}

// 801930C4 (t, node): from node, as long as it is not the end node 80238FC8: this
// function on (t, the word at node + 8), then the next node is the word at node + 0,
// 8019314C (t, node + 0x10) and 80192F48 (t, node), which by its callee frees the node
// (a guess). By the shape, the erase of a subtree of a tree whose nodes have the right
// child at +8 and the left at +0 (a guess). r3 is t when node is the end node, else as
// 80192F48 leaves it. Frame 0x20: r31 at +0x1C (= 80238FC8), r30 at +0x18 (= the next
// node), r29 at +0x14 (= the node), r28 at +0x10 (= t). Callers: 80193048 (in
// 80192F70), 80193100 (itself). Time: 13; each pass 2 (the test), 3, 4, 3, 1; the last
// test 2; 9.
void EraseSubtree_801930C4(void) {
    uint32_t t = G_ARG(0), node = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, node);
    g_set_gpr(4, HI_80240000);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, t);
    g_set_gpr(30, node);
    g_set_gpr(31, TREE_END);
    g_charge(13);
    uint32_t cur = node, next = node;
    for (;;) {
        g_charge(2);
        if (next == TREE_END) break;
        g_charge(3);
        g_set_gpr(4, g_read32(next + 8));
        g_set_gpr(3, t);
        g_call_from(SELF_801930C4, 0x80193100);
        g_charge(4);
        next = g_read32(next);
        g_set_gpr(30, next);
        g_set_gpr(3, t);
        g_set_gpr(4, cur + 0x10);
        g_call_from(NOTHING_RETURN_SECOND_8019314C, 0x80193110);
        g_charge(3);
        g_set_gpr(3, t);
        g_set_gpr(4, cur);
        g_call_from(CALL_80192F48, 0x8019311C);
        g_charge(1);
        cur = next;
        g_set_gpr(29, cur);
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 80193174 (a, b, c) -> as 80192738 leaves it: 80193214 (frame + 8, c, 0) and 8019292C
// (frame + 8) give a node n; 801DB7E4 (b, n) gives a node m (by the shape, n taken out of
// tree b, a guess); 8019314C (b, m + 0x10), 80192F48 (b, m), then 80192738 (a, c).
// Frame 0x20: r31 at +0x1C (= m from the fourth call on), r30 at +0x18 (= c), r29 at
// +0x14 (= b), r28 at +0x10 (= a); the word 80193214 writes at +8. Callers: 8019300C (in
// 80192F70), 801945B8 (in 80194584). Time: 14, 2, 4, 4, 3, 3, 9.
void EraseAt_80193174(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, c);
    g_set_gpr(5, 0);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, b);
    g_set_gpr(4, c);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, a);
    g_set_gpr(3, frame + 8);
    g_charge(14);
    g_call(POSTFIX_STEP_80193214);
    g_charge(2);
    g_set_gpr(3, frame + 8);
    g_call(READ_WORD_8019292C);
    g_charge(4);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, b);
    g_call(CALL_801DB7E4);
    g_charge(4);
    uint32_t m = g_gpr(3);
    g_set_gpr(31, m);
    g_set_gpr(3, b);
    g_set_gpr(4, m + 0x10);
    g_call(NOTHING_RETURN_SECOND_8019314C);
    g_charge(3);
    g_set_gpr(3, b);
    g_set_gpr(4, m);
    g_call(CALL_80192F48);
    g_charge(3);
    g_set_gpr(3, a);
    g_set_gpr(4, c);
    g_call(COPY_WORD_RETURN_P_80192738);
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Strings (by the use of strlen and a 16-bit length, a guess at what they are)

// 80192114 (p, s, n): when n is 0, the word at p = the word at 805D83A8 (r3 stays p);
// else the word at p = 80196798 (n + 1), a new block, and 8019699C (that block, read
// back from p, s, n + 1) copies s into it. Frame 0x20: r31 at +0x1C (= n), r30 at +0x18
// (= s), r29 at +0x14 (= p). Callers: 801920F0, 80194220, 801952B0, 80195348. Time: 10,
// then 3 (n = 0) or 2, 5; 8.
void SetCopy_80192114(void) {
    uint32_t p = G_ARG(0), s = G_ARG(1), n = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, n);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, s);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, p);
    g_charge(10);
    if (n == 0) {
        g_charge(3);
        g_write32(p, g_read32(0x805D83A8));
    } else {
        g_charge(2);
        g_set_gpr(3, n + 1);
        g_call(ALLOC_80196798);
        g_charge(5);
        g_write32(p, g_gpr(3));
        g_set_gpr(4, s);
        g_set_gpr(5, n + 1);
        g_set_gpr(3, g_read32(p));
        g_call(MEMMOVE_8019699C);
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 801920B0 (a, b) -> a: 80192114 (a, 8018E798 (b), the low half of 80192180 (b)).
// Frame 0x20: r31 at +0x1C (= that half, from the second call on), r30 at +0x18 (= b),
// r29 at +0x14 (= a). Callers: 80191BD4, 80194454, 80194498. Time: 10, 3, 4, 9.
void SetCopyOf_801920B0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, b);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, a);
    g_set_gpr(3, b);
    g_charge(10);
    g_call(STRING_LENGTH16_80192180);
    g_charge(3);
    uint32_t len = g_gpr(3) & 0xFFFF;
    g_set_gpr(31, len);
    g_set_gpr(3, b);
    g_call(READ_WORD_8018E798);
    g_charge(4);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, a);
    g_set_gpr(5, len);
    g_call(CALL_80192114);
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    G_RETURN(a);
    g_set_gpr(1, sp);
}

// 801941F0 (p, s) -> p: 80192114 (p, s, strlen (s)). Frame 0x10: r31 at +0xC (= s), r30
// at +8 (= p). Callers: 8019352C, 801935F0, 80194508, 80195074, 801955C0, 801C5A28,
// 801C82F4, 801C8560. Time: 9, 4, 8.
void SetCopyOfCString_801941F0(void) {
    uint32_t p = G_ARG(0), s = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, s);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_set_gpr(3, s);
    g_charge(9);
    g_call(STRLEN_800187A0);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, p);
    g_set_gpr(4, s);
    g_call(CALL_80192114);
    g_charge(8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 80194438 (p, a, b) -> p: 801920B0 (p, a), then the word at p + 4 = the word at b.
// Frame 0x10: r31 at +0xC (= b), r30 at +8 (= p). Caller: 8019355C (in 80193508).
// Time: 8, 10.
void SetCopyAndWord4_80194438(void) {
    uint32_t p = G_ARG(0), b = G_ARG(2);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(8);
    g_call(CALL_801920B0);
    g_charge(10);
    uint32_t v = g_read32(b);
    g_write32(p + 4, v);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Constructors and other short ones

// 801923D8 (p) -> p: 801A3330 (p), then the word at p + 0 = 80236DF0 (by the shape a
// class's table of functions put in by a derived constructor, a guess). Frame 0x10, r31
// at +0xC (= p). Caller: 8019238C (in 80192350). Time: 6, 10.
void InitWithTable80236DF0_801923D8(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    g_call(CALL_801A3330);
    g_charge(10);
    g_set_gpr(4, 0x80230000);
    g_write32(p, 0x80236DF0);
    load_reg(31, frame + 0xC);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// Three calls with temporaries in a 0x20-byte frame: first (frame + 8); second (frame +
// 0x10, frame + 8); third (p, frame + 0x10, frame + 0x14). r31 saved at +0x1C (= p).
// r3 as the third callee leaves it. Time: 7, 3, 4, 6. Written out twice below (not as a
// helper given the callees) so that tools/g_call_check.py can follow every call.

// 8019261C (p): 8019276C (frame + 8), 80193318 (frame + 0x10, frame + 8), then 801926F4
// (p, frame + 0x10, frame + 0x14), which copies a word and a byte into p (by its name).
// Caller: 8019251C (in 80192444). Time: 7, 3, 4, 6.
void ThroughTemporaries_8019261C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, frame + 8);
    g_charge(7);
    g_call(CALL_8019276C);
    g_charge(3);
    g_set_gpr(3, frame + 0x10);
    g_set_gpr(4, frame + 8);
    g_call(COPY_WORD_AND_BYTE_80193318);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 0x10);
    g_set_gpr(5, frame + 0x14);
    g_call(COPY_WORD_AND_BYTE_801926F4);
    g_charge(6);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}

// 801942EC (p): 80193C6C (frame + 8), 801943F4 (frame + 0x10, frame + 8), then 801943B0
// (p, frame + 0x10, frame + 0x14). Caller: 8019356C (in 80193508). Time: 7, 3, 4, 6.
void ThroughTemporaries_801942EC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    g_set_gpr(3, frame + 8);
    g_charge(7);
    g_call(CALL_80193C6C);
    g_charge(3);
    g_set_gpr(3, frame + 0x10);
    g_set_gpr(4, frame + 8);
    g_call(COPY_WORD_AND_BYTE4_801943F4);
    g_charge(4);
    g_set_gpr(3, p);
    g_set_gpr(4, frame + 0x10);
    g_set_gpr(5, frame + 0x14);
    g_call(COPY_WORD_AND_BYTE4_801943B0);
    g_charge(6);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}

// 80194338 (p, a, b): 80189F34 (frame + 8, b) makes a temporary, then 80189F68 (p, a,
// its result). r3 as that leaves it. Frame 0x20: r31 at +0x1C (= a), r30 at +0x18
// (= p). Caller: 80193960 (in 801935C4). Time: 10, 4, 7.
void CallWithTemporary_80194338(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, a);
    g_set_gpr(4, b);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, p);
    g_set_gpr(3, frame + 8);
    g_charge(10);
    g_call(COPY_80189F34);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, p);
    g_set_gpr(4, a);
    g_call(CALL_80189F68);
    g_charge(7);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
}

// 80192BFC (p, a, b) -> n: n = 8019335C (p + 0xC, 0x14), a new 0x14-byte node; the word
// at n + 4 = a, then 80187690 (n, b) stores b at n + 0xC (by its name). Frame 0x10: r31
// at +0xC (= b, then n), r30 at +8 (= a). Callers: 80192A24 (in 801929F4), 801940FC (in
// 801940D8). Time: 10, 4, 8.
void NewNode_80192BFC(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_set_gpr(3, p + 0xC);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    g_set_gpr(4, 0x14);
    g_charge(10);
    g_call(CALL_8019335C);
    g_charge(4);
    uint32_t n = g_gpr(3);
    g_write32(n + 4, a);
    g_set_gpr(4, b);
    g_set_gpr(31, n);
    g_call(STORE_FIELD_0C_80187690);
    g_charge(8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    G_RETURN(n);
    g_set_gpr(1, sp);
}

// 801933E0 (p, h) -> p: when p is not 0, 80192EA0 (p, -1), and when h (signed 16 bits) is
// above 0, also 80010508 (p). By the shape a destructor with a delete flag (a guess).
// Frame 0x10: r31 at +0xC (= h), r30 at +8 (= p). Caller: 801925EC (in 8019253C).
// Time: 8, then [2 with the call, 2, [2 with the second]] when p is not 0; 8.
void DestroyAndMaybeFree_801933E0(void) {
    uint32_t p = G_ARG(0), h = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, h);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(8);
    if (p != 0) {
        g_charge(2);
        g_set_gpr(4, (uint32_t)-1);
        g_call(CALL_80192EA0);
        g_charge(2);
        if ((int16_t)h > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(CALL_80010508);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 80194074 (p, a, b, c) -> p: 80187698 (p, b) sets byte p + 4 (by its name); byte p + 0xC
// = the byte at c, byte p + 0xD = the byte at a; then 801940D8 (p). Frame 0x20: r31 at
// +0x1C (= c), r30 at +0x18 (= a), r29 at +0x14 (= p). Caller: 80194568 (in 8019454C).
// Time: 11, 6, 9.
void InitTree_80194074(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, c);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, a);
    g_set_gpr(4, b);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, p);
    g_charge(11);
    g_call(SET_BYTE4_80187698);
    g_charge(6);
    g_write8(p + 0xC, g_read8(c));
    g_set_gpr(3, p);
    g_write8(p + 0xD, g_read8(a));
    g_call(CALL_801940D8);
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    G_RETURN(p);
    g_set_gpr(1, sp);
}

// 801940D8 (p): a header node h = 80192BFC (p, 80238FC8, 0), stored with 80192F40 (p,
// h); the word at p + 8 = 0; then the word 801929A4 (p) points to = 80192C7C (p), and the
// word 80192B54 (p) points to = 80192C7C (p) again (by the callees' names, the header's
// links set to itself, as an empty tree's are; a guess). r3 as 80192B54 leaves it.
// Frame 0x10: r31 at +0xC (the caller's r31, then what 80192C7C returned), r30 at +8
// (= p). Caller: 801940B4 (in 80194074). Time: 10, 3, 4, 3, 3, 3, 8.
void InitTreeHeader_801940D8(void) {
    uint32_t p = G_ARG(0);
    g_set_gpr(4, TREE_END);
    g_set_gpr(5, 0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(10);
    g_call(CALL_80192BFC);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(STORE_WORD_80192F40);
    g_charge(4);
    g_write32(p + 8, 0);
    g_set_gpr(3, p);
    g_call_from(READ_WORD_80192C7C, 0x80194118);
    g_charge(3);
    uint32_t w = g_gpr(3);
    g_set_gpr(31, w);
    g_set_gpr(3, p);
    g_call(READ_WORD_VIA_80192C7C_801929A4);
    g_charge(3);
    g_write32(g_gpr(3), w);
    g_set_gpr(3, p);
    g_call_from(READ_WORD_80192C7C, 0x80194130);
    g_charge(3);
    w = g_gpr(3);
    g_set_gpr(31, w);
    g_set_gpr(3, p);
    g_call(READ_WORD_PLUS8_80192B54);
    g_charge(8);
    g_write32(g_gpr(3), w);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}
