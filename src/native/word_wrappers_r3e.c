// Thin wrappers around the one-word helpers of 80187xxx-8018Dxxx (ReadWord, StoreWord,
// CopyWord, ReturnArg1, already native). Each builds a stack frame, calls one helper and
// returns either the helper's result (sometimes plus a constant) or its own first
// argument. Several groups below are the same code at different addresses: the
// structure of these one-word objects (a handle or a reference wrapper; a guess from the
// shape) is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each wrapper's own
// blocks only, the block with the call charged before it; the `mtlr` counts 2. The
// helper passes its own time. Callers listed are all direct `bl` sites in the binary.
//
// Frames (since round 12): each builds the original's 0x10-byte frame around its call:
// the back chain at sp - 0x10, the return address at sp + 4, r1 at the frame during the
// call; the ones that keep their first argument save r31 at sp - 4 (frame + 0xC) and hold
// the argument in r31 during the call. r1 and r31 are put back before returning. Every
// function here has one path.
#include "guest/guest.h"
#include "native.h"

enum {
    READ_WORD = 0x80188850,         // (p) -> word at p
    READ_WORD_80188B90 = 0x80188B90,
    READ_WORD_8018BD54 = 0x8018BD54,
    READ_WORD_8018D2D8 = 0x8018D2D8,
    STORE_WORD = 0x801875A4,        // (p, value): word at p = value
    COPY_WORD = 0x80187858,         // (dst, src): word at dst = word at src
    RETURN_ARG1 = 0x8018AB6C,       // (unused, value) -> value
};

// stwu r1, -0x10(r1) and the return address at sp + 4; r1 = the frame. Returns the
// caller's sp.
static uint32_t open_frame(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    return sp;
}

// As open_frame, and r31 saved at sp - 4 and set to `self`. Returns the caller's sp; the
// saved r31 goes to *saved31.
static uint32_t open_frame_r31(uint32_t self, uint32_t *saved31) {
    uint32_t sp = open_frame();
    *saved31 = g_gpr(31);
    g_write32(sp - 4, *saved31);
    g_set_gpr(31, self);
    return sp;
}

// Calls `callee` with r3 as given and returns its r3 unchanged: 4 before, 5 after.
static void forward_read(uint32_t callee) {
    g_charge(4);
    uint32_t sp = open_frame();
    g_call(callee);
    g_set_gpr(1, sp);
    g_charge(5);
}

// Calls `callee` with r3 as given and returns its r3 plus `offset`: 4 before, 6 after.
static void forward_read_plus(uint32_t callee, uint32_t offset) {
    g_charge(4);
    uint32_t sp = open_frame();
    g_call(callee);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) + offset);
}

// Calls `callee` with r3 and r4 as given and returns the original r3: 6 before, 7 after.
static void call_return_self(uint32_t callee) {
    uint32_t self = G_ARG(0), saved31;
    g_charge(6);
    uint32_t sp = open_frame_r31(self, &saved31);
    g_call(callee);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(self);
}

// (p, src) -> p. Reads the word at src, passes it to StoreWord(p, word) in r4 (left
// there, as the original leaves it) and returns p: 7 before, 7 after.
static void store_from_return_self(void) {
    uint32_t self = G_ARG(0), saved31;
    g_charge(7);
    uint32_t sp = open_frame_r31(self, &saved31);
    g_set_gpr(4, g_read32(G_ARG(1)));
    g_call(STORE_WORD);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(self);
}

// 801889D0: (p) -> the word at p, through ReadWord (80188850). Callers: 80188960,
// 80188CA4, 80188D7C, 8018A78C, 8018A7A0.
void ReadWordVia80188850_801889D0(void) { forward_read(READ_WORD); }

// 8018BED4: (p) -> the word at p, through 8018BD54. Callers: 8018BE64, 8018C1A8,
// 8018C280, 8018C6BC, 8018C6D0.
void ReadWordVia8018BD54_8018BED4(void) { forward_read(READ_WORD_8018BD54); }

