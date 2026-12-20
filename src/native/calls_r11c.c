// Round 11 batch c: functions of 8004E02C-80074530 that call other game functions,
// native ones or not. What the records and globals are is not known unless a comment
// says so; names say what the code does.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3, `mullw` and
// `mulhw` 5, `divw`/`divwu` 40, `lmw`/`stmw` 11. Callers named are every direct `bl`
// site in the binary (tools/blocks.py --callers); "none" means the function is reached
// through a pointer only.
//
// Stack frames (since round 11): every function here builds its original's frame
// around its calls: the back chain at sp - size, the return address (g_lr()) at the
// caller's sp + 4, each register the original saves in its slot, r1 at the frame during
// the calls, and each saved register holding during every call what the original has in
// it; r1 and those registers are put back on every path. Each function's comment gives
// its frame. Each callee gets the argument registers as the original leaves them (the
// ones the original does not set are left as they came or as the previous callee left
// them, which g_call keeps). Every function is INT: r3 is left as the original leaves it
// on each path (mostly what the last callee left).
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    MEMSET_80003100 = 0x80003100,       // (to, byte, size): fills memory (by its use)
    MEMMOVE_800031EC = 0x800031EC,      // (to, from, size): copies, allowing overlap
    STRCPY_800186E8 = 0x800186E8,
    STRICMP_800270F0 = 0x800270F0,      // native: StrICmp_800270F0
    ADDRESS_803E7C0D_80031FE0 = 0x80031FE0,  // native
    LOOKUP_BY_ID_800466A0 = 0x800466A0,      // native
    CALLEE_8004C314 = 0x8004C314,
    RETURN64_8004E5A8 = 0x8004E5A8,          // native
    CALLEE_80054334 = 0x80054334,
    SELF_80057A84 = 0x80057A84,
    CALLEE_8005B164 = 0x8005B164,
    CALLS_800688A8 = 0x800688A8,             // this file
    INIT_BYTE_8006CD3C = 0x8006CD3C,         // native: InitByte805D7378_8006CD3C
    GET_WORD4_8006C4CC = 0x8006C4CC,         // native
    GET_WORD0_8006C4D4 = 0x8006C4D4,         // native
    CALLEE_8006E48C = 0x8006E48C,
    CALLEE_8006E8D4 = 0x8006E8D4,            // (record, a) -> a byte
    CALL_WITH_KIND_8006DEDC = 0x8006DEDC,    // native: CallWithKindByLevel_8006DEDC
    CLEAR_RECORD20_8006DF68 = 0x8006DF68,    // native
    CALLEE_8006ED84 = 0x8006ED84,
    CALLEE_8006EE18 = 0x8006EE18,
    MARK_IF_LISTED_8006F9C4 = 0x8006F9C4,    // native: MarkRecordIfListed_8006F9C4
    SELF_80070110 = 0x80070110,
    CALLEE_80070EA8 = 0x80070EA8,
    CALLEE_80075F08 = 0x80075F08,
    LIST_UNLINK_80091F10 = 0x80091F10,       // native: ListNode_Unlink_80091F10
    CALLEE_800921E4 = 0x800921E4,
    SET_WORD_805D8B5C_800973EC = 0x800973EC, // native
    SET_STATE6_80099708 = 0x80099708,        // native: SetWord805D8BA0State6_80099708
    CALLEE_8009A610 = 0x8009A610,
    RETURN_ZERO_8009C110 = 0x8009C110,       // native
    RETURN_ZERO_8009C118 = 0x8009C118,       // native
    SET_WORD_805D74D0_8009F4A0 = 0x8009F4A0, // native: CallSetWord805D74D0_8009F4A0
    NOTHING_80141538 = 0x80141538,           // native: does nothing

    ENTRIES_80427B98 = 0x80427B98,      // records of 0x250 bytes, indexed by a global
    RECORD_8042CC88 = 0x8042CC88,
    TABLE_8042EA08 = 0x8042EA08,        // records of 0x2E0 bytes, by a halfword
    SLOTS_8042F620 = 0x8042F620,        // slots of 0xFC bytes from +0x1F8
    NAMES_801FAB40 = 0x801FAB40,        // string addresses, a count at 805D7174
    NAMES_801FABCC = 0x801FABCC,        // twelve string addresses
    RECORD_803F2EA8 = 0x803F2EA8,
    BYTE_803E7C0C = 0x803E7C0C,

    WORD_805D7174 = 0x805D7174,         // r13 - 0x7E0C
    BYTES_805D7304 = 0x805D7304,        // r13 - 0x7C7C: three bytes
    BYTE_805D73A0 = 0x805D73A0,         // r13 - 0x7BE0
    WORD_805D85A0 = 0x805D85A0,         // r13 - 0x69E0
    WORD_805D8700 = 0x805D8700,         // r13 - 0x6880
    WORD_805D8704 = 0x805D8704,
    WORD_805D87E0 = 0x805D87E0,
    WORD_805D87E8 = 0x805D87E8,
    WORD_805D889C = 0x805D889C,
    INDEX_805D88D8 = 0x805D88D8,        // an index into ENTRIES_80427B98
    INDEX_805D88EC = 0x805D88EC,        // another index into ENTRIES_80427B98
    WORD_805D8958 = 0x805D8958,
    WORD_805D895C = 0x805D895C,
    WORD_805D8960 = 0x805D8960,
    WORD_805D8964 = 0x805D8964,
    FN_805D8988 = 0x805D8988,           // three function addresses (by their values)
    FN_805D898C = 0x805D898C,
    FN_805D8990 = 0x805D8990,
    COUNT_805D89B4 = 0x805D89B4,
    LAST_805D89B8 = 0x805D89B8,
    ZERO_805DA6F8 = 0x805DA6F8,         // the single 0.0 (.sdata2, r2 - 0x72E8)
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

