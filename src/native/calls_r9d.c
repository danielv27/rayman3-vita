// Functions of round 9 batch d, 80116EA8-80189890, that call other game functions (all
// of them native already): a value-and-type setter that may skip a subtree, a lookup in
// a table reached through two records, a point put through a transform or copied, two
// users of the table of records at 8050D040, and wrappers around the one-word helpers
// (like word_wrappers_r8g.c, with which they belong). What the records are is not known
// unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; the `mtlr` counts 2. Callers named are
// every direct `bl` site in the binary (tools/blocks.py --callers); "no direct caller"
// means reached through a pointer. Each function builds the original's stack frame
// (round 12): the back chain, the return address at the caller's sp + 4, the registers
// the original saves in their slots and holding the original's values during the calls,
// r1 at the frame during the calls; the temporary whose address goes to a callee in
// 801394FC sits at the original's address in that frame. None has a float instruction.
#include "guest/guest.h"
#include "native.h"

enum {
    ENTRY_AFTER_SUBTREE_80116DF8 = 0x80116DF8,  // (owner, entry) -> entry, cached skip
    GET_WORD4_8006C4CC = 0x8006C4CC,            // (p) -> the word at p + 4
    READ_WORD0_800FF5F8 = 0x800FF5F8,           // (p) -> the word at p
    GET_FIELD24_8007D8E8 = 0x8007D8E8,          // (p) -> the word at p + 0x24
    THROUGH_TRANSFORM_8007568C = 0x8007568C,    // (out, transform, in) -> r3 as it leaves it
    TABLE_8050D040_GET_8013C874 = 0x8013C874,   // (index) -> record
    TABLE_8050D040_SLOT60_8013C84C = 0x8013C84C,  // (index, slot) -> word at record + 0x60 + 4 * slot
    READ_WORD_80186988 = 0x80186988,            // (p) -> the word at p
    COPY_WORD_RETURN_P_80186BFC = 0x80186BFC,   // (p, src) -> p, the word at src to p
    READ_WORD_80188850 = 0x80188850,            // (p) -> the word at p
    READ_WORD_80188EE4 = 0x80188EE4,            // (p) -> the word at p
    STORE_WORD_801875A4 = 0x801875A4,           // (p, value): the word at p = value
    READ_WORD_80189484 = 0x80189484,            // (p) -> the word at p

