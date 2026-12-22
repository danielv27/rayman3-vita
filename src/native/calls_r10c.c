// Functions of 80056CF4-8005FDE8 that call other game functions: copies into a record
// through the game's memory move, a walk of a record's children, a sweep of a table of
// 256 entries that frees the old ones, and the save and restore of the words that
// 8005F51C-8005F710 sum. What the records are is not known unless a comment says so.
// Callers named are all the direct callers (tools/blocks.py --callers).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each function builds the original's stack
// frame around its calls (back chain, return address, saved r29-r31 in their slots and
// holding during each call what the original has in them). Each callee gets the
// argument registers the original sets and the others as they stand. Where r3 is left
// at a callee's result, the function is listed INT: r3 is then the same as the
// original's without any work here.
#include "guest/guest.h"
#include "native.h"

enum {
    MEMMOVE_800031EC = 0x800031EC,          // (dst, src, n) -> dst: copies n bytes, overlap safe
    FREE_80010688 = 0x80010688,             // (p): not native; perhaps a free (a guess)
    GET_LOW16_805D84F4_80032BC0 = 0x80032BC0,  // native
    SET_80032D0C = 0x80032D0C,              // (half) not native
    WORD_TABLE_CONTAINS_8004DB58 = 0x8004DB58,  // native
    GET_FIELD04_04_20_8004ED7C = 0x8004ED7C,    // native
    INIT_TRANSFORMS_80056C04 = 0x80056C04,      // native
    RESET_RECORD_POOL_80056C84 = 0x80056C84,    // native
    CHILD_STEP_80057A84 = 0x80057A84,           // (child): not native
    KIND2_FIELD_B4_NON_ZERO_80058CDC = 0x80058CDC,  // native
    SUM_ENTRY_WORDS_8005F51C = 0x8005F51C,      // native
    SET_ENTRY_WORD4_AND_SUM_8005F5A0 = 0x8005F5A0,  // native: (which, value)
    SET_ENTRY_WORD0_8005F650 = 0x8005F650,      // native: (which, value)
    SUMMED_ENTRY_WORD_8005F66C = 0x8005F66C,    // native: (which) -> word
    ENTRY_WORD_8005F710 = 0x8005F710,           // native: (which) -> word
    RESET_WORDS_8009D47C = 0x8009D47C,          // native

    TOTAL_805D8700 = 0x805D8700,      // a running total 8005AD60 lowers (r13 - 0x6880)
    ENTRIES_80413DDC = 0x80413DDC,    // 256 entries of 12 bytes (8005AD60)
    ROWS_804DD598 = 0x804DD598,       // table of row addresses: sizes (8005AD60)
    ROWS_804DD728 = 0x804DD728,       // table of row addresses: cleared slots (8005AD60)
    SELECTED_805D71B8 = 0x805D71B8,   // r13 - 0x7DC8
    SAVED_SELECTED_805D71C0 = 0x805D71C0,  // r13 - 0x7DC0
    FLAG_805D8850 = 0x805D8850,       // r13 - 0x6730
    WORD_805D8854 = 0x805D8854,
    WORD_805D8858 = 0x805D8858,
    WORD_805D885C = 0x805D885C,
    WORD_805D8860 = 0x805D8860,
    SAVED_805D886C = 0x805D886C,
    SAVED_805D8870 = 0x805D8870,
    SAVED_805D8878 = 0x805D8878,
    SAVED_805D887C = 0x805D887C,
    WORD_805D88A4 = 0x805D88A4,       // r13 - 0x66DC
};

// stwu r1, -size(r1) and the return address at sp + 4; returns the caller's r1.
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

