// Functions of 8018BF7C-80194994 that call other game functions: forwards to one
// callee (some adding 0x10 to its result or returning their argument), two
// "construct in place" functions, a find in a tree-shaped container and a walk over all
// of its entries, the start of a record of seven words, and a list emptied onto a free
// list. What the records are is not known unless a comment says so; the container
// functions are named for the shape of what they call (iterator-like temporaries
// compared with an end), a guess. Callers named are all the direct callers
// (tools/blocks.py --callers).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, and the callee passes its own time. Each callee gets the argument
// registers the original sets and the others as they stand. Stack frames and saved
// registers: each function builds the original's frame (since round 12; docs/NATIVE.md,
// "The stack frame"): back chain, return address, saved registers in their slots, r1 at
// the frame and the saved registers holding the original's values during the calls;
// temporaries whose address goes to a callee sit at the original's addresses in it.
#include "guest/guest.h"
#include "native.h"

enum {
    RETURN_SECOND_ARG_801861D4 = 0x801861D4,      // (unused, value) -> value
    WORDS_DIFFER_8018764C = 0x8018764C,           // (a, b) -> 1 if the words at a, b differ
    OBJECT_8018BAAC = 0x8018BAAC,                 // (q): not native; called per entry
    NOTHING_8018BFA0 = 0x8018BFA0,                // does nothing
    RETURN_SECOND_ARG_8018CAE4 = 0x8018CAE4,      // (unused, value) -> value
    READ_WORD8_8018CB18 = 0x8018CB18,             // (p) -> the word at p + 8
    COPY_TWO_WORDS_8018CCD4 = 0x8018CCD4,         // (dst, src): two words from src to dst
    COPY_WORD_THEN_STEP_8018D620 = 0x8018D620,    // (out, it, 0): out = it, it steps on
    READ_WORD_PLUS10_8018D890 = 0x8018D890,       // (it) -> the word at it, + 0x10
    COPY_WORD_RETURN_SELF_8018D8B4 = 0x8018D8B4,  // (dst, src) -> dst: the word copied
    NOTHING_RETURN_SELF_8018D8E4 = 0x8018D8E4,    // (p) -> p
    COPY_WORD_FWD_8018DF50 = 0x8018DF50,          // (out, tree) -> out: the end
    STORE_DEREF_FWD_8018DF7C = 0x8018DF7C,        // (out, tree) -> out: the first entry
    TREE_FIND_8018DFF8 = 0x8018DFF8,              // (out, tree, key*) -> out: the entry
    COPY_TWO_WORDS_8018E114 = 0x8018E114,         // (dst, src): two words from src to dst
    READ_WORD8_8018FA2C = 0x8018FA2C,             // (p) -> the word at p + 8
    READ_WORD_8018FA58 = 0x8018FA58,              // (p) -> the word at p
    COPY_WORD_VIA_HELPERS_8018FA60 = 0x8018FA60,  // (p, q) -> p: the word at q to p
    COPY_WORD_8018FD1C = 0x8018FD1C,              // (dst, src): the word at src to dst
    OBJECT1C_START_80190428 = 0x80190428,         // (p) -> p: starts a 0x1C-byte record
    SET_WORD_80236E68_80190480 = 0x80190480,      // (p): 80236E68 stored at p
    TREE_FIND_OR_END_80192CE4 = 0x80192CE4,       // (out, tree, key) -> out
    UNLOCK_MUTEX_80196B00 = 0x80196B00,           // (mutex): not native; OSUnlockMutex
    CALLEE_801D8628 = 0x801D8628,                // not native; a large function
    READ_WORD_8018A000 = 0x8018A000,              // (p) -> the word at p
    COPY_WORD_VIA_HELPERS_8018A090 = 0x8018A090,  // (p, q) -> p: the word at q to p
    RECORD_803B4508_801886D4 = 0x801886D4,        // () -> 803B4508, set up on first use
    SET_WORDS_08_TO_10_8019495C = 0x8019495C,     // (p, a, b, c): words p + 8..0x10
    PUSH_FRONT_805D9700_8019496C = 0x8019496C,    // (node): onto the list at 805D9700
    PUSH_FRONT_805D96FC_801949FC = 0x801949FC,    // (node): onto the list at 805D96FC
    COPY_RECORD_805D6D44_80194B50 = 0x80194B50,   // (unused, out) -> 805D6D44
    MUTEX_805D9694 = 0x805D9694,  // a word (.sbss, r13 - 0x58EC): the mutex 8018EE88 unlocks
    WORD_80236EDC = 0x80236EDC,   // an address in .data stored at +0 (a class table?)
};

