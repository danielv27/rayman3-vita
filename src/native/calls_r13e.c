// Round 13 batch e: functions of 8006DC54-8009EB34 that call other game functions, some
// of which can make the thread sleep or give way to another (tools/g_call_check.py:
// `switch`), or call through a pointer (`pointer`).
//
// Several share a guard around a record at 8042D98C: 8006DE7C () is called first (it
// sets up the object at 8042E9FC once, through 8006DE40 and 80010AE4, then calls
// 80010B38 on it) and 8006DEB4 () last. That 80010AE4 / 80010B38 / 8006DEB4 initialise,
// take and give back a lock is a guess from that shape; not checked. Another group passes
// the table at 80436A00 to 8008EE40, 8008ED50 or 8008ED8C, with a kind in r6 (0x1000,
// 0x3000, 0x5000) that 8008F478 later reads back from bits 10-15 of a record's
// half-word at +0x10. What the records are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3, `lmw`/`stmw`
// 11. Callers named are every direct `bl` site in the binary (tools/blocks.py
// --callers).
//
// Frames (since round 11): each function builds the original's stack frame around its
// calls, on every path as the original does (also a path that makes no call): the back
// chain at sp - size, the return address g_lr() at sp + 4, each register the original
// saves written to its slot, r1 at the frame during the calls, each callee-saved register
// holding during a call what the original has in it there; at the end the saved
// registers are loaded back from their slots, as the original does, and r1 is put back.
// Each callee gets the argument registers as the original leaves them; registers the
// original does not set before a call are left as the previous callee left them.
// Functions whose r3 is what a callee leaves are declared INT and leave it so.
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    MEMSET_80003100 = 0x80003100,   // (to, byte, size): fills memory, by its arguments
    MEMCPY_800031EC = 0x800031EC,   // (to, from, size): copies memory, by its arguments
    ALLOC_800105E4 = 0x800105E4,    // (size) -> address, a guess from 8008BEE8
    FREE_80010688 = 0x80010688,     // (address), a guess from 8008B570
    INIT_80010AE4 = 0x80010AE4,     // (object), run once on 8042E9FC
    TAKE_80010B38 = 0x80010B38,     // (object), on 8042E9FC
    TEST_80010CCC = 0x80010CCC,     // () -> byte, tested for 0
    CALL_80030788 = 0x80030788,
    CALL_800308B8 = 0x800308B8,     // (r3, r4, ... r10): eight arguments
    ALLOC_8006D044 = 0x8006D044,    // (size, flag) -> address, a guess from its callers
    CALL_8006D160 = 0x8006D160,     // (address, 1)
    CALL_8006D910 = 0x8006D910,
    SETUP_ONCE_8006DE40 = 0x8006DE40,  // in this batch
    ENTER_8006DE7C = 0x8006DE7C,    // in this batch
    LEAVE_8006DEB4 = 0x8006DEB4,
    CALL_8006DDB0 = 0x8006DDB0,     // in this batch
    PAD_INIT_8006F48C = 0x8006F48C, // in this batch
    CALL_8006F708 = 0x8006F708,
    PAD_READY_8006F7E0 = 0x8006F7E0,  // in this batch
    ADD_8006F894 = 0x8006F894,      // in this batch
    CALL_8006FDD8 = 0x8006FDD8,
    CALL_80075648 = 0x80075648,
    CALL_8008B368 = 0x8008B368,
    FREE_SLOT_8008B570 = 0x8008B570,  // in this batch
    CALL_8008B5B4 = 0x8008B5B4,
    CALL_8008B6B8 = 0x8008B6B8,
    CALL_8008B700 = 0x8008B700,
    CALL_8008BA68 = 0x8008BA68,
    CALL_8008C5F4 = 0x8008C5F4,
    CALL_8008EC04 = 0x8008EC04,
    CALL_8008EC64 = 0x8008EC64,     // (x) -> half-word key
    FIND_8008ED50 = 0x8008ED50,     // (table, a, key) -> record or 0
    REMOVE_8008ED8C = 0x8008ED8C,   // in this batch
    ADD_8008EE40 = 0x8008EE40,      // (table, a, count, kind, b)
    CALL_8009D404 = 0x8009D404,
    CALL_8009D464 = 0x8009D464,
    CALL_8009D4A4 = 0x8009D4A4,
    CALL_80095004 = 0x80095004,     // in this batch

    RECORD_8042D98C = 0x8042D98C,   // a record of words and bytes, the guarded state
    OBJECT_8042E9FC = 0x8042E9FC,   // the object 8006DE40 / 8006DE7C pass on
    PADS_8042F588 = 0x8042F588,     // 0x10 bytes cleared, then a word per added entry
    PADS_8042F620 = 0x8042F620,     // four 0xFC-byte blocks
    TABLE_80431860 = 0x80431860,    // words indexed by a byte
    COUNTS_80431C5C = 0x80431C5C,   // bytes indexed alike
    TABLE_80436A00 = 0x80436A00,
    BYTE_805D7380 = 0x805D7380,     // the index into 80431860 for 8006DCE8 / 8006DD60
    BYTE_805D7418 = 0x805D7418,
    WORD_805D7430 = 0x805D7430,
    BYTE_805D74C8 = 0x805D74C8,
    DONE_805D89A8 = 0x805D89A8,     // set once 8006DE40 has run
    READY_805D89C8 = 0x805D89C8,    // set once 8006F48C has said 1
    COUNT_805D89CA = 0x805D89CA,    // half-word count of words at 8042F588
    TABLE_PTR_805D8A54 = 0x805D8A54,  // address of 8-byte entries
};