    BYTE_805D7790 = 0x805D7790,  // .sdata, r13 - 0x77F0: a flag, read signed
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

// 80116EA8 (unused, entry, out) -> entry, or another entry. entry is a 12-byte entry of
// a table; when the word at entry - 0xC (the entry before it) is 0xE and the byte at
// 805D7790 is not 0, EntryAfterSubtreeCached_80116DF8 (entry - 0xC, entry - 0xC) is
// called (r3 and r4 both set so) and its result is returned instead. Either way the
// word at out = 0 and the word at out + 0xC = 0x14, in that order: out is a value-and-
// type record (as in calls_r8e.c, where 0x15 is the type of three floats), and 0x14
// would be a type whose value is 0; a guess. No direct caller. Time: 19 when the word
// is not 0xE, 22 when the byte is 0; else 14 before the call and 12 after. Frame 0x10
// bytes on every path: r31 saved at +0xC, r31 = out during the call.
void StoreType14SkipSubtree_80116EA8(void) {
    uint32_t entry = G_ARG(1), out = G_ARG(2);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    if ((int32_t)g_read32(entry - 0xC) != 0xE) {
        g_charge(8 + 11);
    } else if ((int8_t)g_read8(BYTE_805D7790) == 0) {
        g_charge(8 + 3 + 11);
    } else {
        g_charge(8 + 3 + 3);
        g_set_gpr(3, entry - 0xC);
        g_set_gpr(4, entry - 0xC);
        g_call(ENTRY_AFTER_SUBTREE_80116DF8);
        entry = g_gpr(3);
        g_charge(1 + 11);
    }
    g_write32(out + 0, 0);
    g_write32(out + 0xC, 0x14);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(entry);
}

// 801337F8 (index, obj) -> a word of a table. With q = ReadWord0_800FF5F8 (the word at
// GetWord4_8006C4CC (obj) + 0xC), m = the word at q + 4 when the byte at q + 0x14 is
// not 0, else the word at q + 8 (both helpers are called again, the same way, to get q
// back before m is read). With t = the word at m + 0x10: the result is the word at
// (the word at t) + 0x68 * (the byte at t + 6) + 12 * (index & 0xFF): a table of rows
// of 0x68 bytes, its row chosen by t and its 12-byte column by index. What the records
// are is not known. The first call has r3 = r4 = obj as the original has them.
// Callers: 800EE860 (in 800EE82C), 800EE964 (in 800EE944). Time: 9, call, 2, call, 3;
// then 2, call, 2, call, 2 with the byte not 0 or 1 with it 0; 19 at the end. Frame
// 0x10 bytes: r31 and r30 saved at +0xC and +8, holding obj and index during the calls;
// the second pair of calls is made from one of two places, by the byte.
void TableCellWord_801337F8(void) {
    uint32_t index = G_ARG(0), obj = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, obj);
    save_reg(30, frame + 8);
    g_set_gpr(30, index);
    g_charge(9);
    g_set_gpr(3, obj);
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call(READ_WORD0_800FF5F8);
    g_charge(3);
    uint32_t which = g_read8(g_gpr(3) + 0x14);
    g_charge(2);
    g_set_gpr(3, obj);
    g_call_from(GET_WORD4_8006C4CC, which != 0 ? 0x80133834 : 0x8013384C);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call_from(READ_WORD0_800FF5F8, which != 0 ? 0x8013383C : 0x80133854);
    uint32_t m;
    if (which != 0) {
        g_charge(2);
        m = g_read32(g_gpr(3) + 4);
    } else {
        g_charge(1);
        m = g_read32(g_gpr(3) + 8);
    }
    g_charge(19);
    uint32_t t = g_read32(m + 0x10);
    uint32_t column = (index & 0xFF) * 12;
    uint32_t row = g_read8(t + 6);
    uint32_t table = g_read32(t + 0);
    G_RETURN(g_read32(table + (row * 0x68 + column)));
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 801394FC (src, dst) -> r3 as below. With t = the word at src + 0x10: when t is 0 the
// three words at src are copied to dst (the first two read, then both written, then
// the third) and r3 is left at the first word, as the original leaves it. Otherwise
// the three words are copied to a temporary in the original's stack frame (r1 - 0x20 +
// 8), GetField24_8007D8E8 (t) is called twice (the first result is not used; r4 holds
// the first word of src for the first call, as in the original), and
// Vec3_ThroughTransformByKind_8007568C (dst, the word at t + 0x24, temporary) puts the
// point through that transform into dst, with r1 lowered by the frame (0x20) for the
// call; r3 is left as that callee leaves it. So the three words at src are a point and
// t an object whose word at +0x24 is its transform; a guess from the callees. 10 direct
// callers, the first 80041510. Time: 23 for the copy; else 17, call, 2, call, 4, call, 8.
// Frame 0x20 bytes on both paths: r31 and r30 saved at +0x1C and +0x18, holding dst and
// src during the calls; the temporary at +8.
void PointThroughTransformOrCopy_801394FC(void) {
    uint32_t src = G_ARG(0), dst = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20, temp = frame + 8;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, dst);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, src);
    uint32_t t = g_read32(src + 0x10);
    if (t == 0) {
        g_charge(10 + 6 + 7);
        uint32_t x = g_read32(src + 0), y = g_read32(src + 4);
        g_write32(dst + 0, x);
        g_write32(dst + 4, y);
        g_write32(dst + 8, g_read32(src + 8));
        G_RETURN(x);
        load_reg(31, frame + 0x1C);
        load_reg(30, frame + 0x18);
        g_set_gpr(1, sp);
        return;
    }
    g_charge(10 + 7);
    uint32_t x = g_read32(src + 0), y = g_read32(src + 4);
    g_write32(temp + 0, x);
    g_write32(temp + 4, y);
    g_write32(temp + 8, g_read32(src + 8));
    g_set_gpr(4, x);
    g_set_gpr(3, t);
    g_call(GET_FIELD24_8007D8E8);
    g_charge(2);
    g_set_gpr(3, g_read32(src + 0x10));
    g_call(GET_FIELD24_8007D8E8);
    g_charge(4);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, dst);
    g_set_gpr(5, temp);
    g_call(THROUGH_TRANSFORM_8007568C);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
    g_charge(1 + 7);
}