// The original's stack frame (docs/NATIVE.md, "The stack frame"), as open_frame and
// close_frame in calls_r11k.c.
typedef struct {
    uint32_t sp;        // the caller's r1
    uint32_t frame;     // sp - size
    int first;          // first saved register (r14-r31), 32 when none
    uint32_t saved[18]; // their values on entry
} Frame;

// stwu r1, -size(r1); the return address at sp + 4; registers first..31 saved at
// frame + at, upwards; r1 = the frame.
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

// Calls callee in a 0x10-byte frame with no saved register (the back chain and the
// return address), the registers as they stand; r3 as the callee leaves it.
static void call_in_frame(uint32_t callee, uint32_t before, uint32_t after) {
    Frame f;
    g_charge(before);
    open_frame(&f, 0x10, 32, 0);
    g_call(callee);
    close_frame(&f);
    g_charge(after);
}

// Calls callee in a 0x10-byte frame with r31 saved at +0xC and = r3 as it came during
// the call (the original keeps its first argument there); r3 as the callee leaves it.
static void call_keeping_r3(uint32_t callee, uint32_t before, uint32_t after) {
    Frame f;
    g_charge(before);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, g_gpr(3));
    g_call(callee);
    close_frame(&f);
    g_charge(after);
}

// 8018BF7C (unused, b) -> b: Nothing_8018BFA0 is called with r3 = b (r4 still b), and
// r3 is returned as it comes back. Callers: 8018BF40 (in 8018BEF4), 8018C058 (in
// 8018BFFC). Time: 5 before the call, 5 after.
// Frame 0x10: back chain and return address.
void ReturnSecondArgVia8018BFA0_8018BF7C(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(NOTHING_8018BFA0);
    close_frame(&f);
    g_charge(5);
}

// Shared by 8018C75C and 8018DE74 (the same code with another copier): (place, src) ->
// r3. ReturnSecondArg_801861D4 (8, place) gives place back (an in-place "new" of 8
// bytes by the shape); when that is not null, copy (place, src) copies the two words.
// r3 is left as the callees leave it: place on both paths. Time: 10 before the first
// call, 2 after it, 3 before the second, 9 at the end.
// Frame 0x30 as the original's: r30 and r31 saved at +0x28 and +0x2C; r31 = the frame
// and r30 = src during the calls; before the second call the frame's own address is
// stored at +0x1C.
static void construct_copy_in_place(uint32_t copy) {
    uint32_t place = G_ARG(0), src = G_ARG(1);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x30, 30, 0x28);
    g_set_gpr(31, f.frame);
    g_set_gpr(30, src);
    g_set_gpr(4, place);
    g_set_gpr(3, 8);
    g_call(RETURN_SECOND_ARG_801861D4);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(3);
        g_write32(f.frame + 0x1C, f.frame);
        g_set_gpr(4, src);
        g_call(copy);
    }
    close_frame(&f);
    g_charge(9);
}

// 8018C75C (place, src) -> place: construct_copy_in_place with CopyTwoWords_8018CCD4.
// Caller: 8018C748 (in 8018C734).
void CopyTwoWordsInPlace_8018C75C(void) { construct_copy_in_place(COPY_TWO_WORDS_8018CCD4); }

// 8018DE74 (place, src) -> place: construct_copy_in_place with CopyTwoWords_8018E114.
// Caller: 8018DE60 (in 8018DE4C).
void CopyTwoWordsInPlace_8018DE74(void) { construct_copy_in_place(COPY_TWO_WORDS_8018E114); }