// ---------------------------------------------------------------------------------
// Frames

typedef struct {
    uint32_t sp;     // the caller's r1
    uint32_t frame;  // sp - size
} Frame;

// stwu r1, -size(r1) and the return address at sp + 4; r1 = the frame.
static void open_frame(Frame *f, uint32_t size) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    g_set_gpr(1, f->frame);
}

// stw rN at frame + at.
static void save_reg(const Frame *f, int n, uint32_t at) { g_write32(f->frame + at, g_gpr(n)); }

// lwz rN from frame + at, as the epilogue does.
static void load_reg(const Frame *f, int n, uint32_t at) { g_set_gpr(n, g_read32(f->frame + at)); }

static void close_frame(const Frame *f) { g_set_gpr(1, f->sp); }

// ---------------------------------------------------------------------------------
// The guarded record at 8042D98C

// 8006DE40 (): when the byte at 805D89A8 is 0, 80010AE4 (8042E9FC) and the byte set to
// 1. r3 is left as it came, or as 80010AE4 leaves it. Frame 0x10 on both paths, no saved
// register. Callers: 8006D454 (in 8006D448), 8006DE94 (in 8006DE7C). Time: 6, then 5
// when set already; 6, 3, the call, 2 + 5 the first time.
void SetupOnce_8006DE40(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10);
    if (g_read8(DONE_805D89A8) == 0) {
        g_charge(3);
        g_set_gpr(3, OBJECT_8042E9FC);
        g_call(INIT_80010AE4);
        g_charge(2);
        g_write8(DONE_805D89A8, 1);
    }
    g_charge(5);
    close_frame(&f);
}

// 8006DE7C (): 8006DE40 () when the byte at 805D89A8 is 0 (r3 passed on as it came), then
// 80010B38 (8042E9FC); r3 as 80010B38 leaves it. Frame 0x10, no saved register.
// Callers: 33, all in 8006CEF4-8006DDB0. Time: 6, [1, the call], 3, the call, 5.
void Enter_8006DE7C(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10);
    if (g_read8(DONE_805D89A8) == 0) {
        g_charge(1);
        g_call(SETUP_ONCE_8006DE40);
    }
    g_charge(3);
    g_set_gpr(3, OBJECT_8042E9FC);
    g_call(TAKE_80010B38);
    g_charge(5);
    close_frame(&f);
}

// 8006DC54 (): when 80010CCC () gives a byte other than 0: 8006DE7C (), the words 6 and 7
// at 8042D98C and 8042D990, then 8006DEB4 (8042D98C, 6). r3 as the last callee leaves
// it. Frame 0x10, no saved register. Callers: 80032CF0, 80043E20, 8005674C, 80059EC0,
// 8005A9F4, 8005EA44. Time: 4, the call, 2, then 5; or 1, the call, 6, the call, 5.
void SetRecordState6And7_8006DC54(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10);
    g_call(TEST_80010CCC);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        g_call(ENTER_8006DE7C);
        g_charge(6);
        g_write32(RECORD_8042D98C, 6);
        g_write32(RECORD_8042D98C + 4, 7);
        g_set_gpr(3, RECORD_8042D98C);
        g_set_gpr(4, 6);
        g_call(LEAVE_8006DEB4);
    }
    g_charge(5);
    close_frame(&f);
}

// 8006DC98 () -> 4: 8006DE7C () then 8006DEB4 () with nothing set between. Frame 0x10.
// Callers: 7 (80032CE4, 8003C370, 8005EA38, 8005F084, 800ED764, 800ED78C, 800EE404).
// Time: 4, the call, 1, the call, 6.
void EnterLeaveReturn4_8006DC98(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10);
    g_call(ENTER_8006DE7C);
    g_charge(1);
    g_call(LEAVE_8006DEB4);
    g_charge(6);
    close_frame(&f);
    G_RETURN(4);
}

// 8006DCC0 () -> 6: as 8006DC98, returning 6. Callers: 7 (80032CF4, 8003C360, 8005EA48,
// 8005F07C, 800ED758, 800ED79C, 800EE414). Time: 4, the call, 1, the call, 6.
void EnterLeaveReturn6_8006DCC0(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10);
    g_call(ENTER_8006DE7C);
    g_charge(1);
    g_call(LEAVE_8006DEB4);
    g_charge(6);
    close_frame(&f);
    G_RETURN(6);
}

// 8006DCE8 (a): 8006DE7C (a); then 8008B368 (8, the byte at 805D7380, w, a, 100000, 4,
// 0xC), w being the word of 80431860 that byte indexes; then the byte at 8042D99C = 0 and
// at 8042D9A5 = 1, and 8006DEB4 (8042D98C, 0). r3 as 8006DEB4 leaves it. Frame 0x10, r31
// saved at +0xC and = a during the calls. Callers: 80035A60, 8009F58C, 800EC7CC.
// Time: 6, the call, 12, the call, 7, the call, 6.
void StartWithIndexedWord_8006DCE8(void) {
    Frame f;
    uint32_t a = G_ARG(0);
    g_charge(6);
    open_frame(&f, 0x10);
    save_reg(&f, 31, 0xC);
    g_set_gpr(31, a);
    g_call(ENTER_8006DE7C);
    g_charge(12);
    uint32_t index = g_read8(BYTE_805D7380);
    uint32_t w = g_read32(TABLE_80431860 + ((index << 2) & 0x3FC));
    g_set_gpr(3, 8);
    g_set_gpr(4, index);
    g_set_gpr(5, w);
    g_set_gpr(6, a);
    g_set_gpr(7, 100000);
    g_set_gpr(8, 4);
    g_set_gpr(9, 0xC);
    g_call(CALL_8008B368);
    g_charge(7);
    g_write8(RECORD_8042D98C + 0x10, 0);
    g_write8(RECORD_8042D98C + 0x19, 1);
    g_set_gpr(3, RECORD_8042D98C);
    g_set_gpr(4, 0);
    g_call(LEAVE_8006DEB4);
    g_charge(6);
    load_reg(&f, 31, 0xC);
    close_frame(&f);
}

