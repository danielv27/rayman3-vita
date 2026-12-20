// Round 11 batch g: functions of 80134468-8013DF38 that call other game functions and
// use no float registers. Six of them (801344B0-801346A8) take memory from a bump
// allocator: a word at p holds the next free address, the function zeroes a block there
// with 80003100 (to, byte, size; a fill, by its arguments) and moves the word on. What
// the records they build are is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3. Callers named
// are every direct `bl` site in the binary (tools/blocks.py --callers); a function with
// none is reached through a pointer.
//
// Stack frames (since round 11): each function builds its original's frame around its
// calls: the back chain at sp - SIZE, the return address at sp + 4, each register the
// original saves in its slot, r1 at the frame during the calls, and r28-r31 holding what
// the original has in them during each call; r1 and those registers are put back on
// every path. Each function's comment gives the frame. The words are written on every
// path, as the original's prologue writes them before any branch.
#include "guest/guest.h"
#include "native.h"

enum {
    FILL_80003100 = 0x80003100,          // (to, byte, size), not native
    CALLEE_80134448 = 0x80134448,        // not native
    CALLEE_80133FD0 = 0x80133FD0,        // not native
    BUMP_ZEROED_801344B0 = 0x801344B0,   // this file
    BUMP_ENTRIES68_8013457C = 0x8013457C,  // this file
    BUMP_RECORD8_801345E0 = 0x801345E0,  // this file
    CALLEE_800F0AA4 = 0x800F0AA4,        // (?, ?, p), not native
    TABLE_SEARCH_BYTE65_80133A1C = 0x80133A1C,  // native
    SELECT_ENTRY_80133E68 = 0x80133E68,  // Record68_SelectEntry, native
    CALLEE_80133D28 = 0x80133D28,        // not native
    CALLEE_80133DE4 = 0x80133DE4,        // not native
    SET_CURRENT_RECORD_801375EC = 0x801375EC,  // this file
    CALLEE_8013B530 = 0x8013B530,        // this file
    FREE_SLOTS_OWNED_BY_8013B58C = 0x8013B58C,  // native
    FILL_TABLES_8013B688 = 0x8013B688,   // FillTablesC0DE0005, native
    CALLEE_80152034 = 0x80152034,        // not native
    COPY_TABLE_SLOT_8013CC18 = 0x8013CC18,   // native
    COPY_TABLE_RECORD_8013CA3C = 0x8013CA3C, // native
    REFRESH_8013DF38 = 0x8013DF38,       // this file
    CALLEE_8013E13C = 0x8013E13C,        // not native

    BYTE_805D9290 = 0x805D9290,  // r13 - 0x5CF0
    BYTE_805D9291 = 0x805D9291,  // r13 - 0x5CEF
    WORD_805D9338 = 0x805D9338,  // r13 - 0x5C48
    WORD_805D9370 = 0x805D9370,  // r13 - 0x5C10
};

// The back chain and the return address of a frame of `size` bytes; returns the
// caller's sp. The saved registers are written by each function, in its order.
static uint32_t open_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    return sp;
}

// 80134468 (a, b): if a is not 0, 80134448 (a, b as they came), then 80133FD0 (a, b).
// r3 is left as the second callee leaves it, or a (0). Callers: 80048154 (in 80048080),
// 8010B244 (in 8010B1EC). Frame 0x10: r31 at sp - 4, r30 at sp - 8; r31 = b, r30 = a
// during the calls. Time: 8, then 1 and 3 before the calls, 7 at the end.
void CallTwoIfNonNull_80134468(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30);
    g_charge(8);
    uint32_t sp = open_frame(0x10);
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    if (a != 0) {
        g_set_gpr(1, sp - 0x10);
        g_set_gpr(31, b);
        g_set_gpr(30, a);
        g_charge(1);
        g_call(CALLEE_80134448);
        g_charge(3);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_call(CALLEE_80133FD0);
        g_set_gpr(31, s31);
        g_set_gpr(30, s30);
        g_set_gpr(1, sp);
    }
    g_charge(7);
}

// 801344B0 (p, n) -> the word at p before: the word at p is moved on by n, and the n
// bytes at its old value are zeroed (80003100 (old, 0, n)). Callers: 80134550 (in
// 801344F4), 80134890 (in 80134748). Frame 0x10: r31 at sp - 4, = old during the call.
// Time: 11 before the call, 7 after.
void BumpAllocZeroed_801344B0(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    uint32_t s31 = g_gpr(31);
    g_charge(11);
    uint32_t sp = open_frame(0x10);
    g_write32(sp - 4, s31);
    uint32_t old = g_read32(p);
    g_write32(p, old + n);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, old);
    g_set_gpr(3, old);
    g_set_gpr(4, 0);
    g_set_gpr(5, n);
    g_call(FILL_80003100);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(7);
    G_RETURN(old);
}