// 80056CF4 (): InitTransforms_80056C04, then ResetRecordPool_80056C84, with the
// registers as they stand (the second gets the first's r3). r3 is left as the second
// leaves it. Caller: 8003C44C (in 8003C160). Time: 4, the call, 1, the call, 5. Frame:
// 0x10 bytes, no saved register.
void InitTransformsAndResetPool_80056CF4(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(INIT_TRANSFORMS_80056C04);
    g_charge(1);
    g_call(RESET_RECORD_POOL_80056C84);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80057B28 (p): when bit 2 of GetField04_04_20 (p) is set, or else when the low byte of
// Kind2FieldB4NonZero_80058CDC (p) is not 0, each child c of p (the first the word at
// p + 8, the next the word at c + 0x14) gets the word at c + 0x1C = p and then 80057A84
// (c); the next child is read after that call. r3 is left as the last call leaves it.
// Callers: 80055988 (in 80054C94), 8005A668 (in 8005A474), 80112700 (in 80111FBC).
// Time: 7 before the first call; 2; when the bit is clear, 2 before the second call and
// 2, then 7 to return when its byte is 0; else 2, then for each child 2 + 3 before its
// call and 1 after, and 2 + 7 at the end. Frame: 0x10 bytes, r31 at + 0xC (the child
// during its call), r30 at + 8 (p during every call).
void UpdateChildrenIfActive_80057B28(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(7);
    g_call(GET_FIELD04_04_20_8004ED7C);
    g_charge(2);
    if ((g_gpr(3) & 2) == 0) {
        g_charge(2);
        g_set_gpr(3, p);
        g_call(KIND2_FIELD_B4_NON_ZERO_80058CDC);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) == 0) {
            load_reg(31, frame + 0xC);
            load_reg(30, frame + 8);
            g_set_gpr(1, sp);
            g_charge(7);
            return;
        }
    }
    g_charge(2);
    uint32_t child = g_read32(p + 8);
    for (;;) {
        g_charge(2);
        if (child == 0)
            break;
        g_charge(3);
        g_write32(child + 0x1C, p);
        g_set_gpr(3, child);
        g_set_gpr(31, child);
        g_call(CHILD_STEP_80057A84);
        g_charge(1);
        child = g_read32(child + 0x14);
    }
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 80059184 (obj, head, value): fills obj from the record whose address is the word at
// head, and makes obj + 0x118 the new word at head (so the words at head form a chain
// through + 0x118; a guess at their use). In order: the word at obj + 0x110 = head,
// + 0x114 = the word at head, + 0x140 = value; 0x10 bytes from the word at head (read
// again) moved to obj + 0x118; the word at obj + 0x118 = obj + 0x128; 0x18 bytes from
// the word at (the word at head) moved to obj + 0x128; the halfword at obj + 0x12C = 1;
// the words at obj + 0x108 = obj, + 0x10C = obj + 0x84, + 0x134 = obj + 0x108; 0x84 bytes
// from s moved to obj, s being the word at (the word at (X + 0xC)), X the word at (the
// word at head); then the word at head = obj + 0x118. All moves by memmove (800031EC).
// r3 is left as the last move leaves it (obj). Caller: 80059A4C (in 80059824). Time: 15
// before the first move, 6 before the second, 14 before the third, 9 after it. Frame:
// 0x10 bytes, r31 at + 0xC (head during the moves), r30 at + 8 (obj).
void FillRecordFromHead_80059184(void) {
    uint32_t obj = G_ARG(0), head = G_ARG(1), value = G_ARG(2);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(31, head);
    g_set_gpr(30, obj);
    g_charge(15);
    g_write32(obj + 0x110, head);
    g_write32(obj + 0x114, g_read32(head));
    g_write32(obj + 0x140, value);
    uint32_t src = g_read32(head);
    g_set_gpr(3, obj + 0x118);
    g_set_gpr(4, src);
    g_set_gpr(5, 0x10);
    g_call(MEMMOVE_800031EC);
    g_charge(6);
    g_write32(obj + 0x118, obj + 0x128);
    src = g_read32(g_read32(head));
    g_set_gpr(3, obj + 0x128);
    g_set_gpr(4, src);
    g_set_gpr(5, 0x18);
    g_call(MEMMOVE_800031EC);
    g_charge(14);
    g_write16(obj + 0x12C, 1);
    g_write32(obj + 0x108, obj);
    g_write32(obj + 0x10C, obj + 0x84);
    g_write32(obj + 0x134, obj + 0x108);
    uint32_t a = g_read32(head);
    uint32_t b = g_read32(a);
    uint32_t c = g_read32(b + 0xC);
    src = g_read32(c);
    g_set_gpr(3, obj);
    g_set_gpr(4, src);
    g_set_gpr(5, 0x84);
    g_call(MEMMOVE_800031EC);
    g_charge(9);
    g_write32(head, obj + 0x118);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80059230 (obj, count, both): moves count * 12 bytes to the word at obj from the word
// at c, and when both is not 0 another count * 12 bytes to the word at obj + 4 from the
// word at c + 4, c being the word at (the word at (X + 0xC)), X the word at (the word at
// obj + 0x114) (read again before the second move). Moves by memmove (800031EC); the first
// also gets r6 = the word at obj + 0x114, as the original leaves it. r3 is left as the
// last move leaves it. Caller: 80059A70 (in 80059824). Time: 19 before the first move
// (mulli counts 3), 2, then 8 before the second move when both is not 0, and 8. Frame:
// 0x20 bytes, r31 at + 0x1C (count * 12 during the moves), r30 at + 0x18 (both), r29
// at + 0x14 (obj).
void CopyTwelveByteRecords_80059230(void) {
    uint32_t obj = G_ARG(0), count = G_ARG(1), both = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    g_charge(19);
    uint32_t size = count * 0xC;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(31, size);
    g_set_gpr(30, both);
    g_set_gpr(29, obj);
    uint32_t t = g_read32(obj + 0x114);
    uint32_t dst = g_read32(obj);
    uint32_t a = g_read32(t);
    uint32_t b = g_read32(a + 0xC);
    uint32_t c = g_read32(b);
    uint32_t src = g_read32(c);
    g_set_gpr(3, dst);
    g_set_gpr(4, src);
    g_set_gpr(5, size);
    g_set_gpr(6, t);
    g_call(MEMMOVE_800031EC);
    g_charge(2);
    if (both != 0) {
        g_charge(8);
        t = g_read32(obj + 0x114);
        dst = g_read32(obj + 4);
        a = g_read32(t);
        b = g_read32(a + 0xC);
        c = g_read32(b);
        src = g_read32(c + 4);
        g_set_gpr(3, dst);
        g_set_gpr(4, src);
        g_set_gpr(5, size);
        g_call(MEMMOVE_800031EC);
    }
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 8005AD60 (limit): for each of the 256 entries of 12 bytes from 80413DDC whose halfword
// at + 0 (h) is not 0xFFFF and whose word at + 4 plus 0x40 is below limit (unsigned, 32
// bits): 80010688 (the word at + 8); the word at (row h of 804DD728) + 4 * k = 0, k the
// halfword at + 2; the word at 805D8700 is lowered by the word at (row h of 804DD598) +
// 4 * k (h and k read again); the halfword at + 0 = 0xFFFF. So it frees entries older
// than limit and takes their sizes off a total (a guess from the shape: the word at + 4
// looks like a time). r3 is left as the original leaves it: the new total after the
// last entry freed, or the word at + 4 of a later entry that was looked at and kept, or
// limit when no entry was looked at. Callers: 80035E4C (in 80035BD4), 8003C644 (in
// 8003C624), 80169458 (in 801693B4). Time: 10; for each entry 3, and 4 more when h is
// not 0xFFFF, and 2 before the call and 23 after it for an entry freed, then 4; 8 at the
// end. Frame: 0x20 bytes, r31 at + 0x1C (the entry during the call), r30 at + 0x18 (its
// index), r29 at + 0x14 (limit). 80010688 can switch threads (tools/g_call_check.py).
void FreeEntriesOlderThan_8005AD60(void) {
    uint32_t limit = G_ARG(0);
    uint32_t r3 = limit;
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, limit);
    g_charge(10);
    uint32_t e = ENTRIES_80413DDC;
    for (int n = 0; n < 0x100; n++, e += 0xC) {
        g_charge(3);
        if (g_read16(e) != 0xFFFF) {
            g_charge(4);
            uint32_t stamp = g_read32(e + 4);
            r3 = stamp;
            if (stamp + 0x40 < limit) {
                g_charge(2);
                g_set_gpr(3, g_read32(e + 8));
                g_set_gpr(31, e);
                g_set_gpr(30, (uint32_t)n);
                g_call(FREE_80010688);
                g_charge(23);
                uint32_t h = g_read16(e);
                uint32_t k = g_read16(e + 2);
                uint32_t row = g_read32(ROWS_804DD728 + (h << 2));
                g_write32(row + (k << 2), 0);
                h = g_read16(e);
                k = g_read16(e + 2);
                uint32_t total = g_read32(TOTAL_805D8700);
                uint32_t sizes = g_read32(ROWS_804DD598 + (h << 2));
                uint32_t size = g_read32(sizes + (k << 2));
                r3 = total - size;
                g_write16(e, 0xFFFF);
                g_write32(TOTAL_805D8700, r3);
            }
        }
        g_charge(4);
    }
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    g_charge(8);
    G_RETURN(r3);
}

// 8005F1B0 (p): h = the low 16 bits of GetWord805D84F4Low16_80032BC0 (p); then when the
// low byte of WordTable803F057C_Contains (p) is not 0, 80032D0C (0), else 80032D0C (h).
// r3 is left as 80032D0C leaves it. Callers: 80046AD8 (in 80046ABC), 8004A998 (in
// 8004A97C), 8004D21C (in 8004D208), 8004DBB0 (in 8004DB90), 8005F244 (in 8005F20C).
// Time: 7 before the first call, 3 before the second, 2, then 2 before the last call and
// 1 after it when the byte is not 0, or 2 before it when it is; 7. Frame: 0x10 bytes,
// r31 at + 0xC (h from the second call on), r30 at + 8 (p during every call). 80032D0C
// can switch threads (tools/g_call_check.py).
void SetFromWordOrZero_8005F1B0(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(7);
    g_call(GET_LOW16_805D84F4_80032BC0);
    g_charge(3);
    uint32_t h = g_gpr(3) & 0xFFFF;
    g_set_gpr(31, h);
    g_set_gpr(3, p);
    g_call(WORD_TABLE_CONTAINS_8004DB58);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(SET_80032D0C);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, h);
        g_call_from(SET_80032D0C, 0x8005F1F0);
    }
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    g_charge(7);
}