// 8006DD60 (): 8006DE7C (); then 8008B570 (8, the byte at 805D7380, w), w the word of
// 80431860 that byte indexes; then the byte at 8042D9A5 = 0 and 8006DEB4 (8042D98C, r4
// as 8008B570 leaves it). r3 as 8006DEB4 leaves it. Frame 0x10, no saved register.
// Callers: 80035A54, 8009F5A8, 800EC7E4. Time: 4, the call, 7, the call, 5, the call, 5.
void StopWithIndexedWord_8006DD60(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10);
    g_call(ENTER_8006DE7C);
    g_charge(7);
    uint32_t index = g_read8(BYTE_805D7380);
    g_set_gpr(4, index);
    g_set_gpr(3, 8);
    g_set_gpr(5, g_read32(TABLE_80431860 + ((index << 2) & 0x3FC)));
    g_call(FREE_SLOT_8008B570);
    g_charge(5);
    g_write8(RECORD_8042D98C + 0x19, 0);
    g_set_gpr(3, RECORD_8042D98C);
    g_call(LEAVE_8006DEB4);
    g_charge(5);
    close_frame(&f);
}

// 8006DDB0 (): when 80010CCC () gives a byte other than 0: 8006DE7C (), the word 8 at
// 8042D98C, then 8006DEB4 with r3 = 80430000 (the original's `lis` half, not the
// record's address). r3 as the last callee leaves it. Frame 0x10. Callers: 8008C2F0,
// 8008C46C (in 8008C208), 8008C7CC, 8008C810. Time: 4, the call, 2, then 5; or 1, the
// call, 4, the call, 5.
void SetRecordState8_8006DDB0(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10);
    g_call(TEST_80010CCC);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        g_call(ENTER_8006DE7C);
        g_charge(4);
        g_write32(RECORD_8042D98C, 8);
        g_set_gpr(3, 0x80430000);
        g_call(LEAVE_8006DEB4);
    }
    g_charge(5);
    close_frame(&f);
}

// ---------------------------------------------------------------------------------
// Controllers


// 8006F7E0 () -> the byte at 805D89C8: when it is 0, 0x10 bytes at 8042F588 cleared with
// 80003100, then 8006F48C (), and the byte set to 1 when that gives 1 (as a signed
// half-word). Frame 0x10. Callers: 80073A90 (in 800739B0), 80073B14 (in 80073AFC).
// Time: 6, then 6 when set; or 5, the call, 1, the call, 3, [2], 6.
void PadReady_8006F7E0(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10);
    if (g_read8(READY_805D89C8) == 0) {
        g_charge(5);
        g_set_gpr(3, PADS_8042F588);
        g_set_gpr(4, 0);
        g_set_gpr(5, 0x10);
        g_call(MEMSET_80003100);
        g_charge(1);
        g_call(PAD_INIT_8006F48C);
        g_charge(3);
        if ((int16_t)g_gpr(3) == 1) {
            g_charge(2);
            g_write8(READY_805D89C8, 1);
        }
    }
    g_charge(6);
    close_frame(&f);
    G_RETURN(g_read8(READY_805D89C8));
}

// 8006F894 (kind, b, c) -> entry or 0: 8006F708 (kind, b, c); when that gives 0 (as a
// half-word), or the half-word count at 805D89CA is 4 or more (signed), 0. Otherwise, for
// kind 0x10 (its low half-word) 8006FDD8 (b, c), any other kind 0; a result other than 0
// is added to the words at 8042F588 at the count, which goes up by one. Frame 0x20, r31
// = c at +0x1C, r30 = b at +0x18, r29 = kind at +0x14. Callers: 80073ABC (in 800739B0),
// 80073B40 (in 80073AFC). Time: 10, the call, 2, then 2 + 8; or 3, then 2 + 8; or 3,
// then 3, the call, 1 (kind 0x10) or 1 + 3 (other), then 7 when added, 8.
void PadAdd_8006F894(void) {
    Frame f;
    uint32_t kind = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    g_charge(10);
    open_frame(&f, 0x20);
    save_reg(&f, 31, 0x1C);
    g_set_gpr(31, c);
    save_reg(&f, 30, 0x18);
    g_set_gpr(30, b);
    save_reg(&f, 29, 0x14);
    g_set_gpr(29, kind);
    g_call(CALL_8006F708);
    g_charge(2);
    uint32_t result;
    if ((int16_t)g_gpr(3) == 0) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(3);
        if ((int16_t)g_read16(COUNT_805D89CA) >= 4) {
            g_charge(2);
            result = 0;
        } else {
            g_charge(3);
            if ((kind & 0xFFFF) == 0x10) {
                g_charge(3);
                g_set_gpr(3, b);
                g_set_gpr(4, c);
                g_call(CALL_8006FDD8);
                g_charge(1);
                result = g_gpr(3);
            } else {
                g_charge(1 + 3);
                result = 0;
            }
            if (result != 0) {
                g_charge(7);
                int32_t count = (int16_t)g_read16(COUNT_805D89CA);
                g_write16(COUNT_805D89CA, (uint16_t)(count + 1));
                g_write32(PADS_8042F588 + ((uint32_t)count << 2), result);
            }
        }
    }
    g_charge(8);
    load_reg(&f, 31, 0x1C);
    load_reg(&f, 30, 0x18);
    load_reg(&f, 29, 0x14);
    close_frame(&f);
    G_RETURN(result);
}