// 801344F4 (p, a, b) -> r: a 12-byte record r taken from the allocator at p and zeroed;
// then r+0 = a, r+4 = 0, r+8 = BumpAllocZeroed_801344B0 (p, b). Caller: 80134850 (in
// 80134748). Frame 0x20: r31 at sp - 4 (= r), r30 at sp - 8 (= b), r29 at sp - 0xC
// (= a), r28 at sp - 0x10 (= p) during both calls. Time: 15, 9 before the second call,
// 11 after.
void BumpAllocRecordC_801344F4(void) {
    uint32_t p = G_ARG(0), a = G_ARG(1), b = G_ARG(2);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30), s29 = g_gpr(29), s28 = g_gpr(28);
    g_charge(15);
    uint32_t sp = open_frame(0x20);
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(sp - 0xC, s29);
    g_write32(sp - 0x10, s28);
    uint32_t r = g_read32(p);
    g_set_gpr(1, sp - 0x20);
    g_set_gpr(31, r);
    g_set_gpr(30, b);
    g_set_gpr(29, a);
    g_set_gpr(28, p);
    g_set_gpr(3, r);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0xC);
    g_call(FILL_80003100);
    g_charge(9);
    uint32_t next = g_read32(p) + 0xC;
    g_write32(p, next);
    g_write32(r, a);
    g_write32(r + 4, 0);
    g_set_gpr(3, p);
    g_set_gpr(4, b);
    g_set_gpr(5, next);
    g_call(BUMP_ZEROED_801344B0);
    g_write32(r + 8, g_gpr(3));
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(28, s28);
    g_set_gpr(1, sp);
    g_charge(11);
    G_RETURN(r);
}

// 8013457C (p, k) -> the word at p before: (k & 0xFF) entries of 0x68 bytes taken from
// the allocator at p and zeroed. Caller: 80134640 (in 801345E0). Frame 0x20: r31 at
// sp - 4 (= the size), r30 at sp - 8 (= the block), r29 at sp - 0xC (= p) during the
// call. Time: 16 before the call (mulli 3), 12 after.
void BumpAllocEntries68_8013457C(void) {
    uint32_t p = G_ARG(0), k = G_ARG(1);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30), s29 = g_gpr(29);
    g_charge(16);
    uint32_t sp = open_frame(0x20);
    uint32_t size = (k & 0xFF) * 0x68;
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(sp - 0xC, s29);
    uint32_t block = g_read32(p);
    g_set_gpr(1, sp - 0x20);
    g_set_gpr(31, size);
    g_set_gpr(30, block);
    g_set_gpr(29, p);
    g_set_gpr(3, block);
    g_set_gpr(4, 0);
    g_set_gpr(5, size);
    g_call(FILL_80003100);
    g_write32(p, g_read32(p) + size);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(1, sp);
    g_charge(12);
    G_RETURN(block);
}

// 801345E0 (p, k) -> r, or 0 when k & 0xFF is 0: an 8-byte record r taken from the
// allocator at p and zeroed; r+4 = k (byte), r+0 = BumpAllocEntries68_8013457C (p, k),
// r+5 = r+6 = 0, and in each of the k & 0xFF entries of 0x68 bytes at r+0, bytes 0x66
// and 0x67 = the bytes at 805D9290 and 805D9291 (read again for each entry). Caller:
// 8013471C (in 801346A8). Frame 0x20: r31 at sp - 4 (= r), r30 at sp - 8 (= k as it
// came), r29 at sp - 0xC (= p) during the calls. Time: 10; for k & 0xFF = 0, 2 and 8;
// else 5 and 4 around the fill, 4 before the second call, 8, 3, 6 per entry (the loop
// helper charges its test with each pass), 1 and 8.
void BumpAllocRecord8_801345E0(void) {
    uint32_t p = G_ARG(0), k = G_ARG(1);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30), s29 = g_gpr(29);
    g_charge(10);
    uint32_t sp = open_frame(0x20);
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(sp - 0xC, s29);
    if ((k & 0xFF) == 0) {
        g_charge(2 + 8);
        G_RETURN(0);
        return;
    }
    g_charge(5);
    uint32_t r = g_read32(p);
    g_set_gpr(1, sp - 0x20);
    g_set_gpr(31, r);
    g_set_gpr(30, k);
    g_set_gpr(29, p);
    g_set_gpr(3, r);
    g_set_gpr(4, 0);
    g_set_gpr(5, 8);
    g_call(FILL_80003100);
    g_charge(4);
    g_write32(p, g_read32(p) + 8);
    g_charge(4);
    g_write8(r + 4, (uint8_t)k);
    g_set_gpr(3, p);
    g_set_gpr(4, k);
    g_call(BUMP_ENTRIES68_8013457C);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(1, sp);
    g_charge(8 + 3);
    g_write32(r, g_gpr(3));
    g_write8(r + 5, 0);
    g_write8(r + 6, 0);
    uint32_t entry = g_read32(r);
    for (uint32_t i = 0; i < (k & 0xFF); i++, entry += 0x68) {
        g_charge(6);
        g_write8(entry + 0x66, g_read8(BYTE_805D9290));
        g_write8(entry + 0x67, g_read8(BYTE_805D9291));
    }
    g_charge(1 + 8);
    G_RETURN(r);
}