// 8005F724 (): SumEntryWords_8005F51C with the registers as they stand. Then, when the
// word at 805D8850 is not 0: the words at 805D8854 and 805D885C = the words at 805D8858
// and 805D8860; when the word at 805D8854 is above (unsigned) SummedEntryWord_8005F66C
// (s), s being the word at 805D71B8, SetEntryWord4AndSum_8005F5A0 (s read again, that
// word); likewise for entry 0 with the word at 805D885C. Then the words at 805D886C and
// 805D8870 = SummedEntryWord (0) and (s), 805D8878 and 805D887C = EntryWord_8005F710 (0)
// and (s), s read again before each call, and the word at 805D71C0 = s. 8005F7D0 puts
// these back. r3 is left as the last call leaves it. Each compare's word also goes to
// r4, as the original leaves it for the next call. Callers: 8003AD14 (in 8003ABB4),
// 800620B0 (in 8006209C), 800637EC (in 800636F4), 80064B20 (in 80064AFC), 80122FA8 (in
// 80122F98). Time: 4 before the first call, 3; when the word is not 0: 6 before the
// call, 3, 2 before the call when above, 2 before the call, 3, 2 before the call when
// above; then 2, 3, 3, 3 before the four calls and 8 at the end. Frame: 0x10 bytes, no
// saved register. Each call names its bl (g_call_from): all three callees are called
// from more than one place.
void SaveEntryWords_8005F724(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(SUM_ENTRY_WORDS_8005F51C);
    g_charge(3);
    if (g_read32(FLAG_805D8850) != 0) {
        g_charge(6);
        uint32_t w58 = g_read32(WORD_805D8858);
        uint32_t w60 = g_read32(WORD_805D8860);
        g_write32(WORD_805D8854, w58);
        uint32_t s = g_read32(SELECTED_805D71B8);
        g_write32(WORD_805D885C, w60);
        g_set_gpr(3, s);
        g_call_from(SUMMED_ENTRY_WORD_8005F66C, 0x8005F754);
        g_charge(3);
        uint32_t w = g_read32(WORD_805D8854);
        g_set_gpr(4, w);
        if (w > g_gpr(3)) {
            g_charge(2);
            g_set_gpr(3, g_read32(SELECTED_805D71B8));
            g_call_from(SET_ENTRY_WORD4_AND_SUM_8005F5A0, 0x8005F768);
        }
        g_charge(2);
        g_set_gpr(3, 0);
        g_call_from(SUMMED_ENTRY_WORD_8005F66C, 0x8005F770);
        g_charge(3);
        w = g_read32(WORD_805D885C);
        g_set_gpr(4, w);
        if (w > g_gpr(3)) {
            g_charge(2);
            g_set_gpr(3, 0);
            g_call_from(SET_ENTRY_WORD4_AND_SUM_8005F5A0, 0x8005F784);
        }
    }
    g_charge(2);
    g_set_gpr(3, 0);
    g_call_from(SUMMED_ENTRY_WORD_8005F66C, 0x8005F78C);
    g_charge(3);
    g_write32(SAVED_805D886C, g_gpr(3));
    g_set_gpr(3, g_read32(SELECTED_805D71B8));
    g_call_from(SUMMED_ENTRY_WORD_8005F66C, 0x8005F798);
    g_charge(3);
    g_write32(SAVED_805D8870, g_gpr(3));
    g_set_gpr(3, 0);
    g_call_from(ENTRY_WORD_8005F710, 0x8005F7A4);
    g_charge(3);
    g_write32(SAVED_805D8878, g_gpr(3));
    g_set_gpr(3, g_read32(SELECTED_805D71B8));
    g_call_from(ENTRY_WORD_8005F710, 0x8005F7B0);
    g_set_gpr(1, sp);
    g_charge(8);
    uint32_t s = g_read32(SELECTED_805D71B8);
    g_write32(SAVED_805D887C, g_gpr(3));
    g_write32(SAVED_SELECTED_805D71C0, s);
}