// 80073AFC (): when 8006F7E0 () gives other than 0 (as a half-word): the byte at 8042F620
// = 1, then for i = 0..3, 8006F894 (0x10, i, 2), and a result other than 0 goes to the
// word at block + 0x200 and the byte at block + 0x1FC = 1, block being 8042F620 + i *
// 0xFC. r3 as the last callee leaves it. Frame 0x20, r29-r31 at +0x14..+0x1C; r31 = 1,
// r30 = the block, r29 = i during the loop's calls. Caller: 8003C008 (in 8003BDE4).
// Time: 7, the call, 2, then 8; or 5, each pass 4, the call, 2, [2], 4; then 8.
void PadsAddFour_80073AFC(void) {
    Frame f;
    g_charge(7);
    open_frame(&f, 0x20);
    save_reg(&f, 31, 0x1C);
    save_reg(&f, 30, 0x18);
    save_reg(&f, 29, 0x14);
    g_call(PAD_READY_8006F7E0);
    g_charge(2);
    if ((int16_t)g_gpr(3) != 0) {
        g_charge(5);
        uint32_t block = PADS_8042F620;
        g_set_gpr(31, 1);
        g_set_gpr(30, block);
        g_set_gpr(29, 0);
        g_write8(block, 1);
        for (int32_t i = 0; i < 4; i++) {
            g_charge(4);
            g_set_gpr(4, (uint32_t)(int32_t)(int16_t)i);
            g_set_gpr(3, 0x10);
            g_set_gpr(5, 2);
            g_call_from(ADD_8006F894, 0x80073B40);
            g_charge(2);
            uint32_t r = g_gpr(3);
            if (r != 0) {
                g_charge(2);
                g_write32(block + 0x200, r);
                g_write8(block + 0x1FC, 1);
            }
            g_charge(4);
            block += 0xFC;
            g_set_gpr(29, (uint32_t)(i + 1));
            g_set_gpr(30, block);
        }
    }
    g_charge(8);
    load_reg(&f, 31, 0x1C);
    load_reg(&f, 30, 0x18);
    load_reg(&f, 29, 0x14);
    close_frame(&f);
}

// ---------------------------------------------------------------------------------
// Slots of 0x10 bytes behind the words of 80431860

// 8008B570 (i, _, base): 80010688 (the word at base + (i & 0xFF) * 0x10), then that word
// = -1 (0xFFFFFFFF). r3 as 80010688 leaves it. Frame 0x10, r31 = (i & 0xFF) << 4 at +0xC,
// r30 = base at +8. Callers: 7, in 8006D6D4, 8006DB18, 8006DB94, 8006DD60.
// Time: 9, the call, 9.
void FreeSlot_8008B570(void) {
    Frame f;
    uint32_t offset = (G_ARG(0) << 4) & 0xFF0, base = G_ARG(2);
    g_charge(9);
    open_frame(&f, 0x10);
    save_reg(&f, 31, 0xC);
    g_set_gpr(31, offset);
    save_reg(&f, 30, 8);
    g_set_gpr(30, base);
    g_set_gpr(3, g_read32(base + offset));
    g_call(FREE_80010688);
    g_charge(9);
    g_write32(base + offset, 0xFFFFFFFFu);
    load_reg(&f, 31, 0xC);
    load_reg(&f, 30, 8);
    close_frame(&f);
}

// 8008BBE0 (a, i): r5 = the entry (i & 0xFF) * 8 of the table whose address is at
// 805D8A54; 8008B700 (a, i, entry) when the entry's byte +1 is not 0xFF, else 8008B5B4
// (a, i, entry). r3 as the callee leaves it. Frame 0x10. Callers: 80038534, 8006CF5C,
// 8006D0D8, 8013C99C, 8013CB40. Time: 9, then 1, the call, 1; or 1, the call; then 5.
void ByEntryKind_8008BBE0(void) {
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10);
    uint32_t entry = g_read32(TABLE_PTR_805D8A54) + ((G_ARG(1) << 3) & 0x7F8);
    g_set_gpr(5, entry);
    if (g_read8(entry + 1) != 0xFF) {
        g_charge(1);
        g_call(CALL_8008B700);
        g_charge(1);
    } else {
        g_charge(1);
        g_call(CALL_8008B5B4);
    }
    g_charge(5);
    close_frame(&f);
}

// 8008BC20 (a, i): as 8008BBE0, with 8008BA68 and 8008B6B8. Callers: 800385AC,
// 8006D01C, 8006D23C, 8013D000, 8013D0C8. Time: 9, then 1, the call, 1; or 1, the call;
// then 5.
void ByEntryKind_8008BC20(void) {
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10);
    uint32_t entry = g_read32(TABLE_PTR_805D8A54) + ((G_ARG(1) << 3) & 0x7F8);
    g_set_gpr(5, entry);
    if (g_read8(entry + 1) != 0xFF) {
        g_charge(1);
        g_call(CALL_8008BA68);
        g_charge(1);
    } else {
        g_charge(1);
        g_call(CALL_8008B6B8);
    }
    g_charge(5);
    close_frame(&f);
}

