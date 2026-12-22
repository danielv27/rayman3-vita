// Round 14 batch e: functions of 8006BCBC-8006FDD8 around the game's memory blocks. Most
// are bracketed by 8006DE7C and 8006DEB4 (Call80010BC0With8042E9FC_8006DEB4, native),
// which by that pairing take and give back a lock (a guess). They use the state record at
// 8042D98C (a word at +0, a word at +4, a byte per range from +0x11, a byte at +0x12, a
// count per range from +0x1C) and the byte at 805D89A0 that says whether it is set up
// (Byte805D89A0_8006D440, native). 8006D044 (size, flag) -> address and 8006D160 (&p,
// flag) by their use allocate a block and free it (p = 0 afterwards); 8008BBE0 (size, 0)
// -> address, 8008BC20 (address, 0), RangeTables_Find_8008BC60 (address, &range, &x) and
// RangeSlot_Set_8008BDB8 (slot, range, 0) are the level below. All of that is read from
// the calls, not checked further; what the records are is not known.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3, `mullw` 5,
// `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Stack frames: every function builds its original's frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there,
// temporaries whose address goes to a callee at the original's address; at the end the
// saved registers are loaded back from their slots and r1 is put back. Functions whose
// r3 is whatever the last callee leaves are declared INT and leave it so.
#include <stdbool.h>
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_80003100 = 0x80003100,     // (to, byte, size): fills memory, by its arguments
    CALL_800112A4 = 0x800112A4,
    PRINT_8001520C = 0x8001520C,    // (format, ...): a report, by its arguments
    CALL_800306E8 = 0x800306E8,     // CountUp805D84E0ClearFirst_800306E8 (native)
    CALL_80030788 = 0x80030788,
    CALL_800308B8 = 0x800308B8,
    ALLOC_8006D044 = 0x8006D044,    // (size, flag) -> address
    FREE_IN_RANGE_8006CF98 = 0x8006CF98,  // in this batch
    FREE_8006D160 = 0x8006D160,     // in this batch
    IS_SET_UP_8006D440 = 0x8006D440,  // Byte805D89A0_8006D440 (native)
    CALL_8006D86C = 0x8006D86C,
    CALL_8006D8A8 = 0x8006D8A8,
    CALL_8006DE40 = 0x8006DE40,
    LOCK_8006DE7C = 0x8006DE7C,
    UNLOCK_8006DEB4 = 0x8006DEB4,   // Call80010BC0With8042E9FC_8006DEB4 (native)
    CALL_8006F4CC = 0x8006F4CC,     // SetFlag802593D8_8006F4CC (native)
    CALL_8006F4EC = 0x8006F4EC,     // FillDefaults_8006F4EC (native)
    CALL_8006F524 = 0x8006F524,     // RecordStateToWordFlag_8006F524 (native)
    CALL_8008B254 = 0x8008B254,     // Nothing_8008B254 (native)
    ALLOC_8008BBE0 = 0x8008BBE0,    // (size, 0) -> address
    FREE_8008BC20 = 0x8008BC20,     // (address, 0)
    FIND_8008BC60 = 0x8008BC60,     // RangeTables_Find_8008BC60 (native)
    SLOT_SET_8008BDB8 = 0x8008BDB8,  // RangeSlot_Set_8008BDB8 (native)
    CALL_8008BEE8 = 0x8008BEE8,
    CALL_8008BFBC = 0x8008BFBC,     // ClearFlag805D7401_8008BFBC (native)

    STATE_8042D98C = 0x8042D98C,
    OWNERS_8042DA5C = 0x8042DA5C,   // words compared with a block's address by 8006D374
    SLOT_805D7380 = 0x805D7380,     // a byte: 0xFF until 800306E8 gives one
};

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

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int r = first; r < 32; r++) g_write32(slot + 4 * (uint32_t)(r - first), g_gpr(r));
}

static void load_regs_from(int first, uint32_t slot) {
    for (int r = first; r < 32; r++) g_set_gpr(r, g_read32(slot + 4 * (uint32_t)(r - first)));
}

