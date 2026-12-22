// Four functions that call one native function each and test its result or their
// arguments around the call.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each builds the original's stack frame
// (docs/NATIVE.md, "The stack frame") on every path, also on one that makes no call:
// 0x10 bytes, the back chain at sp - 0x10 and the return address at sp + 4; 8013A740
// also saves r31 at sp - 4 and holds p in it during the call. r1 is at the frame during
// the calls and back on every return.
#include "guest/guest.h"
#include "native.h"

enum {
    RECORD68_ROW_WORD_801336B4 = 0x801336B4,  // (table, row) -> a word of the row
    LOOKUP_BY_ID_800466A0 = 0x800466A0,       // (id) -> object
    LIST_FIND_VALUE_80137A00 = 0x80137A00,    // (list, key, out) -> 0 or -1
    GET_HALF_5A_8013A0A8 = 0x8013A0A8,        // (p) -> the halfword at p + 0x5A
    LIMIT_803E7C78 = 0x803E7C78,              // a word (.data), +0x6C of 803E7C0C
};

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp. As in calls_r11d.c.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// 800EEA9C (row) -> 4 or 1: v = Record68_RowWord_801336B4 (0, row); returns 1 when the
// word at 803E7C78 is below v (unsigned), else 4, as a byte. No direct caller in the
// binary (reached through a pointer). What the word and the row are is not known.
// Time: 6 before the call; after it 12 when 4 is returned, 13 when 1.
void RowWordAboveLimit_800EEA9C(void) {
    uint32_t row = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, 0);
    g_set_gpr(4, row);
    g_call(RECORD68_ROW_WORD_801336B4);
    g_set_gpr(1, sp);
    uint32_t v = g_gpr(3);
    if (g_read32(LIMIT_803E7C78) >= v) {
        g_charge(12);
        G_RETURN(4);
    } else {
        g_charge(13);
        G_RETURN(1);
    }
}

// 800F05F0 (p) -> word: by the signed word at p + 0xC (a type, by its use): 9, the word
// at p + 0; 0x24, LookupById_800466A0 (the word at p + 0) as it comes, called with r4 =
// 0 as the original leaves it; anything else, 0. What p points to is not known; 56
// direct callers, the first 8003903C. Time: 15 for 9 and for other types; for 0x24, 11
// before the call and 7 after.
void ValueByType_800F05F0(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    int32_t type = (int32_t)g_read32(p + 0xC);
    if (type == 9) {
        g_charge(8);
        G_RETURN(g_read32(p + 0));
        g_set_gpr(1, sp);
        return;
    }
    if (type != 0x24) {
        g_charge(8);
        G_RETURN(0);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(4);
    g_set_gpr(3, g_read32(p + 0));
    g_set_gpr(4, 0);
    g_call(LOOKUP_BY_ID_800466A0);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80138C8C (p, key, out) -> result: -1 when p or key is null; otherwise
// List_FindValue_80137A00 (the word at p + 0x18, key, out) as it comes (r4 and r5
// passed on unchanged). Callers: 80137FF8, 801388D0, 80138B84, 80138BF0, 80138F24,
// 80138FC8, 801390B4. Time: 11 for a null p, 13 for a null key; 9 before the call and 6
// after it.
void FindInList18Checked_80138C8C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10);
    if (p == 0) {
        g_charge(11);
        G_RETURN(0xFFFFFFFFu);
        g_set_gpr(1, sp);
        return;
    }
    if (G_ARG(1) == 0) {
        g_charge(13);
        G_RETURN(0xFFFFFFFFu);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(9);
    g_set_gpr(3, g_read32(p + 0x18));
    g_call(LIST_FIND_VALUE_80137A00);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8013A740 (p) -> 1 or 0: h = GetHalf5A (p), called first even when p is null; returns
// 1 when p is not null and h has both bits 0x10 and 0x04 set, else 0. Caller: 80160480.
// Time: 6 before the call; after it 9 for a null p, 12 when the bits are not both set,
// 13 when they are.
void Half5AHasBits14_8013A740(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t saved31 = g_gpr(31);
    uint32_t sp = enter_frame(0x10);
    g_write32(sp - 4, saved31);
    g_set_gpr(31, p);
    g_call(GET_HALF_5A_8013A0A8);
    g_set_gpr(31, saved31);
    g_set_gpr(1, sp);
    uint32_t h = g_gpr(3);
    if (p == 0) {
        g_charge(9);
        G_RETURN(0);
        return;
    }
    if ((h & 0x14) == 0x14) {
        g_charge(13);
        G_RETURN(1);
    } else {
        g_charge(12);
        G_RETURN(0);
    }
}