// 8008BEE8 (i, n): when n (its low byte) is not 0: 800105E4 (n * 0x10 rounded up to 0x20)
// goes to the word of 80431860 that the byte i indexes, the first word of each of its n
// 0x10-byte slots is set to -1, and the byte of 80431C5C at i = n. Returns r3 = 80431C5C
// then, else as it came. Frame 0x10, r31 = n at +0xC, r30 = i at +8. Callers: 80038478,
// 8006D480, 8013C4F0. Time: 9, then 7 when n is 0; or 4, the call, 10, 3 + 3 a slot, 3,
// 7 (the loop is a generated helper charging 3 a pass).
void AllocSlots_8008BEE8(void) {
    Frame f;
    uint32_t i = G_ARG(0), n = G_ARG(1);
    g_charge(9);
    open_frame(&f, 0x10);
    save_reg(&f, 31, 0xC);
    g_set_gpr(31, n);
    save_reg(&f, 30, 8);
    g_set_gpr(30, i);
    if ((n & 0xFF) != 0) {
        g_charge(4);
        g_set_gpr(3, (((n << 4) & 0xFF0) + 0x1F) & 0xFFFFFFE0u);
        g_call(ALLOC_800105E4);
        g_charge(10);
        uint32_t slot_word = TABLE_80431860 + ((i << 2) & 0x3FC);
        g_write32(slot_word, g_gpr(3));
        uint32_t count = n & 0xFF;
        uint32_t p = g_read32(slot_word);
        g_charge(3);
        for (uint32_t k = 0; (k & 0xFF) < count; k++) {
            g_charge(3);
            g_write32(p, 0xFFFFFFFFu);
            p += 0x10;
        }
        g_charge(3);
        g_write8(COUNTS_80431C5C + (i & 0xFF), (uint8_t)n);
        G_RETURN(COUNTS_80431C5C);
    }
    g_charge(7);
    load_reg(&f, 31, 0xC);
    load_reg(&f, 30, 8);
    close_frame(&f);
}

// 8008C1C8 (size): 800105E4 (size), passed on. Frame 0x10. No direct caller (its address
// goes to 8008C208 from 8008C7B0). Time: 4, the call, 5.
void CallAlloc_8008C1C8(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10);
    g_call(ALLOC_800105E4);
    g_charge(5);
    close_frame(&f);
}

// 8008C1E8 (p): 80010688 (p), passed on. Frame 0x10. No direct caller (its address goes
// to 8008C5F4 from 8008C7FC). Time: 4, the call, 5.
void CallFree_8008C1E8(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10);
    g_call(FREE_80010688);
    g_charge(5);
    close_frame(&f);
}


// 8008C7FC (a): 8006DDB0 (a), then 8008C5F4 (a, 8008C1E8). r3 as 8008C5F4 leaves it.
// Frame 0x10, r31 = a at +0xC. Callers: 800ED2A0, 800EE34C, 800EE428, 800EE450.
// Time: 6, the call, 4, the call, 6.
void StopWithFree_8008C7FC(void) {
    Frame f;
    uint32_t a = G_ARG(0);
    g_charge(6);
    open_frame(&f, 0x10);
    save_reg(&f, 31, 0xC);
    g_set_gpr(31, a);
    g_call(CALL_8006DDB0);
    g_charge(4);
    g_set_gpr(3, a);
    g_set_gpr(4, 0x8008C1E8);
    g_call(CALL_8008C5F4);
    g_charge(6);
    load_reg(&f, 31, 0xC);
    close_frame(&f);
}

// ---------------------------------------------------------------------------------
// Copies

// 8008C838 (p) -> copy: copy = 8006D044 (0x84, 1), the 0x84 bytes of p copied to it
// (800031EC), then 8006D044 (n * 0xC, 1), n the signed half-word at p + 0x24, goes to the
// copy's first word, and n * 0xC bytes from the address in p's first word are copied there.
// A record of 0x84 bytes with an array of n 0xC-byte entries behind its first word (by
// the copy; what they are is not known). Frame 0x20, r31 = n (then n * 0xC) at +0x1C,
// r30 = copy at +0x18, r29 = p at +0x14. Callers: 8008CDFC, 8008D3F0, 8008D7FC.
// Time: 11, the call, 4, the call, 6, the call, 5, the call, 9.
void CopyRecord84_8008C838(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(11);
    open_frame(&f, 0x20);
    g_set_gpr(4, 1);
    save_reg(&f, 31, 0x1C);
    save_reg(&f, 30, 0x18);
    save_reg(&f, 29, 0x14);
    g_set_gpr(29, p);
    g_set_gpr(3, 0x84);
    int32_t n = (int16_t)g_read16(p + 0x24);
    g_set_gpr(31, (uint32_t)n);
    g_call_from(ALLOC_8006D044, 0x8008C860);
    g_charge(4);
    uint32_t copy = g_gpr(3);
    g_set_gpr(4, p);
    g_set_gpr(30, copy);
    g_set_gpr(5, 0x84);
    g_call_from(MEMCPY_800031EC, 0x8008C870);
    g_charge(6);
    uint32_t size = (uint32_t)(n * 0xC);
    g_set_gpr(31, size);
    g_set_gpr(4, 1);
    g_set_gpr(3, size);
    g_call_from(ALLOC_8006D044, 0x8008C880);
    g_charge(5);
    g_write32(copy, g_gpr(3));
    g_set_gpr(5, size);
    g_set_gpr(3, g_read32(copy));
    g_set_gpr(4, g_read32(p));
    g_call_from(MEMCPY_800031EC, 0x8008C894);
    g_charge(9);
    load_reg(&f, 31, 0x1C);
    load_reg(&f, 30, 0x18);
    load_reg(&f, 29, 0x14);
    close_frame(&f);
    G_RETURN(copy);
}