// ---------------------------------------------------------------------------------

// 8006BCBC (n, m, k) -> record: allocates a 0x80-byte record (8006D044 (0x80, 0)) and,
// with n (signed half) not 0, arrays of 6n bytes at +0xC, k * 6n bytes at +0x14 (k a
// signed half; 0 there, and no call, when k is 0; +0x10 = 0 in between) and 12n bytes at
// +0x18; with n 0, +0xC, +0x14, +0x18 = 0 and 80030788 (0), 800308B8 (4, the byte at
// 805D7370, 0, 9, -1, 0xFF, 0xFF, 0) (an error report, by the look of the arguments).
// Then 8m bytes at +0x1C (0 when m is 0); halves +6 = m, +8 = k, +4 = n, +0x2C = 0,
// word +0x28 = 0, half +0x2E = -1, byte +0x34 = 1. What the arrays hold (by the sizes,
// three-half and three-word entries) is a guess. Frame 0x20: r26-r31 by stmw at +8; r31
// = n, r26 = m, r27 = k from the start, r28 = the record after the first call, r29 = n
// (signed) and r30 = 6n on the n path. Caller: 8006BC94 (in 8006BC1C).
// Time: 20, 3, then 7, 5, 8 + 2 or 1, 5, 2 (n not 0) or 6, 9 (n 0); 2, 4 + 2 or 2; 27.
void NewRecord80_8006BCBC(void) {
    uint32_t n = G_ARG(0), m = G_ARG(1), k = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(26, frame + 8);
    g_set_gpr(31, n);
    g_set_gpr(26, m);
    g_set_gpr(27, k);
    g_charge(20);
    g_set_gpr(3, 0x80);
    g_set_gpr(4, 0);
    g_call_from(ALLOC_8006D044, 0x8006BCE0);
    g_charge(3);
    uint32_t record = g_gpr(3);
    g_set_gpr(28, record);
    if ((int16_t)n != 0) {
        g_charge(7);
        int32_t count = (int16_t)n;
        uint32_t six = (uint32_t)count * 6;
        g_set_gpr(29, (uint32_t)count);
        g_set_gpr(30, six);
        g_set_gpr(3, six);
        g_set_gpr(4, 0);
        g_call_from(ALLOC_8006D044, 0x8006BD00);
        g_charge(5);
        g_write32(record + 0xC, g_gpr(3));
        g_set_gpr(3, 0);
        g_write32(record + 0x10, 0);
        if ((int16_t)k != 0) {
            g_charge(8);
            g_set_gpr(3, (uint32_t)(int32_t)(int16_t)k * six);
            g_set_gpr(4, 0);
            g_call_from(ALLOC_8006D044, 0x8006BD24);
            g_charge(2);
            g_write32(record + 0x14, g_gpr(3));
        } else {
            g_charge(1);
            g_write32(record + 0x14, 0);
        }
        g_charge(5);
        g_set_gpr(3, (uint32_t)count * 0xC);
        g_set_gpr(4, 0);
        g_call_from(ALLOC_8006D044, 0x8006BD3C);
        g_charge(2);
        g_write32(record + 0x18, g_gpr(3));
    } else {
        g_charge(6);
        g_write32(record + 0xC, 0);
        g_write32(record + 0x14, 0);
        g_write32(record + 0x18, 0);
        g_set_gpr(3, 0);
        g_call(CALL_80030788);
        g_charge(9);
        g_set_gpr(4, g_read8(0x805D7370));
        g_set_gpr(3, 4);
        g_set_gpr(5, 0);
        g_set_gpr(6, 9);
        g_set_gpr(7, 0xFFFFFFFF);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call(CALL_800308B8);
    }
    g_charge(2);
    if ((int16_t)m != 0) {
        g_charge(4);
        g_set_gpr(4, 0);
        g_set_gpr(3, (uint32_t)(int32_t)(int16_t)m << 3);
        g_call_from(ALLOC_8006D044, 0x8006BD98);
        g_charge(2);
        g_write32(record + 0x1C, g_gpr(3));
    } else {
        g_charge(2);
        g_write32(record + 0x1C, 0);
    }
    g_charge(27);
    g_write16(record + 6, (uint16_t)m);
    g_write16(record + 8, (uint16_t)k);
    g_write16(record + 4, (uint16_t)n);
    g_write16(record + 0x2C, 0);
    g_write32(record + 0x28, 0);
    g_write16(record + 0x2E, 0xFFFF);
    g_write8(record + 0x34, 1);
    G_RETURN(record);
    load_regs_from(26, frame + 8);
    g_set_gpr(1, sp);
}

