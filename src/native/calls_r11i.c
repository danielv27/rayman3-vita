// Round 11 batch i: functions of 80189084-8018FC00. Three call nothing (80189454,
// 80189C1C, 8018AF0C); the others call other game functions, most of them native
// already (calls_r10i.c, calls_r10j.c and neighbours), and six that are not native yet:
// 8018AE94, 8018E648, 801A4A54, 8018FD28, 8018FC40 and 80188EB4. Many of them look like the
// parts of an ordered tree with a sentinel node at 80238FC8 (nodes linked at +0, +8,
// a key compared through SignedWordLess_801879BC): that reading comes from the shape of
// the code here and is a guess; what the records and their fields are is not known
// unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `lmw`/`stmw` 11.
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Stack frames (since round 11): every function that calls others builds the
// original's frame around its calls: the back chain at sp - size, the return address
// (g_lr()) at sp + 4, each register the original saves in its slot, r1 at the frame
// during the calls, and r14-r31 holding during each call what the original has in them;
// r1 and those registers are put back before returning. The frame of each function is
// written out in its comment. The frames' temporaries whose addresses go to callees are
// at the original's addresses (the callees fill them).
#include "guest/guest.h"
#include "native.h"

enum {
    SENTINEL_80238FC8 = 0x80238FC8,  // .data: a node that ends the lists walked here
    HEAD_805D9670 = 0x805D9670,      // .sbss (r13 - 0x5910): the first record of a list
    POOL_805D6F80 = 0x805D6F80,      // .sdata (r13 - 0x8000): a pool's address

    SET_BYTE4_80187698 = 0x80187698,
    PARSE_HEX_80198D48 = 0x80198D48,
    STORE_FIELD0C_80187690 = 0x80187690,
    WORDS_EQUAL_80187678 = 0x80187678,
    SIGNED_WORD_LESS_801879BC = 0x801879BC,
    READ_WORD_80188EE4 = 0x80188EE4,
    CALL_80188EB4 = 0x80188EB4,            // (p, q), not native
    DECREMENT_VIA_8018ADC0_80188EBC = 0x80188EBC,
    READ_WORD_PLUS8_80189040 = 0x80189040,
    READ_WORD_VIA_80188EE4_80189064 = 0x80189064,
    WALK_NODES_80189084 = 0x80189084,      // this file
    CALL_EMPTY_WITH_SECOND_8018910C = 0x8018910C,
    INIT_RECORD_80189A3C = 0x80189A3C,     // this file
    RESET_ROOT_80189AA4 = 0x80189AA4,      // this file
    NEW_NODE_80189B28 = 0x80189B28,        // this file
    CONSTRUCT_PAIR_AT_8018A82C = 0x8018A82C,
    COUNTED_NEW_8018AE44 = 0x8018AE44,     // this file
    CALL_8018AE94 = 0x8018AE94,            // (p, size), not native
    COPY_WORDS_0_AND_38_8018AF0C = 0x8018AF0C,  // this file
    READ_WORD_8018BD54 = 0x8018BD54,
    COPY_VIA_STORE_WORD_8018BFC8 = 0x8018BFC8,
    READ_WORD_8018C094 = 0x8018C094,
    COPY_WORD_VIA_HELPERS_8018C124 = 0x8018C124,
    STORE_WORD_RETURN_SELF_8018C160 = 0x8018C160,
    COPY_TWO_WORDS_IN_PLACE_8018C75C = 0x8018C75C,
    ADDRESS_PLUS10_8018C7B8 = 0x8018C7B8,
    FIND_8018C7E4 = 0x8018C7E4,            // this file
    BOUND_WRAPPED_8018C8B4 = 0x8018C8B4,   // this file
    BOUND_8018C8F4 = 0x8018C8F4,           // this file
    READ_WORD_PLUS4_8018C97C = 0x8018C97C,
    NOTHING_8018D524 = 0x8018D524,
    COPY_TWO_WORDS_IN_PLACE_8018DE74 = 0x8018DE74,
    ADDRESS_PLUS4_8018E610 = 0x8018E610,
    WORD_PAIR_EQUAL_8018E618 = 0x8018E618,
    CALL_8018E648 = 0x8018E648,            // (p) -> an address, not native
    READ_WORD8_8018F97C = 0x8018F97C,
    READ_WORD8_AT_64_8018F8D0 = 0x8018F8D0,  // this file
    COPY_WORD_VIA_8018FA60_8018F99C = 0x8018F99C,
    FIND_VIA_8018FB04_8018F9C8 = 0x8018F9C8,  // this file
    COPY_WORD_RETURN_P_8018F9FC = 0x8018F9FC,
    READ_WORD_PLUS10_8018FA34 = 0x8018FA34,
    READ_WORD_8018FA58 = 0x8018FA58,
    COPY_WORD_VIA_HELPERS_8018FA60 = 0x8018FA60,
    STORE_WORD_RETURN_SELF_8018FA9C = 0x8018FA9C,
    COPY_WORD_RETURN_SELF_8018FAD4 = 0x8018FAD4,
    FIND_8018FB04 = 0x8018FB04,            // this file
    ADDRESS_PLUS10_8018FBD4 = 0x8018FBD4,
    BOUND_WRAPPED_8018FC00 = 0x8018FC00,   // this file
    CALL_8018FC40 = 0x8018FC40,            // (b, c) -> a node, not native
    NOTHING_RETURN_SELF_8018FCEC = 0x8018FCEC,
    CALL_8018FD28 = 0x8018FD28,            // (p, a, b) -> a byte, not native
    TABLE_ENTRY16_TO_TWO_WORDS_8006DDEC = 0x8006DDEC,
    POOL_FREE_80010930 = 0x80010930,
    CALL_801A4A54 = 0x801A4A54,            // () -> an address, not native
};