// 8013C7E0 (index, out) -> 1 or 0. With record = Table8050D040_Get (index) (called
// with r4 = out as it comes), finds the first of the 16 words at record + 0x60 that is
// 0: its number (0 to 15) is stored in the halfword at out and the result is 1; when
// none is 0 the halfword is set to -1 and the result is 0. So the words are 16 slots
// and this finds a free one (Table8050D040_GetSlot60 reads them); a guess. Caller:
// 8013CAD4 (in 8013CAA4, the only direct one). Time: 6 before the call, 2 after; per
// slot 3 for the count test and 3 for the word test, then 3 + 6 when it is 0 or 2 to
// step on; after 16 slots 3 for the last count test and 3 + 6. Frame 0x10 bytes: r31
// saved at +0xC, r31 = out during the call.
void Table8050D040_FindFreeSlot_8013C7E0(void) {
    uint32_t out = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    g_charge(6);
    g_call(TABLE_8050D040_GET_8013C874);
    uint32_t record = g_gpr(3);
    g_charge(2);
    uint32_t slot = 0;
    for (; slot < 16; slot++) {
        g_charge(3 + 3);
        if (g_read32(record + 0x60 + 4 * slot) == 0)
            break;
        g_charge(2);
    }
    if (slot < 16) {
        g_charge(3 + 6);
        g_write16(out, (uint16_t)slot);
        G_RETURN(1);
    } else {
        g_charge(3 + 3 + 6);
        g_write16(out, 0xFFFF);
        G_RETURN(0);
    }
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8013D0FC (unused, id, value) -> 1. id is read as a signed halfword and split into
// index = id / 16 and slot = id % 16 (both rounding towards zero, as C's / and %).
// Table8050D040_Get (index) is called first and its result not used (r4 is the id as
// it came, r5 value); then Table8050D040_GetSlot60 (index, slot) gives a pointer, and
// the word at that pointer + 0x68 = value. Callers: 8003E8B0 (in 8003E7EC), 8003EA40
// (in 8003E964). Time: 13 before the first call, 8 before the second, 10 after. Frame
// 0x20 bytes: r31, r30, r29 saved at +0x1C, +0x18, +0x14, holding id, index and value
// during the calls.
void Table8050D040_SetSlotWord68_8013D0FC(void) {
    int32_t id = (int16_t)G_ARG(1);
    uint32_t value = G_ARG(2);
    int32_t index = (int16_t)(id / 16);
    int32_t slot = (int16_t)(id % 16);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, (uint32_t)id);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, (uint32_t)index);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, value);
    g_charge(13);
    g_set_gpr(3, (uint32_t)index);
    g_call(TABLE_8050D040_GET_8013C874);
    g_charge(8);
    g_set_gpr(3, (uint32_t)index);
    g_set_gpr(4, (uint32_t)slot);
    g_call(TABLE_8050D040_SLOT60_8013C84C);
    g_charge(10);
    g_write32(g_gpr(3) + 0x68, value);
    G_RETURN(1);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// Calls `callee` with the registers as they came, then returns its r3 plus `add`:
// 4 before, 6 after (5 when nothing is added). Frame 0x10 bytes, no saved register.
static void call_and_add(uint32_t callee, uint32_t add) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(callee);
    g_set_gpr(1, sp);
    if (add == 0) {
        g_charge(5);
        return;
    }
    g_charge(6);
    G_RETURN(g_gpr(3) + add);
}