// 8006CEF4 (size) -> address: 8006DE7C (size); with size 0, 80030788 (0) and 800308B8
// (0xA, the byte at 805D7380, 0, 4, -1, 0xFF, 0xFF, 0) (an error report); then 8008BFBC,
// 8008BDB8 (the byte at 805D7380, 1, 0), 8008BBE0 (size, 0). When that gives 0,
// 8001520C (801FB608) and the original then loops for ever (the game stops: a fatal
// allocation failure, by the look); else 8006DEB4 and the address is returned. Frame
// 0x10: r31 saved at +0xC, = size during the calls up to 8008BBE0 and the address from
// then on. Caller: 8006D350 (in 8006D264).
// Time: 6, 2, [2, 9], 1, 4, 3, 2, then 1 and 7 (or 4 and 1 a pass for ever).
void Alloc_8006CEF4(void) {
    uint32_t size = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, size);
    g_charge(6);
    g_call(LOCK_8006DE7C);
    g_charge(2);
    if (size == 0) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(CALL_80030788);
        g_charge(9);
        g_set_gpr(4, g_read8(SLOT_805D7380));
        g_set_gpr(3, 0xA);
        g_set_gpr(5, 0);
        g_set_gpr(6, 4);
        g_set_gpr(7, 0xFFFFFFFF);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call(CALL_800308B8);
    }
    g_charge(1);
    g_call(CALL_8008BFBC);
    g_charge(4);
    g_set_gpr(3, g_read8(SLOT_805D7380));
    g_set_gpr(4, 1);
    g_set_gpr(5, 0);
    g_call(SLOT_SET_8008BDB8);
    g_charge(3);
    g_set_gpr(3, size);
    g_set_gpr(4, 0);
    g_call(ALLOC_8008BBE0);
    g_charge(2);
    uint32_t address = g_gpr(3);
    g_set_gpr(31, address);
    if (address == 0) {
        // Never seen in a run: the original reports (a call with a variable argument
        // list, cr1's eq bit cleared before it) and then branches to itself for ever,
        // at 8006CF78. The native ends the run there.
        g_charge(4);
        g_set_gpr(3, 0x801FB608);
        g_set_cr_bit(6, false);
        g_call(PRINT_8001520C);
        g_dead_end(0x8006CF78);
        return;
    }
    g_charge(1);
    g_call(UNLOCK_8006DEB4);
    g_charge(7);
    G_RETURN(address);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8006CF98 (&p): 8006DE7C (&p); when the memory state is set up (8006D440) and the byte