// The prologue every function here shares: `stwu r1, -size(r1)` (the back chain) and
// the return address at the caller's sp + 4. Returns the frame's address; r1 is not
// moved yet (each function moves it where its saved registers are written).
static uint32_t open_frame(uint32_t sp, uint32_t size) {
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    return sp - size;
}

// ---------------------------------------------------------------------------------
// Functions that call nothing (no frame).

// 80189454 (p, value): the word at p = value; r3 is left as p. Callers: 8018941C (in
// 801893B4), 80189994 (in 80189964). Time: 2.
void StoreWord_80189454(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 80189C1C (p, value): the same as 80189454. Callers: 80189BE4 (in 80189B7C), 8018A1D0
// (in 8018A1A0). Time: 2.
void StoreWord_80189C1C(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 8018AF0C (dst, src): copies the word at src to dst, then the word at src + 0x38 to
// dst + 0x38 (read, write, read, write); r3 is left as dst. Caller: 80189A70 (in
// 80189A3C). Time: 5.
void CopyWords0And38_8018AF0C(void) {
    uint32_t dst = G_ARG(0), src = G_ARG(1);
    g_charge(5);
    g_write32(dst, g_read32(src));
    g_write32(dst + 0x38, g_read32(src + 0x38));
}

// ---------------------------------------------------------------------------------
// One-call wrappers.

// 8018A804, 8018C734, 8018DE4C (x, a, b): callee (a, b), the first argument dropped;
// r5 is left as it came (b). r3 as the callee leaves it. Frame 0x10 bytes: the back
// chain and the return address only. Time: 6 before the call, 5 after.
static void call_dropping_first(uint32_t callee) {
    uint32_t sp = g_gpr(1);
    g_charge(6);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(3, G_ARG(1));
    g_set_gpr(4, G_ARG(2));
    g_set_gpr(1, frame);
    g_call(callee);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8018A804: ConstructPairAt_8018A82C (a, b). Caller: 8018A6F8 (in 8018A6A4).
void ConstructPairDroppingFirst_8018A804(void) { call_dropping_first(CONSTRUCT_PAIR_AT_8018A82C); }

// 8018C734: CopyTwoWordsInPlace_8018C75C (a, b). Caller: 8018C628 (in 8018C5D4).
void CopyTwoWordsDroppingFirst_8018C734(void) {
    call_dropping_first(COPY_TWO_WORDS_IN_PLACE_8018C75C);
}

// 8018DE4C: CopyTwoWordsInPlace_8018DE74 (a, b). Caller: 8018DD40 (in 8018DCEC).
void CopyTwoWordsDroppingFirst_8018DE4C(void) {
    call_dropping_first(COPY_TWO_WORDS_IN_PLACE_8018DE74);
}

// 8018D500 (x, a): Nothing_8018D524 (a), r4 as it came; r3 as the callee leaves it (a).
// Callers: 8018D4C4 (in 8018D478), 8018D5DC (in 8018D580). Frame 0x10 bytes: the back
// chain and the return address. Time: 5 before the call, 5 after.
void Call8018D524WithSecond_8018D500(void) {
    uint32_t sp = g_gpr(1);
    g_charge(5);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(3, G_ARG(1));
    g_set_gpr(1, frame);
    g_call(NOTHING_8018D524);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8018F8D0 (p): ReadWord8Via8018FA2C_8018F97C (p + 0x64); r3 as it leaves it. Callers:
// 8018EC98 (in 8018EBE0), 8018F954 (in 8018F8F4), 801912C4 (in 80191244). Frame 0x10
// bytes: the back chain and the return address. Time: 5 before the call, 5 after.
void ReadWord8At64_8018F8D0(void) {
    uint32_t sp = g_gpr(1);
    g_charge(5);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(3, G_ARG(0) + 0x64);
    g_set_gpr(1, frame);
    g_call(READ_WORD8_8018F97C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8018CAEC and 8018F9C8 (p, ...): callee with every register as it came; r3 as the
// callee leaves it. Frame 0x10 bytes: the back chain, the return address, r31 saved at
// frame + 0xC; r31 = p during the call (the original sets it and never reads it).
// Time: 6 before the call, 6 after.
static void call_keeping_first(uint32_t callee) {
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(6);
    uint32_t frame = open_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, G_ARG(0));
    g_set_gpr(1, frame);
    g_call(callee);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8018CAEC: Find_8018C7E4 (a, b, c). Callers: 8018BA2C (in 8018B9E4), 8018BC08 (in
// 8018BBD4).
void FindVia8018C7E4_8018CAEC(void) { call_keeping_first(FIND_8018C7E4); }

// 8018F9C8: Find_8018FB04 (a, b, c). Caller: 8018F920 (in 8018F8F4).
void FindVia8018FB04_8018F9C8(void) { call_keeping_first(FIND_8018FB04); }

// 8018AC00 (p) -> p: ParseHex8_4_4_80198D48 (p, ...) with every register as it came,
// then p. Callers: 801880D4 and 801880EC (in 80188044). Frame 0x10 bytes: the back
// chain, the return address, r31 at frame + 0xC; r31 = p during the call. Time: 6
// before the call, 7 after.
void ParseHexReturnSelf_8018AC00(void) {
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), p = G_ARG(0);
    g_charge(6);
    uint32_t frame = open_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, p);
    g_set_gpr(1, frame);
    g_call(PARSE_HEX_80198D48);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(p);
}

// 8018AA74 (p, a, b) -> p: InitRecord_80189A3C (p, a, 0, b). Caller: 8018AE04 (in
// 8018ADD0). Frame 0x10 bytes: the back chain, the return address, r31 at frame + 0xC;
// r31 = p during the call. Time: 8 before the call, 7 after.
void InitRecordWithZero_8018AA74(void) {
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), p = G_ARG(0), b = G_ARG(2);
    g_charge(8);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(6, b);
    g_set_gpr(5, 0);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, p);
    g_set_gpr(1, frame);
    g_call(INIT_RECORD_80189A3C);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(p);
}

// 8018C8B4 and 8018FC00 (out, a, b): out gets bound (a, b) through store (out, node):
// the first callee gets r3 = a, r4 = b and r5 as it came (b); r3 as the second leaves
// it. Frame 0x10 bytes: the back chain, the return address, r31 at frame + 0xC;
// r31 = out during both calls. Time: 8 before the first call, 3 before the second, 6
// after.
static void bound_then_store(uint32_t bound, uint32_t store) {
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), out = G_ARG(0);
    g_charge(8);
    uint32_t frame = open_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, out);
    g_set_gpr(3, G_ARG(1));
    g_set_gpr(4, G_ARG(2));
    g_set_gpr(1, frame);
    g_call(bound);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, out);
    g_call(store);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8018C8B4: Bound_8018C8F4, then StoreWordReturnSelf_8018C160. Caller: 8018C810 (in
// 8018C7E4).
void BoundWrapped_8018C8B4(void) {
    bound_then_store(BOUND_8018C8F4, STORE_WORD_RETURN_SELF_8018C160);
}

// 8018FC00: 8018FC40 (not native), then StoreWordReturnSelf_8018FA9C. Caller: 8018FB30
// (in 8018FB04).
void BoundWrapped_8018FC00(void) {
    bound_then_store(CALL_8018FC40, STORE_WORD_RETURN_SELF_8018FA9C);
}

// ---------------------------------------------------------------------------------
// Record set-up.

// 8018AE44 (p, size) -> an address: when the word at p + 0x38 is 0, r3 = p + 4 (no
// call); otherwise r3 = 8018AE94 (the word at p, size as it came). Either way the word
// at p + 0x38 is then read again and stored plus 1 (a count of what was handed out, by
// the look of it). r3: p + 4 or the callee's result. Caller: 80189B4C (in 80189B28).
// Frame 0x10 bytes: the back chain, the return address, r31 at frame + 0xC; r31 = p
// during the call. Time: 8, then 2 on either branch, 9 at the end.
void CountedNew_8018AE44(void) {
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), p = G_ARG(0);
    g_charge(8);
    uint32_t frame = open_frame(sp, 0x10);
    g_write32(frame + 0xC, saved31);
    if (g_read32(p + 0x38) == 0) {
        g_charge(2);
        g_set_gpr(3, p + 4);
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(p));
        g_set_gpr(31, p);
        g_set_gpr(1, frame);
        g_call(CALL_8018AE94);
        g_set_gpr(31, saved31);
        g_set_gpr(1, sp);
    }
    g_write32(p + 0x38, g_read32(p + 0x38) + 1);
    g_charge(9);
}