// 8008C8B8 (p): the word at p goes to frame + 8; 8006D160 (that word, 1), then 8006D160
// (frame + 8, 1), then the word at p = 0. r3 as 8006D160 leaves it. Frame 0x20, r31 = p
// at +0x1C. Caller: 8008C930 (in 8008C904). Time: 9, the call, 3, the call, 8.
void ReleaseWord_8008C8B8(void) {
    Frame f;
    uint32_t p = G_ARG(0);
    g_charge(9);
    open_frame(&f, 0x20);
    g_set_gpr(4, 1);
    save_reg(&f, 31, 0x1C);
    g_set_gpr(31, p);
    uint32_t w = g_read32(p);
    g_set_gpr(3, w);
    g_write32(f.frame + 8, w);
    g_call_from(CALL_8006D160, 0x8008C8D8);
    g_charge(3);
    g_set_gpr(3, f.frame + 8);
    g_set_gpr(4, 1);
    g_call_from(CALL_8006D160, 0x8008C8E4);
    g_charge(8);
    g_write32(p, 0);
    load_reg(&f, 31, 0x1C);
    close_frame(&f);
}


// 8008E8B0 () -> n: n is the word at 804369F0 (80436924 + 0xCC), which goes up by one.
// When it is above 50 (unsigned) first 80030788 (0) and 800308B8 (7, the byte at
// 805D7418, 0, 5, -1, 0xFF, 0xFF, 0); the word is read again after. Frame 0x10, r31 =
// 80436924 at +0xC. Callers: 80042254, 80046650. Time: 9, [2, the call, 9, the call],
// 10.
void NextNumber_8008E8B0(void) {
    enum { BASE = 0x80436924 };
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10);
    save_reg(&f, 31, 0xC);
    g_set_gpr(31, BASE);
    if (g_read32(BASE + 0xCC) > 0x32) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(CALL_80030788);
        g_charge(9);
        g_set_gpr(4, g_read8(BYTE_805D7418));
        g_set_gpr(3, 7);
        g_set_gpr(5, 0);
        g_set_gpr(6, 5);
        g_set_gpr(7, 0xFFFFFFFFu);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call(CALL_800308B8);
    }
    g_charge(10);
    uint32_t n = g_read32(BASE + 0xCC) + 1;
    g_write32(BASE + 0xCC, n);
    load_reg(&f, 31, 0xC);
    close_frame(&f);
    G_RETURN(n - 1);
}

// ---------------------------------------------------------------------------------
// The table at 80436A00

// 8008EB54 (): 8006D910 (), then 8008EC04 (80436A00, its result). r3 as 8008EC04 leaves
// it. Frame 0x10. Caller: 800465E0 (in 800465CC). Time: 4, the call, 4, the call, 5.
void TableCall_8008EB54(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10);
    g_call(CALL_8006D910);
    g_charge(4);
    g_set_gpr(5, 0x80430000u);  // the lis that builds the table's address
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, TABLE_80436A00);
    g_call(CALL_8008EC04);
    g_charge(5);
    close_frame(&f);
}

// 8008ED8C (list, a, x) -> 1 when found, else 0: key = 8008EC64 (x) & 0xFFFF; walks the
// records linked by their first word from the list's word +4, for the first whose word +4
// is a and whose half-word +0x10 has key in its low 10 bits; that record is unlinked (the
// previous record's first word, or the list's word +4, takes its next) and when it was
// the last, the list's word +8 = the previous record (0 when none). Frame 0x20, r27-r31
// by stmw at +0xC; during the call r27 = list, r28 = a, r29 = 0, r30 = the first record,
// r31 = 0. Caller: 8008F464 (in 8008F444). Time: 21, the call, 2; each record 2 + 3,
// then 2 more when it differs (+4 when its word +4 matches), the match 3 + 4 + 2; the end
// 2; then 2, and when found 2 + 2 (the list's word) or 2 + 3 (a record's), 3, [1]; 17.
void Unlink_8008ED8C(void) {
    Frame f;
    uint32_t list = G_ARG(0), a = G_ARG(1), x = G_ARG(2);
    g_charge(21);
    open_frame(&f, 0x20);
    for (int n = 27; n <= 31; n++) save_reg(&f, n, 0xC + 4 * (uint32_t)(n - 27));
    g_set_gpr(27, list);
    g_set_gpr(28, a);
    g_set_gpr(31, 0);
    g_set_gpr(29, 0);
    uint32_t r = g_read32(list + 4);
    g_set_gpr(30, r);
    g_set_gpr(3, x);
    g_call(CALL_8008EC64);
    g_charge(2);
    uint32_t key = g_gpr(3) & 0xFFFF;
    uint32_t prev = 0, found = 0;
    unsigned c = 0;
    for (;;) {
        c += 2;
        if (r == 0) break;
        c += 3;
        if (g_read32(r + 4) == a) {
            c += 4;
            if ((int32_t)(g_read16(r + 0x10) & 0x3FF) == (int32_t)key) {
                c += 2;
                found = 1;
                break;
            }
        }
        c += 2;
        prev = r;
        r = g_read32(r);
    }
    c += 2;
    if (found) {
        c += 2;
        if (prev != 0) {
            c += 3;
            g_write32(prev, g_read32(r));
        } else {
            c += 2;
            g_write32(list + 4, g_read32(r));
        }
        c += 3;
        if (g_read32(r) == 0) {
            c += 1;
            g_write32(list + 8, prev);
        }
    }
    g_charge(c + 17);
    for (int n = 27; n <= 31; n++) load_reg(&f, n, 0xC + 4 * (uint32_t)(n - 27));
    close_frame(&f);
    G_RETURN(found);
}

