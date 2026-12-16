// Functions of 80103400-80116EA8 that call others: two that test a halfword of flags
// reached through a pointer, and five without a direct caller (reached through
// pointers). Those five take (a, src, out) or (unused, src): src points just past a
// 12-byte entry whose first word, at src - 0xC, is its kind (the entries of
// EntryAfterSubtreeCached_80116DF8, calls_r8e.c), and four of them fill the 16-byte
// output records of tagged_values_r8f.c (a value at +0, a tag at +0xC). That these are
// the nodes and values of a script interpreter is a guess; what the kinds, tags, flags
// and records are is not shown by this code.
//
// Several take an object from Pending805D9258_Take (flag, fallback, out), which stores
// it in a temporary in their frame. Those lower the stack pointer by their frame for all
// their calls, as the original has it, keep the temporary at its address (below the
// caller's stack pointer, dead after the return) and read it back from there; when the
// callee stores nothing the original reads what was there, and so does this code.
//
// Time: each block as the generated code charges it (tools/blocks.py); a callee passes
// its own time.
#include "guest/guest.h"
#include "native.h"

enum {
    INDEX_805D9260 = 0x805D9260,  // r13 - 0x5D20: a record number (as in calls_r8e.c)
    GET_WORD_4_8006C4CC = 0x8006C4CC,
    GET_WORD_0_8006C4D4 = 0x8006C4D4,
    NOT_NULL_NOT_CDCDCDCD_8006CC60 = 0x8006CC60,
    GET_WORD_4_8006CC8C = 0x8006CC8C,
    GET_HALF_2_8006CE34 = 0x8006CE34,
    GET_ENTRY_WORDS_2D8_80074960 = 0x80074960,
    CHAIN_WORD_148_800F0A20 = 0x800F0A20,
    HANDLER_TABLE_A_BYTE4_80106A80 = 0x80106A80,
    HANDLER_TABLE_B_BYTE4_80106B20 = 0x80106B20,
    GET_BYTE_1C_80111F6C = 0x80111F6C,
    ENTRY_AFTER_SUBTREE_CACHED_80116DF8 = 0x80116DF8,
    PENDING_TAKE_8011C920 = 0x8011C920,
};