// 80189B28 (p, a, b) -> node: node = CountedNew_8018AE44 (p + 0xC, 0x34) (r5 as it came,
// b); the word at node + 4 = a; then StoreField0C_80187690 (node, b). Returns node.
// Caller: 80189AC8 (in 80189AA4). Frame 0x10 bytes: the back chain, the return address,
// r31 at frame + 0xC, r30 at frame + 8; r30 = a, r31 = b during the first call, r31 =
// node during the second. Time: 10 before the first call, 4 before the second, 8 after.
void NewNode_80189B28(void) {
    uint32_t sp = g_gpr(1), saved30 = g_gpr(30), saved31 = g_gpr(31);
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(10);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(3, p + 0xC);
    g_write32(frame + 0xC, saved31);
    g_set_gpr(31, b);
    g_write32(frame + 8, saved30);
    g_set_gpr(30, a);
    g_set_gpr(4, 0x34);
    g_set_gpr(1, frame);
    g_call(COUNTED_NEW_8018AE44);
    g_charge(4);
    uint32_t node = g_gpr(3);
    g_write32(node + 4, a);
    g_set_gpr(4, b);
    g_set_gpr(31, node);
    g_call(STORE_FIELD0C_80187690);
    g_set_gpr(30, saved30);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(8);
    G_RETURN(node);
}

