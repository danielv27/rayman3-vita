// Functions of 8009F164-800FF7E4 that call another game function: a timer started from
// the time base, wrappers of one call, a set-up that calls two empty functions, a chain
// of checks giving 1 or 4, and a halfword flag set or cleared in up to three places.
// What the records and globals are is not known unless a comment says so. Callers named
// are all the direct callers (tools/blocks.py --callers); "none direct" means the
// function is reached through a pointer.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each function builds the original's
// stack frame (since round 12): the back chain, the return address at the caller's
// sp + 4, the registers the original saves in their slots, r1 at the frame and the
// saved registers holding what the original has in them during each call, all put back
// before the return (open_frame/close_frame). Each callee gets the argument registers
// the original sets and the others as they stand. r3 is left as the original leaves it
// (INT), mostly the last callee's result.
#include "guest/guest.h"
#include "native.h"

enum {
    TIME_BASE_LOW_800C5990 = 0x800C5990,        // () -> the time base's lower word (mftb)
    START_TIMER_8009F164 = 0x8009F164,          // (timer) below
    COUNT_UP_805D84E0_800306E8 = 0x800306E8,    // () -> a byte (CountUp805D84E0ClearFirst)
    NOTHING_8009F264 = 0x8009F264,              // returns at once
    NOTHING_8009F260 = 0x8009F260,              // returns at once
    SET_WORD_805D74D0_8009F458 = 0x8009F458,    // (v): the word at 805D74D0 = v
    CALLEE_800A103C = 0x800A103C,               // not known
    GET_WORD_805D76A0_CLAMPED_800E556C = 0x800E556C,
    KEY_TABLE_802788C0_FIND_800DD124 = 0x800DD124,
    CALLEE_800E69BC = 0x800E69BC,               // (found, p) not known
    TABLE_CELL_WORD_801337F8 = 0x801337F8,      // (column, p) -> a word
    RECORD68_ROW_WORD_801336B4 = 0x801336B4,    // (column, p) -> a word
    CHAIN_WORD8_EQUALS_8005856C = 0x8005856C,   // (p, w) -> 0 or not
    CHAIN_BYTE90_WORD4_IS88_80058C64 = 0x80058C64,  // (p) -> 0 or not
    CALLEE_80048C84 = 0x80048C84,               // (.., a, b, c, mode, set, mask) not known

    BYTE_805D74D8 = 0x805D74D8,
};

// The original's stack frame: stwu r1, -size (the back chain at sp - size), the return
// address at sp + 4, and rFIRST..r31 stored from frame + at up (first 32: none saved).
typedef struct {
    uint32_t sp, frame, at;
    int first;
} Frame;

static void open_frame(Frame *f, uint32_t size, int first, uint32_t at) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->at = at;
    f->first = first;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int r = first; r < 32; r++)
        g_write32(f->frame + at + 4 * (uint32_t)(r - first), g_gpr(r));
    g_set_gpr(1, f->frame);
}

// The epilogue: the saved registers loaded back from their slots, r1 put back.
static void close_frame(const Frame *f) {
    for (int r = f->first; r < 32; r++)
        g_set_gpr(r, g_read32(f->frame + f->at + 4 * (uint32_t)(r - f->first)));
    g_set_gpr(1, f->sp);
}

// 8009F164 (timer) -> t: t = the time base's lower word (800C5990, mftb; it gets r3 =
// timer, as it stands); the word at timer = t and the word at timer + 4 = 0, in that
// order. That this starts a timer is a guess from the time base and the zero. r3 is
// left at t. Callers: 8009F1CC (in 8009F1BC), 8009F23C (in 8009F22C). Time: 6 before
// the call, 9 after. Frame: 0x10 bytes, r31 saved at +0xC and holding timer during the
// call.
void StartTimer_8009F164(void) {
    uint32_t timer = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, timer);
    g_call(TIME_BASE_LOW_800C5990);
    g_charge(9);
    g_write32(timer, g_gpr(3));
    g_write32(timer + 4, 0);
    close_frame(&f);
}