// 8018C7B8 (p) -> p + 0x10, through ReturnSecondArg_8018CAE4 (frame + 8, p + 0x10),
// whose first argument (the address of a slot in the original's 0x10-byte frame) it
// does not read. As AddressPlus10Via8018F9F4_8018FBD4. Callers: 8018C430 and 8018C538
// (in 8018C3E4), 8018C65C (in 8018C5D4), 8018C84C (in 8018C7E4), 8018C930 (in 8018C8F4).
// Time: 7 before the call, 5 after.
// Frame 0x10: back chain and return address.
void AddressPlus10Via8018CAE4_8018C7B8(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, f.frame + 8);
    g_set_gpr(4, p + 0x10);
    g_call(RETURN_SECOND_ARG_8018CAE4);
    close_frame(&f);
    g_charge(5);
}

// 8018CBF8 (p) -> 1 when ReadWord8_8018CB18 (p) differs from the word at p + 0x14 (read
// after the call), else 0: the sign bit of (x - w) | (w - x). Callers: 8018BA08 (in
// 8018B9E4), 8018F068 (in 8018F00C), 8018F2A8 (in 8018F17C). Time: 6 before the call,
// 11 after.
// Frame 0x10: r31 saved at +0xC and = p during the call.
void Word8DiffersFromWord14_8018CBF8(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(READ_WORD8_8018CB18);
    close_frame(&f);
    g_charge(11);
    uint32_t x = g_gpr(3), w = g_read32(p + 0x14);
    G_RETURN(((x - w) | (w - x)) >> 31);
}

// 8018CEB4 (tree, key) -> the word at entry + 0x14 for the entry of tree found for key,
// or 0. In the original's 0x20-byte frame (the caller's r1 - 0x20): key at +8, and
// iterator-like words at +0xC, +0x10 and +0x14. NothingReturnSelf_8018D8E4 (t14);
// TreeFindVia8018D914_8018DFF8 (t10, tree, &key) finds; CopyWordReturnSelf_8018D8B4
// (t14, t10) copies; CopyWordFwd_8018DF50 (t0C, tree) gives the end; when WordsDiffer_
// 8018764C (t14, t0C) is not 0 in its low byte, ReadWordPlus10_8018D890 (t14) gives the
// entry's address (+ 0x10) and the word 4 past it is the result. Each callee gets the
// registers the original sets and the others as the previous callee leaves them (r4 is
// still key for the first). r30 and r31 are saved at +0x18 and +0x1C; r30 = tree
// during the calls, r31 = 0 from the second call on (the caller's before). Callers:
// 8018CF84 (in 8018CF40), 8018F058 (in 8018F00C), 8018F290 (in 8018F17C).
// Time: 9, 5, 3, 3 and 3 before the five calls, 2 after the comparison; not found: 8;
// found: 2 before the read call, 1 after it, 8.
void TreeFindValueOrZero_8018CEB4(void) {
    uint32_t tree = G_ARG(0), key = G_ARG(1);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x20, 30, 0x18);
    uint32_t frame = f.frame;
    g_set_gpr(30, tree);
    g_write32(frame + 8, key);
    g_set_gpr(3, frame + 0x14);
    g_call(NOTHING_RETURN_SELF_8018D8E4);
    g_charge(5);
    g_set_gpr(31, 0);
    g_set_gpr(3, frame + 0x10);
    g_set_gpr(4, tree);
    g_set_gpr(5, frame + 8);
    g_call(TREE_FIND_8018DFF8);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call(COPY_WORD_RETURN_SELF_8018D8B4);
    g_charge(3);
    g_set_gpr(3, frame + 0xC);
    g_set_gpr(4, tree);
    g_call(COPY_WORD_FWD_8018DF50);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0xC);
    g_call(WORDS_DIFFER_8018764C);
    g_charge(2);
    uint32_t value = 0;
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(READ_WORD_PLUS10_8018D890);
        g_charge(1);
        value = g_read32(g_gpr(3) + 4);
    }
    close_frame(&f);
    g_charge(8);
    G_RETURN(value);
}