// 8008F30C (a, b): 8008EE40 (80436A00, a, 1, 0x1000, b). r3 as it leaves it. Frame 0x10.
// Callers: 12 (in 8004A498, 8004C080, 8004D000, 8004EC10, 80152A1C). Time: 11, the call,
// 5.
void TableAdd1000_8008F30C(void) {
    Frame f;
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(11);
    open_frame(&f, 0x10);
    g_set_gpr(5, 1);
    g_set_gpr(3, TABLE_80436A00);
    g_set_gpr(7, b);
    g_set_gpr(4, a);
    g_set_gpr(6, 0x1000);
    g_call(ADD_8008EE40);
    g_charge(5);
    close_frame(&f);
}

// 8008F348 (a, b): 8008EE40 (80436A00, a, 4, 0x3000, b). Frame 0x10. Callers: 8004D018,
// 8004D024. Time: 11, the call, 5.
void TableAdd3000_8008F348(void) {
    Frame f;
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(11);
    open_frame(&f, 0x10);
    g_set_gpr(5, 4);
    g_set_gpr(3, TABLE_80436A00);
    g_set_gpr(7, b);
    g_set_gpr(4, a);
    g_set_gpr(6, 0x3000);
    g_call(ADD_8008EE40);
    g_charge(5);
    close_frame(&f);
}

// 8008F444 (a, x): 8008ED8C (80436A00, a, x) -> 1 when found and unlinked. Frame 0x10.
// Callers: 36 (in 800470F8, 8004A4D8, 8004C130, 8004D04C, 8004EC5C, 8004EC90, 80152B18).
// Time: 9, the call, 5.
void TableRemove_8008F444(void) {
    Frame f;
    uint32_t a = G_ARG(0), x = G_ARG(1);
    g_charge(9);
    open_frame(&f, 0x10);
    g_set_gpr(3, TABLE_80436A00);
    g_set_gpr(5, x);
    g_set_gpr(4, a);
    g_call(REMOVE_8008ED8C);
    g_charge(5);
    close_frame(&f);
}

// 8008F478 (a, x) -> address or 0: the record 8008ED50 (80436A00, a, 8008EC64 (x)) finds;
// by bits 10-15 of its half-word +0x10 (h & 0xFC00): 0x1000, 0x2000, 0x3000, 0x4000,
// 0x7000 and 0x8000 give the record + 8, 0x5000 the word at record + 8, anything else
// (and no record) 0. Frame 0x10, r31 = 0 at +0xC, r30 = a at +8. Callers: 11 (80032548,
// 80032A80, 8003B8BC, 8003B918, six in 800400E0, 80046B64). Time: 9, the call, 5, the
// call, 2; then the compares as the original's tree of them (below); 8.
void TableFind_8008F478(void) {
    Frame f;
    uint32_t a = G_ARG(0), x = G_ARG(1);
    g_charge(9);
    open_frame(&f, 0x10);
    save_reg(&f, 31, 0xC);
    g_set_gpr(31, 0);
    save_reg(&f, 30, 8);
    g_set_gpr(30, a);
    g_set_gpr(3, x);
    g_call(CALL_8008EC64);
    g_charge(5);
    g_set_gpr(6, 0x80430000u);  // the lis that builds the table's address
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(4, a);
    g_set_gpr(3, TABLE_80436A00);
    g_call(FIND_8008ED50);
    uint32_t rec = g_gpr(3), result = 0;
    unsigned c = 2;
    if (rec != 0) {
        int32_t h = (int32_t)(g_read16(rec + 0x10) & 0xFC00);
        c += 4;
        if (h == 0x4000) {
            c += 2;
            result = rec + 8;
        } else if (h > 0x4000) {
            c += 1 + 2;
            if (h == 0x7000) {
                c += 2;
                result = rec + 8;
            } else if (h > 0x7000) {
                c += 1 + 4;
                if (h == 0x8000) {
                    c += 2;
                    result = rec + 8;
                } else {
                    c += 1 + 1;
                }
            } else {
                c += 1 + 2;
                if (h == 0x5000) {
                    c += 2;
                    result = g_read32(rec + 8);
                } else {
                    c += 1 + 1;
                }
            }
        } else {
            c += 1 + 2;
            if (h == 0x2000) {
                c += 2;
                result = rec + 8;
            } else if (h > 0x2000) {
                c += 1 + 2;
                if (h == 0x3000) {
                    c += 2;
                    result = rec + 8;
                } else {
                    c += 1 + 1;
                }
            } else {
                c += 1 + 2;
                if (h == 0x1000) {
                    c += 2;
                    result = rec + 8;
                } else {
                    c += 1 + 1;
                }
            }
        }
    }
    g_charge(c + 8);
    load_reg(&f, 31, 0xC);
    load_reg(&f, 30, 8);
    close_frame(&f);
    G_RETURN(result);
}

// 8008F56C (a, b, c): 8008EE40 (80436A00, a, b, 0x5000, c). Frame 0x10. Callers: 7
// (800470E0, 8008F430, 80134284, four in 80152A1C). Time: 11, the call, 5.
void TableAdd5000_8008F56C(void) {
    Frame f;
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    g_charge(11);
    open_frame(&f, 0x10);
    g_set_gpr(7, c);
    g_set_gpr(4, a);
    g_set_gpr(3, TABLE_80436A00);
    g_set_gpr(5, b);
    g_set_gpr(6, 0x5000);
    g_call(ADD_8008EE40);
    g_charge(5);
    close_frame(&f);
}


// ---------------------------------------------------------------------------------
// Others