// The original's prologue: `stwu r1, -size(r1)` (the back chain) and the link register
// saved at the caller's sp + 4. Returns the frame's address; r1 is set to it.
static uint32_t open_frame(uint32_t sp, uint32_t size) {
    uint32_t frame = sp - size;
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, frame);
    return frame;
}

// `stw rN, off(r1)` of the prologue.
static void save_reg(uint32_t frame, uint32_t off, int n) { g_write32(frame + off, g_gpr(n)); }

// 8004E02C (p): ListNode_Unlink_80091F10 (the word at +4 of the word at +0x20 of the
// word at p + 4); then, when the word at +0x1C of the word at p + 4 is not 0,
// 800921E4 (8004C314 (that word)). r3: 0 when that word is 0, else as 800921E4 leaves
// it. Callers: 8003194C, 8003C708, 8003F42C, 8003F4EC, 8004DE10, 8012E440, 8012E564,
// 8012EF74. Frame 0x10: r31 saved at +0xC, r31 = p during the calls. Time: 9, 4,
// 1 + 1 when the calls are made, 6.
void UnlinkThenRelease_8004E02C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31);
    g_charge(9);
    uint32_t frame = open_frame(sp, 0x10);
    save_reg(frame, 0xC, 31);
    g_set_gpr(31, p);
    g_set_gpr(3, g_read32(g_read32(g_read32(p + 4) + 0x20) + 4));
    g_call(LIST_UNLINK_80091F10);
    g_charge(4);
    uint32_t w = g_read32(g_read32(p + 4) + 0x1C);
    g_set_gpr(3, w);
    if (w != 0) {
        g_charge(1);
        g_call(CALLEE_8004C314);
        g_charge(1);
        g_call(CALLEE_800921E4);
    }
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8004ECFC (a, b): Return64_8004E5A8 (a, b) gives a size (64), then
// 800031EC (the word at a + 4, the word at b + 4, size): a copy of b's block into a's.
// r3 as 800031EC leaves it. Callers: none. Frame 0x10: r31 at +0xC (= b during the
// calls), r30 at +8 (= a). Time: 8, 4, 7.
void CopyBlockAt4_8004ECFC(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(8);
    uint32_t frame = open_frame(sp, 0x10);
    save_reg(frame, 0xC, 31);
    g_set_gpr(31, b);
    save_reg(frame, 0x8, 30);
    g_set_gpr(30, a);
    g_call(RETURN64_8004E5A8);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, g_read32(a + 4));
    g_set_gpr(4, g_read32(b + 4));
    g_call(MEMMOVE_800031EC);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 800543F8 (flag) -> a status: 0 when ReturnZero_8009C118 (flag) gives -1; else -1 when
// ReturnZero_8009C110 () gives a low byte of 0; else 1 when flag's low byte is 0; else
// -2 when 80054334 () gives a low byte of 0, and 1 otherwise. (Both "ReturnZero"
// callees return 0, so the calls in the runs return -1 after two calls.) Callers:
// 800538D0. Frame 0x10: r31 at +0xC (= 1 during every call), r30 at +8 (= flag).
// Time: 8, 2, then 2 (the -1 case) or 1 + call, 2, then 2 (low byte 0) or 2, then
// (flag's byte 0) or 1 + call, 2, 1 when that byte is 0; 8 at the end.
void CheckStatus_800543F8(void) {
    uint32_t flag = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(8);
    uint32_t frame = open_frame(sp, 0x10);
    save_reg(frame, 0xC, 31);
    g_set_gpr(31, 1);
    save_reg(frame, 0x8, 30);
    g_set_gpr(30, flag);
    g_call(RETURN_ZERO_8009C118);
    g_charge(2);
    uint32_t result = 1;
    if (g_gpr(3) == 0xFFFFFFFFu) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(1);
        g_call(RETURN_ZERO_8009C110);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            g_charge(2);
            result = 0xFFFFFFFFu;
        } else {
            g_charge(2);
            if ((flag & 0xFF) != 0) {
                g_charge(1);
                g_call(CALLEE_80054334);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) == 0) {
                    g_charge(1);
                    result = 0xFFFFFFFEu;
                }
            }
        }
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(8);
    G_RETURN(result);
}