// at 8042D98C + 0x12 is not 0: 8008BDB8 (the byte at 805D7380, 1, 0), the count of range
// 1 (8042D98C + 0x20) down by 1, 8008BC20 (p, 0) and p = 0. 8006DEB4 on every path. So a
// free from range 1 (a guess from 8006D160, which does the same for a block's own
// range). r3 as 8006DEB4 leaves it. Frame 0x10: r31 at +0xC (= 1 from the second test
// on), r30 at +8 (= &p). Caller: 8006D424 (in 8006D374).
// Time: 7, 1, 2, then 1 + 1, or 6 and 1 + 1, or 6, 4, 10, 3; 7.
void FreeInRange1_8006CF98(void) {
    uint32_t pp = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, pp);
    g_charge(7);
    g_call(LOCK_8006DE7C);
    g_charge(1);
    g_call(IS_SET_UP_8006D440);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(1);
        g_call_from(UNLOCK_8006DEB4, 0x8006CFC0);
        g_charge(1);
    } else {
        g_charge(6);
        g_set_gpr(31, 1);
        if (g_read8(STATE_8042D98C + 0x12) == 0) {
            g_set_gpr(3, STATE_8042D98C);
            g_charge(1);
            g_call_from(UNLOCK_8006DEB4, 0x8006CFE0);
            g_charge(1);
        } else {
            g_charge(4);
            g_set_gpr(3, g_read8(SLOT_805D7380));
            g_set_gpr(4, 1);
            g_set_gpr(5, 0);
            g_call(SLOT_SET_8008BDB8);
            g_charge(10);
            uint32_t at = STATE_8042D98C + 4;
            g_write32(at + 0x1C, g_read32(at + 0x1C) - 1);
            g_set_gpr(5, at);
            g_set_gpr(4, 0);
            g_set_gpr(3, g_read32(pp));
            g_call(FREE_8008BC20);
            g_charge(3);
            g_write32(pp, 0);
            g_call_from(UNLOCK_8006DEB4, 0x8006D028);
        }
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8006D160 (&p, flag): frees the block p when the memory state is set up (8006D440):
// 8008BC60 (p, frame + 8, frame + 0xC) finds its range, a half at frame + 8. Range
// 0xFFFF (none): the slot is 8006D8A8 () when flag's low byte is not 0, else 8006D86C ()
// (low byte), and 8008BDB8 (the byte at 805D7380, 0xFF, 0); any other range r: nothing
// more when the byte at 8042D98C + 0x11 + r is 0, else 8008BDB8 (the byte at 805D7380,
// r, 0). Then the count at 8042D98C + 0x1C + 4 x (the slot or r) down by 1, 8008BC20 (p,
// 0) and p = 0. 8006DEB4 on every path. r3 as 8006DEB4 leaves it. Frame 0x20: r31 at
// +0x1C (= &p), r30 at +0x18 (= flag, then the slot or range from its call on); the
// range at frame + 8 and the word at frame + 0xC are 8008BC60's. Callers: 82 (from
// 80010534 to 8017BBD0).
// Time: 8, 1, 2, then 1 + 1, or 4, 3, then [2, 1, 2 or 1, 1; 5, 1] or [7, then 1 + 1 or
// 4]; 10, 3; 7.
void Free_8006D160(void) {
    uint32_t pp = G_ARG(0), flag = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, pp);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, flag);
    g_charge(8);
    g_call(LOCK_8006DE7C);
    g_charge(1);
    g_call(IS_SET_UP_8006D440);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(1);
        g_call_from(UNLOCK_8006DEB4, 0x8006D18C);
        g_charge(1);
    } else {
        g_charge(4);
        g_set_gpr(3, g_read32(pp));
        g_set_gpr(4, frame + 8);
        g_set_gpr(5, frame + 0xC);
        g_call(FIND_8008BC60);
        g_charge(3);
        uint32_t range = g_read16(frame + 8);
        uint32_t slot;
        bool go_on = true;
        if (range == 0xFFFF) {
            g_charge(2);
            if ((flag & 0xFF) != 0) {
                g_charge(1);
                g_call(CALL_8006D8A8);
                g_charge(2);
            } else {
                g_charge(1);
                g_call(CALL_8006D86C);
                g_charge(1);
            }
            slot = g_gpr(3) & 0xFF;
            g_charge(5);
            g_set_gpr(30, slot);
            g_set_gpr(3, g_read8(SLOT_805D7380));
            g_set_gpr(4, 0xFF);
            g_set_gpr(5, 0);
            g_call_from(SLOT_SET_8008BDB8, 0x8006D1DC);
            g_charge(1);
        } else {
            g_charge(7);
            slot = range & 0xFF;
            g_set_gpr(30, slot);
            if (g_read8(STATE_8042D98C + slot + 0x11) == 0) {
                g_set_gpr(3, STATE_8042D98C + slot);
                g_charge(1);
                g_call_from(UNLOCK_8006DEB4, 0x8006D200);
                g_charge(1);
                go_on = false;
            } else {
                g_charge(4);
                g_set_gpr(3, g_read8(SLOT_805D7380));
                g_set_gpr(4, slot);
                g_set_gpr(5, 0);
                g_call_from(SLOT_SET_8008BDB8, 0x8006D214);
            }
        }
        if (go_on) {
            g_charge(10);
            uint32_t at = STATE_8042D98C + (slot << 2);
            g_write32(at + 0x1C, g_read32(at + 0x1C) - 1);
            g_set_gpr(5, at);
            g_set_gpr(4, 0);
            g_set_gpr(3, g_read32(pp));
            g_call(FREE_8008BC20);
            g_charge(3);
            g_write32(pp, 0);
            g_call_from(UNLOCK_8006DEB4, 0x8006D248);
        }
    }
    g_charge(7);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    g_set_gpr(1, sp);
}

