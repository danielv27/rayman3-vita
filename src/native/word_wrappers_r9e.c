// Functions of round 9 batch e, 80189DCC-8018FCEC: one-word accessors of the 8018xxxx
// group and wrappers around helpers of that group that are native already. Reads of
// the word at p (+0, +8), a word read through a helper with 4 or 8 added, stores and
// copies of one or two words, copies that go through a store helper and then copy a
// byte to +4, calls of an empty function or of a step that return their argument, a
// copy through two one-word helpers, a "copy, then step, then copy back" through a
// temporary, a forwarded tree find, and the fill of a queue record. Like
// word_wrappers_r3e.c, tree_wrappers_r6c.c and word_wrappers_r8g.c, with which they
// belong. That the one-word objects are iterators into a tree or list (and the
// 8018B6B0 shape a post-increment: the old position kept, the object stepped) is the
// likeliest reading of the shape, a guess, not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block with a
// call is charged before it, the callee passes its own time; the `mtlr` counts 2.
// Every function here has one path. Callers named are every direct `bl` site in the
// binary (tools/blocks.py --callers). Each function that calls builds the original's
// stack frame (round 12): the back chain, the return address at the caller's sp + 4,
// the registers the original saves in their slots and holding the original's values
// during the calls, r1 at the frame during the calls; the temporary of 8018B6B0, whose
// address goes to a callee, sits at the original's address in that frame. The VOID
// functions do not write r3, so it is left as it came;
// every other function is INT with r3 as the original leaves it. None has a float
// instruction.
#include "guest/guest.h"
#include "native.h"

enum {
    CHAIN_STEP_801875AC = 0x801875AC,               // (p): moves the node held at p along
    NOTHING_8018776C = 0x8018776C,                  // returns at once
    COPY_WORD_80187858 = 0x80187858,                // (p, q): the word at q to p
    COPY_VIA_STORE_80188AC4 = 0x80188AC4,           // (p, q) -> p, the word at q to p
    READ_WORD_80189C4C = 0x80189C4C,                // (p) -> the word at p
    STORE_WORD_RETURN_SELF_8018A0CC = 0x8018A0CC,   // (p, value) -> p, the word at p = value
    STORE_WORD_RETURN_SELF_8018B354 = 0x8018B354,   // (p, value) -> p, the word at p = value
    COPY_WORD_RETURN_SELF_8018B580 = 0x8018B580,    // (p, q) -> p, the word at q to p
    STEP_WORD_8018B700 = 0x8018B700,                // (p): the word at p = the word it points to
    NOTHING_8018B7FC = 0x8018B7FC,                  // returns at once
    READ_WORD_8018BD54 = 0x8018BD54,                // (p) -> the word at p
    COPY_VIA_STORE_8018BFC8 = 0x8018BFC8,           // (p, q) -> p, the word at q to p
    READ_WORD8_8018C11C = 0x8018C11C,               // (p) -> the word at p + 8
    READ_WORD_8018D2D8 = 0x8018D2D8,                // (p) -> the word at p
    COPY_VIA_STORE_8018D54C = 0x8018D54C,           // (p, q) -> p, the word at q to p
    TREE_FIND_8018D914 = 0x8018D914,                // (out, tree, key) -> out
    QUEUE_RECORD_SET_8018E5A4 = 0x8018E5A4,         // (p, a, b, c, d, e, f): fills a record
    STORE_WORD_RETURN_SELF_8018FA9C = 0x8018FA9C,   // (p, value) -> p, the word at p = value
    READ_WORD_8018FACC = 0x8018FACC,                // (p) -> the word at p

    QUEUE_805D9670 = 0x805D9670,  // a word (.sbss, r13 - 0x5910): the queue's newest record
};

// The original's prologue (stwu r1, -size, and the return address saved): the back
// chain at sp - size, g_lr() at sp + 4, r1 lowered to the frame. Returns the caller's
// sp.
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