// 80189AA4 (p): node = NewNode_80189B28 (p, 80238FC8, 0); 80188EB4 (p, node); the word
// at p + 8 = 0; then the word at ReadWordVia80188EE4_80189064 (p) = ReadWord_80188EE4
// (p), and the word at ReadWordPlus8_80189040 (p) = ReadWord_80188EE4 (p) (each pair in
// that order: the value is read first). r3 as the last callee leaves it. Caller:
// 80189A80 (in 80189A3C). Frame 0x10 bytes: the back chain, the return address, r31 at
// frame + 0xC, r30 at frame + 8; r30 = p during every call, r31 as it came during the
// first three, then the value about to be stored.
// Time: 10, 3, 4, 3, 3 and 3 before the six calls, 8 after.
void ResetRoot_80189AA4(void) {
    uint32_t sp = g_gpr(1), saved30 = g_gpr(30), saved31 = g_gpr(31), p = G_ARG(0);
    g_charge(10);
    uint32_t frame = open_frame(sp, 0x10);
    g_set_gpr(5, 0);
    g_set_gpr(4, SENTINEL_80238FC8);
    g_write32(frame + 0xC, saved31);
    g_write32(frame + 8, saved30);
    g_set_gpr(30, p);
    g_set_gpr(1, frame);
    g_call(NEW_NODE_80189B28);
    g_charge(3);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, p);
    g_call(CALL_80188EB4);
    g_charge(4);
    g_write32(p + 8, 0);
    g_set_gpr(3, p);
    g_call(READ_WORD_80188EE4);
    g_charge(3);
    uint32_t value = g_gpr(3);
    g_set_gpr(31, value);
    g_set_gpr(3, p);
    g_call(READ_WORD_VIA_80188EE4_80189064);
    g_charge(3);
    g_write32(g_gpr(3), value);
    g_set_gpr(3, p);
    g_call(READ_WORD_80188EE4);
    g_charge(3);
    value = g_gpr(3);
    g_set_gpr(31, value);
    g_set_gpr(3, p);
    g_call(READ_WORD_PLUS8_80189040);
    g_write32(g_gpr(3), value);
    g_set_gpr(30, saved30);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 80189A3C (p, a, b, c) -> p: SetByte4_80187698 (p, b) (r5 = b and r6 = c as they
// came); CopyWords0And38_8018AF0C (p + 0xC, c); the byte at p + 0x48 = the byte at a;
// ResetRoot_80189AA4 (p) (r4 as the previous callee leaves it). Caller: 8018AA90 (in
// 8018AA74). Frame 0x20 bytes: the back chain, the return address, r31 at frame + 0x1C,
// r30 at + 0x18, r29 at + 0x14; r29 = p, r30 = a, r31 = c during every call. Time: 11, 3
// and 4 before the three calls, 9 after.
void InitRecord_80189A3C(void) {
    uint32_t sp = g_gpr(1);
    uint32_t saved29 = g_gpr(29), saved30 = g_gpr(30), saved31 = g_gpr(31);
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2), c = G_ARG(3);
    g_charge(11);
    uint32_t frame = open_frame(sp, 0x20);
    g_write32(frame + 0x1C, saved31);
    g_set_gpr(31, c);
    g_write32(frame + 0x18, saved30);
    g_set_gpr(30, a);
    g_set_gpr(4, b);
    g_write32(frame + 0x14, saved29);
    g_set_gpr(29, p);
    g_set_gpr(1, frame);
    g_call(SET_BYTE4_80187698);
    g_charge(3);
    g_set_gpr(4, c);
    g_set_gpr(3, p + 0xC);
    g_call(COPY_WORDS_0_AND_38_8018AF0C);
    g_charge(4);
    g_write8(p + 0x48, g_read8(a));
    g_set_gpr(3, p);
    g_call(RESET_ROOT_80189AA4);
    g_set_gpr(29, saved29);
    g_set_gpr(30, saved30);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(9);
    G_RETURN(p);
}