// 80103400 (x, mask) -> 1 or 0: 0 when NotNullNotCDCDCDCD_8006CC60 (x) is 0 (called with
// r4 = mask as it came), or when v = GetWord4_8006CC8C (x) is -1; otherwise h =
// GetHalf2_8006CE34 (v) and the result is 1 when every bit of the low 16 bits of mask
// is set in the low 16 bits of h, else 0. So v points at something with a halfword of
// flags at +2. 11 direct callers: 801034B0 (in 80103480), six in 80104524 (801045D0 to
// 801046CC), four in 80105760 (8010582C to 80105880).
// Time: 8 before the first call; after it 2 + 2 + 7 when 0 (19 in all); else 2 before
// the second call, then 3 + 2 + 7 for -1; else 3 + 1 before the third and 6 + 7 after.
void Word4HalfFlagsHaveAll_80103400(void) {
    uint32_t x = G_ARG(0), mask = G_ARG(1);
    g_charge(8);
    g_set_gpr(3, x);
    g_set_gpr(4, mask);
    g_call(NOT_NULL_NOT_CDCDCDCD_8006CC60);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(2 + 7);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    g_set_gpr(3, x);
    g_call(GET_WORD_4_8006CC8C);
    uint32_t v = g_gpr(3);
    g_charge(3);
    if (v == 0xFFFFFFFFu) {
        g_charge(2 + 7);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_set_gpr(3, v);
    g_call(GET_HALF_2_8006CE34);
    uint32_t h = g_gpr(3);
    g_charge(6 + 7);
    uint32_t m = mask & 0xFFFF;
    G_RETURN((m & (h & 0xFFFF)) == m ? 1 : 0);
}

// 801042DC (a, src, out) -> src. kind = the word at src - 0xC (signed). The frame is
// 0x20 bytes, the temporary at +8. flag = HandlerTableA_Byte4_80106A80 (kind) (called
// with r4 = src and r5 = out as they came); Pending805D9258_Take (flag, a, temp); q =
// ChainWord148_800F0A20 (the word in temp). When q is 0 the word at out + 0 = 0.
// Otherwise, with w = the word at q + 4 (read for every kind), the word at out + 0 =
// 1 or 0 by kind: 0x1B: w bit 0 set; 0x1C: bit 2 (4); 0x1D: w is 0; 0x1E: bit 4 (0x10);
// 0x1F: bit 16 (0x10000); 0x20: bit 6 (0x40); any other kind 0. No tag is written.
// No direct caller.
// Time: 13, 3 and 2 before the three calls; after them 2 + 4 + 9 for q = 0 (33 in all);
// else 2 + 3, then by kind 7 (0x1E), 1 + 2 + 7 (0x20), 1 + 2 + 1 + 3 (above 0x20),
// 1 + 2 + 1 + 1 + 8 (0x1F), 1 + 2 + 7 (0x1C), 1 + 2 + 1 + 5 (0x1D), 1 + 2 + 1 + 2 + 7
// (0x1B), 1 + 2 + 1 + 2 + 1 + 3 (below 0x1B); then 9.
void TaggedValue_ChainFlagByKind_801042DC(void) {
    uint32_t a = G_ARG(0), src = G_ARG(1), out = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, temp = frame + 8;
    g_set_gpr(1, frame);  // this function's frame: the callees' go below it
    g_charge(13);
    int32_t kind = (int32_t)g_read32(src - 0xC);
    g_set_gpr(3, (uint32_t)kind);
    g_call(HANDLER_TABLE_A_BYTE4_80106A80);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, temp);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(temp));
    g_call(CHAIN_WORD_148_800F0A20);
    uint32_t q = g_gpr(3);
    g_set_gpr(1, sp);
    g_charge(2);
    if (q == 0) {
        g_charge(4 + 9);
        g_write32(out, 0);
        G_RETURN(src);
        return;
    }
    g_charge(3);
    uint32_t w = g_read32(q + 4);
    uint32_t value;
    if (kind == 0x1E) {
        g_charge(7);
        value = (w & 0x10) != 0;
    } else if (kind > 0x1E) {
        g_charge(1 + 2);
        if (kind == 0x20) {
            g_charge(7);
            value = (w & 0x40) != 0;
        } else if (kind > 0x20) {
            g_charge(1 + 3);
            value = 0;
        } else {
            g_charge(1 + 1 + 8);
            value = (w & 0x10000) != 0;
        }
    } else {
        g_charge(1 + 2);
        if (kind == 0x1C) {
            g_charge(7);
            value = (w & 4) != 0;
        } else if (kind > 0x1C) {
            g_charge(1 + 5);
            value = w == 0;
        } else if (kind >= 0x1B) {
            g_charge(1 + 2 + 7);
            value = (w & 1) != 0;
        } else {
            g_charge(1 + 2 + 1 + 3);
            value = 0;
        }
    }
    g_charge(9);
    g_write32(out, value);
    G_RETURN(src);
}

// 80107158 (unused, out) -> 1: GetEntryWords2D8_80074960 (the byte at 805D9260, temp)
// copies three words to a temporary in this function's frame (0x20 bytes, the temporary
// at +8); they are copied on to out + 0, + 4, + 8, word by word (each read, then
// written), and then the word at out + 0xC = 0x15 (the tag, as in
// TaggedValue_SetThreeWordsTag15 of tagged_values_from_pointer.c). The neighbour of
// TaggedValue_SetRecordFloat2E8_801072C0 (calls_r8e.c), which does the same with one
// float. r3 on entry is not read. No direct caller. Time: 8 before the call, 15 after.
void TaggedValue_SetRecordWords2D8_80107158(void) {
    uint32_t out = G_ARG(1);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, temp = frame + 8;
    g_charge(8);
    g_set_gpr(3, g_read8(INDEX_805D9260));
    g_set_gpr(4, temp);
    g_set_gpr(1, frame);  // this function's frame: the callee's goes below it
    g_call(GET_ENTRY_WORDS_2D8_80074960);
    g_set_gpr(1, sp);
    g_charge(15);
    g_write32(out + 0, g_read32(temp + 0));
    g_write32(out + 4, g_read32(temp + 4));
    g_write32(out + 8, g_read32(temp + 8));
    g_write32(out + 0xC, 0x15);
    G_RETURN(1);
}