// 801346A8 (a, b, c) -> r, or 0 when the word at +4 of the record at the word at b is 0:
// a 0x18-byte record r taken from the allocator at a and zeroed; r+0 = b, r+0x14 = the
// word at +8 of the record at the word at b, r+0x10 = BumpAllocRecord8_801345E0 (a, c).
// Callers: 8013479C, 801347F8 (both in 80134748). Frame 0x20: r31 at sp - 4 (= r, set to
// 0 before the test), r30 at sp - 8 (= c), r29 at sp - 0xC (= b), r28 at sp - 0x10 (= a)
// during the calls. Time: 15; then 10 when the word is 0; else 5, 10 before the second
// call, 1 and 10.
void BumpAllocRecord18_801346A8(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30), s29 = g_gpr(29), s28 = g_gpr(28);
    g_charge(15);
    uint32_t sp = open_frame(0x20);
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(sp - 0xC, s29);
    g_write32(sp - 0x10, s28);
    if (g_read32(g_read32(b) + 4) == 0) {
        g_charge(10);
        G_RETURN(0);
        return;
    }
    g_charge(5);
    uint32_t r = g_read32(a);
    g_set_gpr(1, sp - 0x20);
    g_set_gpr(31, r);
    g_set_gpr(30, c);
    g_set_gpr(29, b);
    g_set_gpr(28, a);
    g_set_gpr(3, r);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x18);
    g_call(FILL_80003100);
    g_charge(10);
    g_write32(a, g_read32(a) + 0x18);
    g_write32(r, b);
    uint32_t rec = g_read32(b);
    g_write32(r + 0x14, g_read32(rec + 8));
    g_set_gpr(3, a);
    g_set_gpr(4, c);
    g_set_gpr(5, rec);
    g_call(BUMP_RECORD8_801345E0);
    g_charge(1);
    g_write32(r + 0x10, g_gpr(3));
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(28, s28);
    g_set_gpr(1, sp);
    g_charge(10);
    G_RETURN(r);
}

// 801350FC (a, b, c) -> 1: 800F0AA4 (c, b, c), then the byte at a = the low byte of the
// word at c. 8013518C is the same with a halfword. No direct callers (reached through
// a pointer). Frame 0x10: r31 at sp - 4 (= c), r30 at sp - 8 (= a) during the call. Time:
// 9 before the call, 10 after.
static void call_then_store(unsigned width) {
    uint32_t a = G_ARG(0), c = G_ARG(2);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30);
    g_charge(9);
    uint32_t sp = open_frame(0x10);
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, c);
    g_set_gpr(30, a);
    g_set_gpr(3, c);
    g_call(CALLEE_800F0AA4);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
    g_charge(10);
    uint32_t v = g_read32(c);
    if (width == 1)
        g_write8(a, (uint8_t)v);
    else
        g_write16(a, (uint16_t)v);
    G_RETURN(1);
}

void CallThenStoreByte_801350FC(void) { call_then_store(1); }

// 8013518C: as 801350FC, the halfword at a.
void CallThenStoreHalf_8013518C(void) { call_then_store(2); }

