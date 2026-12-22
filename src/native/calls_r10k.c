// Round 10 batch k: functions of 80195C48-801A1CBC that call other game functions.
// Five are one-call wrappers around functions not native yet (a byte copy that allows
// overlap, three of the OS's mutex functions, 8006D374); the others call native ones (ReadWordVia80195F94_80195C88, StoreWordReturnP_80195CA8,
// SetWords0And4_80196EAC, CopyPair_80199064, SetWords0To8_801A1BB8). What the records
// are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; the `mtlr` counts 2. Every function here
// has one path. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers). Each function builds the original's stack frame
// (docs/NATIVE.md, "The stack frame"): back chain, return address, saved registers in
// their slots and holding the original's values during the calls, r1 at the frame;
// temporaries whose address goes to a callee (801967E0, 80199250) are written where the
// original has them. Each callee gets the argument registers as the original leaves them.
//
// The three mutex wrappers (80196AB4, 80196AD4, 80196B00) call OS code that can wait
// for (lock) or wake (unlock) another thread (docs/NATIVE.md, "A callee that makes the
// thread sleep, or switches to another").
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    MEMMOVE_800031EC = 0x800031EC,              // (dst, src, n) -> dst: a byte copy that
                                                // goes backwards when src < dst
    CALL_8006D374 = 0x8006D374,                 // (p): reads and may clear the word at p
    LOCK_MUTEX_800C2D18 = 0x800C2D18,           // OSLockMutex (mutex)
    UNLOCK_MUTEX_800C2DF4 = 0x800C2DF4,         // OSUnlockMutex (mutex)
    TRY_LOCK_MUTEX_800C2F2C = 0x800C2F2C,       // (mutex) -> 1 when taken, else 0
    READ_WORD_VIA_80195C88 = 0x80195C88,        // (p) -> the word at p (native)
    STORE_WORD_RETURN_P_80195CA8 = 0x80195CA8,  // (p, value) -> p, value at p (native)
    SET_WORDS_0_AND_4_80196EAC = 0x80196EAC,    // (p, a, b): a and b at p, p + 4 (native)
    COPY_PAIR_80199064 = 0x80199064,            // (dst, src): two words (native)
    SET_WORDS_0_TO_8_801A1BB8 = 0x801A1BB8,     // (p, a, b): 802375E0, a, b (native)
    SINGLE_805D7CE0 = 0x805D7CE0,               // .sdata (r13 - 0x72A0): a single
    PAIR_805D9730 = 0x805D9730,                 // .sbss (r13 - 0x5850): two words
    RECORD_803B58C8 = 0x803B58C8,               // four words
    TABLE_802372B8 = 0x802372B8,                // addresses in .data (tables of the
    TABLE_80237438 = 0x80237438,                // records' functions, by the look of
    TABLE_80237690 = 0x80237690,                // it, not checked)
};

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double load_single(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    if (((bits >> 23) & 0xFF) != 0xFF) {
        float f;
        memcpy(&f, &bits, sizeof f);
        return (double)f;
    }
    uint64_t wide = ((uint64_t)(bits & 0x80000000u) << 32) | 0x7FF0000000000000ull |
                    ((uint64_t)(bits & 0x007FFFFFu) << 29);
    double d;
    memcpy(&d, &wide, sizeof d);
    return d;
}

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

// Calls callee with the registers as they came, in the original's 0x10-byte frame (the
// back chain and the return address, no saved register); r3 as the callee leaves it.
static void wrap(uint32_t callee, uint32_t before, uint32_t after) {
    Frame f;
    g_charge(before);
    open_frame(&f, 0x10, 32, 0);
    g_call(callee);
    close_frame(&f);
    g_charge(after);
}