// 80091AC0 () -> p: p = 8006D044 (0x10, 0), its words +4, +8, +0xC = 0. Frame 0x10.
// Caller: 8004DB2C (in 8004DB0C). Time: 6, the call, 9.
void NewCleared10_80091AC0(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10);
    g_set_gpr(3, 0x10);
    g_set_gpr(4, 0);
    g_call(ALLOC_8006D044);
    g_charge(9);
    uint32_t p = g_gpr(3);
    g_write32(p + 4, 0);
    g_write32(p + 8, 0);
    g_write32(p + 0xC, 0);
    close_frame(&f);
}

// 80095004 () -> p: p = 8006D044 (0x54, 0), then 80075648 (p). Frame 0x10, r31 = p at
// +0xC. Callers: 8004ADDC, 8009504C (in 80095040), 8009675C. Time: 7, the call, 2, the
// call, 7.
void New54_80095004(void) {
    Frame f;
    g_charge(7);
    open_frame(&f, 0x10);
    g_set_gpr(3, 0x54);
    g_set_gpr(4, 0);
    save_reg(&f, 31, 0xC);
    g_call(ALLOC_8006D044);
    g_charge(2);
    uint32_t p = g_gpr(3);
    g_set_gpr(31, p);
    g_call(CALL_80075648);
    g_charge(7);
    load_reg(&f, 31, 0xC);
    close_frame(&f);
    G_RETURN(p);
}

// 80095040 () -> p: p = 80095004 (), the word at 805D8AC0 = 1 and the word at 80436CB4 =
// p. Frame 0x10. Caller: 8003C060 (in 8003BDE4). Time: 4, the call, 9.
void NewAndStore_80095040(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10);
    g_call(CALL_80095004);
    g_charge(9);
    g_set_gpr(4, 0x80430000);
    g_write32(0x805D8AC0, 1);
    g_write32(0x80436CB4, g_gpr(3));
    close_frame(&f);
}


// 80097DC8 and 8009C2E0 (a, b) -> byte: k = 8009D4A4 (a, b) & 0xFF; when the word at
// 805D7430 is not a, 8009D404 (a, b); when k is not 0, 8009D464 () with r3 as the last
// callee left it. Returns k. Frame 0x20, r31 = k (after the first call), r30 = b, r29 =
// a, at +0x1C, +0x18, +0x14. Time: 9, the call, 4, [3, the call], 2, [1, the call], 9.
static void select_then_call(void) {
    Frame f;
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(9);
    open_frame(&f, 0x20);
    save_reg(&f, 31, 0x1C);
    save_reg(&f, 30, 0x18);
    g_set_gpr(30, b);
    save_reg(&f, 29, 0x14);
    g_set_gpr(29, a);
    g_call(CALL_8009D4A4);
    g_charge(4);
    uint32_t k = g_gpr(3) & 0xFF;
    g_set_gpr(31, k);
    if (g_read32(WORD_805D7430) != a) {
        g_charge(3);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_call(CALL_8009D404);
    }
    g_charge(2);
    if (k != 0) {
        g_charge(1);
        g_call(CALL_8009D464);
    }
    g_charge(9);
    load_reg(&f, 31, 0x1C);
    load_reg(&f, 30, 0x18);
    load_reg(&f, 29, 0x14);
    close_frame(&f);
    G_RETURN(k);
}

// 80097DC8: callers 19, in 80097FF0-8009CEF8.
void SelectThenCall_80097DC8(void) { select_then_call(); }

// 8009C2E0: callers 55, in 80098068-8009D904.
void SelectThenCall_8009C2E0(void) { select_then_call(); }

// 8009EB34 (i, p) -> 0 or 0x7FFF: when the half-word at 805D8BF2 is 0, 800308B8 (1, the
// byte at 805D74C8, 0, 2, -1, 0xFF, 0xFF, 0) and 0x7FFF; when i (signed half-word) is 16
// or more, the same with 5; when the signed half-word at 80475C2C + i * 0x24 is above 2,
// the same with 6; otherwise that entry's words +0x14 and +0x18 = p's words +0 and +4 and
// its half-word +2 = 4, and 0. Frame 0x10 on every path. Caller: 80034FB0 (in
// 80034F78). Time: 6, then 9, the call, 2; or 3, then 9, the call, 2; or 8, then 9, the
// call, 2, or 8; then 5.
void SetEntry24_8009EB34(void) {
    enum { TABLE = 0x80475C2C };
    Frame f;
    uint32_t p = G_ARG(1);
    int32_t i = (int16_t)G_ARG(0);
    uint32_t code = 0;
    g_charge(6);
    open_frame(&f, 0x10);
    if (g_read16(0x805D8BF2) == 0) {
        code = 2;
    } else {
        g_charge(3);
        if (i >= 0x10) {
            code = 5;
        } else {
            g_charge(8);
            uint32_t offset = (uint32_t)(i * 0x24);
            if ((int16_t)g_read16(TABLE + offset) > 2) {
                code = 6;
            } else {
                g_charge(8);
                uint32_t e = TABLE + offset;
                g_write32(e + 0x14, g_read32(p));
                g_write32(e + 0x18, g_read32(p + 4));
                g_write16(e + 2, 4);
                G_RETURN(0);
            }
        }
    }
    if (code != 0) {
        g_charge(9);
        g_set_gpr(4, g_read8(BYTE_805D74C8));
        g_set_gpr(3, 1);
        g_set_gpr(5, 0);
        g_set_gpr(6, code);
        g_set_gpr(7, 0xFFFFFFFFu);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call_from(CALL_800308B8, code == 2 ? 0x8009EB6C : code == 5 ? 0x8009EBA4 : 0x8009EBE8);
        g_charge(2);
        G_RETURN(0x7FFF);
    }
    g_charge(5);
    close_frame(&f);
}