// The 0x10-byte frame of the functions below that keep one value for after the call (or
// only save it): r31 saved at +0xC and holding `kept` during the call.
static uint32_t enter_frame_keeping(uint32_t kept) {
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 0x10 + 0xC);
    g_set_gpr(31, kept);
    return sp;
}
static void leave_frame_keeping(uint32_t sp) {
    load_reg(31, sp - 0x10 + 0xC);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------------
// Leaves: no call.

// 8018A000 (p) -> the word at p. Callers: 80189FA4, 80193A0C, 80193AE8, 80193DBC.
// Time: 2.
void ReadWord_8018A000(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8018FA58 (p) -> the word at p. Callers: 8018FA40, 8018FB68. Time: 2.
void ReadWord_8018FA58(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8018B828 (p) -> the word at p + 8. Caller: 8018B80C. Time: 2.
void ReadWord8_8018B828(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 8018FA2C (p) -> the word at p + 8. Callers: 8018F988, 801B4EAC. Time: 2.
void ReadWord8_8018FA2C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 8018CAE4 (unused, value) -> value. Callers: 8018C440, 8018C528, 8018C66C, 8018C7D0.
// Time: 2.
void ReturnSecondArg_8018CAE4(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 8018BD24 (p, value): the word at p = value. r3 is left as p. Callers: 8018BCEC,
// 8018C264. Time: 2.
void StoreWord_8018BD24(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 8018B7C0 (p, q): the word at q to p. r3 is left as p. Caller: 8018B7A4. Time: 3.
void CopyWord_8018B7C0(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(3);
    g_write32(p, g_read32(q));
}

// 8018B14C (p, a, b): the word at a to p, then the word at b to p + 4, each read just
// before it is written. r3 is left as p. Caller: 8018830C (in 8018823C). Time: 5.
void StoreWordPair_8018B14C(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(5);
    g_write32(p, g_read32(a));
    g_write32(p + 4, g_read32(b));
}

// 8018B160 (p, q): the two words at q to p, word by word (each read just before it is
// written). r3 is left as p. Caller: 8018A864 (in 8018A82C). Time: 5.
void CopyWordPair_8018B160(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(5);
    g_write32(p, g_read32(q));
    g_write32(p + 4, g_read32(q + 4));
}

// ---------------------------------------------------------------------------------------
// One call, its result passed on (with 4 or 8 added for some).

// (p) -> callee (p), r3 as the callee leaves it. Time: 4 before the call, 5 after.
// Frame 0x10 bytes, no saved register.
static void forward_call(uint32_t callee) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(callee);
    g_set_gpr(1, sp);
    g_charge(5);
}

// (p) -> callee (p) + add. Time: 4 before the call, 6 after. Frame 0x10 bytes, no saved
// register.
static void forward_call_plus(uint32_t callee, uint32_t add) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(callee);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_gpr(3) + add);
}

// 80189DCC (p) -> the word at p, through ReadWord_80189C4C. Callers: 80189D5C (in
// 80189C54), 8018A114 (in 8018A0FC), 8018A1EC (in 8018A1A0), 80193F44 and 80193F58 (in
// 80193E5C).
void ReadWordVia80189C4C_80189DCC(void) { forward_call(READ_WORD_80189C4C); }

// 8018CB18 (p) -> the word at p + 8, through ReadWord8_8018C11C. Caller: 8018CC0C (in
// 8018CBF8).
void ReadWord8Via8018C11C_8018CB18(void) { forward_call(READ_WORD8_8018C11C); }

// 8018BEB0 (p) -> the word at p (through ReadWord_8018BD54), plus 8. Callers: 8018BE7C
// (in 8018BD5C), 8018C298 (in 8018C234), 8018C6AC, 8018C6E4 and 8018C6F8 (in 8018C5D4).
void ReadWordPlus8_8018BEB0(void) { forward_call_plus(READ_WORD_8018BD54, 8); }

// 8018BFA4 (p) -> the word at p (through ReadWord_8018BD54), plus 4. Callers: 8018BE24
// (in 8018BD5C), 8018C404 (in 8018C3E4), 8018C6A0 (in 8018C5D4).
void ReadWordPlus4_8018BFA4(void) { forward_call_plus(READ_WORD_8018BD54, 4); }

// 8018C97C (p) -> the word at p (through ReadWord_8018BD54), plus 4. The same code as
// 8018BFA4. Caller: 8018C90C (in 8018C8F4).
void ReadWordPlus4_8018C97C(void) { forward_call_plus(READ_WORD_8018BD54, 4); }

// 8018D528 (p) -> the word at p (through ReadWord_8018D2D8), plus 4. Callers: 8018D3A8
// (in 8018D2E0), 8018DB1C (in 8018DAFC), 8018DDB8 (in 8018DCEC).
void ReadWordPlus4_8018D528(void) { forward_call_plus(READ_WORD_8018D2D8, 4); }

// 8018DFF8 (out, tree, key) -> out: TreeFind_8018D914 with r3 to r5 as they come, its
// result passed on. The original also keeps r3 in r31 without using it. Callers:
// 8018CEE8 (in 8018CEB4), 8018D0D4 (in 8018D0A0). Time: 6 before the call, 6 after.
// Frame 0x10 bytes: r31 saved at +0xC, r31 = out during the call.
void TreeFindVia8018D914_8018DFF8(void) {
    uint32_t sp = enter_frame_keeping(G_ARG(0));
    g_charge(6);
    g_call(TREE_FIND_8018D914);
    leave_frame_keeping(sp);
    g_charge(6);
}

// ---------------------------------------------------------------------------------------
// One call, the first argument returned.

// (p, ...) -> p after callee (p, ...) with the argument registers as they come.
// Time: 6 before the call, 7 after. Frame 0x10 bytes: r31 saved at +0xC, r31 = p during
// the call.
static void call_return_self(uint32_t callee) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame_keeping(p);
    g_charge(6);
    g_call(callee);
    leave_frame_keeping(sp);
    g_charge(7);
    G_RETURN(p);
}

// 8018A058 (p) -> p, after ChainStep_801875AC (p), which moves the node held at p
// along. Caller: 8018A030 (in 8018A008).
void ChainStepReturnSelf_8018A058(void) { call_return_self(CHAIN_STEP_801875AC); }

// 8018B7CC (p) -> p, through Nothing_8018B7FC. Caller: 801884C8 (in 80188494).
void NothingReturnSelf_8018B7CC(void) { call_return_self(NOTHING_8018B7FC); }

// 8018FCEC (p) -> p, through Nothing_8018776C. Caller: 8018F910 (in 8018F8F4).
void NothingReturnSelf_8018FCEC(void) { call_return_self(NOTHING_8018776C); }

// 8018FAD4 (p, q) -> p, after CopyWord_80187858 (p, q): the word at q to p. Caller:
// 8018F92C (in 8018F8F4).
void CopyWordReturnSelf_8018FAD4(void) { call_return_self(COPY_WORD_80187858); }

// 8018E52C (p, a, b, c, d) -> p, after QueueRecord_Set_8018E5A4 (p, a, b, c, d, e, f)
// with r3 to r7 as they come, e = the word at 805D9670 (r8) and f = 0 (r9): the
// record's two links are set to the queue's newest record and null. Callers: 8018E4E8
// (in 8018E464), 80194A7C (in 80194A24). Time: 8 before the call, 7 after. Frame 0x10
// bytes: r31 saved at +0xC, r31 = p during the call.
void QueueRecord_SetAtFront_8018E52C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame_keeping(p);
    g_charge(8);
    g_set_gpr(9, 0);
    g_set_gpr(8, g_read32(QUEUE_805D9670));
    g_call(QUEUE_RECORD_SET_8018E5A4);
    leave_frame_keeping(sp);
    g_charge(7);
    G_RETURN(p);
}

// ---------------------------------------------------------------------------------------
// A word read from q and stored at p through a helper that returns p.

// 8018B400 (p, q) -> p: StoreWordReturnSelf_8018B354 (p, the word at q + 4), whose
// result is passed on; r4 holds the word, as the original leaves it. Callers: 80188550
// (in 80188494), 8018B27C (in 8018B258), 8018B44C (in 8018B424). Time: 5 before the
// call, 5 after. Frame 0x10 bytes, no saved register.
void StoreWord4ReturnSelf_8018B400(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(5);
    g_set_gpr(4, g_read32(G_ARG(1) + 4));
    g_call(STORE_WORD_RETURN_SELF_8018B354);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8018B710 (p, q) -> p: StoreWordReturnSelf_8018B354 (p, the word at (the word at
// q + 4)), whose result is passed on; r4 holds the word, as the original leaves it.
// Callers: 801884D8 (in 80188494), 8018B460 (in 8018B424). Time: 6 before the call, 5
// after. Frame 0x10 bytes, no saved register.
void StoreWordAtWord4ReturnSelf_8018B710(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    g_set_gpr(4, g_read32(g_read32(G_ARG(1) + 4)));
    g_call(STORE_WORD_RETURN_SELF_8018B354);
    g_set_gpr(1, sp);
    g_charge(5);
}

// (p, q) -> p: v = reader (q); store (p, v), whose result is passed on. r4 = v for the
// second call, as the original has it. Time: 7 before the first call, 3 before the
// second, 6 after. Frame 0x10 bytes: r31 saved at +0xC, r31 = p during the calls.
static void copy_through_helpers(uint32_t reader, uint32_t store) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t sp = enter_frame_keeping(p);
    g_charge(7);
    g_set_gpr(3, q);
    g_call(reader);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(store);
    leave_frame_keeping(sp);
    g_charge(6);
}

// 8018A090 (p, q) -> p: the word at q (ReadWord_80189C4C) stored at p
// (StoreWordReturnSelf_8018A0CC). Callers: 80189BA4 (in 80189B7C), 80189CB8 (in
// 80189C54), 801939C8 (in 801939AC), 80193ACC and 80193B1C (in 80193A84), 80194274 (in
// 80194260).
void CopyWordViaHelpers_8018A090(void) {
    copy_through_helpers(READ_WORD_80189C4C, STORE_WORD_RETURN_SELF_8018A0CC);
}

// 8018FA60 (p, q) -> p: the word at q (ReadWord_8018FACC) stored at p
// (StoreWordReturnSelf_8018FA9C). Callers: 8018F9B0 (in 8018F99C), 8018FB4C and
// 8018FB9C (in 8018FB04).
void CopyWordViaHelpers_8018FA60(void) {
    copy_through_helpers(READ_WORD_8018FACC, STORE_WORD_RETURN_SELF_8018FA9C);
}

// ---------------------------------------------------------------------------------------
// A word copied through CopyViaStoreWordReturnSelf, then a byte to p + 4; p returned.
// The callee gets r3 to r5 as they come. The byte is read after the call. Time: 8
// before the call, 10 after. Frame 0x10 bytes: r31 and r30 saved at +0xC and +8, holding
// `kept` (the argument the byte's address comes from) and p during the call.

static void copy_then_byte(uint32_t callee, uint32_t kept, uint32_t byte_src) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, kept);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(8);
    g_call(callee);
    g_charge(10);
    g_write8(p + 4, g_read8(byte_src));
    G_RETURN(p);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8018B0C4 (p, q, b) -> p: the word at q to p (CopyViaStoreWordReturnSelf_80188AC4),
// then the byte at b to p + 4. Callers: 8018A574, 8018A5E0, 8018A648, 8018A65C (in
// 8018A4B4), 8018ABA8 (in 8018AB74).
void CopyViaStoreAndByte_8018B0C4(void) {
    copy_then_byte(COPY_VIA_STORE_80188AC4, G_ARG(2), G_ARG(2));
}

// 8018B108 (p, q) -> p: the word at q to p (CopyViaStoreWordReturnSelf_80188AC4), then
// the byte at q + 4 to p + 4. Caller: 8018AB98 (in 8018AB74).
void CopyViaStoreAndByte4_8018B108(void) {
    copy_then_byte(COPY_VIA_STORE_80188AC4, G_ARG(1), G_ARG(1) + 4);
}

// 8018CC38 (p, q, b) -> p: the word at q to p (CopyViaStoreWordReturnSelf_8018BFC8),
// then the byte at b to p + 4. Callers: 8018C4A4, 8018C510, 8018C578, 8018C58C (in
// 8018C3E4), 8018CACC (in 8018CA98).
void CopyViaStoreAndByte_8018CC38(void) {
    copy_then_byte(COPY_VIA_STORE_8018BFC8, G_ARG(2), G_ARG(2));
}

// 8018E078 (p, q, b) -> p: the word at q to p (CopyViaStoreWordReturnSelf_8018D54C),
// then the byte at b to p + 4. Callers: 8018DBBC, 8018DC28, 8018DC90, 8018DCA4 (in
// 8018DAFC), 8018E060 (in 8018E02C).
void CopyViaStoreAndByte_8018E078(void) {
    copy_then_byte(COPY_VIA_STORE_8018D54C, G_ARG(2), G_ARG(2));
}

// ---------------------------------------------------------------------------------------

// 8018B6B0 (a, b) -> a: t = the word at b (CopyWordReturnSelf_8018B580 (t, b), r4 = b
// as it comes); then StepWord_8018B700 (b), which replaces the word at b by the word it
// points to; then the word t to a (CopyWordReturnSelf_8018B580 (a, &t)), whose result,
// a, is passed on. t is the word at +8 in the original's 0x20-byte frame, which also
// has r31 and r30 saved at +0x1C and +0x18, holding b and a during the calls; r1 is
// that frame for the three calls and is put back after. (An iterator copied before it is
// stepped: a post-increment, a guess from the shape.) Callers: 80188544 (in 80188494),
// 8018B524 (in 8018B4E8), 8018B634 (in 8018B600). Time: 9 before the first call, 2
// before the second, 3 before the third, 7 after.
void PostStep_8018B6B0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, b);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, a);
    g_charge(9);
    g_set_gpr(3, frame + 8);
    g_call(COPY_WORD_RETURN_SELF_8018B580);
    g_charge(2);
    g_set_gpr(3, b);
    g_call(STEP_WORD_8018B700);
    g_charge(3);
    g_set_gpr(3, a);
    g_set_gpr(4, frame + 8);
    g_call(COPY_WORD_RETURN_SELF_8018B580);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
    g_charge(7);
}