// Calls `callee` with r3 and r4 as they came and returns the original r3: 6 before,
// 7 after. Frame 0x10 bytes: r31 saved at +0xC, r31 = r3 during the call.
static void call_return_self(uint32_t callee) {
    uint32_t self = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, self);
    g_charge(6);
    g_call(callee);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(self);
}

// 80186BD8 (p) -> ReadWord_80186988 (p) + 4: the word at p, plus 4. Callers: 80186A58
// (in 80186990), 80186F60 (in 80186F40), 801871FC (in 80187130). Time: 4, call, 6.
void ReadWordPlus4_80186BD8(void) { call_and_add(READ_WORD_80186988, 4); }

// 8018790C (p, src, flag) -> p: CopyWordReturnP_80186BFC (p, src) with the registers
// as they came (the word at src to p), then the byte at p + 4 = the byte at flag, read
// after the call. Callers: 80187000, 8018706C, 801870D4, 801870E8 (in 80186F40),
// 801877DC (in 801877A8). Time: 8, call, 10. Frame 0x10 bytes: r31 and r30 saved at
// +0xC and +8, holding flag and p during the call.
void CopyWordAndByte4_8018790C(void) {
    uint32_t p = G_ARG(0), flag = G_ARG(2);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, flag);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_charge(8);
    g_call(COPY_WORD_RETURN_P_80186BFC);
    g_charge(10);
    g_write8(p + 4, g_read8(flag));
    G_RETURN(p);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 801889AC (p) -> ReadWord (p) + 8, with ReadWord at 80188850. Callers: 80188978 (in
// 80188858), 80188D94 (in 80188D30), 8018A77C, 8018A7B4, 8018A7C8 (in 8018A6A4).
// Time: 4, call, 6.
void ReadWordPlus8_801889AC(void) { call_and_add(READ_WORD_80188850, 8); }

// 80188AA0 (p) -> ReadWord (p) + 4, with ReadWord at 80188850. Callers: 80188920 (in
// 80188858), 8018A4D4 (in 8018A4B4), 8018A770 (in 8018A6A4). Time: 4, call, 6.
void ReadWordPlus4_80188AA0(void) { call_and_add(READ_WORD_80188850, 4); }

// 80189040 (p) -> ReadWord_80188EE4 (p) + 8. Callers: 8018900C (in 80188EEC), 80189B08
// (in 80189AA4), 801C966C (in 801C9550). Time: 4, call, 6.
void ReadWordPlus8_80189040(void) { call_and_add(READ_WORD_80188EE4, 8); }

// 80189064 (p) -> ReadWord_80188EE4 (p), the word at p, left in r3 as the callee leaves
// it. Callers: 80188FF4 (in 80188EEC), 80189338 (in 80189320), 80189AF0 (in 80189AA4),
// 801C9654 (in 801C9550). Time: 4, call, 5.
void ReadWordVia80188EE4_80189064(void) { call_and_add(READ_WORD_80188EE4, 0); }

// 801892F0 (p, value) -> p: StoreWord (p, value) with the registers as they came (the
// word at p = value). Callers: 801892D8 (in 801892B4), 80189348 (in 80189320).
// Time: 6, call, 7.
void StoreWordReturnP_801892F0(void) { call_return_self(STORE_WORD_801875A4); }

// 80189604 (p) -> ReadWord_80189484 (p), the word at p, left in r3 as the callee leaves
// it. Callers: 80189594 (in 8018948C), 801898D8 (in 801898C0), 801899B0 (in 80189964),
// 801C94D4 (in 801C93D0). Time: 4, call, 5.
void ReadWordVia80189484_80189604(void) { call_and_add(READ_WORD_80189484, 0); }

// 80189890 (p, value) -> p: StoreWord (p, value) as 801892F0 does; the same code.
// Callers: 80189878 (in 80189854), 801898E8 (in 801898C0). Time: 6, call, 7.
void StoreWordReturnP_80189890(void) { call_return_self(STORE_WORD_801875A4); }