// 8009F1BC (x, timer) -> StartTimer_8009F164 (timer) as it comes (r3 = r4; r4 stays
// timer). Callers: 8009EAD8 (in 8009E9D0), 8009ED54 (in 8009EC24). Time: 5 before the
// call, 5 after. Frame: 0x10 bytes, no saved register.
void StartTimerOfArg2_8009F1BC(void) {
    Frame f;
    g_charge(5);
    open_frame(&f, 0x10, 32, 0);
    g_set_gpr(3, G_ARG(1));
    g_call(START_TIMER_8009F164);
    close_frame(&f);
    g_charge(5);
}

// 8009F468 (): when the byte at 805D74D8 is 0xFF (unset, a guess), it is set to the low
// byte of CountUp805D84E0ClearFirst_800306E8 (); then the two empty functions 8009F264
// and 8009F260 are called. r3 is left as they leave it: as it came, or the count's
// result after a set. Caller: 8003C124 (in 8003C0D0). Time: 6; 1 before the count and
// 1 after; 1 before each empty call; 5. Frame: 0x10 bytes, no saved register.
void InitByte805D74D8_8009F468(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 32, 0);
    if (g_read8(BYTE_805D74D8) == 0xFF) {
        g_charge(1);
        g_call(COUNT_UP_805D84E0_800306E8);
        g_charge(1);
        g_write8(BYTE_805D74D8, (uint8_t)g_gpr(3));
    }
    g_charge(1);
    g_call(NOTHING_8009F264);
    g_charge(1);
    g_call(NOTHING_8009F260);
    close_frame(&f);
    g_charge(5);
}

// 8009F4A0 (v) -> SetWord805D74D0_8009F458 (v) as it comes. Callers: 800535FC (in
// 800535A4), 8006022C (in 800601B0). Time: 4 before the call, 5 after. Frame: 0x10
// bytes, no saved register.
void CallSetWord805D74D0_8009F4A0(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(SET_WORD_805D74D0_8009F458);
    close_frame(&f);
    g_charge(5);
}

// 800A0590 (..) -> 800A103C (..) as it comes, the argument registers as they stand.
// Caller: 80064B64 (in 80064B48). Time: 4 before the call, 5 after. Frame: 0x10 bytes,
// no saved register.
void Call800A103C_800A0590(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(CALLEE_800A103C);
    close_frame(&f);
    g_charge(5);
}

// 800E5528 (p): n = GetWord805D76A0_Clamped_800E556C (1) (r4 as it came); when n is
// not 0, k = KeyTable802788C0_Find_800DD124 (n) (r4 as the first callee left it) and
// then 800E69BC (k, p). r3 is left at n (0) or as 800E69BC leaves it. Caller: 800C8FBC
// (in 800C8EC0). Time: 7 before the first call, 2 after it; 1 before the second; 2
// before the third; 6. Frame: 0x10 bytes, r31 saved at +0xC and holding p during the
// calls. 800E69BC can switch threads (tools/g_call_check.py): the frame is the
// original's and each block is charged before its call.
void FindAndApply_800E5528(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_set_gpr(3, 1);
    g_call(GET_WORD_805D76A0_CLAMPED_800E556C);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(1);
        g_call(KEY_TABLE_802788C0_FIND_800DD124);
        g_charge(2);
        g_set_gpr(4, p);
        g_call(CALLEE_800E69BC);
    }
    close_frame(&f);
    g_charge(6);
}