// 80195C48 (p, q) -> p: StoreWordReturnP_80195CA8 (p, the word at w), where w is
// ReadWordVia80195F94_80195C88 (q), the word at q: so the word at p = the word at the
// address held at q. r3 is left as the second callee leaves it (p). The first callee gets
// r3 = q and r4 = q as it came. Callers: 80195968 (in 80195954), 80195B40 (in
// 80195A50), 80195FE8 (in 80195FC0), 80196058, 80196144 (in 80196014), 80196454 (in
// 80196420). Time: 7, 4 between the calls, 6 after.
// The original's frame is built as it is (0x10 bytes: the back chain, r31 saved at
// sp - 4, the return address at sp + 4, r31 = p during the calls), so that the callees'
// frames, and what they leave in the stack below, are where and what the original's
// are: a whole run with this function native changed by 6,682 instructions by frame
// 8000 without it (tools/native_run_diff.py), game code later reading a word the
// callees had left there.
void StoreWordBehindViaHelpers_80195C48(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(7);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    g_set_gpr(3, q);
    g_call(READ_WORD_VIA_80195C88);
    g_charge(4);
    uint32_t w = g_gpr(3);
    g_set_gpr(3, p);
    g_set_gpr(4, g_read32(w));
    g_call(STORE_WORD_RETURN_P_80195CA8);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 801967E0 (value) -> 8006D374 (&copy): value is stored in a temporary of this
// function's stack frame (frame + 8, as the original has it) and the callee gets its
// address, with r1 at the frame. r3 is left as the callee leaves it. 336 direct
// callers in 801861A8-801D4A44 (tools/blocks.py --callers). Time: 6 before the call, 5
// after. Frame 0x10: back chain, return address, the temporary at +8.
// 8006D374 can switch threads (tools/g_call_check.py); such calls are run once.
void Call8006D374OnLocalCopy_801967E0(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    uint32_t temp = f.frame + 8;
    g_write32(temp, G_ARG(0));
    g_set_gpr(3, temp);
    g_call(CALL_8006D374);
    close_frame(&f);
    g_charge(5);
}

// 8019699C (dst, src, n) -> dst: 800031EC (dst, src, n) as it comes, a copy of n bytes
// that allows the two to overlap (memmove, by what it does). 87 direct callers in
// 80192114-801DC4D4. Time: 4 before the call, 5 after.
void MemmoveVia800031EC_8019699C(void) { wrap(MEMMOVE_800031EC, 4, 5); }

// 80196AB4 (mutex): OSLockMutex (mutex); r3 as it leaves it. Callers: 8018EE68 (in
// 8018EE14), 801DB730 (in 801DB704), 801DC344 (in 801DC32C). Time: 4 before the call,
// 5 after. Frame 0x10 (wrap).
// 800C2D18 can switch threads (tools/g_call_check.py); such calls are run once.
void LockMutexVia800C2D18_80196AB4(void) { wrap(LOCK_MUTEX_800C2D18, 4, 5); }

// 80196AD4 (mutex) -> 1 when 800C2F2C (mutex) gives 1, else 0. 800C2F2C takes the mutex
// when it is free or already the current thread's and gives 1, and gives 0 otherwise
// (OSTryLockMutex, by what it does). Caller: 8018EE50 (in 8018EE14). Time: 4 before the
// call, 8 after.
// Frame 0x10: back chain and return address.
void TryLockMutexIsOne_80196AD4(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(TRY_LOCK_MUTEX_800C2F2C);
    close_frame(&f);
    g_charge(8);
    G_RETURN(g_gpr(3) == 1);
}

// 80196B00 (mutex): OSUnlockMutex (mutex); r3 as it leaves it. Callers: 8018EE98 (in
// 8018EE88), 801DB6D4 (in 801DB69C), 801DC318 (in 801DC300). Time: 4 before the call,
// 5 after. Frame 0x10 (wrap).
// 800C2DF4 can switch threads (tools/g_call_check.py); such calls are run once.
void UnlockMutexVia800C2DF4_80196B00(void) { wrap(UNLOCK_MUTEX_800C2DF4, 4, 5); }

// 80196B48 (p, a, b) -> p: the words at p + 0xC, p + 0x10 and p + 0x14 = 0, the single
// at p + 8 = the single at 805D7CE0 (its bits), then SetWords0And4_80196EAC (p, a, b):
// the words at p and p + 4 = a and b. Float registers: f0 = the single at 805D7CE0 as
// loaded (both halves; the callee has no float instruction), nothing else changed.
// Callers: 801948A8 (in 80194864), 80196BE8 (in 80196B90). Time: 12 before the call, 7
// after. Frame 0x10: r31 saved at +0xC and = p during the call.
void InitRecordWithSingleAndPair_80196B48(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(12);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_write32(p + 0xC, 0);
    g_write32(p + 0x10, 0);
    g_write32(p + 0x14, 0);
    uint32_t bits = g_read32(SINGLE_805D7CE0);
    g_set_fpr_single(0, load_single(SINGLE_805D7CE0));
    g_write32(p + 8, bits);
    g_call(SET_WORDS_0_AND_4_80196EAC);
    close_frame(&f);
    g_charge(7);
    G_RETURN(p);
}

// 80199250 () -> 803B58C8: sets the four words at 803B58C8 through a copy in its stack
// frame (r1 - 0x20 as the original has it): a word at frame + 8 = 0; CopyPair_80199064
// (frame + 0xC, 805D9730) copies the two words at 805D9730 there; the word at frame +
// 0x14 = 0; the word at 803B58C8 = the word at frame + 8; CopyPair_80199064 (803B58CC,
// frame + 0xC); the word at 803B58D4 = the word at frame + 0x14. Each frame word is read
// back where the original reads it. r1 is at the frame for both calls; the second gets
// r5 = 803B58C8 as the original leaves it. r3 is left holding 803B58C8. A static
// record's start-up copy of the pair at 805D9730, by the look of it. No direct caller
// (reached through a pointer; seen once, in frame 4). Time: 10 before the first call, 9
// before the second, 10 after. Frame 0x20: back chain, return address, r31 saved at
// +0x1C and = frame + 0xC during the calls, the temporaries at +8 to +0x14.
void InitRecord803B58C8_80199250(void) {
    Frame f;
    g_charge(10);
    open_frame(&f, 0x20, 31, 0x1C);
    uint32_t frame = f.frame;
    g_set_gpr(31, frame + 0xC);
    g_write32(frame + 8, 0);
    g_set_gpr(4, PAIR_805D9730);
    g_set_gpr(3, frame + 0xC);
    g_call(COPY_PAIR_80199064);
    g_charge(9);
    uint32_t first = g_read32(frame + 8);
    g_write32(frame + 0x14, 0);
    g_write32(RECORD_803B58C8, first);
    g_set_gpr(5, RECORD_803B58C8);
    g_set_gpr(4, frame + 0xC);
    g_set_gpr(3, RECORD_803B58C8 + 4);
    g_call(COPY_PAIR_80199064);
    g_charge(10);
    g_write32(RECORD_803B58C8 + 0xC, g_read32(frame + 0x14));
    close_frame(&f);
    G_RETURN(RECORD_803B58C8);
}

// (p, q) -> p, r5 passed through: SetWords0To8_801A1BB8 (p, 0, r5), then the word at p
// = 802372B8, the word at p + 0xC = q, the word at p = table, in that order. A
// constructor setting a base's table of functions and then its own, by the look of it.
// Frame 0x10: r30 and r31 saved at +8 and +0xC; r31 = q and r30 = p during the call.
static void init_record_table(uint32_t table) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(31, q);
    g_set_gpr(30, p);
    g_set_gpr(4, 0);
    g_call(SET_WORDS_0_TO_8_801A1BB8);
    close_frame(&f);
    g_charge(15);
    g_write32(p, TABLE_802372B8);
    g_write32(p + 0xC, q);
    g_write32(p, table);
    G_RETURN(p);
}

// 8019F3A4 (p, q, b) -> p: init_record_table with 80237438. Caller: 8019F370 (in
// 8019F348). Time: 9 before the call, 15 after.
void InitRecordTable80237438_8019F3A4(void) { init_record_table(TABLE_80237438); }

// 801A1CBC (p, q, b) -> p: init_record_table with 80237690. Caller: 801A1C88 (in
// 801A1C60). Time: 9 before the call, 15 after.
void InitRecordTable80237690_801A1CBC(void) { init_record_table(TABLE_80237690); }