// 8018D458: (p) -> the word at p, through 8018D2D8. Callers: 8018D3E8, 8018D72C,
// 8018D804, 8018DDD4, 8018DDE8.
void ReadWordVia8018D2D8_8018D458(void) { forward_read(READ_WORD_8018D2D8); }

// 8018A278: (p) -> (the word at p) + 0x10, the word read through 80188B90. Callers:
// 80188218, 801883B8, 80188410, 801885BC, 8018F52C, 801900BC, 80193800.
void ReadWordPlus10_8018A278(void) { forward_read_plus(READ_WORD_80188B90, 0x10); }

// 8018A460: (p) -> (the word at p) + 4, the word read through ReadWord (80188850).
// Caller: 8018A3F0.
void ReadWordPlus4_8018A460(void) { forward_read_plus(READ_WORD, 4); }

// 8018A36C: (p) -> p + 0x10, computed by passing it through ReturnArg1 (8018AB6C) as
// its second argument; the first argument is the address of a slot in the original's
// own stack frame (its stack pointer, after the 0x10-byte frame is made, plus 8), which
// the callee does not read. Both are set as the original sets them. Callers: 8018A304,
// 8018A414, 8018A500, 8018A608, 8018A72C.
void AddressPlus10_8018A36C(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = open_frame();
    g_set_gpr(4, p + 0x10);
    g_set_gpr(3, sp - 0x10 + 8);
    g_call(RETURN_ARG1);
    g_set_gpr(1, sp);
    g_charge(5);
}

// (p, value) -> p: StoreWord(p, value) (801875A4), then returns p.
// 80188C5C. Callers: 80188C44, 80188CB4, 8018A3C0, 8018A584, 8018A7EC.
void StoreWordReturnSelf_80188C5C(void) { call_return_self(STORE_WORD); }
// 8018C160. Callers: 8018C148, 8018C1B8, 8018C4B4, 8018C71C, 8018C8DC.
void StoreWordReturnSelf_8018C160(void) { call_return_self(STORE_WORD); }
// 8018D6E4. Callers: 8018D6CC, 8018D73C, 8018DA38, 8018DBCC, 8018DE34.
void StoreWordReturnSelf_8018D6E4(void) { call_return_self(STORE_WORD); }

// (dst, src) -> dst: CopyWord(dst, src) (80187858), then returns dst.
// 8018AB10. Callers: 801881F0, 80188404, 801885B0, 8018F520, 801900B0, 801937F4.
void CopyWordReturnSelf_8018AB10(void) { call_return_self(COPY_WORD); }
// 8018C384. Callers: 8018B95C, 8018BAF0, 8018BC14.
void CopyWordReturnSelf_8018C384(void) { call_return_self(COPY_WORD); }
// 8018D8B4. Callers: 8018CD7C, 8018CEF4, 8018D040, 8018D0E0.
void CopyWordReturnSelf_8018D8B4(void) { call_return_self(COPY_WORD); }

// (dst, src) -> dst: reads the word at src here, stores it at dst through StoreWord
// (801875A4), returns dst. Same effect as the CopyWord group above, different route.
// 80188AC4. Callers: 80188390, 80188914, 80188B6C, 80188BB8, 80188BCC, 8018A2D4,
// 8018A348, 8018A590, 8018B0E0, 8018B124.
void CopyViaStoreWordReturnSelf_80188AC4(void) { store_from_return_self(); }
// 8018BFC8. Callers: 8018BC50, 8018BE18, 8018C070, 8018C0BC, 8018C0D0, 8018C4C0,
// 8018C81C, 8018C890, 8018CB5C, 8018CC54, 8018CC98.
void CopyViaStoreWordReturnSelf_8018BFC8(void) { store_from_return_self(); }
// 8018D54C. Callers: 8018D120, 8018D39C, 8018D5F4, 8018D640, 8018D654, 8018D94C,
// 8018D9C0, 8018DBD8, 8018DFCC, 8018E094, 8018E0D8.
void CopyViaStoreWordReturnSelf_8018D54C(void) { store_from_return_self(); }