// ---------------------------------------------------------------------------------
// Walks over linked records.

// 80189084 (p, node): while node is not the sentinel 80238FC8: itself (p, the word at
// node + 8), next = the word at node, CallEmptyWithSecond_8018910C (p, node + 0x10),
// DecrementVia8018ADC0_80188EBC (p, node), node = next. The tear-down of a tree by
// the shape (recursion into +8, the loop along +0); a guess. r3: p when the loop does
// not run, else as the last callee leaves it. Callers: 80188FC4 (in 80188EEC), 801890C0
// (itself), 801C9624 (in 801C9550). Frame 0x20 bytes: the back chain, the return
// address, r31 at frame + 0x1C, r30 at + 0x18, r29 at + 0x14, r28 at + 0x10; during the
// calls r28 = p, r31 = the sentinel, r29 = node, r30 = node for the first call and next
// for the other two. Time: 13; per node 2 (the test), 3, 4 and 3 before the calls, 1
// after; 2 for the last test and 9 at the end.
void WalkNodes_80189084(void) {
    uint32_t sp = g_gpr(1);
    uint32_t saved28 = g_gpr(28), saved29 = g_gpr(29), saved30 = g_gpr(30),
             saved31 = g_gpr(31);
    uint32_t p = G_ARG(0), node = G_ARG(1);
    g_charge(13);
    uint32_t frame = open_frame(sp, 0x20);
    g_write32(frame + 0x1C, saved31);
    g_write32(frame + 0x18, saved30);
    g_write32(frame + 0x14, saved29);
    g_write32(frame + 0x10, saved28);
    g_set_gpr(4, 0x80240000);  // lis r4: left so when the loop does not run
    g_set_gpr(28, p);
    g_set_gpr(29, node);
    g_set_gpr(30, node);
    g_set_gpr(31, SENTINEL_80238FC8);
    g_set_gpr(1, frame);
    for (;;) {
        g_charge(2);
        if (node == SENTINEL_80238FC8)
            break;
        g_charge(3);
        g_set_gpr(4, g_read32(node + 8));
        g_set_gpr(3, p);
        g_call(WALK_NODES_80189084);
        g_charge(4);
        uint32_t next = g_read32(node);
        g_set_gpr(30, next);
        g_set_gpr(3, p);
        g_set_gpr(4, node + 0x10);
        g_call(CALL_EMPTY_WITH_SECOND_8018910C);
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, node);
        g_call(DECREMENT_VIA_8018ADC0_80188EBC);
        g_charge(1);
        node = next;
        g_set_gpr(29, node);
    }
    g_set_gpr(28, saved28);
    g_set_gpr(29, saved29);
    g_set_gpr(30, saved30);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(9);
}