// 8018D010 (tree) -> 1: for every entry of tree in turn, 8018BAAC (not native) is
// called with the word at entry + 0x14. In the original's 0x20-byte frame (the
// caller's r1 - 0x20): iterator-like words at +8, +0xC, +0x10 and +0x14.
// NothingReturnSelf_8018D8E4 (t14); StoreDerefFwd_8018DF7C (t10, tree) gives the first
// entry; CopyWordReturnSelf_8018D8B4 (t14, t10). Then, while WordsDiffer_8018764C (t14,
// t08) is not 0 in its low byte, t08 being CopyWordFwd_8018DF50 (t08, tree), the end
// (fetched again before each test): ReadWordPlus10_8018D890 (t14) gives the entry's
// address (+ 0x10), 8018BAAC (the word 4 past it), and CopyWordThenStep_8018D620 (t0C,
// t14, 0) steps t14 on. r31 is saved at +0x1C and = tree during the calls. Caller: 8018F644 (in
// 8018F5E8). Time: 7, 3 and 3 before the first three calls, 1; per test 3 before each
// of its two calls and 2 after; per entry 2, 2 and 4 before its three calls; 7 at the
// end.
// 8018BAAC can switch threads (tools/g_call_check.py); such calls are run once.
void TreeForEachCall8018BAAC_8018D010(void) {
    uint32_t tree = G_ARG(0);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x20, 31, 0x1C);
    uint32_t frame = f.frame;
    g_set_gpr(31, tree);
    g_set_gpr(3, frame + 0x14);
    g_call(NOTHING_RETURN_SELF_8018D8E4);
    g_charge(3);
    g_set_gpr(4, tree);
    g_set_gpr(3, frame + 0x10);
    g_call(STORE_DEREF_FWD_8018DF7C);
    g_charge(3);
    g_set_gpr(3, frame + 0x14);
    g_set_gpr(4, frame + 0x10);
    g_call(COPY_WORD_RETURN_SELF_8018D8B4);
    g_charge(1);
    for (;;) {
        g_charge(3);
        g_set_gpr(4, tree);
        g_set_gpr(3, frame + 8);
        g_call(COPY_WORD_FWD_8018DF50);
        g_charge(3);
        g_set_gpr(3, frame + 0x14);
        g_set_gpr(4, frame + 8);
        g_call(WORDS_DIFFER_8018764C);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0)
            break;
        g_charge(2);
        g_set_gpr(3, frame + 0x14);
        g_call(READ_WORD_PLUS10_8018D890);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3) + 4));
        g_call(OBJECT_8018BAAC);
        g_charge(4);
        g_set_gpr(3, frame + 0xC);
        g_set_gpr(4, frame + 0x14);
        g_set_gpr(5, 0);
        g_call(COPY_WORD_THEN_STEP_8018D620);
    }
    close_frame(&f);
    g_charge(7);
    G_RETURN(1);
}

// 8018EE88 () -> r3 as 80196B00 leaves it: 80196B00 (not native; it calls OSUnlockMutex)
// with the word at 805D9694, so this unlocks the mutex kept there. Callers: 8018F0C0 (in
// 8018F00C), 8018F160 (in 8018F0DC), 8018F3BC (in 8018F17C), 8018F650 (in 8018F5E8).
// Time: 5 before the call, 5 after. Frame 0x10: back chain and return address.
// 80196B00 can switch threads (tools/g_call_check.py); such calls are run once.
void UnlockMutex805D9694_8018EE88(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, g_read32(MUTEX_805D9694));
    g_call(UNLOCK_MUTEX_80196B00);
    close_frame(&f);
    g_charge(5);
}

// 8018F97C (p) -> ReadWord8_8018FA2C (p): the word at p + 8, as it comes. Caller:
// 8018F8E0 (in 8018F8D0). Time: 4 before the call, 5 after.
// Frame 0x10: back chain and return address.
void ReadWord8Via8018FA2C_8018F97C(void) { call_in_frame(READ_WORD8_8018FA2C, 4, 5); }

