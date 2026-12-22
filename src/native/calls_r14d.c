// Round 14 batch d: functions of 8004D208-8005F258 that call other game functions, some
// of which can make the thread sleep or give way to another (tools/g_call_check.py
// `switch`), or call through a pointer (`pointer`).
//
// Many start with one or two checks of the same shape: when a pointer argument (or a
// word behind it) is not what it should be, 80030788 (0) and then 800308B8 (0x30, the
// byte at 805D7058, 0, code, -1, 0xFF, 0xFF, 0) are called, with code 0xD, 0xE or 0xF,
// and the function then goes on as if nothing had happened. By the shape an error
// report (an assertion that does not stop); a guess, the callees are not read here.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr`/`mtctr` count 2, `mulli` 3. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers); "no direct
// caller" means it is reached through a pointer.
//
// Stack frames: every function here builds its original's frame on every path: the back
// chain at sp - size, the return address g_lr() at sp + 4, each register the original
// saves written to its slot, r1 at the frame during the calls, the callee-saved
// registers holding during each call what the original has in them, temporaries whose
// address goes to a callee where the original writes them; at the end the saved
// registers are loaded back from their slots, as the original does, and r1 is put back.
// Each callee gets the argument registers as the original leaves them; registers the
// original does not set before a call are left as the previous callee left them.
// Functions whose r3 is whatever the last callee (or the argument) leaves are declared
// INT and leave it so.
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ERROR_BEGIN_80030788 = 0x80030788,  // (0): first half of the error report
    ERROR_REPORT_800308B8 = 0x800308B8, // (0x30, byte, 0, code, -1, 0xFF, 0xFF, 0)
    ERROR_BYTE_805D7058 = 0x805D7058,   // the byte passed as the report's second argument

    POP_STATE_80032D50 = 0x80032D50,    // PopState_80032D50 (native)
    GET_WORD_803E8210_8003CE2C = 0x8003CE2C,  // GetWord803E8210 () (native)
    GET_FIELD04_8003CE24 = 0x8003CE24,  // GetField04 (p) -> the word at p + 4 (native)
    CALL_8004D39C = 0x8004D39C,
    CALL_8004D3BC = 0x8004D3BC,
    CALL_8004DB0C = 0x8004DB0C,
    MOVE_NODE_8004DEE4 = 0x8004DEE4,    // MoveNodeInList_8004DEE4 (native)
    UNLINK_RELEASE_8004E02C = 0x8004E02C,  // UnlinkThenRelease_8004E02C (native)
    CALL_8004EC5C = 0x8004EC5C,
    CALL_8004EC90 = 0x8004EC90,
    FIELD0C_OR_ZERO_8004ED44 = 0x8004ED44,  // GetField0COrZero (p) (native)
    CALL_8004C314 = 0x8004C314,
    CALL_8004C528 = 0x8004C528,
    SET_WORD_803F3A18_80053594 = 0x80053594,  // SetWord803F3A18_80053594 (native)
    CALL_800535A4 = 0x800535A4,
    CALL_80053614 = 0x80053614,
    CALL_800536D4 = 0x800536D4,
    CALL_80053734 = 0x80053734,
    SET_FROM_WORD_8005F1B0 = 0x8005F1B0,  // SetFromWordOrZero_8005F1B0 (native)
    STORE_WORD0_80091AF8 = 0x80091AF8,  // StoreWord0_80091AF8 (p, v) (native)
    CALL_80091B38 = 0x80091B38,
    CALL_80091BFC = 0x80091BFC,
    CALL_80096930 = 0x80096930,

    BLOCK_803F2EA8 = 0x803F2EA8,        // a block of state words; +0xB70 to +0xB90 here
    WORD_805D8598 = 0x805D8598,

    BSEARCH_80013E00 = 0x80013E00,      // (key, base, count, size, compare) by its arguments
    CALL_80032C30 = 0x80032C30,
    CALL_8003AFA4 = 0x8003AFA4,
    GET_FIELD5C_80041FB0 = 0x80041FB0,  // GetField5C (p) (native)
    GET_BYTE89_80041FD8 = 0x80041FD8,   // GetByte89_80041FD8 (p) (native)
    RESCALE_BY_F0_800471A0 = 0x800471A0,  // RescaleByByteF0_800471A0 (r, b) (native)
    CALL_80047410 = 0x80047410,
    WORD_TABLE_CONTAINS_8004DB58 = 0x8004DB58,
    GET_FLAGS_8004ED7C = 0x8004ED7C,    // (owner) -> flags, by the use here
    SET_FLAGS_8004ED8C = 0x8004ED8C,    // (owner, flags), by the use here
    CALL_80053A48 = 0x80053A48,
    CALL_800538BC = 0x800538BC,
    CALL_80053EFC = 0x80053EFC,
    CALL_80055D88 = 0x80055D88,
    CALL_80057B28 = 0x80057B28,
    ENTRY_RECORD_BYTE7_8005A838 = 0x8005A838,  // CurrentEntryRecordByte7_8005A838 (native)
    ACT_ON_ENTRY_8005A474 = 0x8005A474, // ActOnEntryKind_8005A474 (in this batch)
    ENTRY_KIND_8005A7CC = 0x8005A7CC,
    ENTRY_VALUE_8005A7F0 = 0x8005A7F0,
    ENTRY_SELECT_8005A85C = 0x8005A85C,
    ENTRY_CHECK_8005A880 = 0x8005A880,
    LEVEL_ENTRY_8005AF98 = 0x8005AF98,  // (a, b) -> an entry with halfwords at +0x1C, +0x34
    FROM_ENTRY_8005B2BC = 0x8005B2BC,   // (to, from), fills a temporary
    TO_OUT_8005B354 = 0x8005B354,       // (out, from)
    BLEND_8005B498 = 0x8005B498,        // (to, a, b, f1)
    GET_WORD54_8005BE68 = 0x8005BE68,   // GetWord54_8005BE68 (native)
    FILL_FROM_SLOT_8005BE70 = 0x8005BE70,  // FillFromSlotEntry_8005BE70 (in this batch)
    CALL_8005C640 = 0x8005C640,
    ENTRY_TO_OUT_8005C6DC = 0x8005C6DC, // BlendSlotEntries_8005C6DC (in this batch)
    APPLY_8005DD88 = 0x8005DD88,
    POSE_FROM_SLOT_8005E6D4 = 0x8005E6D4,  // ApplyPoseFromSlot_8005E6D4 (in this batch)
    SELECT_8005E7E8 = 0x8005E7E8,       // Block805D8740_Select_8005E7E8 (native)
    SLOT_ENTRY_8005E988 = 0x8005E988,   // Slot_Entry_8005E988 (native)
    SETTING_A_SET_8006D7D8 = 0x8006D7D8,
    SETTING_B_SET_8006D820 = 0x8006D820,
    SETTING_A_8006D86C = 0x8006D86C,
    SETTING_B_8006D8A8 = 0x8006D8A8,
    CALL_8006D750 = 0x8006D750,
    CALL_8006D8E8 = 0x8006D8E8,
    RECORD_STATE_8006F524 = 0x8006F524, // RecordStateToWordFlag_8006F524 (native)
    TABLE_IS_ZERO_8006F5A8 = 0x8006F5A8,  // WordTable802593E8_IsZero (native)
    CLEAR_WORD28_800711D4 = 0x800711D4, // ClearWord28WhereByte30IsOne_800711D4 (native)
    SET_BYTE_805D73CC_80073C94 = 0x80073C94,  // SetByte805D73CC_ResetOnZero_80073C94 (native)
    RANDOM_IN_RANGE_8008E964 = 0x8008E964,  // Random_InRange_8008E964 (native)
    CALL_800C5B4C = 0x800C5B4C,
    CALL_800C64C0 = 0x800C64C0,
    CALL_800C67D8 = 0x800C67D8,
    CALL_8013EE58 = 0x8013EE58,
    CALL_8018F00C = 0x8018F00C,

    CLOCK_803E7C0C = 0x803E7C0C,        // words at +0x6C and +0xB8 read as times (a guess)
    BYTE_STACK_803E5BC0 = 0x803E5BC0,
    REQUEST_8042F5C8 = 0x8042F5C8,
    WORD_805D70B4 = 0x805D70B4,
    WORD_805D70B8 = 0x805D70B8,
    WORD_805D70BC = 0x805D70BC,
    WORD_805D70C0 = 0x805D70C0,
    WORD_805D70C4 = 0x805D70C4,
    WORD_805D7130 = 0x805D7130,
    WORD_805D8560 = 0x805D8560,
    HALF_805D864A = 0x805D864A,
    WORD_805D8664 = 0x805D8664,
    WORD_805D8670 = 0x805D8670,
    WORD_805D8674 = 0x805D8674,
    WORD_805D86F4 = 0x805D86F4,
    WORD_805D8738 = 0x805D8738,
    WORD_805D8740 = 0x805D8740,
    WORD_805D8744 = 0x805D8744,
    WORD_805D8754 = 0x805D8754,
    WORD_805D8758 = 0x805D8758,
    WORD_805D875C = 0x805D875C,
    WORD_805D8760 = 0x805D8760,
    WORD_805D8764 = 0x805D8764,
    WORD_805D8768 = 0x805D8768,
    WORD_805D876C = 0x805D876C,
    WORD_805D8784 = 0x805D8784,
    BYTE_805D8788 = 0x805D8788,
    BYTE_805D8789 = 0x805D8789,
    WORD_805D89C4 = 0x805D89C4,
    WORD_805D8B10 = 0x805D8B10,
    ZERO_805DA358 = 0x805DA358,         // the single 0.0 (.sdata2)
    ONE_805DA35C = 0x805DA35C,          // the single 1.0 (.sdata2)
};