// 8018C8F4 (t, key) -> node: start = the word at ReadWordPlus4_8018C97C (t); best =
// ReadWord_8018BD54 (t); then from start until the sentinel 80238FC8: when
// SignedWordLess_801879BC (t + 0xD, AddressPlus10Via8018CAE4_8018C7B8 (node), key)
// gives 0, best = node and node = the word at node; otherwise node = the word at
// node + 8. Returns best (a lower bound in a search tree, by the shape; a guess).
// Caller: 8018C8D0 (in 8018C8B4). Frame 0x20 bytes: the back chain, the return address,
// r27-r31 at frame + 0xC to + 0x1C (stmw); during the calls r27 = t, r28 = key, r30 =
// start (second call) or node, r29 = best and r31 = the sentinel in the loop (as they
// came before it). Time: 17 before the first call, 3 before the second, 4, then per
// node 2 (the test), 2 and 4 before the two calls, 2 and 2; 2 for the last test and 17
// at the end.
void Bound_8018C8F4(void) {
    uint32_t sp = g_gpr(1);
    uint32_t saved[5];
    for (int i = 0; i < 5; i++)
        saved[i] = g_gpr(27 + i);
    uint32_t t = G_ARG(0), key = G_ARG(1);
    g_charge(17);
    uint32_t frame = open_frame(sp, 0x20);
    for (int i = 0; i < 5; i++)
        g_write32(frame + 0xC + 4 * i, saved[i]);
    g_set_gpr(27, t);
    g_set_gpr(28, key);
    g_set_gpr(1, frame);
    g_call(READ_WORD_PLUS4_8018C97C);
    g_charge(3);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(30, node);
    g_set_gpr(3, t);
    g_call(READ_WORD_8018BD54);
    g_charge(4);
    g_set_gpr(4, 0x80240000);  // lis r4, overwritten in the loop
    uint32_t best = g_gpr(3);
    g_set_gpr(29, best);
    g_set_gpr(31, SENTINEL_80238FC8);
    for (;;) {
        g_charge(2);
        if (node == SENTINEL_80238FC8)
            break;
        g_charge(2);
        g_set_gpr(3, node);
        g_call(ADDRESS_PLUS10_8018C7B8);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(5, key);
        g_set_gpr(3, t + 0xD);
        g_call(SIGNED_WORD_LESS_801879BC);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(2);
            node = g_read32(node + 8);
        } else {
            g_charge(2);
            best = node;
            g_set_gpr(29, best);
            node = g_read32(node);
        }
        g_set_gpr(30, node);
    }
    for (int i = 0; i < 5; i++)
        g_set_gpr(27 + i, saved[i]);
    g_set_gpr(1, sp);
    g_charge(17);
    G_RETURN(best);
}

// 8018C7E4 and 8018FB04 (out, t, key): the search that both share, with another set of
// helpers. With the frame's words at +0x10, +0x14, +0xC and +8 (temporaries the callees
// fill):
//   bound (frame + 0x10, t, key); copy (frame + 0x14, frame + 0x10);
//   end (frame + 0xC, t); found = 0;
//   if WordsEqual_80187678 (frame + 0x14, frame + 0xC) gives a nonzero byte, found = 1;
//   else found = 1 when less (t + 0xD, ...) gives a nonzero byte, with the node's key;
//   if found: end (frame + 8, t) and copy (out, frame + 8); else copy (out, frame + 0x14).
// So out gets the end position when the bound is the end or the key is less than the
// bound's key, else the bound (a find in an ordered tree, by the shape; a guess).
// r3 as the last copy leaves it. Frame 0x30 bytes: the back chain, the return address,
// r31 at frame + 0x2C, r30 at + 0x28, r29 at + 0x24, r28 at + 0x20; during the calls
// r28 = out, r29 = t, r30 = key, r31 as it came for the first two calls, then found.
// Time: 12, 3, 4, 3 before the first four calls; 2 for the first test; then either 1
// (found) or 2, 1, 4 before the three calls and 2 for their test (and 1 when found);
// 2 for the test of found; 3 before the call and 2 (found) or 1; 2 before the last
// call, 9 after.
// deref_key (8018FB04): the key and the node's key are read through pointers.
static void find_or_end(uint32_t bound, uint32_t copy, uint32_t end, uint32_t read_node, uint32_t node_key, uint32_t less, int deref_key) {
    uint32_t sp = g_gpr(1);
    uint32_t saved28 = g_gpr(28), saved29 = g_gpr(29), saved30 = g_gpr(30),
             saved31 = g_gpr(31);
    uint32_t out = G_ARG(0), t = G_ARG(1), key = G_ARG(2);
    g_charge(12);
    uint32_t frame = open_frame(sp, 0x30);
    g_write32(frame + 0x2C, saved31);
    g_write32(frame + 0x28, saved30);
    g_set_gpr(30, key);
    g_write32(frame + 0x24, saved29);
    g_set_gpr(29, t);
    g_write32(frame + 0x20, saved28);
    g_set_gpr(28, out);
    g_set_gpr(3, frame + 0x10);
    g_set_gpr(1, frame);
    g_call(bound);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call(copy);
    g_charge(4);
    g_set_gpr(4, t);
    g_set_gpr(3, frame + 0xC);
    g_set_gpr(31, 0);
    g_call(end);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0xC);
    g_call(WORDS_EQUAL_80187678);
    g_charge(2);
    int found = 0;
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        found = 1;
    } else {
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(read_node);
        g_charge(1);
        g_call(node_key);
        g_charge(4);
        if (deref_key) {
            g_set_gpr(5, g_read32(g_gpr(3)));
            g_set_gpr(3, t + 0xD);
            g_set_gpr(4, g_read32(key));
        } else {
            g_set_gpr(5, g_gpr(3));
            g_set_gpr(4, key);
            g_set_gpr(3, t + 0xD);
        }
        g_call(less);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(1);
            found = 1;
        }
    }
    g_set_gpr(31, (uint32_t)found);
    g_charge(2);
    if (found) {
        g_charge(3);
        g_set_gpr(4, t);
        g_set_gpr(3, frame + 8);
        g_call(end);
        g_charge(2);
        g_set_gpr(4, frame + 8);
    } else {
        g_charge(1);
        g_set_gpr(4, frame + 0x14);
    }
    g_charge(2);
    g_set_gpr(3, out);
    g_call(copy);
    g_set_gpr(28, saved28);
    g_set_gpr(29, saved29);
    g_set_gpr(30, saved30);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(9);
}