// 8018F99C (p, q) -> CopyWordViaHelpers_8018FA60 (p, q) as it comes: p, the word at q
// copied to p. The original keeps p in r31 without using it. Caller: 8018F938 (in
// 8018F8F4). Time: 6 before the call, 6 after.
// Frame 0x10: r31 saved at +0xC and = p during the call.
void CopyWordVia8018FA60_8018F99C(void) {
    call_keeping_r3(COPY_WORD_VIA_HELPERS_8018FA60, 6, 6);
}

// 8018F9FC (p, q) -> p: CopyWord_8018FD1C (p, q) copies the word at q to p. Callers:
// 8018FB3C and 8018FBB0 (in 8018FB04). Time: 6 before the call, 7 after.
// Frame 0x10: r31 saved at +0xC and = p during the call.
void CopyWordReturnP_8018F9FC(void) {
    uint32_t p = G_ARG(0);
    call_keeping_r3(COPY_WORD_8018FD1C, 6, 7);
    G_RETURN(p);
}

// 8018FA34 (p) -> ReadWord_8018FA58 (p) + 0x10: the word at p, plus 0x10. Caller:
// 8018F960 (in 8018F8F4). Time: 4 before the call, 6 after.
// Frame 0x10: back chain and return address.
void ReadWordPlus10_8018FA34(void) {
    call_in_frame(READ_WORD_8018FA58, 4, 6);
    G_RETURN(g_gpr(3) + 0x10);
}

// 8018FD54 () -> r3 as 801D8628 (not native) leaves it; every register is passed as it
// stands. What 801D8628 does is not known (it reads the time when a flag at 805D9958 is
// set, then walks a table at 803B6690). Caller: 8018F64C (in 8018F5E8). Time: 4 before
// the call, 5 after. Frame 0x10: back chain and return address.
// 801D8628 can switch threads (tools/g_call_check.py); such calls are run once.
void Forward801D8628_8018FD54(void) { call_in_frame(CALLEE_801D8628, 4, 5); }

// 801906D0 (p) -> p: the seven words p + 0 to p + 0x18 = 0, in rising order, then
// Object1C_Start_80190428 (p + 0x4C). Callers: 80185688 (in 8018565C), 80191E80 and
// 80191EA0 (in 80191E50). Time: 15 before the call, 7 after.
// The frame is made as the original has it, for the callee's sake: the game later
// copies a byte of the word 80190428 saves in its frame (its caller's r31; see
// word_wrappers_r8g.c), so 80190428 is called with r1 lowered by this function's
// 0x10-byte frame and with r31 = p, as in the original, and the caller's r31 is written
// where the original saves it (frame + 0xC), with the back chain and the return
// address. r1 and r31 are put back after the call.
void ClearSevenWordsStart4C_801906D0(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(15);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    for (uint32_t offset = 0; offset <= 0x18; offset += 4)
        g_write32(p + offset, 0);
    g_set_gpr(3, p + 0x4C);
    g_call(OBJECT1C_START_80190428);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// 80191F04 (p) -> p: SetWord80236E68_80190480 (p), then 80236EDC is stored at p over it
// (a base and then a derived class table, by the shape; a guess). Caller: 80191EDC (in
// 80191EC8). Time: 6 before the call, 10 after.
// Frame 0x10: r31 saved at +0xC and = p during the call.
void SetWord80236EDCAfterBase_80191F04(void) {
    uint32_t p = G_ARG(0);
    call_keeping_r3(SET_WORD_80236E68_80190480, 6, 10);
    g_write32(p, WORD_80236EDC);
    G_RETURN(p);
}

// 8019269C (out, tree, key) -> TreeFindOrEnd_80192CE4 (out, tree, key) as it comes; r4
// and r5 are passed as they stand (the callee reads them). The original keeps r3 in r31
// without using it. Callers: 801924F8 (in 80192444), 801936C0, 801937A4 and 80193890
// (in 801935C4). Time: 6 before the call, 6 after.
// Frame 0x10: r31 saved at +0xC and = out during the call.
void TreeFindOrEndVia80192CE4_8019269C(void) {
    call_keeping_r3(TREE_FIND_OR_END_80192CE4, 6, 6);
}

// 80193A00 (p) -> ReadWord_8018A000 (p) + 0x10: the word at p, plus 0x10. Callers:
// 8019347C (in 80193434), 80193590 (in 80193508), 80193640 and 80193670 (in 801935C4).
// Time: 4 before the call, 6 after.
// Frame 0x10: back chain and return address.
void ReadWordPlus10_80193A00(void) {
    call_in_frame(READ_WORD_8018A000, 4, 6);
    G_RETURN(g_gpr(3) + 0x10);
}

// 80194260 (p, q) -> CopyWordViaHelpers_8018A090 (p, q) as it comes: p, the word at q
// copied to p. The original keeps p in r31 without using it. Callers: 801934A4 (in
// 80193434), 80193624 and 80193754 (in 801935C4). Time: 6 before the call, 6 after.
// Frame 0x10: r31 saved at +0xC and = p during the call.
void CopyWordVia8018A090_80194260(void) {
    call_keeping_r3(COPY_WORD_VIA_HELPERS_8018A090, 6, 6);
}

// 801947A0 (out) -> CopyRecord805D6D44_80194B50 (r, out) as it comes (805D6D44), r being
// 801886D4 () (not native: 803B4508, a record set up and registered for destruction on
// its first use). The record at 805D6D44 is copied to out. Callers: 8003D838 (in
// 8003D7E0), 8004CD70 (in 8004CD50), 80190A68 (in 80190834). Time: 6 before the first
// call, 2 before the second, 6 after. Frame 0x10: r31 saved at +0xC and = out during
// the calls.
// 801886D4 can switch threads (tools/g_call_check.py); such calls are run once.
void CopyRecord805D6D44Via801886D4_801947A0(void) {
    uint32_t out = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, out);
    g_call(RECORD_803B4508_801886D4);
    g_charge(2);
    g_set_gpr(4, out);
    g_call(COPY_RECORD_805D6D44_80194B50);
    close_frame(&f);
    g_charge(6);
}