// 8010EB40 (p) -> GetHalf2_8006CE34 (v), or 0: 0 when p is null; x = the word at p +
// 0x20; 0 when NotNullNotCDCDCDCD_8006CC60 (x) is 0; v = GetWord4_8006CC8C (x); 0 when v
// is 0 or -1; otherwise the halfword at v + 2 by the last call, returned as it comes
// (zero-extended). The same chain as 80103400 above, which tests the halfword against a
// mask. 7 direct callers: six in 8010EC10 (8010EC4C to 8010ECD0), 8010ED98 (in
// 8010ECF4).
// Time: 6 + 1 + 6 for null (13); else 3 before the first call; after it 2 + 1 + 6 for
// 0; else 2 before the second call, then 2 + 1 + 6 for v = 0, 2 + 3 + 1 + 6 for -1,
// else 2 + 3 + 1 before the third call and 1 + 6 after.
void Word20Word4Half2_8010EB40(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    if (p == 0) {
        g_charge(1 + 6);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    uint32_t x = g_read32(p + 0x20);
    g_set_gpr(3, x);
    g_call(NOT_NULL_NOT_CDCDCDCD_8006CC60);
    g_charge(2);
    if (g_gpr(3) == 0) {
        g_charge(1 + 6);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    g_set_gpr(3, x);
    g_call(GET_WORD_4_8006CC8C);
    uint32_t v = g_gpr(3);
    g_charge(2);
    if (v == 0) {
        g_charge(1 + 6);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    if (v == 0xFFFFFFFFu) {
        g_charge(1 + 6);
        G_RETURN(0);
        return;
    }
    g_charge(1);
    g_set_gpr(3, v);
    g_call(GET_HALF_2_8006CE34);
    g_charge(1 + 6);
}

// 8011047C (a, src, out) -> src. The frame is 0x20 bytes, the temporary at +8. flag =
// HandlerTableB_Byte4_80106B20 (0x3F) (called with r4 = src and r5 = out as they came);
// Pending805D9258_Take (flag, a, temp); r = GetWord4_8006C4CC (the word in temp). When
// the word at r + 8 is 0 nothing is written. Otherwise q = ChainWord148_800F0A20 (the
// word in temp, read again), and value = 0, or by kind (the word at src - 0xC, signed,
// read only when q is not 0), with w = the word at q + 4: 0x3F: the word at q + 0x54
// when w bit 0 is set; 0x40: the word at q + 0x7C when w bit 2 (4) is set; 0x41: the
// word at q + 0xF4 when w bit 4 (0x10) is set. Then the word at out + 0 = value and at
// out + 0xC = 0x1E (the tag of CopyWordTag1E_80135948 in tagged_values_r8f.c). No
// direct caller.
// Time: 13, 3 and 2 before the first three calls, 3 after; 2 + 9 when the word at r + 8
// is 0 (32 in all); else 2 before the fourth call and 2 after; then for q = 0 4 + 9;
// else 3, then by kind 4 (+ 2 for a word) for 0x40, 1 + 2 + 1 + 4 (+ 1) for 0x41,
// 1 + 2 for 0x42 and above, 1 + 2 + 4 (+ 2) for 0x3F, 1 + 2 + 1 below 0x3F; then 4 + 9.
void TaggedValue_ChainWordByKindTag1E_8011047C(void) {
    uint32_t a = G_ARG(0), src = G_ARG(1), out = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x20, temp = frame + 8;
    g_set_gpr(1, frame);  // this function's frame: the callees' go below it
    g_charge(13);
    g_set_gpr(3, 0x3F);
    g_call(HANDLER_TABLE_B_BYTE4_80106B20);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, temp);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(temp));
    g_call(GET_WORD_4_8006C4CC);
    uint32_t r = g_gpr(3);
    g_charge(3);
    if (g_read32(r + 8) == 0) {
        g_set_gpr(1, sp);
        g_charge(2 + 9);
        G_RETURN(src);
        return;
    }
    g_charge(2);
    g_set_gpr(3, g_read32(temp));
    g_call(CHAIN_WORD_148_800F0A20);
    uint32_t q = g_gpr(3);
    g_set_gpr(1, sp);
    g_charge(2);
    uint32_t value = 0;
    if (q != 0) {
        g_charge(3);
        int32_t kind = (int32_t)g_read32(src - 0xC);
        if (kind == 0x40) {
            g_charge(4);
            if ((g_read32(q + 4) & 4) == 4) {
                g_charge(2);
                value = g_read32(q + 0x7C);
            }
        } else if (kind > 0x40) {
            g_charge(1 + 2);
            if (kind < 0x42) {
                g_charge(1 + 4);
                if ((g_read32(q + 4) & 0x10) == 0x10) {
                    g_charge(1);
                    value = g_read32(q + 0xF4);
                }
            }
        } else {
            g_charge(1 + 2);
            if (kind >= 0x3F) {
                g_charge(4);
                if ((g_read32(q + 4) & 1) == 1) {
                    g_charge(2);
                    value = g_read32(q + 0x54);
                }
            } else {
                g_charge(1);
            }
        }
    }
    g_charge(4 + 9);
    g_write32(out + 0, value);
    g_write32(out + 0xC, 0x1E);
    G_RETURN(src);
}

// 80116010 (a, src, out) -> src. kind = the word at src - 0xC (signed). The frame is
// 0x30 bytes, the temporary at +8. flag = HandlerTableB_Byte4_80106B20 (kind) (called
// with r4 = src and r5 = out as they came); Pending805D9258_Take (flag, a, temp);
// r = GetWord4_8006C4CC (the word in temp, read again) when GetWord0_8006C4D4 (the word
// in temp) is 2 (compared unsigned), else 0. value = 0, or for kind 0xDD
// GetByte1C_80111F6C (the word at r + 4). For r = 0 that reads address 4, outside RAM:
// the original gets a logged 0 and goes on, and so does this code. Then the word at out
// + 0 = the low byte of value and at out + 0xC = 3. No direct caller.
// Time: 21 (stmw 11), 3 and 2 before the first three calls; after them 2, then 2 for a
// word not 2, or 2 before GetWord4; then 2, and 1 for a kind not 0xDD, or 2 before
// GetByte1C and 1 after; then 21 (lmw 11). So 54 without GetByte1C, 56 with it.
void TaggedValue_Byte1CTag3_80116010(void) {
    uint32_t a = G_ARG(0), src = G_ARG(1), out = G_ARG(2);
    uint32_t sp = g_gpr(1), frame = sp - 0x30, temp = frame + 8;
    g_set_gpr(1, frame);  // this function's frame: the callees' go below it
    g_charge(21);
    int32_t kind = (int32_t)g_read32(src - 0xC);
    g_set_gpr(3, (uint32_t)kind);
    g_call(HANDLER_TABLE_B_BYTE4_80106B20);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, temp);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(temp));
    g_call(GET_WORD_0_8006C4D4);
    g_charge(2);
    uint32_t r;
    if (g_gpr(3) != 2) {
        g_charge(2);
        r = 0;
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(temp));
        g_call(GET_WORD_4_8006C4CC);
        r = g_gpr(3);
    }
    g_charge(2);
    uint32_t value = 0;
    if (kind == 0xDD) {
        g_charge(2);
        g_set_gpr(3, g_read32(r + 4));
        g_call(GET_BYTE_1C_80111F6C);
        value = g_gpr(3);
        g_charge(1);
    } else {
        g_charge(1);
    }
    g_set_gpr(1, sp);
    g_charge(21);
    g_write32(out + 0, value & 0xFF);
    g_write32(out + 0xC, 3);
    G_RETURN(src);
}

// 80116E80 (unused, src) -> EntryAfterSubtreeCached_80116DF8 (src - 0xC, src - 0xC),
// returned as it comes: the entry before src is passed both as the owner and as the
// entry. No direct caller. Time: 6 before the call, 5 after.
void EntryAfterSubtreeCached_Self_80116E80(void) {
    uint32_t src = G_ARG(1);
    g_charge(6);
    g_set_gpr(3, src - 0xC);
    g_set_gpr(4, src - 0xC);
    g_call(ENTRY_AFTER_SUBTREE_CACHED_80116DF8);
    g_charge(5);
}