// 8018C7E4: bound BoundWrapped_8018C8B4 (r4 = t and r5 = key as they came), copy
// CopyViaStoreWordReturnSelf_8018BFC8, end CopyWordViaHelpers_8018C124, the node
// ReadWord_8018C094, its key's address AddressPlus10Via8018CAE4_8018C7B8, and
// SignedWordLess_801879BC (t + 0xD, key, that address). Caller: 8018CB00 (in 8018CAEC).
void Find_8018C7E4(void) {
    find_or_end(BOUND_WRAPPED_8018C8B4, COPY_VIA_STORE_WORD_8018BFC8, COPY_WORD_VIA_HELPERS_8018C124, READ_WORD_8018C094, ADDRESS_PLUS10_8018C7B8, SIGNED_WORD_LESS_801879BC, 0);
}

// 8018FB04: bound BoundWrapped_8018FC00, copy CopyWordReturnP_8018F9FC, end
// CopyWordViaHelpers_8018FA60, the node ReadWord_8018FA58, its key's address
// AddressPlus10Via8018F9F4_8018FBD4, and 8018FD28 (t + 0xD, the word at key, the word
// at that address), not native. Caller: 8018F9DC (in 8018F9C8).
void Find_8018FB04(void) {
    find_or_end(BOUND_WRAPPED_8018FC00, COPY_WORD_RETURN_P_8018F9FC, COPY_WORD_VIA_HELPERS_8018FA60, READ_WORD_8018FA58, ADDRESS_PLUS10_8018FBD4, CALL_8018FD28, 1);
}