// ---------------------------------------------------------------------------------
// Floats and division, as the reference does them

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
static double single_from_bits(uint32_t bits) {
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

static double load_single(uint32_t addr) { return single_from_bits(g_read32(addr)); }

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// fctiwz as the reference does it: toward zero; a NaN and values below the range give
// 0x80000000, values of 2^31 and above 0x7FFFFFFF; the register then holds that word
// under 0xFFF80000, with bit 32 set for a result of 0 from a negative value. As
// fctiwz_bits in floats_r10f.c.
static uint64_t fctiwz_bits(double value) {
    uint32_t result;
    double t = trunc(value);
    if (isnan(value))
        result = 0x80000000u;
    else if (t >= 2147483648.0)
        result = 0x7FFFFFFFu;
    else if (t < -2147483648.0)
        result = 0x80000000u;
    else
        result = (uint32_t)(int32_t)t;
    return 0xFFF8000000000000ull | result | ((result == 0 && signbit(value)) ? 0x100000000ull : 0);
}

// divw as the reference does it: a quotient that does not exist (a divisor of 0, or
// -2^31 by -1) comes out -1 for a negative dividend and 0 otherwise. As divw in
// small_leaves_r9b.c.
static uint32_t divw(int32_t dividend, int32_t divisor) {
    if (divisor == 0 || (dividend == INT32_MIN && divisor == -1))
        return dividend < 0 ? 0xFFFFFFFFu : 0;
    return (uint32_t)(dividend / divisor);
}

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

// The error report (see the top of the file): 2 instructions up to the first call, 9 up
// to the second. `first` and `second` are the sites of the two bl.
static void report_error(uint32_t code, uint32_t first, uint32_t second) {
    g_charge(2);
    g_set_gpr(3, 0);
    g_call_from(ERROR_BEGIN_80030788, first);
    g_charge(9);
    g_set_gpr(4, g_read8(ERROR_BYTE_805D7058));
    g_set_gpr(3, 0x30);
    g_set_gpr(5, 0);
    g_set_gpr(6, code);
    g_set_gpr(7, 0xFFFFFFFFu);
    g_set_gpr(8, 0xFF);
    g_set_gpr(9, 0xFF);
    g_set_gpr(10, 0);
    g_call_from(ERROR_REPORT_800308B8, second);
}

// ---------------------------------------------------------------------------------
// 8004D208-8004EAE8: functions on records whose word at +0x18, +0x20 or +4 they check

// 8004D208 (p): SetFromWordOrZero_8005F1B0 (p); an error report 0xE when p is 0; q =
// the word at p + 0x18, an error report 0xF when q is 0; then 8004D39C (q) and
// PopState_80032D50 (). r3 is left as the last callee leaves it. No direct caller.
// Frame 0x10, r31 at +0xC: p during the first call, q from then on. Time: 6 before the
// first call, 2 for the test, 3 for the second test, 2 and 1 before the last calls, 6.
void CheckedCallOnField18_8004D208(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    g_call(SET_FROM_WORD_8005F1B0);
    g_charge(2);
    if (p == 0) report_error(0xE, 0x8004D22C, 0x8004D250);
    g_charge(3);
    uint32_t q = g_read32(p + 0x18);
    g_set_gpr(31, q);
    if (q == 0) report_error(0xF, 0x8004D264, 0x8004D288);
    g_charge(2);
    g_set_gpr(3, q);
    g_call(CALL_8004D39C);
    g_charge(1);
    g_call(POP_STATE_80032D50);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8004D2AC (p): an error report 0xE when p is 0; q = the word at p + 0x18, an error
// report 0xF when q is 0; then 8004D3BC (q), whose r3 is left. No direct caller.
// Frame 0x10, r31 at +0xC: p, then q. Time: 6, 3 for the second test, 2 before the last
// call, 6.
void CheckedCallOnField18_8004D2AC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    if (p == 0) report_error(0xE, 0x8004D2C8, 0x8004D2EC);
    g_charge(3);
    uint32_t q = g_read32(p + 0x18);
    g_set_gpr(31, q);
    if (q == 0) report_error(0xF, 0x8004D300, 0x8004D324);
    g_charge(2);
    g_set_gpr(3, q);
    g_call(CALL_8004D3BC);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8004DA74 (p): an error report 0xE when p is 0, one 0xD when the word at p + 0x20 is
// not 0; then the word at p + 0x20 = 8004DB0C (r3 as it stands: p, or what the report
// left), whose r3 is left. No direct caller. Frame 0x10, r31 at +0xC = p. Time: 6, 3
// for the second test, 1 before the last call, 7.
void SetField20FromCall_8004DA74(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    if (p == 0) report_error(0xE, 0x8004DA90, 0x8004DAB4);
    g_charge(3);
    if (g_read32(p + 0x20) != 0) report_error(0xD, 0x8004DAC8, 0x8004DAEC);
    g_charge(1);
    g_call(CALL_8004DB0C);
    g_write32(p + 0x20, g_gpr(3));
    g_charge(7);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8004DD60 (p, n): an error report 0xE when p is 0, one 0xF when the word at p + 0x20
// is 0; then, when n (signed) is 1 to 5 and GetField0COrZero (the word at p + 4) is not
// 0, UnlinkThenRelease_8004E02C (GetField0COrZero (the word at p + 4), read again). r3
// is left as the last callee leaves it, or p. No direct caller. Frame 0x10, r31 at +0xC
// = n, r30 at +8 = p. Time: 8, 3, 2 for n < 6, 2 for n >= 1 (then 1 when n < 1), 2
// before the first GetField0COrZero, 2 for its test, 2 and 1 before the next calls, 7.
void ReleaseField4Entry_8004DD60(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, n);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(8);
    if (p == 0) report_error(0xE, 0x8004DD84, 0x8004DDA8);
    g_charge(3);
    if (g_read32(p + 0x20) == 0) report_error(0xF, 0x8004DDBC, 0x8004DDE0);
    g_charge(2);
    if ((int32_t)n < 6) {
        g_charge(2);
        if ((int32_t)n < 1) {
            g_charge(1);
        } else {
            g_charge(2);
            g_set_gpr(3, g_read32(p + 4));
            g_call_from(FIELD0C_OR_ZERO_8004ED44, 0x8004DDFC);
            g_charge(2);
            if (g_gpr(3) != 0) {
                g_charge(2);
                g_set_gpr(3, g_read32(p + 4));
                g_call_from(FIELD0C_OR_ZERO_8004ED44, 0x8004DE0C);
                g_charge(1);
                g_call(UNLINK_RELEASE_8004E02C);
            }
        }
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8004DE30 (p): r = the word at (the word at p + 4) + 0x20; v = 80091BFC (the word at
// 805D8598, with r5 = the word at p + 4), or when that is 0, 80096930 (the word at
// 805D8598, its word at +0x10 minus 1); the word at r = v; StoreWord0_80091AF8 (the word
// at r + 4, p). Then when q = the word at (the word at p + 4) + 0x1C is not 0:
// 80091B38 (8004C314 (q), 8004C528 (q)). Last MoveNodeInList_8004DEE4 (the word at r,
// p), whose r3 is left. Callers: 9 (8003FB54, 8004DC78, 8004E55C, 8004E8E0, 8004E934,
// 8004E9AC, 8004EA20, 800F82D0, 800FF850). Frame 0x20: r31 at +0x1C (8004C528's
// result), r30 at +0x18 = r, r29 at +0x14 = q, r28 at +0x10 = p. Time: 12, 2 for the
// test, then 1 (a result) or 4 before 80096930; 4, 4 for q's test, 2, 3, 2 before the
// calls on q; 3 before the last call, 9.
void AttachToNode_8004DE30(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, p);
    uint32_t rec = g_read32(p + 4);
    g_set_gpr(5, rec);
    g_set_gpr(3, g_read32(WORD_805D8598));
    uint32_t r = g_read32(rec + 0x20);
    g_set_gpr(30, r);
    g_charge(12);
    g_call(CALL_80091BFC);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(1);
    } else {
        g_charge(4);
        uint32_t w = g_read32(WORD_805D8598);
        g_set_gpr(3, w);
        g_set_gpr(4, g_read32(w + 0x10) - 1);
        g_call(CALL_80096930);
    }
    g_charge(4);
    g_write32(r, g_gpr(3));
    g_set_gpr(4, p);
    g_set_gpr(3, g_read32(r + 4));
    g_call(STORE_WORD0_80091AF8);
    g_charge(4);
    uint32_t rec2 = g_read32(p + 4);
    g_set_gpr(3, rec2);
    uint32_t q = g_read32(rec2 + 0x1C);
    g_set_gpr(29, q);
    if (q != 0) {
        g_charge(2);
        g_set_gpr(3, q);
        g_call(CALL_8004C528);
        g_charge(3);
        g_set_gpr(31, g_gpr(3));
        g_set_gpr(3, q);
        g_call(CALL_8004C314);
        g_charge(2);
        g_set_gpr(4, g_gpr(31));
        g_call(CALL_80091B38);
    }
    g_charge(3);
    g_set_gpr(3, g_read32(r));
    g_set_gpr(4, p);
    g_call(MOVE_NODE_8004DEE4);
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 8004E6C4 (p): an error report 0xE when p is 0, one 0xF when the word at p + 4 is 0;
// 8004EC5C (the word at p + 4); then GetWord803E8210 () and GetField04 (its result);
// when that word equals p, 8004EC90 (the word at p + 4). r3 is left as the last callee
// leaves it. No direct caller. Frame 0x10, r31 at +0xC = p. Time: 6, 3, 2, 1, 1, 3 for
// the test, then 2 before the last call; 6.
void CheckAndCall_8004E6C4(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    if (p == 0) report_error(0xE, 0x8004E6E0, 0x8004E704);
    g_charge(3);
    if (g_read32(p + 4) == 0) report_error(0xF, 0x8004E718, 0x8004E73C);
    g_charge(2);
    g_set_gpr(3, g_read32(p + 4));
    g_call(CALL_8004EC5C);
    g_charge(1);
    g_call(GET_WORD_803E8210_8003CE2C);
    g_charge(1);
    g_call(GET_FIELD04_8003CE24);
    g_charge(3);
    if (p == g_read32(g_gpr(3) + 4)) {
        g_charge(2);
        g_set_gpr(3, g_read32(p + 4));
        g_call(CALL_8004EC90);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8004EAE8 (p, n): an error report 0xE when p is 0, one 0xF when the word at p + 4 is
// 0; then, when n (signed) is 1 to 5, bit 1 of the byte at (the word at p + 4) + 0x29
// is cleared (r3 = that word). r3 is otherwise p, or what a report left. No direct
// caller. Frame 0x10, r31 at +0xC = n, r30 at +8 = p. Time: 8, 3, 2, 2 (then 1 when
// n < 1, or 4 for the store), 7.
void ClearFlagOnField4_8004EAE8(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, n);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(8);
    if (p == 0) report_error(0xE, 0x8004EB0C, 0x8004EB30);
    g_charge(3);
    if (g_read32(p + 4) == 0) report_error(0xF, 0x8004EB44, 0x8004EB68);
    g_charge(2);
    if ((int32_t)n < 6) {
        g_charge(2);
        if ((int32_t)n < 1) {
            g_charge(1);
        } else {
            g_charge(4);
            uint32_t q = g_read32(p + 4);
            g_set_gpr(3, q);
            g_write8(q + 0x29, (uint8_t)(g_read8(q + 0x29) & 0xFD));
        }
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// 80053528-80053A84: the block of words at 803F3A18-803F3A38 (803F2EA8 + 0xB70 to +0xB90)

// 80053528 (): SetWord803F3A18_80053594 (the word at 803F3A18), then 80053614 (the word
// at 803F3A28), 800535A4 (803F3A30), 800536D4 (803F3A34), 80053734 (803F3A38): by the
// shape each stored value handed again to the function that sets it, a guess. r3 is
// left as the last callee leaves it. Callers: 800359C8, 80035AC0, 80035AD4, 80053A24.
// Frame 0x10, no saved register. Time: 7, 4, 4, 4, 4 before the calls, 5.
void ApplyBlockWords_80053528(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(7);
    g_set_gpr(3, g_read32(BLOCK_803F2EA8 + 0xB70));
    g_call(SET_WORD_803F3A18_80053594);
    g_charge(4);
    g_set_gpr(3, g_read32(BLOCK_803F2EA8 + 0xB80));
    g_call(CALL_80053614);
    g_charge(4);
    g_set_gpr(3, g_read32(BLOCK_803F2EA8 + 0xB88));
    g_call(CALL_800535A4);
    g_charge(4);
    g_set_gpr(3, g_read32(BLOCK_803F2EA8 + 0xB8C));
    g_call(CALL_800536D4);
    g_charge(4);
    g_set_gpr(3, g_read32(BLOCK_803F2EA8 + 0xB90));
    g_call(CALL_80053734);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80053800 () -> 1 or 0: r31 = 1; 80053EFC (); when 800538BC (803F2FAC) is 0 and the low
// byte of 80053A48 () is 0, r31 = 0 and the block is reset: the words at 803F3A28,
// 803F3A2C, 803F3A30, 803F3A34 = 0x7F, at 803F3A18 and 803F3A1C = 0, then two counting
// loops that do nothing but take time (12 passes adding 8 to r6, then 100 - 96 = 4
// passes of a bdnz to itself), then the words at 805D8674 and 805D8670 = 0. Returns the
// low byte of r31 (1 when nothing was reset). Caller: 8003C00C (in 8003BDE4).
// Frame 0x10, r31 at +0xC. Time: 6, 4, 2 (then 1 and 2 before/after 80053A48, 1 for
// r31 = 0), 2; on reset 14, 2 a pass of the first loop (12), 5, 1 a pass of the second
// (4), 3; 7. Leaves r4 = 803F2EA8, r5 = 0x7F, r6 = 96 on reset, as the original.
void ResetBlockUnlessReady_80053800(void) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, 1);
    g_charge(6);
    g_call(CALL_80053EFC);
    g_charge(4);
    g_set_gpr(3, BLOCK_803F2EA8 + 0x104);
    g_call(CALL_800538BC);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(1);
        g_call(CALL_80053A48);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            g_charge(1);
            g_set_gpr(31, 0);
        }
    }
    g_charge(2);
    if ((g_gpr(31) & 0xFF) == 0) {
        g_charge(14);
        g_set_gpr(5, 0x7F);
        g_set_gpr(4, BLOCK_803F2EA8);
        g_write32(BLOCK_803F2EA8 + 0xB80, 0x7F);
        g_write32(BLOCK_803F2EA8 + 0xB84, 0x7F);
        g_write32(BLOCK_803F2EA8 + 0xB88, 0x7F);
        g_write32(BLOCK_803F2EA8 + 0xB8C, 0x7F);
        g_write32(BLOCK_803F2EA8 + 0xB70, 0);
        g_write32(BLOCK_803F2EA8 + 0xB74, 0);
        g_charge(2 * 12);
        g_set_gpr(6, 96);
        g_charge(5);
        g_charge(1 * 4);
        g_charge(3);
        g_write32(WORD_805D8674, 0);
        g_write32(WORD_805D8670, 0);
    }
    g_charge(7);
    uint32_t result = g_gpr(31) & 0xFF;
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 80053A84 (): a step of a state machine on the words at 805D7130, 805D89C4, 805D8664
// and the record at 8042F5C8, whose signed byte at +0xA is a status (-1, -3, 0 and others
// are tested). When the word at 805D7130 is set: RecordStateToWordFlag_8006F524 (0); when
// WordTable802593E8_IsZero (0) is 0, ClearWord28WhereByte30IsOne_800711D4 (),
// SetByte805D73CC_ResetOnZero_80073C94 (0) and 805D7130 = 0. Then, with 805D7130 clear:
// when 805D89C4 is 0, 800C67D8 (8042F5C8) and 800C5B4C (8042F5C8), else 805D89C4 = 0;
// then on the status byte: -1: when 800C64C0 (0x80000000) is 0, 805D8664 = 1; -3 or 0:
// when 805D8664 is 1, 800C64C0 (0x80000000); then 805D8664 = 0, 805D7130 = 1 and
// 80073C94 (1); anything else: nothing. The callees at 800C5B4C-800C67D8 are in the
// part of the binary that looks like the system library (a guess: by the status byte,
// an asynchronous card or disc request). r3 is left as the last callee or the code
// leaves it. Callers: 8003CB54, 8009DBAC, 80167D58. Frame 0x10, no saved register.
// Time: 6; 2, 2, 2, then 1, 2, 2 when the table is 0; 3; 3, then 3 + 3 + 1 for the two
// calls or 2; 6; -1: 2, 2 (2 for the store); else 1, then 2 (and 1 to leave) or 2;
// for -3 and 0: 3, 2 when 805D8664 is 1, 6 and 1; 5.
void StepAsyncRequest_80053A84(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if ((int32_t)g_read32(WORD_805D7130) != 0) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(RECORD_STATE_8006F524);
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(TABLE_IS_ZERO_8006F5A8);
        g_charge(2);
        if ((int32_t)g_gpr(3) == 0) {
            g_charge(1);
            g_call(CLEAR_WORD28_800711D4);
            g_charge(2);
            g_set_gpr(3, 0);
            g_call_from(SET_BYTE_805D73CC_80073C94, 0x80053ABC);
            g_charge(2);
            g_write32(WORD_805D7130, 0);
        }
    }
    g_charge(3);
    if ((int32_t)g_read32(WORD_805D7130) == 0) {
        g_charge(3);
        if ((int32_t)g_read32(WORD_805D89C4) == 0) {
            g_charge(3);
            g_set_gpr(3, REQUEST_8042F5C8);
            g_call(CALL_800C67D8);
            g_charge(3);
            g_set_gpr(3, REQUEST_8042F5C8);
            g_call(CALL_800C5B4C);
            g_charge(1);
        } else {
            g_charge(2);
            g_write32(WORD_805D89C4, 0);
        }
        g_charge(6);
        g_set_gpr(3, REQUEST_8042F5C8);
        int32_t status = (int8_t)g_read8(REQUEST_8042F5C8 + 0xA);
        int restart = 0;
        if (status == -1) {
            g_charge(2);
            g_set_gpr(3, 0x80000000u);
            g_call_from(CALL_800C64C0, 0x80053B68);
            g_charge(2);
            if ((int32_t)g_gpr(3) == 0) {
                g_charge(2);
                g_write32(WORD_805D8664, 1);
            }
        } else {
            g_charge(1);
            if (status >= -1) {
                g_charge(2);
                if (status < 1) restart = 1;
            } else {
                g_charge(2);
                if (status == -3) restart = 1;
                else g_charge(1);
            }
        }
        if (restart) {
            g_charge(3);
            if ((int32_t)g_read32(WORD_805D8664) == 1) {
                g_charge(2);
                g_set_gpr(3, 0x80000000u);
                g_call_from(CALL_800C64C0, 0x80053B44);
            }
            g_charge(6);
            g_write32(WORD_805D8664, 0);
            g_set_gpr(3, 1);
            g_write32(WORD_805D7130, 1);
            g_call_from(SET_BYTE_805D73CC_80073C94, 0x80053B5C);
            g_charge(1);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80054B10 (p, a, b) -> the address of a 0x26-byte entry whose halfwords at +0 and +2
// are a and b (b's low 16 bits; a compared whole), or 0. When the byte at p + 0x5F is 0:
// the key (a at frame + 8, b at frame + 0xA, halfwords) goes to 80013E00 (frame + 8,
// table, count, 0x26, 80054AC8), whose result is returned, where table = the word at
// 805D8744 + the halfword at +0x3A of 8005AF98 (the halfword at p + 0x5C, b) times 0x26,
// stored at p + 0x58 and read back, and count = that entry's halfword at +0x28: by its
// arguments a binary search with 80054AC8 as the comparison (a guess). Otherwise the
// entries at the word at p + 0x58 are searched in order, as many as the halfword at +8
// of Slot_Entry_8005E988 (the halfword at p + 0x5C). Callers: 80055130, 80055158,
// 80055170 (in 80054C94). Frame 0x40: r31 at +0x3C = p, r30 at +0x38 = b, r29 at +0x34
// = a, the key at +8. Time: 12; search: 5, 15, 1; scan: 2, 8, then a pass 5 (3 more
// when a matches), 3 to go on, 5 when found; 1 when not found; 8.
void FindEntry26_80054B10(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_reg(31, frame + 0x3C);
    g_set_gpr(31, p);
    save_reg(30, frame + 0x38);
    g_set_gpr(30, b);
    save_reg(29, frame + 0x34);
    g_set_gpr(29, a);
    g_charge(12);
    if (g_read8(p + 0x5F) == 0) {
        g_charge(5);
        g_write16(frame + 0xA, (uint16_t)b);
        g_set_gpr(4, b & 0xFFFF);
        g_write16(frame + 8, (uint16_t)a);
        g_set_gpr(3, g_read16(p + 0x5C));
        g_call(LEVEL_ENTRY_8005AF98);
        g_charge(15);
        uint32_t e = g_gpr(3);
        uint32_t index = g_read16(e + 0x3A);
        g_set_gpr(7, 0x80054AC8);
        uint32_t base = g_read32(WORD_805D8744);
        g_set_gpr(3, frame + 8);
        g_set_gpr(6, 0x26);
        g_write32(p + 0x58, base + index * 0x26);
        g_set_gpr(4, g_read32(p + 0x58));
        g_set_gpr(5, g_read16(e + 0x28));
        g_call(BSEARCH_80013E00);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, g_read16(p + 0x5C));
        g_call(SLOT_ENTRY_8005E988);
        g_charge(8);
        uint32_t n = g_read16(g_gpr(3) + 8);
        uint32_t key = b & 0xFFFF;
        g_set_gpr(3, key);
        g_set_gpr(7, 0);
        g_set_gpr(4, 0);
        uint32_t result = 0;
        int found = 0;
        for (uint32_t i = 0, off = 0; (int32_t)n > 0 && i < n; i++, off += 0x26) {
            g_charge(5);
            uint32_t table = g_read32(p + 0x58);
            uint32_t at = table + off;
            g_set_gpr(6, table);
            g_set_gpr(5, at);
            if (a == g_read16(at)) {
                g_charge(3);
                if (key == g_read16(at + 2)) {
                    g_charge(5);
                    result = table + i * 0x26;
                    found = 1;
                    break;
                }
            }
            g_charge(3);
            g_set_gpr(4, off + 0x26);
            g_set_gpr(7, i + 1);
        }
        if (!found) g_charge(1);
        G_RETURN(result);
    }
    g_charge(8);
    load_reg(31, frame + 0x3C);
    load_reg(30, frame + 0x38);
    load_reg(29, frame + 0x34);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// 800559B8-8005F258: functions on the actors' animation records (by the names of their
// neighbours, a guess) and on the tables at 805D8738-805D876C

// 800559B8 (a) -> 0 or 1: r = the word at the word at a + 4; q = the word at r + 4.
// 1 when q is 0; 0 when the word at q + 0x5C (s) is 0; 1 when the byte at r + 0xF0 is 0.
// Otherwise: Block805D8740_Select_8005E7E8 (the byte at (the word at r + 0x14) + 0x4E);
// the byte at r + 0x155 = 0; when the word at r + 0xFC is 0, the word at r + 0xC8 +=
// (the word at 803E7C78 - the word at 803E7CC4), made 1 when negative, and the word at
// r + 0xD0 = the word at 803E7C78; the word at r + 0xFC = the word at 805D8B10; the
// halfword at r + 0xEE counts up to 0xFFFF. Then 0 when the byte at r + 0xD9 is 0; else,
// when the byte at r + 0x15B is 0 and 8005C640 (s, the single at r + 0x70 truncated,
// its low 16 bits) is not 0, 8003AFA4 (a, f1 = the single at r + 0xD4); the byte at
// r + 0xD9 = 0 and 1 is returned. Caller: 8003682C (in 800366F0). Frame 0x20: r31 at
// +0x1C = r, r30 at +0x18 = s, r29 at +0x14 = a, the conversion's two words at +8.
// Float registers: f0 = the conversion (first half) over the loaded single (second
// half) and f1 = the single at r + 0xD4 (both halves) when set, before the calls that
// follow; otherwise as the callees leave them. Time: 12, then 2 (q 0); 3, then 2 (s 0);
// 3, then 2 (byte 0); 3, 5, then 8 (1 more for the clamp) and 3 when 0xFC is 0; 5, 2
// for the count; 3, 1 when 0xD9 is 0; else 3, then 7, 2 and 3 for the calls; 4; 8.
void StepAnimationRecord_800559B8(void) {
    uint32_t a = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, a);
    uint32_t r = g_read32(g_read32(a + 4));
    g_set_gpr(31, r);
    uint32_t q = g_read32(r + 4);
    uint32_t result;
    g_charge(12);
    if (q == 0) {
        g_charge(2);
        result = 1;
    } else {
        g_charge(3);
        uint32_t s = g_read32(q + 0x5C);
        g_set_gpr(30, s);
        if (s == 0) {
            g_charge(2);
            result = 0;
        } else {
            g_charge(3);
            if (g_read8(r + 0xF0) == 0) {
                g_charge(2);
                result = 1;
            } else {
                g_charge(3);
                g_set_gpr(3, g_read8(g_read32(r + 0x14) + 0x4E));
                g_call(SELECT_8005E7E8);
                g_charge(5);
                g_write8(r + 0x155, 0);
                if ((int32_t)g_read32(r + 0xFC) == 0) {
                    g_charge(8);
                    uint32_t c = g_read32(r + 0xC8);
                    uint32_t later = g_read32(CLOCK_803E7C0C + 0xB8);
                    uint32_t now = g_read32(CLOCK_803E7C0C + 0x6C);
                    uint32_t v = (now - later) + c;
                    if ((int32_t)v < 0) {
                        g_charge(1);
                        v = 1;
                    }
                    g_charge(3);
                    g_write32(r + 0xC8, v);
                    g_write32(r + 0xD0, g_read32(CLOCK_803E7C0C + 0x6C));
                }
                g_charge(5);
                g_write32(r + 0xFC, g_read32(WORD_805D8B10));
                uint32_t count = g_read16(r + 0xEE);
                if (count != 0xFFFF) {
                    g_charge(2);
                    g_write16(r + 0xEE, (uint16_t)(count + 1));
                }
                g_charge(3);
                if (g_read8(r + 0xD9) == 0) {
                    g_charge(1);
                    result = 0;
                } else {
                    g_charge(3);
                    if (g_read8(r + 0x15B) == 0) {
                        g_charge(7);
                        uint32_t bits = g_read32(r + 0x70);
                        double x = single_from_bits(bits);
                        uint64_t conv = fctiwz_bits(x);
                        g_write32(frame + 8, (uint32_t)(conv >> 32));
                        g_write32(frame + 0xC, (uint32_t)conv);
                        g_set_fpr_single(0, x);
                        g_set_fpr(0, double_from_bits(conv));
                        g_set_gpr(3, s);
                        g_set_gpr(4, g_read32(frame + 0xC) & 0xFFFF);
                        g_call(CALL_8005C640);
                        g_charge(2);
                        if (g_gpr(3) != 0) {
                            g_charge(3);
                            g_set_fpr_single(1, load_single(r + 0xD4));
                            g_set_gpr(3, a);
                            g_call(CALL_8003AFA4);
                        }
                    }
                    g_charge(4);
                    g_write8(r + 0xD9, 0);
                    result = 1;
                }
            }
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// The tail shared by 8005BE70 and 8005BF90: e is a 0xE-byte entry of the table at
// 805D875C. The word at q + 0x10 = the word at 805D8764 + 4 * the halfword at e + 6 when
// the halfword at e + 4 is not 0 (then read back and copied to p + 0x7C), else 0; with
// `counts`, the words at q + 0xC and q + 0x14 = the halfwords at e + 4 and e + 8; the
// word at q + 0x18 = the word at 805D8740 + 8 * the halfword at e + 0xA when the
// halfword at e + 8 is not 0, else 0. Returns r3 as the original leaves it (`r3` when no
// word is loaded into it).
static uint32_t entry_tail(uint32_t p, uint32_t q, uint32_t e, int counts, uint32_t r3) {
    g_charge(3);
    if (g_read16(e + 4) != 0) {
        g_charge(8);
        r3 = g_read32(WORD_805D8764);
        g_write32(q + 0x10, r3 + (g_read16(e + 6) << 2));
        g_write32(p + 0x7C, g_read32(q + 0x10));
    } else {
        g_charge(2);
        g_write32(q + 0x10, 0);
    }
    if (counts) {
        g_charge(7);
        g_write32(q + 0xC, g_read16(e + 4));
        g_write32(q + 0x14, g_read16(e + 8));
    } else {
        g_charge(3);
    }
    if (g_read16(e + 8) != 0) {
        g_charge(6);
        r3 = g_read32(WORD_805D8740);
        g_write32(q + 0x18, r3 + (g_read16(e + 0xA) << 3));
    } else {
        g_charge(2);
        g_write32(q + 0x18, 0);
    }
    return r3;
}

// 8005BE70 (p, q): fills q's words at +8, +0xC, +0x10, +0x14, +0x18 from an entry of the
// table at 805D875C. The word at 805D8738 = the byte at (the word at p + 0x14) + 0x4E;
// s = Slot_Entry_8005E988 (the halfword at (the word at q + 0x1C) + 0x5C); e = the word
// at 805D875C + 0xE * (the halfword at +0x34 of 8005AF98 (the halfwords at s and s + 4)
// + the halfword at s + 4). The word at q + 8 = 0 when the halfword at e + 2 is 0xFFFF
// or the halfword at s + 0xA is not 0, else the word at 805D876C + 0xC * that halfword;
// then entry_tail with the counts. Caller: 8005BFBC (in 8005BF90). Frame 0x20: r31 at
// +0x1C = q, r30 at +0x18 = p, r29 at +0x14 = s. Time: 14, 4, 11, then 3 (+ 3 for 0) or
// 3 and 6; entry_tail; 8. r3 is left as the original leaves it (declared INT).
void FillFromSlotEntry_8005BE70(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, q);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, p);
    save_reg(29, frame + 0x14);
    uint32_t rec = g_read32(q + 0x1C);
    uint32_t r4 = g_read32(p + 0x14);
    g_set_gpr(4, r4);
    g_set_gpr(3, g_read16(rec + 0x5C));
    g_write32(WORD_805D8738, g_read8(r4 + 0x4E));
    g_charge(14);
    g_call(SLOT_ENTRY_8005E988);
    g_charge(4);
    uint32_t s = g_gpr(3);
    g_set_gpr(29, s);
    g_set_gpr(3, g_read16(s));
    g_set_gpr(4, g_read16(s + 4));
    g_call(LEVEL_ENTRY_8005AF98);
    g_charge(11);
    uint32_t base = g_read16(g_gpr(3) + 0x34);
    uint32_t index = base + g_read16(s + 4);
    uint32_t e = g_read32(WORD_805D875C) + index * 0xE;
    g_set_gpr(4, e);
    uint32_t r3 = g_read16(e + 2);
    int none = r3 == 0xFFFF;
    if (!none) {
        g_charge(3);
        none = g_read16(s + 0xA) != 0;
    }
    if (none) {
        g_charge(3);
        g_write32(q + 8, 0);
    } else {
        g_charge(6);
        uint32_t k = r3;
        r3 = g_read32(WORD_805D876C);
        g_write32(q + 8, r3 + k * 0xC);
    }
    r3 = entry_tail(p, q, e, 1, r3);
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 8005BF90 (p, q): as 8005BE70, which it calls (p, q, r5 = the record) when the byte at
// +0x5F of the record at the word at q + 0x1C is set. Otherwise: the word at 805D8738 =
// the byte at (the word at p + 0x14) + 0x4E; a = 8005AF98 (the halfword at record +
// 0x5C, the halfword at q + 0x20); e = the word at 805D875C + 0xE * (the halfword at
// a + 0x34 + (the halfword at q + 0x20 - the halfword at a + 0x1C, low 16 bits)); the
// word at q + 8 = 0 when the halfword at e + 2 is 0xFFFF, else the word at 805D876C +
// 0xC * it; then entry_tail without the counts. Callers: 80036930, 80055B80, 80056F8C,
// 800598B0, 80059B4C. Frame 0x10: r31 at +0xC = q, r30 at +8 = p. Time: 11, then 1 and
// 1 around the call; else 6, 14, 3 or 6, entry_tail; 7. r3 as the original leaves it.
void FillFromRecordEntry_8005BF90(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, q);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    uint32_t rec = g_read32(q + 0x1C);
    g_set_gpr(5, rec);
    g_charge(11);
    if (g_read8(rec + 0x5F) != 0) {
        g_charge(1);
        g_call(FILL_FROM_SLOT_8005BE70);
        g_charge(1);
    } else {
        g_charge(6);
        uint32_t r4 = g_read32(p + 0x14);
        g_set_gpr(4, r4);
        g_set_gpr(3, g_read16(rec + 0x5C));
        g_write32(WORD_805D8738, g_read8(r4 + 0x4E));
        g_set_gpr(4, g_read16(q + 0x20));
        g_call(LEVEL_ENTRY_8005AF98);
        g_charge(14);
        uint32_t a = g_gpr(3);
        uint32_t first = g_read16(a + 0x1C);
        uint32_t n = g_read16(q + 0x20);
        uint32_t base = g_read16(a + 0x34);
        uint32_t index = base + ((n - first) & 0xFFFF);
        uint32_t e = g_read32(WORD_805D875C) + index * 0xE;
        g_set_gpr(4, e);
        uint32_t r3 = base;
        uint32_t k = g_read16(e + 2);
        if (k == 0xFFFF) {
            g_charge(3);
            g_write32(q + 8, 0);
        } else {
            g_charge(6);
            r3 = g_read32(WORD_805D876C);
            g_write32(q + 8, r3 + k * 0xC);
        }
        r3 = entry_tail(p, q, e, 0, r3);
        G_RETURN(r3);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8005C810 (p, n, out) -> out or 0: 0 when n's low 16 bits are not below the halfword at
// p + 0x50; when the byte at p + 0x5F is set, 8005C6DC (p, n, out) as it comes; else
// a = 8005AF98 (the halfword at p + 0x5C, n & 0xFFFF), k = the halfword at the word at
// 805D875C + 0xE * (the halfword at a + 0x34 + (n - the halfword at a + 0x1C, low 16
// bits)); 0 when k is 0xFFFF, else 8005B2BC (frame + 8, the word at 805D8768 + 8 * k)
// and 8005B354 (out, frame + 8), and out is returned. Caller: 80058AA8 (in 800589E4).
// Frame 0x20: r31 at +0x1C = out, r30 at +0x18 = n (n - the halfword at a + 0x1C from
// the lookup on), a temporary at +8 that 8005B2BC fills. Time: 11, then 2 (out of
// range); 3, then 1 + 1 around 8005C6DC; 3, 12, then 2 (k 0xFFFF) or 5, 3, 1; 7.
void EntryToOut_8005C810(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1), out = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    uint32_t low = n & 0xFFFF;
    g_set_gpr(6, low);
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, out);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, n);
    g_charge(11);
    if (low >= g_read16(p + 0x50)) {
        g_charge(2);
        G_RETURN(0);
    } else {
        g_charge(3);
        if (g_read8(p + 0x5F) != 0) {
            g_charge(1);
            g_call(ENTRY_TO_OUT_8005C6DC);
            g_charge(1);
        } else {
            g_charge(3);
            g_set_gpr(3, g_read16(p + 0x5C));
            g_set_gpr(4, low);
            g_call(LEVEL_ENTRY_8005AF98);
            g_charge(12);
            uint32_t a = g_gpr(3);
            uint32_t first = g_read16(a + 0x1C);
            uint32_t base = g_read16(a + 0x34);
            uint32_t m = n - first;
            g_set_gpr(30, m);
            uint32_t table = g_read32(WORD_805D875C);
            g_set_gpr(4, table);
            uint32_t k = g_read16(table + (base + (m & 0xFFFF)) * 0xE);
            if (k == 0xFFFF) {
                g_charge(2);
                G_RETURN(0);
            } else {
                g_charge(5);
                g_set_gpr(4, g_read32(WORD_805D8768) + ((k << 3) & 0x0007FFF8u));
                g_set_gpr(3, frame + 8);
                g_call_from(FROM_ENTRY_8005B2BC, 0x8005C8A4);
                g_charge(3);
                g_set_gpr(3, out);
                g_set_gpr(4, frame + 8);
                g_call_from(TO_OUT_8005B354, 0x8005C8B0);
                g_charge(1);
                G_RETURN(out);
            }
        }
    }
    g_charge(7);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
}

// 8005F098 (p): pushes two bytes on the stack of bytes at 803E5BC0 (the index is the word
// at 805D8784, counted up after each): 8006D86C () and 8006D8A8 (), which by the pair
// 8005F258 keeps are two settings saved before a change (a guess). Then, when p is 0, or
// when 8004DB58 (the word at p + 4 when the word at p is 2, else 0) has a low byte not
// 0: when the low byte of 80032C30 () is 0, 8006D750 (), 8006D8E8 () and 8013EE58 ().
// r3 is left as the last callee leaves it. Caller: 8005EA24 (in 8005E9F8). Frame 0x10,
// r31 at +0xC = p. Time: 6, 7, 8; p 0: 1, 2, then 1, 1, 1; else 1, 3, 2 (r3 0) or 1
// (the word), 1, 2, then 1, 2, 1, 1, 1, 1; 6. 80032C30 and the next three are called
// from two places each.
void PushSettingsAndRefresh_8005F098(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    g_call(SETTING_A_8006D86C);
    g_charge(7);
    uint32_t i = g_read32(WORD_805D8784);
    g_set_gpr(5, i);
    g_set_gpr(4, BYTE_STACK_803E5BC0);
    g_write8(BYTE_STACK_803E5BC0 + i, (uint8_t)g_gpr(3));
    g_write32(WORD_805D8784, i + 1);
    g_call(SETTING_B_8006D8A8);
    g_charge(8);
    i = g_read32(WORD_805D8784);
    g_set_gpr(5, i);
    g_set_gpr(4, BYTE_STACK_803E5BC0);
    g_write8(BYTE_STACK_803E5BC0 + i, (uint8_t)g_gpr(3));
    g_write32(WORD_805D8784, i + 1);
    if (p == 0) {
        g_charge(1);
        g_call_from(CALL_80032C30, 0x8005F130);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            g_charge(1);
            g_call_from(CALL_8006D750, 0x8005F13C);
            g_charge(1);
            g_call_from(CALL_8006D8E8, 0x8005F140);
            g_charge(1);
            g_call_from(CALL_8013EE58, 0x8005F144);
        }
    } else {
        g_charge(1);
        g_charge(3);
        if (g_read32(p) == 2) {
            g_charge(1);
            g_set_gpr(3, g_read32(p + 4));
        } else {
            g_charge(2);
            g_set_gpr(3, 0);
        }
        g_charge(1);
        g_call(WORD_TABLE_CONTAINS_8004DB58);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(1);
            g_call_from(CALL_80032C30, 0x8005F114);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) == 0) {
                g_charge(1);
                g_call_from(CALL_8006D750, 0x8005F120);
                g_charge(1);
                g_call_from(CALL_8006D8E8, 0x8005F124);
                g_charge(1);
                g_call_from(CALL_8013EE58, 0x8005F128);
                g_charge(1);
            }
        }
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8005F258 (n): n 0: the bytes at 805D8789 and 805D8788 = 8006D86C () and 8006D8A8 ();
// n 1: 8006D7D8 (the byte at 805D8789) and 8006D820 (the byte at 805D8788), which puts
// them back (by the pairing, a guess); anything else: nothing. r3 is left as the last
// callee leaves it, or n. Callers: 80010C78, 80011064, 8005F2C0. Frame 0x10, no saved
// register. Time: 5; n 1: 2, 2; n 0: 1, 2, 2 (1 and 2 for the tests between); else 1
// (n > 1) or 1, 2, 1 (n < 0); 5.
void SaveOrRestoreSettings_8005F258(void) {
    uint32_t sp = enter_frame(0x10);
    int32_t n = (int32_t)G_ARG(0);
    g_charge(5);
    if (n == 1) {
        g_charge(2);
        g_set_gpr(3, g_read8(BYTE_805D8789));
        g_call(SETTING_A_SET_8006D7D8);
        g_charge(2);
        g_set_gpr(3, g_read8(BYTE_805D8788));
        g_call(SETTING_B_SET_8006D820);
    } else {
        g_charge(1);
        if (n < 1) {
            g_charge(2);
            if (n >= 0) {
                g_charge(1);
                g_call(SETTING_A_8006D86C);
                g_charge(2);
                g_write8(BYTE_805D8789, (uint8_t)g_gpr(3));
                g_call(SETTING_B_8006D8A8);
                g_charge(2);
                g_write8(BYTE_805D8788, (uint8_t)g_gpr(3));
            } else {
                g_charge(1);
            }
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8005A474 (e, mode, owner): e is a 0xC-byte entry (the callers pass one of a list);
// sets the word at 805D8560 = owner and acts on the low byte of 8005A7CC (e, mode,
// owner), a kind:
//   0: target = -1 when the halfword at e + 0xA is 0, else the word at (the word at
//      (the word at the word at owner + 4) + 0x94) + 0x8C * the halfword at e + 8 (0
//      when that table is 0), and -1 when 0; v = 8005A7F0 (e), kept at frame + 0xC;
//      c = one of the words at 805D70B4-805D70C4 by the low byte of 8005A85C (e) (1:
//      70C4, 2: 70B8, 3: 70C0, 4: 70BC, else 70B4), or 805D70B8 when 8005A880 (e) is
//      not -3; then, when the halfword at 805D864A is 0, 8018F00C (?, owner, target, c,
//      frame + 8 holding v, 0, 0);
//   2: when q = the word at (the word at the word at owner + 4) + 0x198 is not 0 and
//      the word at q + 0x17C is not 0, the word at +0x1C of that = 8005A7F0 (e) (q read
//      again);
//   3: k = the low byte of 8005A7F0 (e); for k of 6 to 0xD, with t = the table entry as
//      for kind 0 (nothing when 0): when bit 1 of f = 8004ED7C (owner) is clear,
//      8004ED8C (owner, f | 2), 80057B28 (owner), 8004ED8C (owner, f); then
//      80047410 (the word at the word at owner + 4, k - 6, 1, the word at t + 0x24);
//   1 and others: nothing.
// What the kinds mean is not known (by 8018F00C's arguments kind 0 may start a sound).
// r3 is left as the last callee leaves it, or as q (kind 2, when q or its word +0x17C
// is 0) or the table word (kind 3, when t is 0). Callers: 10 (8005A04C, 8005A0A4, 8005A0FC,
// 8005A1D0, 8005A268, 8005A394, 8005A41C, 8005AA7C, 8005AB20, 8005AC28). Frame 0x20:
// r31 at +0x1C = e (t in kind 3), r30 at +0x18 (owner in kind 0, k in kind 3), r29 at
// +0x14 = owner (target in kind 0), r28 at +0x10 (c in kind 0, the record in kind 2, f
// in kind 3); v at +0xC and +8 in kind 0. Time: 11, 3; then by kind as the blocks are
// charged (see the code); 9.
void ActOnEntryKind_8005A474(void) {
    uint32_t e = G_ARG(0), owner = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, e);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, owner);
    save_reg(28, frame + 0x10);
    g_write32(WORD_805D8560, owner);
    g_charge(11);
    g_call(ENTRY_KIND_8005A7CC);
    g_charge(3);
    uint32_t kind = g_gpr(3) & 0xFF;
    if (kind == 2) {
        g_charge(5);
        uint32_t rec = g_read32(g_read32(owner + 4));
        g_set_gpr(28, rec);
        uint32_t q = g_read32(rec + 0x198);
        g_set_gpr(3, q);  // the original has q in r3, and leaves it there on the two exits below
        if (q != 0) {
            g_charge(3);
            if (g_read32(q + 0x17C) != 0) {
                g_charge(2);
                g_set_gpr(3, e);
                g_call_from(ENTRY_VALUE_8005A7F0, 0x8005A5E4);
                g_charge(4);
                uint32_t w = g_read32(g_read32(rec + 0x198) + 0x17C);
                g_set_gpr(4, w);
                g_write32(w + 0x1C, g_gpr(3));
            }
        }
    } else if (kind > 2) {
        g_charge(1);
        g_charge(2);
        if (kind < 4) {
            g_charge(1);
            g_charge(2);
            g_set_gpr(3, e);
            g_call_from(ENTRY_VALUE_8005A7F0, 0x8005A5FC);
            g_charge(3);
            uint32_t k = g_gpr(3) & 0xFF;
            g_set_gpr(30, k);
            if (k >= 6) {
                g_charge(2);
                if (k <= 0xD) {
                    g_charge(6);
                    uint32_t index = g_read16(e + 8);
                    uint32_t table = g_read32(g_read32(g_read32(owner + 4)) + 0x94);
                    g_set_gpr(3, table);  // as the original: r3 is the table word when t is 0
                    uint32_t t;
                    if (table != 0) {
                        g_charge(5);
                        t = g_read32(table + index * 0x8C);
                    } else {
                        g_charge(1);
                        t = 0;
                    }
                    g_set_gpr(31, t);
                    g_charge(2);
                    if (t != 0) {
                        g_charge(2);
                        g_set_gpr(3, owner);
                        g_call(GET_FLAGS_8004ED7C);
                        g_charge(3);
                        uint32_t f = g_gpr(3);
                        g_set_gpr(28, f);
                        if ((f & 2) == 0) {
                            g_charge(3);
                            g_set_gpr(3, owner);
                            g_set_gpr(4, f | 2);
                            g_call_from(SET_FLAGS_8004ED8C, 0x8005A660);
                            g_charge(2);
                            g_set_gpr(3, owner);
                            g_call(CALL_80057B28);
                            g_charge(3);
                            g_set_gpr(3, owner);
                            g_set_gpr(4, f);
                            g_call_from(SET_FLAGS_8004ED8C, 0x8005A674);
                        }
                        g_charge(7);
                        uint32_t w = g_read32(owner + 4);
                        g_set_gpr(6, g_read32(t + 0x24));
                        g_set_gpr(4, (k - 6) & 0xFF);
                        g_set_gpr(3, g_read32(w));
                        g_set_gpr(5, 1);
                        g_call(CALL_80047410);
                    }
                }
            }
        }
    } else {
        g_charge(1);
        g_charge(2);
        if (kind == 0) {
            g_charge(4);
            g_set_gpr(30, owner);
            uint32_t target;
            if (g_read16(e + 0xA) == 0) {
                g_charge(1);
                target = 0xFFFFFFFFu;
            } else {
                g_charge(6);
                uint32_t index = g_read16(e + 8);
                uint32_t table = g_read32(g_read32(g_read32(owner + 4)) + 0x94);
                if (table != 0) {
                    g_charge(5);
                    target = g_read32(table + index * 0x8C);
                } else {
                    g_charge(1);
                    target = 0;
                }
                g_charge(2);
                if (target == 0) {
                    g_charge(2);
                    target = 0xFFFFFFFFu;
                }
            }
            g_set_gpr(29, target);
            g_charge(2);
            g_set_gpr(3, e);
            g_call_from(ENTRY_VALUE_8005A7F0, 0x8005A518);
            g_charge(3);
            g_write32(frame + 0xC, g_gpr(3));
            g_set_gpr(3, e);
            g_call(ENTRY_SELECT_8005A85C);
            g_charge(3);
            uint32_t sel = g_gpr(3) & 0xFF;
            uint32_t from;
            if (sel == 3) {
                g_charge(2);
                from = WORD_805D70C0;
            } else if (sel > 3) {
                g_charge(1);
                g_charge(2);
                if (sel < 5) {
                    g_charge(1);
                    g_charge(2);
                    from = WORD_805D70BC;
                } else {
                    g_charge(1);
                    from = WORD_805D70B4;
                }
            } else {
                g_charge(1);
                g_charge(2);
                if (sel == 1) {
                    g_charge(2);
                    from = WORD_805D70C4;
                } else {
                    g_charge(1);
                    if (sel == 2) {
                        g_charge(2);
                        from = WORD_805D70B8;
                    } else {
                        g_charge(1);
                        g_charge(1);
                        from = WORD_805D70B4;
                    }
                }
            }
            g_set_gpr(28, g_read32(from));
            g_charge(2);
            g_set_gpr(3, e);
            g_call(ENTRY_CHECK_8005A880);
            g_charge(2);
            if ((int32_t)g_gpr(3) != -3) {
                g_charge(1);
                g_set_gpr(28, g_read32(WORD_805D70B8));
            }
            g_charge(3);
            if (g_read16(HALF_805D864A) == 0) {
                g_charge(9);
                uint32_t v = g_read32(frame + 0xC);
                g_set_gpr(4, owner);
                g_set_gpr(5, target);
                g_set_gpr(6, g_gpr(28));
                g_write32(frame + 8, v);
                g_set_gpr(7, frame + 8);
                g_set_gpr(8, 0);
                g_set_gpr(9, 0);
                g_call(CALL_8018F00C);
                g_charge(1);
            }
        } else {
            g_charge(1);
        }
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// lfs f0 from addr, fctiwz f0, stfd f0 at frame + 8, and the low word read back, as the
// original does it: f0 = the conversion (first half) over the loaded single (second).
static uint32_t truncate_through_frame(uint32_t addr, uint32_t frame) {
    double x = load_single(addr);
    uint64_t conv = fctiwz_bits(x);
    g_set_fpr_single(0, x);
    g_set_fpr(0, double_from_bits(conv));
    g_write32(frame + 8, (uint32_t)(conv >> 32));
    g_write32(frame + 0xC, (uint32_t)conv);
    return g_read32(frame + 0xC);
}

// 8005A148 (p): steps a list of 0xC-byte entries, each with a time (the halfword at +6),
// against a clock, the single at r + 0x70 truncated (r = the word at the word at p + 4).
// The word at 805D8560 = p; nothing when q = the word at r + 4 is 0; s = GetField5C (q);
// base = GetWord54_8005BE68 (s, clock & 0xFFFF, r5 = the word at r + 0x10), nothing when
// 0. The position is the byte at r + 0x75 and the byte at (the word at r + 0x78) +
// position a countdown per entry. When the signed byte GetByte89_80041FD8 (q) is
// positive, forwards: while the position is not the byte at s + 0x5E and its entry's
// time is not past the clock (unsigned, <=): a countdown of 0 runs the entry,
// 8005A474 (entry, 0, p), and sets the countdown to the low byte of
// CurrentEntryRecordByte7_8005A838 (the entry, the position read again); one of 0xFF
// stays; others count down; the position goes up by 1. Otherwise backwards, with
// 8005A474 (entry, 1, p), while the position is not 0xFF and the entry's time is not
// before the clock, the position going down. The clock is truncated again for each test.
// That it plays events of an animation in time is a guess. Caller: 8005691C (in
// 80055D88). Frame 0x30: r27-r31 by stmw at +0x1C (r27 = q, r28 = p, r29 = r, r30 = s,
// r31 = base), the conversion's two words at +8. Float registers: f0 = the last
// conversion (first half) over its loaded single (second half), set before the calls
// that follow it. r3 as the original leaves it (declared INT).
void StepTimedEntries_8005A148(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    for (int n = 27; n <= 31; n++) save_reg(n, frame + 0x1C + 4 * (uint32_t)(n - 27));
    g_set_gpr(28, p);
    g_write32(WORD_805D8560, p);
    uint32_t r3 = g_read32(p + 4);
    uint32_t r = g_read32(r3);
    g_set_gpr(29, r);
    uint32_t q = g_read32(r + 4);
    g_set_gpr(27, q);
    g_charge(21);
    if (q == 0) {
        G_RETURN(r3);
    } else {
        g_charge(2);
        g_set_gpr(3, q);
        g_call(GET_FIELD5C_80041FB0);
        g_charge(8);
        uint32_t s = g_gpr(3);
        g_set_gpr(30, s);
        g_set_gpr(5, g_read32(r + 0x10));
        g_set_gpr(4, truncate_through_frame(r + 0x70, frame) & 0xFFFF);
        g_call(GET_WORD54_8005BE68);
        g_charge(2);
        uint32_t base = g_gpr(3);
        g_set_gpr(31, base);
        if (base != 0) {
            g_charge(2);
            g_set_gpr(3, q);
            g_call(GET_BYTE89_80041FD8);
            g_charge(2);
            if ((int8_t)g_gpr(3) > 0) {
                g_charge(1);
                for (;;) {
                    g_charge(4);
                    uint32_t pos = g_read8(r + 0x75);
                    g_set_gpr(5, pos);
                    if (g_read8(s + 0x5E) == pos) break;
                    g_charge(12);
                    uint32_t entry = base + pos * 0xC;
                    uint32_t time = g_read16(entry + 6);
                    uint32_t clock = truncate_through_frame(r + 0x70, frame) & 0xFFFF;
                    g_set_gpr(3, entry);
                    g_set_gpr(4, time);
                    if (!(time <= clock)) {
                        g_charge(1);
                        break;
                    }
                    g_charge(4);
                    uint32_t counts = g_read32(r + 0x78);
                    g_set_gpr(6, counts);
                    uint32_t count = g_read8(counts + pos);
                    g_set_gpr(4, count);
                    if (count == 0) {
                        g_charge(3);
                        g_set_gpr(5, p);
                        g_set_gpr(4, 0);
                        g_call_from(ACT_ON_ENTRY_8005A474, 0x8005A1D0);
                        g_charge(6);
                        g_set_gpr(3, base + g_read8(r + 0x75) * 0xC);
                        g_call_from(ENTRY_RECORD_BYTE7_8005A838, 0x8005A1E0);
                        g_charge(4);
                        uint32_t at = g_read32(r + 0x78);
                        g_set_gpr(4, at);
                        g_write8(at + g_read8(r + 0x75), (uint8_t)g_gpr(3));
                    } else {
                        g_charge(2);
                        if (count != 0xFF) {
                            g_charge(2);
                            g_write8(counts + pos, (uint8_t)(count - 1));
                        }
                    }
                    g_charge(3);
                    uint32_t now = g_read8(r + 0x75);
                    g_set_gpr(3, now);
                    g_write8(r + 0x75, (uint8_t)(now + 1));
                }
            } else {
                for (;;) {
                    g_charge(3);
                    uint32_t pos = g_read8(r + 0x75);
                    g_set_gpr(5, pos);
                    if (pos == 0xFF) break;
                    g_charge(12);
                    uint32_t entry = base + pos * 0xC;
                    uint32_t time = g_read16(entry + 6);
                    uint32_t clock = truncate_through_frame(r + 0x70, frame) & 0xFFFF;
                    g_set_gpr(3, entry);
                    g_set_gpr(4, time);
                    if (!(time >= clock)) break;
                    g_charge(4);
                    uint32_t counts = g_read32(r + 0x78);
                    g_set_gpr(6, counts);
                    uint32_t count = g_read8(counts + pos);
                    g_set_gpr(4, count);
                    if (count == 0) {
                        g_charge(3);
                        g_set_gpr(5, p);
                        g_set_gpr(4, 1);
                        g_call_from(ACT_ON_ENTRY_8005A474, 0x8005A268);
                        g_charge(6);
                        g_set_gpr(3, base + g_read8(r + 0x75) * 0xC);
                        g_call_from(ENTRY_RECORD_BYTE7_8005A838, 0x8005A278);
                        g_charge(4);
                        uint32_t at = g_read32(r + 0x78);
                        g_set_gpr(4, at);
                        g_write8(at + g_read8(r + 0x75), (uint8_t)g_gpr(3));
                    } else {
                        g_charge(2);
                        if (count != 0xFF) {
                            g_charge(2);
                            g_write8(counts + pos, (uint8_t)(count - 1));
                        }
                    }
                    g_charge(3);
                    uint32_t now = g_read8(r + 0x75);
                    g_set_gpr(3, now);
                    g_write8(r + 0x75, (uint8_t)(now - 1));
                }
            }
        }
    }
    g_charge(16);
    for (int n = 27; n <= 31; n++) load_reg(n, frame + 0x1C + 4 * (uint32_t)(n - 27));
    g_set_gpr(1, sp);
}

// 8005A2F0 (p): as 8005A148, but all at once: the clock (the single at r + 0x70
// truncated, minus 1) picks base = GetWord54_8005BE68 (s, clock, r5 = the word at
// r + 0x10); then, when the signed byte GetByte89_80041FD8 (q) is positive, every entry
// from the position (the byte at r + 0x75, signed) up to the byte at s + 0x5E (compared
// signed) is handled as in 8005A148 with 8005A474 (entry, 0, p), and the position is set
// to 0; otherwise, unless the position is 0xFF, every entry from it down to 0 with
// 8005A474 (entry, 1, p); then the position = the byte at s + 0x5E - 1. The entries'
// times are not looked at. Caller: 80055E9C (in 80055D88). Frame 0x30: r26-r31 by stmw
// at +0x18 (r26 = the index, r27 = q, then the entry; r28 = base, then the index
// sign-extended; r29 = p, r30 = r, r31 = s), the conversion's two words at +8. Float
// registers: f0 = the conversion (first half) over the loaded single (second half), set
// before 8005BE68. r3 as the original leaves it (declared INT).
void RunAllEntries_8005A2F0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    for (int n = 26; n <= 31; n++) save_reg(n, frame + 0x18 + 4 * (uint32_t)(n - 26));
    g_set_gpr(29, p);
    g_write32(WORD_805D8560, p);
    uint32_t r3 = g_read32(p + 4);
    uint32_t r = g_read32(r3);
    g_set_gpr(30, r);
    uint32_t q = g_read32(r + 4);
    g_set_gpr(27, q);
    g_charge(21);
    if (q == 0) {
        G_RETURN(r3);
    } else {
        g_charge(2);
        g_set_gpr(3, q);
        g_call(GET_FIELD5C_80041FB0);
        g_charge(9);
        uint32_t s = g_gpr(3);
        g_set_gpr(31, s);
        g_set_gpr(5, g_read32(r + 0x10));
        g_set_gpr(4, (truncate_through_frame(r + 0x70, frame) & 0xFFFF) - 1);
        g_call(GET_WORD54_8005BE68);
        g_charge(2);
        uint32_t base = g_gpr(3);
        g_set_gpr(28, base);
        if (base != 0) {
            g_charge(2);
            g_set_gpr(3, q);
            g_call(GET_BYTE89_80041FD8);
            g_charge(2);
            if ((int8_t)g_gpr(3) > 0) {
                g_charge(7);
                uint32_t i = (uint32_t)(int32_t)(int8_t)g_read8(r + 0x75);
                uint32_t entry = base + i * 0xC;
                for (;;) {
                    g_set_gpr(26, i);
                    g_set_gpr(27, entry);
                    g_charge(4);
                    uint32_t end = g_read8(s + 0x5E);
                    g_set_gpr(3, (uint32_t)(int32_t)(int8_t)i);
                    if (!((int32_t)(int8_t)i < (int32_t)end)) break;
                    g_charge(5);
                    uint32_t counts = g_read32(r + 0x78);
                    g_set_gpr(3, counts);
                    uint32_t at = (uint32_t)(int32_t)(int8_t)i;
                    g_set_gpr(28, at);
                    uint32_t count = g_read8(counts + at);
                    g_set_gpr(4, count);
                    if (count == 0) {
                        g_charge(4);
                        g_set_gpr(3, entry);
                        g_set_gpr(5, p);
                        g_set_gpr(4, 0);
                        g_call_from(ACT_ON_ENTRY_8005A474, 0x8005A394);
                        g_charge(2);
                        g_set_gpr(3, entry);
                        g_call_from(ENTRY_RECORD_BYTE7_8005A838, 0x8005A39C);
                        g_charge(3);
                        uint32_t w = g_read32(r + 0x78);
                        g_set_gpr(4, w);
                        g_write8(w + at, (uint8_t)g_gpr(3));
                    } else {
                        g_charge(2);
                        if (count != 0xFF) {
                            g_charge(2);
                            g_write8(counts + at, (uint8_t)(count - 1));
                        }
                    }
                    g_charge(2);
                    entry += 0xC;
                    i += 1;
                }
                g_charge(3);
                g_write8(r + 0x75, 0);
            } else {
                g_charge(3);
                uint32_t pos = g_read8(r + 0x75);
                if (pos != 0xFF) {
                    g_charge(6);
                    uint32_t i = (uint32_t)(int32_t)(int8_t)pos;
                    uint32_t entry = base + i * 0xC;
                    for (;;) {
                        g_set_gpr(26, i);
                        g_set_gpr(27, entry);
                        g_charge(2);
                        if ((int8_t)i < 0) break;
                        g_charge(5);
                        uint32_t counts = g_read32(r + 0x78);
                        g_set_gpr(3, counts);
                        uint32_t at = (uint32_t)(int32_t)(int8_t)i;
                        g_set_gpr(28, at);
                        uint32_t count = g_read8(counts + at);
                        g_set_gpr(4, count);
                        if (count == 0) {
                            g_charge(4);
                            g_set_gpr(3, entry);
                            g_set_gpr(5, p);
                            g_set_gpr(4, 1);
                            g_call_from(ACT_ON_ENTRY_8005A474, 0x8005A41C);
                            g_charge(2);
                            g_set_gpr(3, entry);
                            g_call_from(ENTRY_RECORD_BYTE7_8005A838, 0x8005A424);
                            g_charge(3);
                            uint32_t w = g_read32(r + 0x78);
                            g_set_gpr(4, w);
                            g_write8(w + at, (uint8_t)g_gpr(3));
                        } else {
                            g_charge(2);
                            if (count != 0xFF) {
                                g_charge(2);
                                g_write8(counts + at, (uint8_t)(count - 1));
                            }
                        }
                        g_charge(2);
                        entry -= 0xC;
                        i -= 1;
                    }
                }
                g_charge(3);
                uint32_t last = g_read8(s + 0x5E);
                g_set_gpr(3, last);
                g_write8(r + 0x75, (uint8_t)(last - 1));
            }
        }
    }
    g_charge(16);
    for (int n = 26; n <= 31; n++) load_reg(n, frame + 0x18 + 4 * (uint32_t)(n - 26));
    g_set_gpr(1, sp);
}

// 80058224 (p, n): r = the word at the word at p + 4; picks a frame number k: when n's
// low halfword is 0x8000, Random_InRange_8008E964 (the word at 805D86F4, 0, count - 1)
// sign-extended, count being the halfword at +0x50 of the word at (the word at r + 4) +
// 0x5C; otherwise n (signed, 16 bits) made 0 when negative and count - 1 when not below
// count. Then the single at r + 0x8C = k, the single at r + 0xD4 = k - 1 (made from the
// integers through the frame, as the compiler does: 0x43300000 over k ^ 0x80000000 at
// frame + 8, minus the double at 805DA300); the byte at r + 0xF1 = 1, the word at r + 0x88
// = the word at r + 4, the bytes at r + 0x91 and r + 0x90 = 0. When the byte b at r +
// 0xF0 is 0, b = the low byte of GetByte89_80041FD8 (the word at r + 4) and
// RescaleByByteF0_800471A0 (r, b). Then the word at r + 0xC8 = the word at 803E7C78 -
// k * 1000 / b (signed; 0 when negative), the word at r + 0xD0 = the word at 803E7C78
// - 1000 / b; 80055D88 (p, 0, 0, r6 = 1000 / b); RescaleByByteF0_800471A0 (r, the
// byte at r + 0xF0 as first read). That this sets an animation to frame k at a rate of
// b frames a second is a guess. Callers: 80052E00, 800547BC, 8012E2B4, 8012E2C8.
// Frame 0x30: r27-r31 by stmw at +0x1C (r27 = k, r28 = p, r29 = b, r30 = r, r31 = the
// first byte), the four words at +8 to +0x14. Float registers: f2 = the double at
// 805DA300 (first half), f1 = k and f0 = k - 1 as singles (both halves), set before the
// calls that follow. Time: 25; 5 and 2 around the random call, or 2 + 2 (negative), or
// 2 + 3 (+ 2 when clamped); 25; 2 and 4 around the two calls when the byte is 0; 49
// (two divisions), 1 more when clamped, 49, 3, 16.
void SetAnimationFrame_80058224(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    for (int i = 27; i <= 31; i++) save_reg(i, frame + 0x1C + 4 * (uint32_t)(i - 27));
    g_set_gpr(28, p);
    uint32_t r = g_read32(g_read32(p + 4));
    g_set_gpr(30, r);
    uint32_t q = g_read32(r + 4);
    uint32_t first = g_read8(r + 0xF0);
    g_set_gpr(31, first);
    uint32_t count = g_read16(g_read32(q + 0x5C) + 0x50);
    g_set_gpr(29, first);
    int32_t sn = (int16_t)n;
    uint32_t k;
    g_charge(25);
    if (sn == -0x8000) {
        g_charge(5);
        g_set_gpr(3, g_read32(WORD_805D86F4));
        g_set_gpr(5, count - 1);
        g_set_gpr(4, 0);
        g_call(RANDOM_IN_RANGE_8008E964);
        g_charge(2);
        k = (uint32_t)(int32_t)(int16_t)g_gpr(3);
    } else {
        g_charge(2);
        if (sn < 0) {
            g_charge(2);
            k = 0;
        } else {
            g_charge(3);
            k = n;
            if (!(sn < (int32_t)count)) {
                g_charge(2);
                k = (uint32_t)(int32_t)(int16_t)(count - 1);
            }
        }
    }
    uint32_t kk = (uint32_t)(int32_t)(int16_t)k;
    g_set_gpr(27, kk);
    g_charge(25);
    g_write32(frame + 8, 0x43300000);
    g_write32(frame + 0xC, kk ^ 0x80000000u);
    g_write32(frame + 0x14, (kk - 1) ^ 0x80000000u);
    double f1 = g_single((double)(int32_t)kk);
    g_write32(frame + 0x10, 0x43300000);
    double f0 = g_single((double)(int32_t)(kk - 1));
    g_set_fpr(2, double_from_bits(0x4330000080000000ull));
    g_set_fpr_single(1, f1);
    g_set_fpr_single(0, f0);
    g_write32(r + 0x8C, float_bits((float)f1));
    g_write32(r + 0xD4, float_bits((float)f0));
    g_write8(r + 0xF1, 1);
    g_write32(r + 0x88, g_read32(r + 4));
    g_write8(r + 0x91, 0);
    g_write8(r + 0x90, 0);
    uint32_t b = first;
    if (first == 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(r + 4));
        g_call(GET_BYTE89_80041FD8);
        g_charge(4);
        b = g_gpr(3) & 0xFF;
        g_set_gpr(29, b);
        g_set_gpr(3, r);
        g_set_gpr(4, b);
        g_call_from(RESCALE_BY_F0_800471A0, 0x80058318);
    }
    g_charge(49);
    uint32_t div = b & 0xFF;
    uint32_t step = divw((int32_t)(kk * 1000), (int32_t)div);
    uint32_t now = g_read32(CLOCK_803E7C0C + 0x6C);
    uint32_t start = now - step;
    if ((int32_t)start < 0) {
        g_charge(1);
        start = 0;
    }
    g_charge(49);
    g_write32(r + 0xC8, start);
    uint32_t one = divw(1000, (int32_t)div);
    g_set_gpr(6, one);
    g_set_gpr(3, p);
    uint32_t now2 = g_read32(CLOCK_803E7C0C + 0x6C);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0);
    g_write32(r + 0xD0, now2 - one);
    g_call(CALL_80055D88);
    g_charge(3);
    g_set_gpr(3, r);
    g_set_gpr(4, first);
    g_call_from(RESCALE_BY_F0_800471A0, 0x80058370);
    g_charge(16);
    for (int i = 27; i <= 31; i++) load_reg(i, frame + 0x1C + 4 * (uint32_t)(i - 27));
    g_set_gpr(1, sp);
}

// 8005C6DC (p, a, out) -> out or 0: s = Slot_Entry_8005E988 (the halfword at p + 0x5C);
// two entries of the table at 805D875C (0xE bytes): e1 at index (the halfword at +0x34
// of 8005AF98 (the halfwords at s and s + 4)) + the halfword at s + 4, e2 at the
// halfword at +0x34 of 8005AF98 (the halfword at s + 2, 0); 0 when the halfword at
// either is 0xFFFF. Else 8005B2BC fills frame + 0x28 and frame + 0x18 from the entries
// of 805D8768 (8 bytes) those halfwords name; t = a / the halfword at p + 0x50 (as
// singles, made through the frame at +0x38 and +0x40), and when t is not 0, t = t *
// ((t * w + 1) - w), w the single at s + 0xC; 8005B498 (frame + 8, frame + 0x28,
// frame + 0x18, f1 = t), then 8005B354 (out, frame + 8) and out is returned. By the
// shape a blend between two poses at t (a guess). Caller: 8005C850 (in 8005C810).
// Frame 0x60: r26-r31 by stmw at +0x48 (r26, r27 the two entries' offsets and the table
// address, r28 = p, r29 = a, r30 = out, r31 = s), temporaries at +8, +0x18, +0x28, the
// conversion words at +0x38-+0x44. Float registers: f3 = the double at 805DA368 (first
// half); f2, f1, f0 as singles (both halves): f2 = a or w, f1 = t, f0 = 0.0 or the
// bracket, set before 8005B498. Time: 19, 4, 10, 8 (3 more for the second test), then 2
// (none); 5, 6, 32, 5 when t is not 0, 4, 3, 1; 16.
void BlendSlotEntries_8005C6DC(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), out = G_ARG(2);
    uint32_t sp = enter_frame(0x60), frame = sp - 0x60;
    for (int i = 26; i <= 31; i++) save_reg(i, frame + 0x48 + 4 * (uint32_t)(i - 26));
    g_set_gpr(28, p);
    g_set_gpr(29, a);
    g_set_gpr(30, out);
    g_set_gpr(3, g_read16(p + 0x5C));
    g_charge(19);
    g_call(SLOT_ENTRY_8005E988);
    g_charge(4);
    uint32_t s = g_gpr(3);
    g_set_gpr(31, s);
    g_set_gpr(3, g_read16(s));
    g_set_gpr(4, g_read16(s + 4));
    g_call_from(LEVEL_ENTRY_8005AF98, 0x8005C70C);
    g_charge(10);
    uint32_t base1 = g_read16(g_gpr(3) + 0x34);
    g_set_gpr(4, 0);
    uint32_t idx1 = base1 + g_read16(s + 4);
    uint32_t table1 = g_read32(WORD_805D875C);
    g_set_gpr(27, table1);
    g_set_gpr(3, g_read16(s + 2));
    uint32_t off1 = idx1 * 0xE;
    g_set_gpr(26, off1);
    g_call_from(LEVEL_ENTRY_8005AF98, 0x8005C72C);
    g_charge(8);
    uint32_t base2 = g_read16(g_gpr(3) + 0x34);
    uint32_t k1 = g_read16(table1 + off1);
    uint32_t off2 = base2 * 0xE;
    g_set_gpr(27, off2);
    uint32_t table2 = g_read32(WORD_805D875C);
    g_set_gpr(26, table2);
    uint32_t k2 = 0;
    int none = k1 == 0xFFFF;
    if (!none) {
        g_charge(3);
        k2 = g_read16(table2 + off2);
        none = k2 == 0xFFFF;
    }
    uint32_t result;
    if (none) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(5);
        g_set_gpr(4, g_read32(WORD_805D8768) + ((k1 << 3) & 0x0007FFF8u));
        g_set_gpr(3, frame + 0x28);
        g_call_from(FROM_ENTRY_8005B2BC, 0x8005C76C);
        g_charge(6);
        k2 = g_read16(table2 + off2);
        g_set_gpr(3, frame + 0x18);
        g_set_gpr(4, g_read32(WORD_805D8768) + (k2 << 3));
        g_call_from(FROM_ENTRY_8005B2BC, 0x8005C784);
        g_charge(32);
        uint32_t frames = g_read16(p + 0x50);
        uint32_t low = a & 0xFFFF;
        g_write32(frame + 0x38, 0x43300000);
        g_write32(frame + 0x3C, low);
        g_write32(frame + 0x44, frames);
        g_write32(frame + 0x40, 0x43300000);
        double zero = load_single(ZERO_805DA358);
        double num = g_single((double)low);
        double den = g_single((double)frames);
        double t = g_single(num / den);
        double f2 = num, f0 = zero;
        if (!(zero == t)) {
            g_charge(5);
            double w = load_single(s + 0xC);
            double one = load_single(ONE_805DA35C);
            double bracket = g_fmadds((float)t, (float)w, (float)one);
            f0 = g_single(bracket - w);
            f2 = w;
            t = g_single(t * f0);
        }
        g_set_fpr(3, double_from_bits(0x4330000000000000ull));
        g_set_fpr_single(2, f2);
        g_set_fpr_single(1, t);
        g_set_fpr_single(0, f0);
        g_charge(4);
        g_set_gpr(3, frame + 8);
        g_set_gpr(4, frame + 0x28);
        g_set_gpr(5, frame + 0x18);
        g_call(BLEND_8005B498);
        g_charge(3);
        g_set_gpr(3, out);
        g_set_gpr(4, frame + 8);
        g_call(TO_OUT_8005B354);
        g_charge(1);
        result = out;
    }
    g_charge(16);
    for (int i = 26; i <= 31; i++) load_reg(i, frame + 0x48 + 4 * (uint32_t)(i - 26));
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// One pass of the loops of 8005E59C and 8005E6D4: c is a 0x10-byte entry whose halfword
// at +2 names a 0x8C-byte record of the table rt (0xFFFF: none); when the record's bytes
// at +0x89 and +0x8A are both 0, 8005DD88 (c, record, 0, h) is called, h being the
// halfword at map2 + 6 * (the halfword at map1 + 2 * (the halfword at c + 6 + base)).
// r5 is (h != 0xFFFF ? -1 : 0) & (h & 0x800, low byte), which is always 0. With
// `sets_r7` (8005E59C) the words at 805D8754 (map1) and 805D8760 (map2) are read in the
// pass and map2 is left in r7; otherwise they come from the caller. Time: 3, 7, 3, then
// `before` and the call. r3-r7 as the original sets them.
static void entry_pass(uint32_t c, uint32_t rt, uint32_t base, uint32_t map1,
                       uint32_t map2, uint32_t before, uint32_t site, int sets_r7) {
    g_charge(3);
    uint32_t i = g_read16(c + 2);
    if (i == 0xFFFF) return;
    g_charge(7);
    uint32_t rec = rt + i * 0x8C;
    g_set_gpr(4, rec);
    if (g_read8(rec + 0x89) != 0) return;
    g_charge(3);
    if (g_read8(rec + 0x8A) != 0) return;
    g_charge(before);
    uint32_t slot = g_read16(c + 6) + base;
    if (sets_r7) {
        map1 = g_read32(WORD_805D8754);
        map2 = g_read32(WORD_805D8760);
        g_set_gpr(6, map1);
        g_set_gpr(7, map2);
    }
    uint32_t m = g_read16(map1 + (slot << 1));
    uint32_t h = g_read16(map2 + m * 6);
    g_set_gpr(6, h);
    g_set_gpr(3, c);
    uint32_t mask = ((0xFFFFu - h) | (h - 0xFFFFu)) >> 31 ? 0xFFFFFFFFu : 0;
    g_set_gpr(5, (h & 0x800 & 0xFF) & mask);
    g_call_from(APPLY_8005DD88, site);
}

// 8005E59C (p, q, f1 = a frame number): n = f1 truncated (through frame + 8), low 16
// bits; nothing when n is not below the halfword at q + 0x50; when the byte at q + 0x5F
// is set, 8005E6D4 (p, q, n) as it comes; else a = 8005AF98 (the halfword at q + 0x5C,
// 0), the entry e of 805D875C at index (the halfword at a + 0x34 + n) * 0xE, and for each
// of the halfword at a + 0xE entries c of 805D8758 from (the halfword at a + 0x36) * 0x10
// on: entry_pass (c, the word at (the word at the word at p + 4) + 0x94, the halfword at
// e + 0xC, 805D8754, 805D8760). By the shape the parts of a pose at frame n being applied
// to their objects (a guess). Caller: 800557E4 (in 80054C94). Frame 0x30: r27-r31 by
// stmw at +0x1C (r27 = n's word, then c; r28 = the index; r29 = the halfword at e + 0xC;
// r30 = the record table; r31 = a), the conversion's words at +8. Float registers: f0 =
// the conversion (first half; the second is left), set at the start. Time: 21, then 3,
// 1 and 1 around 8005E6D4; 6, 16, then per entry entry_pass (22 before the call) and 4
// for the test; 16. r3 as the original leaves it (declared INT).
void ApplyPoseAtFrame_8005E59C(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x30;
    double x = g_fpr(1);
    uint64_t conv = fctiwz_bits(x);
    g_set_fpr(0, double_from_bits(conv));
    enter_frame(0x30);
    for (int i = 27; i <= 31; i++) save_reg(i, frame + 0x1C + 4 * (uint32_t)(i - 27));
    g_write32(frame + 8, (uint32_t)(conv >> 32));
    g_write32(frame + 0xC, (uint32_t)conv);
    uint32_t word = g_read32(frame + 0xC);
    g_set_gpr(27, word);
    uint32_t n = word & 0xFFFF;
    g_set_gpr(5, n);
    g_charge(21);
    if (n < g_read16(q + 0x50)) {
        g_charge(3);
        if (g_read8(q + 0x5F) != 0) {
            g_charge(1);
            g_call(POSE_FROM_SLOT_8005E6D4);
            g_charge(1);
        } else {
            g_charge(6);
            uint32_t w0 = g_read32(g_read32(p + 4));
            g_set_gpr(5, w0);
            uint32_t rt = g_read32(w0 + 0x94);
            g_set_gpr(30, rt);
            g_set_gpr(3, g_read16(q + 0x5C));
            g_set_gpr(4, 0);
            g_call(LEVEL_ENTRY_8005AF98);
            g_charge(16);
            uint32_t a = g_gpr(3);
            g_set_gpr(31, a);
            uint32_t base = g_read16(a + 0x34);
            g_set_gpr(28, 0);
            uint32_t first = g_read16(a + 0x36);
            uint32_t e = g_read32(WORD_805D875C) + (base + n) * 0xE;
            uint32_t c = g_read32(WORD_805D8758) + (first << 4);
            g_set_gpr(27, c);
            uint32_t slot_base = g_read16(e + 0xC);
            g_set_gpr(29, slot_base);
            for (uint32_t i = 0;; i++) {
                g_charge(4);
                uint32_t count = g_read16(a + 0xE);
                g_set_gpr(3, i & 0xFFFF);
                if (!((i & 0xFFFF) < count)) break;
                entry_pass(c, rt, slot_base, 0, 0, 22, 0x8005E6A4, 1);
                g_charge(2);
                c += 0x10;
                g_set_gpr(27, c);
                g_set_gpr(28, i + 1);
            }
        }
    }
    g_charge(16);
    for (int i = 27; i <= 31; i++) load_reg(i, frame + 0x1C + 4 * (uint32_t)(i - 27));
    g_set_gpr(1, sp);
}

// 8005E6D4 (p, q): as 8005E59C for an object whose byte at q + 0x5F is set: s =
// Slot_Entry_8005E988 (the halfword at q + 0x5C), a = 8005AF98 (the halfwords at s and
// s + 4), the entry e of 805D875C at index (the halfword at a + 0x34 + the halfword at
// s + 4) * 0xE, then the same loop over the halfword at a + 0xE entries of 805D8758 from
// (the halfword at a + 0x36) * 0x10, the words at 805D8754 and 805D8760 read once before
// it. Caller: 8005E5D4 (in 8005E59C). Frame 0x30: r25-r31 by stmw at +0x14 (r25 = s,
// then the word at 805D8760; r26 = the word at 805D8754; r27 = the index; r28 = c; r29 =
// the halfword at e + 0xC; r30 = the record table; r31 = a). Time: 19, 4, 18, then per
// entry entry_pass (20 before the call) and 4 for the test; 16. r3 as the original
// leaves it (declared INT).
void ApplyPoseFromSlot_8005E6D4(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    for (int i = 25; i <= 31; i++) save_reg(i, frame + 0x14 + 4 * (uint32_t)(i - 25));
    uint32_t w = g_read32(p + 4);
    g_set_gpr(5, w);
    g_set_gpr(3, g_read16(q + 0x5C));
    uint32_t w0 = g_read32(w);
    g_set_gpr(4, w0);
    uint32_t rt = g_read32(w0 + 0x94);
    g_set_gpr(30, rt);
    g_charge(19);
    g_call(SLOT_ENTRY_8005E988);
    g_charge(4);
    uint32_t s = g_gpr(3);
    g_set_gpr(25, s);
    g_set_gpr(3, g_read16(s));
    g_set_gpr(4, g_read16(s + 4));
    g_call(LEVEL_ENTRY_8005AF98);
    g_charge(18);
    uint32_t a = g_gpr(3);
    g_set_gpr(31, a);
    uint32_t idx = g_read16(s + 4);
    uint32_t base = g_read16(a + 0x34);
    g_set_gpr(27, 0);
    uint32_t first = g_read16(a + 0x36);
    uint32_t e = g_read32(WORD_805D875C) + (base + idx) * 0xE;
    uint32_t c = g_read32(WORD_805D8758) + (first << 4);
    uint32_t map1 = g_read32(WORD_805D8754);
    g_set_gpr(26, map1);
    uint32_t map2 = g_read32(WORD_805D8760);
    g_set_gpr(25, map2);
    uint32_t slot_base = g_read16(e + 0xC);
    g_set_gpr(29, slot_base);
    g_set_gpr(28, c);
    for (uint32_t i = 0;; i++) {
        g_charge(4);
        uint32_t count = g_read16(a + 0xE);
        g_set_gpr(3, i & 0xFFFF);
        if (!((i & 0xFFFF) < count)) break;
        entry_pass(c, rt, slot_base, map1, map2, 20, 0x8005E7B8, 0);
        g_charge(2);
        c += 0x10;
        g_set_gpr(28, c);
        g_set_gpr(27, i + 1);
    }
    g_charge(16);
    for (int i = 25; i <= 31; i++) load_reg(i, frame + 0x14 + 4 * (uint32_t)(i - 25));
    g_set_gpr(1, sp);
}