// 80057A84 (node): when the word at node has any of bits 0x19: 80075F08 (the word at
// node + 0x24, the word at +0x24 of the word at node + 0x1C, the word at node + 0x20),
// then for each child in the list from the word at node + 8 (linked by +0x14): the
// child's +0x1C = node; when the child's +0x14 is not 0 and equals its +0x18, both are
// cleared; then 80057A84 (child), itself, and the next child is read from +0x14 after
// that call. A tree walk. r3: node when the bits are clear, else as the last callee
// leaves it. Callers: 800558D4, 80057AFC (itself), 80057B6C. Frame 0x20: r31 at +0x1C,
// r30 at +0x18, r29 at +0x14; r29 = node during every call, r30 and r31 as they came
// during 80075F08, r30 = the child and r31 = 0 during the recursive calls. Time: 10,
// then 8 (bits clear) or 5 + call, 1, 3; each child 2 (the test), 4, 3 when +0x14 is
// not 0, 2 when it equals +0x18, 2 + call, 1; the last test 2; 8 at the end.
void WalkChildren_80057A84(void) {
    uint32_t node = G_ARG(0);
    uint32_t sp = g_gpr(1);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_charge(10);
    uint32_t frame = open_frame(sp, 0x20);
    save_reg(frame, 0x1C, 31);
    save_reg(frame, 0x18, 30);
    save_reg(frame, 0x14, 29);
    g_set_gpr(29, node);
    if ((g_read32(node) & 0x19) != 0) {
        g_charge(5);
        uint32_t r4 = g_read32(node + 0x1C);
        uint32_t r3 = g_read32(node + 0x24);
        r4 = g_read32(r4 + 0x24);
        uint32_t r5 = g_read32(node + 0x20);
        g_set_gpr(3, r3);
        g_set_gpr(4, r4);
        g_set_gpr(5, r5);
        g_call(CALLEE_80075F08);
        g_charge(1 + 3);
        uint32_t child = g_read32(node + 8);
        g_set_gpr(31, 0);
        g_set_gpr(30, child);
        for (;;) {
            g_charge(2);
            if (child == 0) break;
            g_charge(4);
            g_write32(child + 0x1C, node);
            uint32_t a = g_read32(child + 0x14);
            if (a != 0) {
                g_charge(3);
                if (a == g_read32(child + 0x18)) {
                    g_charge(2);
                    g_write32(child + 0x14, 0);
                    g_write32(child + 0x18, 0);
                }
            }
            g_charge(2);
            g_set_gpr(3, child);
            g_call(SELF_80057A84);
            g_charge(1);
            child = g_read32(child + 0x14);
            g_set_gpr(30, child);
        }
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 8005ACB8 (): 80003100 (80413DDC, 0xFF, 0xC00), a fill of 0xC00 bytes with 0xFF, then
// the words at 805D8700 and 805D8704 = 0. r3 as 80003100 leaves it. Callers: 8003C1D4.
// Frame 0x10, no saved registers. Time: 8, 8.
void ResetTable80413DDC_8005ACB8(void) {
    uint32_t sp = g_gpr(1);
    g_charge(8);
    open_frame(sp, 0x10);
    g_set_gpr(3, 0x80413DDC);
    g_set_gpr(4, 0xFF);
    g_set_gpr(5, 0xC00);
    g_call(MEMSET_80003100);
    g_charge(8);
    g_write32(WORD_805D8700, 0);
    g_write32(WORD_805D8704, 0);
    g_set_gpr(1, sp);
}

// 8005E8F0 (...): 8005B164 with the registers as they came; r3 as it leaves it.
// Callers: 8003BFD0. Frame 0x10, no saved registers. Time: 4, 5.
void Call8005B164_8005E8F0(void) {
    uint32_t sp = g_gpr(1);
    g_charge(4);
    open_frame(sp, 0x10);
    g_call(CALLEE_8005B164);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8005FEAC (name) -> 1 when StrICmp_800270F0 (one of the twelve strings whose addresses
// are at 801FABCC, name) gives 0 for one of them, tried in order, else 0. Callers:
// 80039798. Frame 0x20: r31 at +0x1C (= the table slot during each call), r30 at +0x18
// (= the slot's index), r29 at +0x14 (= 0), r28 at +0x10 (= name). Time: 12; each
// string 3 + call, 2, then 2 (found) or 4; 10 at the end.
void NameInTable801FABCC_8005FEAC(void) {
    uint32_t name = G_ARG(0);
    uint32_t sp = g_gpr(1);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29),
             saved28 = g_gpr(28);
    g_charge(12);
    uint32_t frame = open_frame(sp, 0x20);
    save_reg(frame, 0x1C, 31);
    g_set_gpr(31, NAMES_801FABCC);
    save_reg(frame, 0x18, 30);
    g_set_gpr(30, 0);
    save_reg(frame, 0x14, 29);
    g_set_gpr(29, 0);
    save_reg(frame, 0x10, 28);
    g_set_gpr(28, name);
    uint32_t found = 0;
    for (uint32_t i = 0; i < 12; i++) {
        uint32_t slot = NAMES_801FABCC + 4 * i;
        g_charge(3);
        g_set_gpr(3, g_read32(slot));
        g_set_gpr(4, name);
        g_call(STRICMP_800270F0);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_charge(2);
            found = 1;
            break;
        }
        g_charge(4);
        g_set_gpr(30, i + 1);
        g_set_gpr(31, slot + 4);
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(28, saved28);
    g_set_gpr(1, sp);
    g_charge(10);
    G_RETURN(found);
}

// One byte b scaled to b * 127 / 10 (signed division, truncated), as the original
// computes it with a multiply-high; *sign is the bit the original adds (0 here, the
// product never being negative).
static uint32_t scale_127_10(uint32_t b, uint32_t *sign) {
    int32_t x = (int32_t)(b * 127u);
    int32_t hi = (int32_t)(((int64_t)0x66666667 * (int64_t)x) >> 32);
    int32_t q = hi >> 2;
    *sign = (uint32_t)q >> 31;
    return (uint32_t)q + *sign;
}

// 800601B0 (): from the three bytes at 805D7304, each b made b * 127 / 10: the first
// to +0xB88 of the record at 803F2EA8, the second to +0xB80, +0xB8C and +0xB90, the
// third to +0xB84; then CallSetWord805D74D0_8009F4A0 with r3 = the first value (r4, r5
// and r6, r7 as the original leaves them: the sign bits, 803F2EA8, 0x66666667). Bytes
// 0..255 to 0..3238 (volumes of 0..127 tenths, a guess). r3 as the callee leaves it.
// Callers: 80060288, 800618BC. Frame 0x10, no saved registers. Time: 50, 5.
void ScaleThreeBytes_800601B0(void) {
    uint32_t sp = g_gpr(1);
    g_charge(50);
    open_frame(sp, 0x10);
    uint32_t s0, s1, s2;
    uint32_t v0 = scale_127_10(g_read8(BYTES_805D7304), &s0);
    g_write32(RECORD_803F2EA8 + 0xB88, v0);
    uint32_t v1 = scale_127_10(g_read8(BYTES_805D7304 + 1), &s1);
    g_write32(RECORD_803F2EA8 + 0xB80, v1);
    g_write32(RECORD_803F2EA8 + 0xB8C, v1);
    g_write32(RECORD_803F2EA8 + 0xB90, v1);
    uint32_t v2 = scale_127_10(g_read8(BYTES_805D7304 + 2), &s2);
    g_write32(RECORD_803F2EA8 + 0xB84, v2);
    g_set_gpr(3, v0);
    g_set_gpr(4, s2);
    g_set_gpr(5, s1);
    g_set_gpr(6, RECORD_803F2EA8);
    g_set_gpr(7, 0x66666667);
    g_call(SET_WORD_805D74D0_8009F4A0);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80063844 (): SetWord805D8BA0State6_80099708 (0), then 8009A610 (0). r3 as 8009A610
// leaves it. Callers: 8006346C, 8006405C, 80064180, 8006425C. Frame 0x10, no saved
// registers. Time: 5, 2, 5.
void TwoCallsWithZero_80063844(void) {
    uint32_t sp = g_gpr(1);
    g_charge(5);
    open_frame(sp, 0x10);
    g_set_gpr(3, 0);
    g_call(SET_STATE6_80099708);
    g_charge(2);
    g_set_gpr(3, 0);
    g_call(CALLEE_8009A610);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80064974 (): the word at 805D889C = 1; 805D895C, 805D8958 = 0; the words at +0x244,
// +0x248, +0x24C of the 0x250-byte entry of 80427B98 that the word at 805D88EC indexes
// = 0; 805D8960, 805D8964 = 0; then 800688A8 () with r3 = that entry, r4 = 80420000,
// r5 = 0 as the original leaves them. r3 as 800688A8 leaves it (1). Callers: 80063490,
// 8006459C, 80064634. Frame 0x10, no saved registers. Time: 21, 5.
void ResetEntryState_80064974(void) {
    uint32_t sp = g_gpr(1);
    g_charge(21);
    open_frame(sp, 0x10);
    uint32_t index = g_read32(INDEX_805D88EC);
    g_write32(WORD_805D889C, 1);
    g_write32(WORD_805D895C, 0);
    uint32_t entry = ENTRIES_80427B98 + index * 0x250;
    g_write32(WORD_805D8958, 0);
    g_write32(entry + 0x244, 0);
    g_write32(entry + 0x248, 0);
    g_write32(entry + 0x24C, 0);
    g_write32(WORD_805D8960, 0);
    g_write32(WORD_805D8964, 0);
    g_set_gpr(3, entry);
    g_set_gpr(4, 0x80420000);
    g_set_gpr(5, 0);
    g_call(CALLS_800688A8);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800649D0 (): in the 0x250-byte entry of 80427B98 that the word at 805D88D8 indexes,
// +0x244 and +0x248 = 2; then the string LookupById_800466A0 gives for the word at
// 8042CC88 + 0x168 is copied (800186E8, strcpy) to the entry's +0x3A, and the one it
// gives for the word at 8042CC88 + 0x164 to +0x6C. The index is read again before each
// copy. r3 as the last strcpy leaves it. Callers: 80060BBC. Frame 0x10, no saved
// registers. Time: 17, 10, 4, 10, 5.
void SetEntryNames_800649D0(void) {
    uint32_t sp = g_gpr(1);
    g_charge(17);
    open_frame(sp, 0x10);
    uint32_t index = g_read32(INDEX_805D88D8);
    uint32_t id = g_read32(RECORD_8042CC88 + 0x168);
    uint32_t offset = index * 0x250;
    uint32_t entry = ENTRIES_80427B98 + offset;
    g_write32(entry + 0x244, 2);
    g_write32(entry + 0x248, 2);
    g_set_gpr(3, id);
    g_set_gpr(4, entry);
    g_set_gpr(5, 2);
    g_set_gpr(6, offset);
    g_call(LOOKUP_BY_ID_800466A0);
    g_charge(10);
    offset = g_read32(INDEX_805D88D8) * 0x250;
    g_set_gpr(5, offset);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, ENTRIES_80427B98 + offset + 0x3A);
    g_call(STRCPY_800186E8);
    g_charge(4);
    g_set_gpr(3, g_read32(RECORD_8042CC88 + 0x164));
    g_call(LOOKUP_BY_ID_800466A0);
    g_charge(10);
    offset = g_read32(INDEX_805D88D8) * 0x250;
    g_set_gpr(5, offset);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, ENTRIES_80427B98 + offset + 0x6C);
    g_call(STRCPY_800186E8);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80064A7C () -> 1 when StrICmp_800270F0 (s, one of the strings whose addresses are at
// 801FAB40) gives 0 for one of the first n, n being the word at 805D7174 (read again
// for each test, compared signed), where s is Address803E7C0D_80031FE0 (); else 0.
// Callers: 80064B08. Frame 0x20: r31 at +0x1C (= the table slot during each StrICmp),
// r30 at +0x18 (= s), r29 at +0x14 (= the index); all three as they came during the
// first call. Time: 7, 5; each test 3, then 3 + call, 2, then 2 (found) or 2; 1 when
// none matches; 8 at the end.
void NameInTable801FAB40_80064A7C(void) {
    uint32_t sp = g_gpr(1);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_charge(7);
    uint32_t frame = open_frame(sp, 0x20);
    save_reg(frame, 0x1C, 31);
    save_reg(frame, 0x18, 30);
    save_reg(frame, 0x14, 29);
    g_call(ADDRESS_803E7C0D_80031FE0);
    g_charge(5);
    uint32_t s = g_gpr(3);
    g_set_gpr(29, 0);
    g_set_gpr(31, NAMES_801FAB40);
    g_set_gpr(30, s);
    uint32_t found = 0;
    for (uint32_t i = 0;; i++) {
        g_charge(3);
        if (!((int32_t)i < (int32_t)g_read32(WORD_805D7174))) {
            g_charge(1);
            break;
        }
        uint32_t slot = NAMES_801FAB40 + 4 * i;
        g_charge(3);
        g_set_gpr(4, g_read32(slot));
        g_set_gpr(3, s);
        g_call(STRICMP_800270F0);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_charge(2);
            found = 1;
            break;
        }
        g_charge(2);
        g_set_gpr(31, slot + 4);
        g_set_gpr(29, i + 1);
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    g_charge(8);
    G_RETURN(found);
}

// 800688A8 () -> 1: SetWord805D8B5C_800973EC (1), SetWord805D8BA0State6_80099708 (0),
// 8009A610 (0), then the word at 805D87E0 = 0 and 805D87E8 = 1. Callers: 800649BC.
// Frame 0x10, no saved registers. Time: 5, 2, 2, 10.
void ThreeCallsThenFlags_800688A8(void) {
    uint32_t sp = g_gpr(1);
    g_charge(5);
    open_frame(sp, 0x10);
    g_set_gpr(3, 1);
    g_call(SET_WORD_805D8B5C_800973EC);
    g_charge(2);
    g_set_gpr(3, 0);
    g_call(SET_STATE6_80099708);
    g_charge(2);
    g_set_gpr(3, 0);
    g_call(CALLEE_8009A610);
    g_set_gpr(1, sp);
    g_charge(10);
    g_write32(WORD_805D87E0, 0);
    g_write32(WORD_805D87E8, 1);
    G_RETURN(1);
}

// 8006CD6C (): the words at 805D8988, 805D8990 and 805D898C = 8006CDB0, 8006CDF4 and
// 8006CE08 (code addresses, handlers by the look of it), then InitByte805D7378_8006CD3C
// with r3 = 80070000, r4 = 8006CDF4, r5 = 8006CDB0 as the original leaves them. r3 as
// the callee leaves it. Callers: 8000F940. Frame 0x10, no saved registers. Time: 13, 5.
void SetHandlers_8006CD6C(void) {
    uint32_t sp = g_gpr(1);
    g_charge(13);
    open_frame(sp, 0x10);
    g_write32(FN_805D8988, 0x8006CDB0);
    g_write32(FN_805D8990, 0x8006CDF4);
    g_write32(FN_805D898C, 0x8006CE08);
    g_set_gpr(3, 0x80070000);
    g_set_gpr(4, 0x8006CDF4);
    g_set_gpr(5, 0x8006CDB0);
    g_call(INIT_BYTE_8006CD3C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8006EADC (a, rec): when a differs from the word at 805D89B8, that word = a and the
// count at 805D89B4 goes up by one. Then, when rec is not 0: with t the 0x2E0-byte
// record of 8042EA08 that the signed halfword at rec + 2 indexes, m = the largest byte
// 8006E8D4 (record, a) gives over the three 0x20-byte records at t and the twenty at
// t + 0x60 (as the original computes a maximum: a call, and when the running maximum is
// not larger, the same call again, whose byte is taken); then
// CallWithKindByLevel_8006DEDC (the count, that halfword, min(m, 255)); then for each
// of the three records r at t whose word at +4 is below a (unsigned) and whose word at
// +0 is not 0, ClearRecord20_8006DF68 (r). r3: the old count when the count changed
// and rec is 0, a when neither, else as the last callee leaves it. Callers: 800746A8.
// Frame 0x20: r26-r31 saved at +8..+0x1C (stmw); during the calls r30 = a, r31 = rec,
// r28 = t (the record being tested in the last loop), r29 = the record of the call
// (the loop index in the last loop), r27 = the loop index (20 after the second loop),
// r26 = the running maximum. Time: 19, 4 when the count changes, 2, then 16 (rec 0) or
// 11; per call of the first two loops 3 + call, 4, then 1 (larger) or 3 + call, 1;
// then 3; 3 per test of those loops, 3 between them; 6, 1 when m < 255, 2 + call, 2;
// the last loop 3 per test, 3, 3 when the word is below a, 2 + call when +0 is not 0,
// 2; 16 at the end.
void LevelOfRecords_8006EADC(void) {
    uint32_t a = G_ARG(0), rec = G_ARG(1);
    uint32_t sp = g_gpr(1);
    uint32_t saved[6];
    for (int n = 26; n <= 31; n++) saved[n - 26] = g_gpr(n);
    g_charge(19);
    uint32_t frame = open_frame(sp, 0x20);
    for (int n = 26; n <= 31; n++) save_reg(frame, 8 + 4 * (uint32_t)(n - 26), n);
    g_set_gpr(30, a);
    g_set_gpr(31, rec);
    if (a != g_read32(LAST_805D89B8)) {
        g_charge(4);
        uint32_t count = g_read32(COUNT_805D89B4);
        g_write32(LAST_805D89B8, a);
        g_write32(COUNT_805D89B4, count + 1);
        G_RETURN(count);
    }
    g_charge(2);
    if (rec != 0) {
        g_charge(11);
        int32_t kind = (int16_t)g_read16(rec + 2);
        uint32_t t = TABLE_8042EA08 + (uint32_t)kind * 0x2E0;
        int32_t max = 0;
        g_set_gpr(27, 0);
        g_set_gpr(26, 0);
        g_set_gpr(28, t);
        for (int pass = 0; pass < 2; pass++) {
            uint32_t first = pass == 0 ? t : t + 0x60;
            uint32_t count = pass == 0 ? 3 : 20;
            if (pass == 1) g_charge(3);
            for (uint32_t i = 0;; i++) {
                g_charge(3);
                if (!(i < count)) break;
                uint32_t r = first + 0x20 * i;
                g_set_gpr(29, r - (pass == 0 ? 0 : 0x60));
                g_charge(3);
                g_set_gpr(3, r);
                g_set_gpr(4, a);
                g_call(CALLEE_8006E8D4);
                g_charge(4);
                uint32_t value = g_gpr(3) & 0xFF;
                uint32_t r3;
                if (max > (int32_t)value) {
                    g_charge(1);
                    r3 = (uint32_t)max;
                } else {
                    g_charge(3);
                    g_set_gpr(3, r);
                    g_set_gpr(4, a);
                    g_call(CALLEE_8006E8D4);
                    g_charge(1);
                    r3 = g_gpr(3) & 0xFF;
                }
                g_charge(3);
                max = (int16_t)r3;
                g_set_gpr(26, (uint32_t)max);
                g_set_gpr(27, i + 1);
            }
            g_set_gpr(29, t);
            g_set_gpr(27, 0);
        }
        // After the second loop r27 stays 20 and r29 points past its records.
        g_set_gpr(27, 20);
        g_set_gpr(29, t + 20 * 0x20);
        g_charge(6);
        uint32_t level = max < 0xFF ? (uint32_t)max : 0xFF;
        if (max < 0xFF) g_charge(1);
        g_charge(2);
        g_set_gpr(3, g_read32(COUNT_805D89B4));
        g_set_gpr(4, (uint32_t)(int32_t)(int16_t)g_read16(rec + 2));
        g_set_gpr(5, level & 0xFF);
        g_call(CALL_WITH_KIND_8006DEDC);
        g_charge(2);
        g_set_gpr(29, 0);
        uint32_t r = t;
        for (uint32_t i = 0;; i++) {
            g_charge(3);
            if (!(i < 3)) break;
            g_charge(3);
            if (g_read32(r + 4) < a) {
                g_charge(3);
                if (g_read32(r) != 0) {
                    g_charge(2);
                    g_set_gpr(3, r);
                    g_call(CLEAR_RECORD20_8006DF68);
                }
            }
            g_charge(2);
            r += 0x20;
            g_set_gpr(28, r);
            g_set_gpr(29, i + 1);
        }
    } else {
        // nothing more: the epilogue below
    }
    for (int n = 26; n <= 31; n++) g_set_gpr(n, saved[n - 26]);
    g_set_gpr(1, sp);
    g_charge(16);
}

// 8006F5CC (rec) -> 8006EE18's result: 800031EC (the word at rec + 0xC, the word at
// rec + 8, 0x60), a copy of 0x60 bytes; then 8006EE18 and 8006ED84, each (the signed
// halfword at rec + 2, the word at rec + 8, the word at rec + 4), all read once before
// the first call. Callers: none. Frame 0x20: r31 at +0x1C (= the word at +8 during the
// calls), r30 at +0x18 (= the word at +4), r29 at +0x14 (= the halfword during the
// first two calls, 8006EE18's result during the last). Time: 13, 4, 6, 9.
void CopyThenTwoCalls_8006F5CC(void) {
    uint32_t rec = G_ARG(0);
    uint32_t sp = g_gpr(1);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29);
    g_charge(13);
    uint32_t frame = open_frame(sp, 0x20);
    save_reg(frame, 0x1C, 31);
    save_reg(frame, 0x18, 30);
    save_reg(frame, 0x14, 29);
    uint32_t w8 = g_read32(rec + 8);
    uint32_t w4 = g_read32(rec + 4);
    uint32_t h2 = (uint32_t)(int32_t)(int16_t)g_read16(rec + 2);
    uint32_t wc = g_read32(rec + 0xC);
    g_set_gpr(31, w8);
    g_set_gpr(30, w4);
    g_set_gpr(29, h2);
    g_set_gpr(3, wc);
    g_set_gpr(4, w8);
    g_set_gpr(5, 0x60);
    g_call(MEMMOVE_800031EC);
    g_charge(4);
    g_set_gpr(3, h2);
    g_set_gpr(4, w8);
    g_set_gpr(5, w4);
    g_call(CALLEE_8006EE18);
    g_charge(6);
    uint32_t result = g_gpr(3);
    g_set_gpr(3, h2);
    g_set_gpr(29, result);
    g_set_gpr(4, w8);
    g_set_gpr(5, w4);
    g_call(CALLEE_8006ED84);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(1, sp);
    g_charge(9);
    G_RETURN(result);
}

// 80070094 (): the byte at 805D73A0 = 1; a block of globals at 805D89D1-805D89FB is
// cleared (bytes 805D89D1, 805D89D8, 805D89F4-805D89F7 and words 805D89D4, 805D89DC,
// 805D89E0 = 0; the singles at 805D89E4, E8, EC, F0 and F8 = 0.0, the single at
// 805DA6F8); then, unless the byte at 803E7C0C is 7, 80070110 (the word at 805D85A0).
// r3: 1 when that byte is 7, else as 80070110 leaves it. Float registers: f0 = that
// single (both halves). Callers: 8003B9CC, 8003BC80. Frame 0x10, no saved registers.
// Time: 25, 2 + call, 5.
void ResetState_80070094(void) {
    uint32_t sp = g_gpr(1);
    g_charge(25);
    open_frame(sp, 0x10);
    double zero = load_single(ZERO_805DA6F8);
    uint32_t bits = g_read32(ZERO_805DA6F8);
    uint8_t mode = g_read8(BYTE_803E7C0C);
    g_write8(BYTE_805D73A0, 1);
    g_write8(0x805D89D1, 0);
    g_write32(0x805D89D4, 0);
    g_write8(0x805D89D8, 0);
    g_write32(0x805D89DC, 0);
    g_write32(0x805D89E0, 0);
    g_write32(0x805D89E4, bits);
    g_write32(0x805D89E8, bits);
    g_write32(0x805D89EC, bits);
    g_write32(0x805D89F0, bits);
    g_write8(0x805D89F4, 0);
    g_write8(0x805D89F5, 0);
    g_write8(0x805D89F6, 0);
    g_write8(0x805D89F7, 0);
    g_write32(0x805D89F8, bits);
    g_set_fpr_single(0, zero);
    G_RETURN(1);
    if (mode != 7) {
        g_charge(2);
        g_set_gpr(3, g_read32(WORD_805D85A0));
        g_set_gpr(4, 0);
        g_call(SELF_80070110);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80070110 (node): first 80070110 (child), itself, for each child in the list from the
// word at node + 8 (linked by +0x14, read after each call); then, when GetWord0_8006C4D4
// (node) is 0x20, with r = GetWord4_8006C4CC (node): when the word at r + 4 is not 0,
// 80070EA8 (r, 0), then the single at r + 0x14 = 0.0 (the single at 805DA6F8) and the
// word at r + 0x10 = -1; then Nothing_80141538 (r). r3 as the last callee leaves it.
// Float registers: f0 = that single (both halves) when it is stored, else untouched.
// Callers: 800700FC, 80070134 (itself). Frame 0x10: r31 at +0xC (= the child during the
// recursive calls, 0 during the two getters, r after), r30 at +8 (= node). Time: 8;
// each child 2 (the test), 2 + call, 1; 2 (the last test); 2 + call, 2, then 7 (not
// 0x20) or 2 + call, 4, then 2 + call, 4 when +4 is not 0; 2 + call; 7 at the end.
void ResetTree_80070110(void) {
    uint32_t node = G_ARG(0);
    uint32_t sp = g_gpr(1), saved31 = g_gpr(31), saved30 = g_gpr(30);
    g_charge(8);
    uint32_t frame = open_frame(sp, 0x10);
    save_reg(frame, 0xC, 31);
    save_reg(frame, 0x8, 30);
    g_set_gpr(30, node);
    uint32_t child = g_read32(node + 8);
    g_set_gpr(31, child);
    for (;;) {
        g_charge(2);
        if (child == 0) break;
        g_charge(2);
        g_set_gpr(3, child);
        g_call(SELF_80070110);
        g_charge(1);
        child = g_read32(child + 0x14);
        g_set_gpr(31, child);
    }
    g_charge(2);
    g_set_gpr(3, node);
    g_call(GET_WORD0_8006C4D4);
    g_charge(2);
    if (g_gpr(3) == 0x20) {
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_WORD4_8006C4CC);
        g_charge(4);
        uint32_t r = g_gpr(3);
        uint32_t w4 = g_read32(r + 4);
        g_set_gpr(31, r);
        if (w4 != 0) {
            g_charge(2);
            g_set_gpr(4, 0);
            g_call(CALLEE_80070EA8);
            g_charge(4);
            uint32_t bits = g_read32(ZERO_805DA6F8);
            g_set_fpr_single(0, load_single(ZERO_805DA6F8));
            g_write32(r + 0x14, bits);
            g_write32(r + 0x10, 0xFFFFFFFFu);
        }
        g_charge(2);
        g_set_gpr(3, r);
        g_call(NOTHING_80141538);
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80073E88 (): for the sixteen 0xFC-byte slots from 8042F620 + 0x1F8 (numbers 2-17),
// each whose byte at +4 is 1 gets 2 there, then MarkRecordIfListed_8006F9C4 (the slot's word at +8); when its result's low
// halfword is not 0, the byte at 8042F620 = 2. r3: 80430000 when no slot calls, else
// as the last call leaves it. Callers: 8012F2E0. Frame 0x20: r31 at +0x1C (= 2), r30 at
// +0x18 (= 8042F620), r29 at +0x14 (= the slot), r28 at +0x10 (= its number). Time: 12;
// per slot 3, 3 + call, 2, 1 when the result is not 0, 4; 9 at the end.
void MarkSlots_80073E88(void) {
    uint32_t sp = g_gpr(1);
    uint32_t saved31 = g_gpr(31), saved30 = g_gpr(30), saved29 = g_gpr(29),
             saved28 = g_gpr(28);
    g_charge(12);
    uint32_t frame = open_frame(sp, 0x20);
    G_RETURN(0x80430000);
    save_reg(frame, 0x1C, 31);
    g_set_gpr(31, 2);
    save_reg(frame, 0x18, 30);
    g_set_gpr(30, SLOTS_8042F620);
    save_reg(frame, 0x14, 29);
    save_reg(frame, 0x10, 28);
    for (uint32_t number = 2; number <= 0x11; number++) {
        uint32_t slot = SLOTS_8042F620 + 0x1F8 + (number - 2) * 0xFC;
        g_set_gpr(29, slot);
        g_set_gpr(28, number);
        g_charge(3);
        if (g_read8(slot + 4) == 1) {
            g_charge(3);
            g_write8(slot + 4, 2);
            g_set_gpr(3, g_read32(slot + 8));
            g_call(MARK_IF_LISTED_8006F9C4);
            g_charge(2);
            if ((uint16_t)g_gpr(3) != 0) {
                g_charge(1);
                g_write8(SLOTS_8042F620, 2);
            }
        }
        g_charge(4);
    }
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(29, saved29);
    g_set_gpr(28, saved28);
    g_set_gpr(1, sp);
    g_charge(9);
}

// 80074530 (a, n): 8006E48C (a, the word at +0x200 of the 0xFC-byte slot n (its low
// byte) from 8042F620). r3 as the callee leaves it. Callers: 80061BEC, 8010BAC4.
// Frame 0x10, no saved registers. Time: 12, 5.
void CallWithSlotWord_80074530(void) {
    uint32_t sp = g_gpr(1);
    g_charge(12);
    open_frame(sp, 0x10);
    uint32_t n = G_ARG(1) & 0xFF;
    g_set_gpr(4, g_read32(SLOTS_8042F620 + n * 0xFC + 0x200));
    g_call(CALLEE_8006E48C);
    g_set_gpr(1, sp);
    g_charge(5);
}