// 8005F7D0 (): puts back what 8005F724 saved. When the word at 805D8850 is not 0, the
// words at 805D8858 and 805D8860 = the words at 805D8854 and 805D885C. Then
// SetEntryWord4AndSum_8005F5A0 (0, the word at 805D886C) and (s, the word at 805D8870),
// SetEntryWord0_8005F650 (0, the word at 805D8878) and (s, the word at 805D887C), s the
// word at 805D71B8 read before each call that takes it; the word at 805D71B8 = the word
// at 805D71C0; SumEntryWords_8005F51C with the registers as they stand. r3 is left as
// that call leaves it. Callers: 800620FC (in 8006209C), 8011D578 (in 8011D340). Time: 6,
// 4 more when the word is not 0, 3 before each of the five calls and 5 at the end.
// Frame: 0x10 bytes, no saved register.
void RestoreEntryWords_8005F7D0(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if (g_read32(FLAG_805D8850) != 0) {
        g_charge(4);
        uint32_t w54 = g_read32(WORD_805D8854);
        uint32_t w5c = g_read32(WORD_805D885C);
        g_write32(WORD_805D8858, w54);
        g_write32(WORD_805D8860, w5c);
    }
    g_charge(3);
    g_set_gpr(4, g_read32(SAVED_805D886C));
    g_set_gpr(3, 0);
    g_call(SET_ENTRY_WORD4_AND_SUM_8005F5A0);
    g_charge(3);
    uint32_t s = g_read32(SELECTED_805D71B8);
    g_set_gpr(4, g_read32(SAVED_805D8870));
    g_set_gpr(3, s);
    g_call(SET_ENTRY_WORD4_AND_SUM_8005F5A0);
    g_charge(3);
    g_set_gpr(4, g_read32(SAVED_805D8878));
    g_set_gpr(3, 0);
    g_call(SET_ENTRY_WORD0_8005F650);
    g_charge(3);
    s = g_read32(SELECTED_805D71B8);
    g_set_gpr(4, g_read32(SAVED_805D887C));
    g_set_gpr(3, s);
    g_call(SET_ENTRY_WORD0_8005F650);
    g_charge(3);
    g_write32(SELECTED_805D71B8, g_read32(SAVED_SELECTED_805D71C0));
    g_call(SUM_ENTRY_WORDS_8005F51C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8005FDE8 (): ResetWords8B3C8B40_7430_749C_8009D47C with the registers as they stand,
// then the word at 805D88A4 = 1. r3 is left as that call leaves it. Caller: 80061A28 (in
// 8006183C). Time: 4 before the call, 7 after. Frame: 0x10 bytes, no saved register.
void ResetWordsAndSetFlag805D88A4_8005FDE8(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(RESET_WORDS_8009D47C);
    g_set_gpr(1, sp);
    g_charge(7);
    g_write32(WORD_805D88A4, 1);
}