// 8006D374 (&p): 8006DE7C, 8008BC60 (p, frame + 8, frame + 0xC); when the memory state
// is not set up (8006D440) or the range half at frame + 8 is 0xFFFF, the words at
// 8042DA5C are searched (count + 1 of them, the count at 805D8998, unsigned) for p: the
// first equal one gets 800112A4 (p), p = 0 and that word = 0, and the search stops; the
// search sets its flag when it ends either way. Then, when the state is set up (8006D440
// again) and the flag is not set (only when the search was not made), 8006CF98 (&p).
// 8006DEB4 at the end. r3 as 8006DEB4 leaves it. Frame 0x30: r27-r31 by stmw at +0x1C;
// r27 = &p, r29 = the flag from the start, r28 = the index, r30 the word's address and
// r31 = 0 in the search. Callers: 801967F4, 80196864, 801968F8, 80196978.
// Time: 17, 4, 1, 2, [3]; search: 5, then a pass: 3, 2, 4, [1, 3], 2; at the end 3 [+ 2]
// and 1; 1, 2, [2, [2]], 1, 16.
void FreeAny_8006D374(void) {
    uint32_t pp = G_ARG(0);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(27, frame + 0x1C);
    g_set_gpr(27, pp);
    g_set_gpr(29, 0);
    uint32_t found = 0;
    g_charge(17);
    g_call(LOCK_8006DE7C);
    g_charge(4);
    g_set_gpr(3, g_read32(pp));
    g_set_gpr(4, frame + 8);
    g_set_gpr(5, frame + 0xC);
    g_call(FIND_8008BC60);
    g_charge(1);
    g_call_from(IS_SET_UP_8006D440, 0x8006D3A0);
    g_charge(2);
    bool search = (g_gpr(3) & 0xFF) == 0;
    if (!search) {
        g_charge(3);
        search = g_read16(frame + 8) == 0xFFFF;
    }
    if (search) {
        g_charge(5);
        uint32_t index = 0, at = OWNERS_8042DA5C;
        g_set_gpr(28, 0);
        g_set_gpr(30, at);
        g_set_gpr(31, 0);
        for (;;) {
            g_charge(3);
            if (index > g_read32(0x805D8998)) break;
            g_charge(2);
            if ((found & 0xFF) != 0) break;
            g_charge(4);
            uint32_t word = g_read32(at);
            uint32_t p = g_read32(pp);
            if (word == p) {
                g_charge(1);
                g_set_gpr(3, p);
                g_call(CALL_800112A4);
                g_charge(3);
                g_write32(pp, 0);
                found = 1;
                g_set_gpr(29, 1);
                g_write32(at, 0);
            }
            g_charge(2);
            at += 4;
            index += 1;
            g_set_gpr(30, at);
            g_set_gpr(28, index);
        }
        g_charge(1);
        found = 1;
        g_set_gpr(29, 1);
    }
    g_charge(1);
    g_call_from(IS_SET_UP_8006D440, 0x8006D40C);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(2);
        if ((found & 0xFF) == 0) {
            g_charge(2);
            g_set_gpr(3, pp);
            g_call(FREE_IN_RANGE_8006CF98);
        }
    }
    g_charge(1);
    g_call(UNLOCK_8006DEB4);
    g_charge(16);
    load_regs_from(27, frame + 0x1C);
    g_set_gpr(1, sp);
}