// 800EE944 (p) -> 1 or 4: a = TableCellWord_801337F8 (1, p); when Record68_RowWord_
// 801336B4 (0, p) is 0, 4; else when ChainWord8Equals_8005856C (p, a) is 0, 4; else
// 1 when ChainByte90AndWord4Is88_80058C64 (p) is 0 (r4 as the previous callee left
// it), 4 when not. What 1 and 4 mean is not known (perhaps a state to go to). Callers:
// none direct. Time: 9 before the first call; 4 before the second; 2, then 2 + 7 for a
// 0; 3 before the third; 2, then 2 + 7 for a 0; 2 before the fourth; 3, and 1 for not
// 0; 7. Frame: 0x10 bytes, r31 at +0xC and r30 at +8; r30 holds p during the calls,
// r31 holds a from the second call on.
void CheckChain_800EE944(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(30, p);
    g_set_gpr(3, 1);
    g_set_gpr(4, p);
    g_call(TABLE_CELL_WORD_801337F8);
    g_charge(4);
    uint32_t a = g_gpr(3);
    g_set_gpr(31, a);
    g_set_gpr(4, p);
    g_set_gpr(3, 0);
    g_call(RECORD68_ROW_WORD_801336B4);
    g_charge(2);
    if ((int32_t)g_gpr(3) == 0) {
        g_charge(2 + 7);
        G_RETURN(4);
        close_frame(&f);
        return;
    }
    g_charge(3);
    g_set_gpr(3, p);
    g_set_gpr(4, a);
    g_call(CHAIN_WORD8_EQUALS_8005856C);
    g_charge(2);
    if ((int32_t)g_gpr(3) == 0) {
        g_charge(2 + 7);
        G_RETURN(4);
        close_frame(&f);
        return;
    }
    g_charge(2);
    g_set_gpr(3, p);
    g_call(CHAIN_BYTE90_WORD4_IS88_80058C64);
    g_charge(3);
    uint32_t result = 1;
    if ((int32_t)g_gpr(3) != 0) {
        g_charge(1);
        result = 4;
    }
    g_charge(7);
    G_RETURN(result);
    close_frame(&f);
}

// 800FF714 (r3, a, b, c, mode, set, mask): mode 1 (compared as a word): 80048C84 is
// called with every register as it came, then the halfword at c is or-ed with mask
// (set not 0) or and-ed with ~mask (set 0). Any other mode: the halfwords at a, b and
// c, in that order, each read and written back, are or-ed with mask (set not 0) or
// and-ed with ~(mask & 0xFFFF) (set 0). r3 is left as the original leaves it: 80048C84's
// result for mode 1, as it came for an or, and the halfword at a as read (before the
// change) for an and. (r6 holds ~(mask & 0xFFFF) after an and; scratch, not set here.)
// What the halfwords are (flags of three records, perhaps) is not known. Callers: 50,
// all in 800F6F50-800FE618 (tools/blocks.py --callers). Time: 11; mode 1: 1 before the
// call, then 2 and 4, and 8; other modes: 2, then 10 for an or or 11 for an and, and 8.
// Frame: 0x20 bytes, r29-r31 at +0x14, +0x18, +0x1C holding set, mask and c (on every
// path: the prologue runs on the paths without the call too).
void SetOrClearHalfFlags_800FF714(void) {
    uint32_t a = G_ARG(1), b = G_ARG(2), c = G_ARG(3), mode = G_ARG(4);
    uint32_t set = G_ARG(5), mask = G_ARG(6);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, c);
    g_set_gpr(30, mask);
    g_set_gpr(29, set);
    if (mode == 1) {
        g_charge(1);
        g_call(CALLEE_80048C84);
        g_charge(2);
        if (set != 0) {
            g_charge(4);
            g_write16(c, (uint16_t)(g_read16(c) | mask));
        } else {
            g_charge(4);
            g_write16(c, (uint16_t)(g_read16(c) & ~mask));
        }
    } else {
        g_charge(2);
        if (set != 0) {
            g_charge(10);
            g_write16(a, (uint16_t)(g_read16(a) | mask));
            g_write16(b, (uint16_t)(g_read16(b) | mask));
            g_write16(c, (uint16_t)(g_read16(c) | mask));
        } else {
            g_charge(11);
            uint32_t keep = ~(mask & 0xFFFF);
            uint32_t at_a = g_read16(a);
            g_write16(a, (uint16_t)(at_a & keep));
            g_write16(b, (uint16_t)(g_read16(b) & keep));
            g_write16(c, (uint16_t)(g_read16(c) & keep));
            G_RETURN(at_a);
        }
    }
    close_frame(&f);
    g_charge(8);
}