// 80136610 (p): i = TableSearchByte65 (p, 0); when i & 0xFF is below the byte at +4 of
// the record at p+0x10, p+4 = Record68_SelectEntry_80133E68 (p, i, that record) and then
// 80133D28 (p) (r4 and r5 as the previous callee leaves them). r3 is left as the last
// callee leaves it, or i & 0xFF. Caller: 801366D8 (in 8013666C). Frame 0x10: r31 at
// sp - 4 (= p) during the calls. Time: 7, 6; then 6, or 2, 3 before the calls and 6.
void SelectEntryIfBelowCount_80136610(void) {
    uint32_t p = G_ARG(0);
    uint32_t s31 = g_gpr(31);
    g_charge(7);
    uint32_t sp = open_frame(0x10);
    g_write32(sp - 4, s31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    g_set_gpr(4, 0);
    g_call(TABLE_SEARCH_BYTE65_80133A1C);
    g_charge(6);
    uint32_t i = g_gpr(3);
    uint32_t rec = g_read32(p + 0x10);
    uint32_t count = g_read8(rec + 4);
    if ((i & 0xFF) < count) {
        g_charge(2);
        g_set_gpr(3, p);
        g_set_gpr(4, i);
        g_set_gpr(5, rec);
        g_call(SELECT_ENTRY_80133E68);
        g_charge(3);
        g_write32(p + 4, g_gpr(3));
        g_set_gpr(3, p);
        g_call(CALLEE_80133D28);
    } else {
        g_set_gpr(3, i & 0xFF);
        g_set_gpr(4, i);
        g_set_gpr(5, rec);
    }
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 801375B4 (p) -> 1: SetCurrentRecord_801375EC (p, the word at p+0x14), then p+0xC = the
// word at p+8. r3 is left as the callee leaves it (1). Callers: 801343E8, 801343F8 (both
// in 801343B4). Frame 0x10: r31 at sp - 4 (= p) during the call. Time: 7 before the
// call, 8 after.
void SetCurrentFromField14_801375B4(void) {
    uint32_t p = G_ARG(0);
    uint32_t s31 = g_gpr(31);
    g_charge(7);
    uint32_t sp = open_frame(0x10);
    g_write32(sp - 4, s31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    g_set_gpr(4, g_read32(p + 0x14));
    g_call(SET_CURRENT_RECORD_801375EC);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(8);
    g_write32(p + 0xC, g_read32(p + 8));
}

// 801375EC (p, q) -> 1: p+0xC = the word at p+8, p+8 = q, 80133DE4 (p, q); then p+4 =
// the word at the address at q+0x104, or 0 when that address is 0. Callers: 80033DCC
// (in 80033DB4), 8011EF24 (in 8011EF04), 801375CC (in 801375B4). Frame 0x10: r31 at
// sp - 4 (= q), r30 at sp - 8 (= p) during the call. Time: 11 before the call, 3, then
// 3 (address 0) or 2, and 8.
void SetCurrentRecord_801375EC(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30);
    g_charge(11);
    uint32_t sp = open_frame(0x10);
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(p + 0xC, g_read32(p + 8));
    g_write32(p + 8, q);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, q);
    g_set_gpr(30, p);
    g_call(CALLEE_80133DE4);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
    g_charge(3);
    uint32_t at = g_read32(q + 0x104);
    if (at == 0) {
        g_charge(3);
        g_write32(p + 4, 0);
    } else {
        g_charge(2);
        g_write32(p + 4, g_read32(at));
    }
    g_charge(8);
    G_RETURN(1);
}

// 8013B344 (p): 8013B530 (p), then FreeSlotsOwnedBy_8013B58C (p). r3 as the second
// callee leaves it. Callers: 800465DC (in 800465CC), 800EE408, 800EE418 (both in
// 800EE3AC). Frame 0x10: r31 at sp - 4 (= p) during the calls. Time: 6, 2, 6.
void CallB530ThenFreeSlots_8013B344(void) {
    uint32_t p = G_ARG(0);
    uint32_t s31 = g_gpr(31);
    g_charge(6);
    uint32_t sp = open_frame(0x10);
    g_write32(sp - 4, s31);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(31, p);
    g_call(CALLEE_8013B530);
    g_charge(2);
    g_set_gpr(3, p);
    g_call(FREE_SLOTS_OWNED_BY_8013B58C);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
    g_charge(6);
}

// 8013B378 (): FillTablesC0DE0005_8013B688 (), then the word at 805D9338 = 0. r3 as the
// callee leaves it. Caller: 8013ED20 (in 8013EC44). Frame 0x10 (no saved registers).
// Time: 4 before the call, 7 after.
void FillTablesAndClear805D9338_8013B378(void) {
    g_charge(4);
    uint32_t sp = open_frame(0x10);
    g_set_gpr(1, sp - 0x10);
    g_call(FILL_TABLES_8013B688);
    g_set_gpr(1, sp);
    g_charge(7);
    g_write32(WORD_805D9338, 0);
}

// 8013B530: 80152034 with the registers as they came; r3 as it leaves it. Callers:
// 8013B358 (in 8013B344), 8013B50C (in 8013B4F8). Frame 0x10 (no saved registers).
// Time: 4 before the call, 5 after.
void Call80152034_8013B530(void) {
    g_charge(4);
    uint32_t sp = open_frame(0x10);
    g_set_gpr(1, sp - 0x10);
    g_call(CALLEE_80152034);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8013DDAC (a, b, c): CopyTableSlot_8013CC18 (a, b, t) into a 0x78-byte temporary t at
// the frame's +8; when it gives 0, returns 0. Otherwise w = the word at t+0x68: when the
// word at w is c, returns w; else the word at w = c and RefreshFromTables_8013DF38
// (a, b, c), whose r3 is returned. 8 direct callers in 8003C160-80090658. Frame 0x90:
// r31 at sp - 4 (= c), r30 at sp - 8 (= b), r29 at sp - 0xC (= a) during the calls; the
// temporary at sp - 0x88. Time: 11, 2; 8 (0); 4, then 8 (same word) or 5 and 8.
void SetSlotWordAndRefresh_8013DDAC(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30), s29 = g_gpr(29);
    g_charge(11);
    uint32_t sp = open_frame(0x90), frame = sp - 0x90;
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(sp - 0xC, s29);
    g_set_gpr(1, frame);
    g_set_gpr(31, c);
    g_set_gpr(30, b);
    g_set_gpr(29, a);
    g_set_gpr(5, frame + 8);
    g_call(COPY_TABLE_SLOT_8013CC18);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(4);
        uint32_t w = g_read32(frame + 0x70);
        g_set_gpr(3, w);
        if (c != g_read32(w)) {
            g_charge(5);
            g_write32(w, c);
            g_set_gpr(3, a);
            g_set_gpr(4, b);
            g_set_gpr(5, c);
            g_call(REFRESH_8013DF38);
        }
    }
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(1, sp);
    g_charge(8);
}