// 80194920 (p, a, b, c) -> p: the words at p and p + 4 = 0, then
// SetWords08To10_8019495C (p, a, b, c) stores a, b and c at p + 8 to p + 0x10. Callers:
// 801948E8 (in 80194864), 80196C2C (in 80196B90). Time: 9 before the call, 7 after.
// Frame 0x10: r31 saved at +0xC and = p during the call.
void SetFiveWords_80194920(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_write32(p, 0);
    g_write32(p + 4, 0);
    g_call(SET_WORDS_08_TO_10_8019495C);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// 80194994 (p, n) -> p. When p is not null: every node of the list at p + 0x14 (linked
// through +0) is taken off its front (the word at p + 0x14 = the node's next) and given
// to PushFront805D9700_8019496C (node), until the word at p + 0x14 is null; then, when
// the low halfword of n is above 0 (signed), PushFront805D96FC_801949FC (p). Each
// callee gets r3 and the other registers as they stand (r4 is n for the first call).
// Callers: 801948B4 (in 80194864), 80196F4C (in 80196F08). Time: 8; for a null p 8
// more; else 1, 3 per test of the list head and 3 per node before its call, 2, then 2
// before the last call when n is above 0, 8.
// Frame 0x10: r30 and r31 saved at +8 and +0xC, on both paths; r30 = p and r31 = n
// during the calls.
void EmptyListThenRelease_80194994(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, n);
    g_set_gpr(30, p);
    if (p != 0) {
        g_charge(1);
        for (;;) {
            g_charge(3);
            uint32_t node = g_read32(p + 0x14);
            if (node == 0)
                break;
            g_charge(3);
            g_write32(p + 0x14, g_read32(node));
            g_set_gpr(3, node);
            g_call(PUSH_FRONT_805D9700_8019496C);
        }
        g_charge(2);
        if ((int16_t)n > 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(PUSH_FRONT_805D96FC_801949FC);
        }
    }
    close_frame(&f);
    g_charge(8);
    G_RETURN(p);
}