// 8006D448 (): sets up the memory state: 8006DE40, 8006DE7C; when the byte at 805D7380
// is 0xFF it becomes 800306E8's result (low byte); 8008BEE8 (that byte, 9, 100000),
// 8008B254; then the record at 8042D98C: word +0 = 0, +4 = 1, the bytes +8 to +0x18 = 0
// (in the original's order), and the byte at 805D89A0 = 1; 8006DEB4 at the end (r3 =
// 8042D98C, r4 = 0). r3 as 8006DEB4 leaves it. Frame 0x10, no saved register. Caller:
// 8003C0DC (in 8003C0D0). Time: 4, 1, 3, [1, 1], 5, 1, 23, 5.
void MemoryStateInit_8006D448(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(CALL_8006DE40);
    g_charge(1);
    g_call(LOCK_8006DE7C);
    g_charge(3);
    if (g_read8(SLOT_805D7380) == 0xFF) {
        g_charge(1);
        g_call(CALL_800306E8);
        g_charge(1);
        g_write8(SLOT_805D7380, (uint8_t)g_gpr(3));
    }
    g_charge(5);
    g_set_gpr(3, g_read8(SLOT_805D7380));
    g_set_gpr(5, 100000);
    g_set_gpr(4, 9);
    g_call(CALL_8008BEE8);
    g_charge(1);
    g_call(CALL_8008B254);
    g_charge(23);
    static const uint8_t bytes[] = {8, 0x11, 9, 0x12, 0xA, 0x13, 0xB, 0x14,
                                    0xC, 0x15, 0xD, 0x16, 0xE, 0x17, 0xF, 0x18};
    g_write32(STATE_8042D98C, 0);
    g_write32(STATE_8042D98C + 4, 1);
    for (unsigned i = 0; i < sizeof bytes; i++) g_write8(STATE_8042D98C + bytes[i], 0);
    g_write8(0x805D89A0, 1);
    g_set_gpr(3, STATE_8042D98C);
    g_set_gpr(4, 0);
    g_call(UNLOCK_8006DEB4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8006FDD8 (n) -> record or 0: when 8006F4CC (n) gives 1 (signed half): a 0x14-byte
// record (8006D044 (0x14, 1)) kept at frame + 8, half +0 = 0x10, half +2 = n; then three
// blocks, each allocated (8006D044 (size, 1)), stored in the record and cleared with
// 80003100 (block, 0, size): 0x58 bytes at +4 (then 8006F4EC (the half at +2, signed,
// that block)), 0x60 at +8 and 0x60 at +0xC; then, when 8006F524 (the half at +2) gives 1,
// bit 0 of the first byte of the block at +8 is set; +0x10 = 8006F5CC (a function's
// address) and the record is returned. When an allocation fails, what was allocated is
// freed with 8006D160 (&field, 1), the record last (through frame + 8), and 0 returned.
// What the record is for is not known (the callees' names in natives.def say a pad's
// state, a guess). Frame 0x20: r31 at +0x1C (= n), the record's address at frame + 8.
// Caller: 8006F8F8 (in 8006F894).
// Time: 6, 3, then 2 (not 1); 3, 3, 7, 6, 3, 4, 3, 6, 3, 3, 6, 3, 3, 3, [5], 6; a
// failed allocation: 1 after the first; 3, 4, 3, 1 after the others, from where it fails;
// 6 at the end.
void NewPadRecord_8006FDD8(void) {
    uint32_t n = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    uint32_t temp = frame + 8;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, n);
    g_charge(6);
    g_call(CALL_8006F4CC);
    g_charge(3);
    if ((int16_t)g_gpr(3) != 1) {
        g_charge(2);
        G_RETURN(0);
    } else {
        g_charge(3);
        g_set_gpr(3, 0x14);
        g_set_gpr(4, 1);
        g_call_from(ALLOC_8006D044, 0x8006FE0C);
        g_charge(3);
        uint32_t record = g_gpr(3);
        g_write32(temp, record);
        int failed = 0;  // 1: the first block, 2: the second, 3: the third
        if (record == 0) {
            g_charge(1);
            G_RETURN(0);
        } else {
            g_charge(7);
            g_write16(record, 0x10);
            g_write16(g_read32(temp) + 2, (uint16_t)n);
            g_set_gpr(3, 0x58);
            g_set_gpr(4, 1);
            g_set_gpr(5, g_read32(temp));  // the record, as the original has it in r5
            g_call_from(ALLOC_8006D044, 0x8006FE34);
            g_charge(6);
            g_write32(g_read32(temp) + 4, g_gpr(3));
            uint32_t block = g_read32(g_read32(temp) + 4);
            g_set_gpr(3, block);
            if (block == 0) {
                failed = 1;
            } else {
                g_charge(3);
                g_set_gpr(4, 0);
                g_set_gpr(5, 0x58);
                g_call_from(CALL_80003100, 0x8006FE58);
                g_charge(4);
                uint32_t r = g_read32(temp);
                g_set_gpr(3, (uint32_t)(int32_t)(int16_t)g_read16(r + 2));
                g_set_gpr(4, g_read32(r + 4));
                g_call(CALL_8006F4EC);
                g_charge(3);
                g_set_gpr(3, 0x60);
                g_set_gpr(4, 1);
                g_call_from(ALLOC_8006D044, 0x8006FE74);
                g_charge(6);
                g_write32(g_read32(temp) + 8, g_gpr(3));
                block = g_read32(g_read32(temp) + 8);
                g_set_gpr(3, block);
                if (block == 0) {
                    failed = 2;
                } else {
                    g_charge(3);
                    g_set_gpr(4, 0);
                    g_set_gpr(5, 0x60);
                    g_call_from(CALL_80003100, 0x8006FE98);
                    g_charge(3);
                    g_set_gpr(3, 0x60);
                    g_set_gpr(4, 1);
                    g_call_from(ALLOC_8006D044, 0x8006FEA4);
                    g_charge(6);
                    g_write32(g_read32(temp) + 0xC, g_gpr(3));
                    uint32_t r4 = g_read32(temp);
                    g_set_gpr(4, r4);
                    block = g_read32(r4 + 0xC);
                    g_set_gpr(3, block);
                    if (block == 0) {
                        failed = 3;
                    } else {
                        g_charge(3);
                        g_set_gpr(4, 0);
                        g_set_gpr(5, 0x60);
                        g_call_from(CALL_80003100, 0x8006FEC8);
                        g_charge(3);
                        g_set_gpr(3, (uint32_t)(int32_t)(int16_t)g_read16(g_read32(temp) + 2));
                        g_call(CALL_8006F524);
                        g_charge(3);
                        if ((int16_t)g_gpr(3) == 1) {
                            g_charge(5);
                            uint32_t b = g_read32(g_read32(temp) + 8);
                            g_write8(b, g_read8(b) | 1);
                        }
                        g_charge(6);
                        g_set_gpr(4, 0x80070000);
                        g_write32(g_read32(temp) + 0x10, 0x8006F5CC);
                        G_RETURN(g_read32(temp));
                    }
                }
            }
            if (failed >= 3) {
                g_charge(3);
                g_set_gpr(3, g_gpr(4) + 8);
                g_set_gpr(4, 1);
                g_call_from(FREE_8006D160, 0x8006FF18);
            }
            if (failed >= 2) {
                g_charge(4);
                g_set_gpr(3, g_read32(temp) + 4);
                g_set_gpr(4, 1);
                g_call_from(FREE_8006D160, 0x8006FF28);
            }
            if (failed >= 1) {
                g_charge(3);
                g_set_gpr(3, temp);
                g_set_gpr(4, 1);
                g_call_from(FREE_8006D160, 0x8006FF34);
                g_charge(1);
                G_RETURN(0);
            }
        }
    }
    g_charge(6);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}