// 8013DF38 (a, b, c): CopyTableRecord_8013CA3C (a, s) into a temporary s at the frame's
// +0x78 (r5 = c as it came), then CopyTableSlot_8013CC18 (a, b, t) into t at +8; when
// either gives 0, returns 0. Then with c = 0, c = the word at 805D9370; else the word at
// 805D9370 = c; and 8013E13C (s, t, c), whose r3 is returned. 13 direct callers in
// 8003E614-8013DDAC. Frame 0xF0: r31 at sp - 4 (= c, then c as above for the last call),
// r30 at sp - 8 (= b), r29 at sp - 0xC (= a) during the calls. Time: 11, 2; 8 (0); 4, 2;
// 8 (0); 3, 1 (c = 0), 2, 1 (c not 0), 4 and 8.
void RefreshFromTables_8013DF38(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t s31 = g_gpr(31), s30 = g_gpr(30), s29 = g_gpr(29);
    g_charge(11);
    uint32_t sp = open_frame(0xF0), frame = sp - 0xF0;
    g_write32(sp - 4, s31);
    g_write32(sp - 8, s30);
    g_write32(sp - 0xC, s29);
    g_set_gpr(1, frame);
    g_set_gpr(31, c);
    g_set_gpr(30, b);
    g_set_gpr(29, a);
    g_set_gpr(4, frame + 0x78);
    g_call(COPY_TABLE_RECORD_8013CA3C);
    g_charge(2);
    if (g_gpr(3) != 0) {
        g_charge(4);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_set_gpr(5, frame + 8);
        g_call(COPY_TABLE_SLOT_8013CC18);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(3);
            bool was_zero = c == 0;
            if (was_zero) {
                g_charge(1);
                c = g_read32(WORD_805D9370);
                g_set_gpr(31, c);
            }
            g_charge(2);
            if (!was_zero) {
                g_charge(1);
                g_write32(WORD_805D9370, c);
            }
            g_charge(4);
            g_set_gpr(3, frame + 0x78);
            g_set_gpr(4, frame + 8);
            g_set_gpr(5, c);
            g_call(CALLEE_8013E13C);
        }
    }
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(1, sp);
    g_charge(8);
}