// 8018F8F4 (p, key) -> a word: key is stored in the frame (+8) and its address goes to
// FindVia8018FB04_8018F9C8 (frame + 0x10, p + 0x64, frame + 8), after
// NothingReturnSelf_8018FCEC (frame + 0x14, key); CopyWordReturnSelf_8018FAD4 (frame +
// 0x14, frame + 0x10); CopyWordVia8018FA60_8018F99C (frame + 0xC, p + 0x64); when
// WordsEqual_80187678 (frame + 0x14, frame + 0xC) gives a nonzero byte (not found, by
// the shape): ReadWord8At64_8018F8D0 (p); otherwise the word at
// ReadWordPlus10_8018FA34 (frame + 0x14) + 4 (the found entry's value, a guess).
// Callers: 8018ECAC (in 8018EBE0), 801912D4 (in 80191244). Frame 0x20 bytes: the back
// chain, the return address, r31 at frame + 0x1C; r31 = p during every call. Time: 8, 4,
// 3, 3, 3 before the first five calls, 2 for the test; 2 before the call and 1 after on
// either branch; 6 at the end.
void LookupOrDefault_8018F8F4(void) {
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), p = G_ARG(0), key = G_ARG(1);
    g_charge(8);
    uint32_t frame = open_frame(sp, 0x20);
    g_write32(frame + 0x1C, saved31);
    g_set_gpr(31, p);
    g_set_gpr(3, frame + 0x14);
    g_write32(frame + 8, key);
    g_set_gpr(1, frame);
    g_call(NOTHING_RETURN_SELF_8018FCEC);
    g_charge(4);
    g_set_gpr(3, frame + 0x10);
    g_set_gpr(4, p + 0x64);
    g_set_gpr(5, frame + 8);
    g_call(FIND_VIA_8018FB04_8018F9C8);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call(COPY_WORD_RETURN_SELF_8018FAD4);
    g_charge(3);
    g_set_gpr(3, frame + 0xC);
    g_set_gpr(4, p + 0x64);
    g_call(COPY_WORD_VIA_8018FA60_8018F99C);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0xC);
    g_call(WORDS_EQUAL_80187678);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        g_set_gpr(3, p);
        g_call(READ_WORD8_AT_64_8018F8D0);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(READ_WORD_PLUS10_8018FA34);
        g_charge(1);
        g_set_gpr(3, g_read32(g_gpr(3) + 4));
    }
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8018E378 (value, a, b) -> 0 or 1: for each record of the list at 805D9670 (linked at
// +0): when its word at +0x18 equals b, and WordPairEqual_8018E618 (AddressPlus4_8018E610
// (8018E648 (the word at +8, plus 0x2C)), a) gives a nonzero byte, and its word at +0x10
// is not 1 (signed compare): the word at +0x10 = value and the result becomes 1.
// Caller: 80191A1C (in 801919A4). Frame 0x20 bytes: the back chain, the return address,
// r27-r31 at frame + 0xC to + 0x1C (stmw); during the calls r27 = value, r28 = a,
// r29 = b, r30 = the record, r31 = the result so far. Time: 20; per record 2 (the test),
// 3, and when +0x18 matches 3, 1 and 2 before the three calls, 2, then 3 when the byte
// is nonzero and 2 more when +0x10 is not 1; 1 to step; 2 for the last test, 17 at the
// end.
// NOT LISTED in natives.def: every compared call of the recorded runs returns 0 and writes nothing, so no test has seen it do anything (docs/NATIVE.md, "Known limits").
void MarkMatching_8018E378(void) {
    uint32_t sp = g_gpr(1);
    uint32_t saved[5];
    for (int i = 0; i < 5; i++)
        saved[i] = g_gpr(27 + i);
    uint32_t value = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    g_charge(20);
    uint32_t frame = open_frame(sp, 0x20);
    for (int i = 0; i < 5; i++)
        g_write32(frame + 0xC + 4 * i, saved[i]);
    g_set_gpr(27, value);
    g_set_gpr(28, a);
    g_set_gpr(29, b);
    uint32_t result = 0;
    g_set_gpr(31, result);
    uint32_t rec = g_read32(HEAD_805D9670);
    g_set_gpr(30, rec);
    g_set_gpr(1, frame);
    for (;;) {
        g_charge(2);
        if (rec == 0)
            break;
        g_charge(3);
        if (g_read32(rec + 0x18) == b) {
            g_charge(3);
            g_set_gpr(3, g_read32(rec + 8) + 0x2C);
            g_call(CALL_8018E648);
            g_charge(1);
            g_call(ADDRESS_PLUS4_8018E610);
            g_charge(2);
            g_set_gpr(4, a);
            g_call(WORD_PAIR_EQUAL_8018E618);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(3);
                if ((int32_t)g_read32(rec + 0x10) != 1) {
                    g_charge(2);
                    g_write32(rec + 0x10, value);
                    result = 1;
                    g_set_gpr(31, result);
                }
            }
        }
        g_charge(1);
        rec = g_read32(rec);
        g_set_gpr(30, rec);
    }
    for (int i = 0; i < 5; i++)
        g_set_gpr(27 + i, saved[i]);
    g_set_gpr(1, sp);
    g_charge(17);
    G_RETURN(result);
}

// 8018F864 (): TableEntry16ToTwoWords_8006DDEC (frame + 0xC, frame + 8) fills two words
// of the frame; then node = the word at 801A4A54 (); while node is not null: next = the
// word at node + 0x18; when next is above (unsigned) the word at frame + 8 (read again
// each pass), the word at node + 0x18 = the word at next + 0x18 and Pool_Free_80010930
// (the pool at 805D6F80, next) (node stays); otherwise node = next. So the records past
// a limit are unlinked and freed (the limit an address, by the compare; what it is, is
// not known). r3 as the last callee leaves it. Caller: 80190340 (in 801902F4). Frame 0x20
// bytes: the back chain, the return address, r31 at frame + 0x1C; r31 as it came during
// the first two calls, node during the frees. Time: 7 and 1 before the first two calls,
// 2; per pass 2 (the test), 4, then 4 before the call and 1, or 1; 2 for the last test,
// 6 at the end.
void PruneAboveLimit_8018F864(void) {
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(7);
    uint32_t frame = open_frame(sp, 0x20);
    g_set_gpr(3, frame + 0xC);
    g_set_gpr(4, frame + 8);
    g_write32(frame + 0x1C, saved31);
    g_set_gpr(1, frame);
    g_call(TABLE_ENTRY16_TO_TWO_WORDS_8006DDEC);
    g_charge(1);
    g_call(CALL_801A4A54);
    g_charge(2);
    uint32_t node = g_read32(g_gpr(3));
    g_set_gpr(31, node);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(4);
        uint32_t next = g_read32(node + 0x18);
        uint32_t limit = g_read32(frame + 8);
        g_set_gpr(4, next);
        if (next > limit) {
            g_charge(4);
            g_write32(node + 0x18, g_read32(next + 0x18));
            g_set_gpr(3, g_read32(POOL_805D6F80));
            g_call(POOL_FREE_80010930);
            g_charge(1);
        } else {
            g_charge(1);
            node = next;
            g_set_gpr(31, node);
        }
    }
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}
