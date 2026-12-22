// Round 13 batch a: short functions of 8000F904-80033A44 that call other game functions,
// several of which can make the thread sleep or give way to another (the OS semaphore
// functions, DVDClose, and what they reach; tools/g_call_check.py lists them). Some wait
// on or signal the semaphores of a block at 803D13E8, some allocate small records with
// 8006D044 (by its use here: (size, flag) -> address) and free them with 8006D160 (by
// its use here: (&pointer, flag)), some walk linked lists. What the records are is not
// known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them, and each block's time charged before
// the call that ends it (other threads and interrupt handlers read the clock while this
// one is in a call); `mtlr` counts 2, `mulli` 3. Callers named are every direct `bl`
// site in the binary (tools/blocks.py --callers).
//
// Stack frames: every function here builds its original's frame around its calls, on
// every path: the back chain at sp - size, the return address g_lr() at sp + 4, each
// register the original saves written to its slot, r1 at the frame during the calls,
// each callee-saved register holding during a call what the original has in it there,
// words the original writes in its frame (a temporary whose address goes to a callee)
// at the original's address; at the end the saved registers are loaded back from their
// slots, as the original does, and r1 is put back. Each callee gets the argument
// registers as the original leaves them. Functions whose r3 is whatever the last callee
// leaves are declared INT and leave it so.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ALLOC_8006D044 = 0x8006D044,      // (size, flag) -> address, by its use here; not native
    FREE_8006D160 = 0x8006D160,       // (&pointer, flag), by its use here; not native
    COUNT_UP_800306E8 = 0x800306E8,   // CountUp805D84E0ClearFirst_800306E8 (native)
    SET_HANDLERS_8006CD6C = 0x8006CD6C,  // SetHandlers_8006CD6C (native)
    CALL_8008BE04 = 0x8008BE04,
    CALL_8003C0D0 = 0x8003C0D0,
    CALL_80035B28 = 0x80035B28,
    CALL_8013C8C0 = 0x8013C8C0,       // (buffer, 805D8420) -> 0 or not
    ALLOC_800105E4 = 0x800105E4,      // (size) -> address, by its use here; not native
    OS_INIT_SEMAPHORE = 0x800C42E0,   // OSInitSemaphore (semaphore, count)
    OS_SIGNAL_SEMAPHORE = 0x800C43FC, // OSSignalSemaphore (semaphore)
    INIT_SEMAPHORE_BLOCK_80010AE4 = 0x80010AE4,  // in this batch
    CALL_80010B38 = 0x80010B38,       // (block): not native
    COUNT_DOWN_SIGNAL_80010BC0 = 0x80010BC0,  // CountDownSignal_80010BC0 (native)
    SPRINTF_80014FEC = 0x80014FEC,    // sprintf (buffer, format, ...)
    CALL_8001520C = 0x8001520C,       // (format, ...): variadic, by the caller's crclr
    MAKE_RECORD8_8002C308 = 0x8002C308,     // in this batch
    MAKE_RECORD8_8002C46C = 0x8002C46C,     // in this batch
    MAKE_RECORD2C_8002D1B4 = 0x8002D1B4,    // in this batch
    RESET_8002D24C = 0x8002D24C,      // ResetHalfArrayRecord_8002D24C (native)
    CALL_8002D35C = 0x8002D35C,       // (record, count): not native
    CALL_8002D420 = 0x8002D420,       // (record, index): not native
    EACH_8002D854 = 0x8002D854,       // in this batch
    CALL_8002DE28 = 0x8002DE28,       // (record, record + 0x20, record + 0x1C): not native
    DVD_CLOSE = 0x800B16A0,           // DVDClose (file info)
    CALL_80031A88 = 0x80031A88,
    TABLE_CONTAINS_8004DB58 = 0x8004DB58,   // WordTable803F057C_Contains (native)
    CALL_8003F834 = 0x8003F834,       // (word, 1): not native
    CALL_8003F72C = 0x8003F72C,       // (word, value): not native
    CALL_800308B8 = 0x800308B8,       // eight arguments in r3-r10: not native
    CALL_80030788 = 0x80030788,       // (0): not native
    CALL_8006D750 = 0x8006D750,
    CALL_8006D8E8 = 0x8006D8E8,
    CALL_8006D794 = 0x8006D794,
    CALL_8006D910 = 0x8006D910,
    SET_WORD_8013EE58 = 0x8013EE58,   // CallSetWord805D9330_8013EE58 (native)
    RETURN_ONE_80154C0C = 0x80154C0C, // ReturnOne_80154C0C (native)
    CALL_80030A20 = 0x80030A20,       // (801FA270, 801FA294, 0x40010): not native
    CALL_80011150 = 0x80011150,       // (-1): not native
    NOTHING_80032F8C = 0x80032F8C,    // Nothing_80032F8C (native)
    CALL_80033AE4 = 0x80033AE4,       // (node): not native

    SEMAPHORE_BLOCK = 0x803D13E8,     // a word, two counts, then semaphores at +0xC..
    BYTE_805D7008 = 0x805D7008,
    BYTE_805D7400 = 0x805D7400,
    LIST_801FA418 = 0x801FA418,       // a list head: +4 the first node, nodes linked by +0
};

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// small_fields_r8f.c.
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

// ---------------------------------------------------------------------------------
// Start-up and one-call wrappers

// 8000F904 (): the bytes at 805D7008 and 805D7400, each set from 800306E8 () when it is
// 0xFF, then 8008BE04 (10) and 8006CD6C (). r3 as 8006CD6C leaves it. Frame 0x10, no
// saved register. Caller: 800101D4 (in 800101AC). Time: 6; 1 before each 800306E8 and 1
// after; 3 before the second test; 2 before 8008BE04; 1 before 8006CD6C; 5 at the end.
void InitBytesAndCall_8000F904(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read8(BYTE_805D7008) == 0xFF) {
        g_charge(1);
        g_call_from(COUNT_UP_800306E8, 0x8000F91C);
        g_write8(BYTE_805D7008, (uint8_t)g_gpr(3));
        g_charge(1);
    }
    g_charge(3);
    if (g_read8(BYTE_805D7400) == 0xFF) {
        g_charge(1);
        g_call_from(COUNT_UP_800306E8, 0x8000F930);
        g_write8(BYTE_805D7400, (uint8_t)g_gpr(3));
        g_charge(1);
    }
    g_charge(2);
    g_set_gpr(3, 10);
    g_call(CALL_8008BE04);
    g_charge(1);
    g_call(SET_HANDLERS_8006CD6C);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8000F95C (): 8003C0D0 () and its r3. Frame 0x10. Caller: 800101D8 (in 800101AC).
// Time: 4, 5.
void Call8003C0D0_8000F95C(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_8003C0D0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8000F9D4 (): 80035B28 () and its r3. Frame 0x10. Caller: 8000FA98 (in 8000FA58).
// Time: 4, 5.
void Call80035B28_8000F9D4(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80035B28);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8000FB00 () -> 1 when 8013C8C0 (frame + 8, 805D8420) returns other than 0, else 0. The
// callee is given frame + 8, with 0x68 bytes above it in this function's 0x70-byte
// frame (what it fills in is not known). Caller: 8003BF20 (in 8003BDE4). Time: 6, then 2
// and 2 for 0 or 2 and 1 for 1, then 5.
void Call8013C8C0IsNonzero_8000FB00(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x70);
    g_set_gpr(4, 0x805D8420);
    g_set_gpr(3, sp - 0x70 + 8);
    g_call(CALL_8013C8C0);
    uint32_t result;
    if ((int32_t)g_gpr(3) == 0) {
        g_charge(4);
        result = 0;
    } else {
        g_charge(3);
        result = 1;
    }
    g_charge(5);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 800104DC (size) -> 8006D044 (size, 1): the size goes through the frame word at
// frame + 8 first. Frame 0x10. Callers: 8017B75C (in 8017B720), 8017C39C (in
// 8017C370). Time: 7, 5.
void Alloc1ViaFrame_800104DC(void) {
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_write32(frame + 8, g_gpr(3));
    g_set_gpr(4, 1);
    g_set_gpr(3, g_read32(frame + 8));
    g_call(ALLOC_8006D044);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80010508 (p): when p is not 0, 8006D160 (frame + 8, 1) with p in that frame word (by
// its use, frees p; the word is the pointer it clears). r3 is p when 0, else as the
// callee leaves it. Frame 0x30, r31 saved at frame + 0x2C and = the frame (a frame
// pointer) during the call; p always written at frame + 8. The original has an
// unreachable call of 8001F09C after the free. Callers: 92, the first 80011128 (in
// 800110FC). Time: 9; 3 and 1 when p is not 0; 8.
void FreeViaFrame_80010508(void) {
    g_charge(9);
    uint32_t sp = enter_frame(0x30);
    uint32_t frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, frame);
    g_write32(frame + 8, g_gpr(3));
    if (g_read32(frame + 8) != 0) {
        g_charge(3);
        g_set_gpr(3, frame + 8);
        g_set_gpr(4, 1);
        g_call(FREE_8006D160);
        g_charge(1);
    }
    g_charge(8);
    load_reg(31, frame + 0x2C);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// The semaphore block at 803D13E8 and its neighbours

// 80010AE4 (block): s = 800105E4 (0xC), OSInitSemaphore (s, 1), then the block's words
// +0 = s, +4 = 0, +8 = 0. r3 as OSInitSemaphore leaves it. Frame 0x10, r31 at frame +
// 0xC (= s during the second call), r30 at frame + 8 (= block during both). Callers:
// 80010D14 (in 80010D00), 8006DE60 (in 8006DE40), 8008BECC (in 8008BE04). Time: 8, 3,
// 11.
void InitSemaphoreBlock_80010AE4(void) {
    uint32_t block = g_gpr(3);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, block);
    g_set_gpr(3, 0xC);
    g_call(ALLOC_800105E4);
    g_charge(3);
    uint32_t s = g_gpr(3);
    g_set_gpr(31, s);
    g_set_gpr(4, 1);
    g_call(OS_INIT_SEMAPHORE);
    g_charge(11);
    g_write32(block, s);
    g_write32(block + 4, 0);
    g_write32(block + 8, 0);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80010D00 (): 80010AE4 (803D13E8). Frame 0x10. Caller: 80010224 (in 800101F4). Time:
// 6, 5.
void InitSemaphoreBlock803D13E8_80010D00(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, SEMAPHORE_BLOCK);
    g_call(INIT_SEMAPHORE_BLOCK_80010AE4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80010D28 (): 80010B38 (803D13E8). Frame 0x10. Callers: 8001103C (in 80010FD4),
// 800ED6B4 (in 800ED3D0). Time: 6, 5.
void Call80010B38On803D13E8_80010D28(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, SEMAPHORE_BLOCK);
    g_call(CALL_80010B38);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80010D50 (): 80010BC0 (803D13E8). Frame 0x10. Callers: 80011040 (in 80010FD4),
// 8005F2C4 (in 8005F2B0), 800ED6D4 (in 800ED3D0). Time: 6, 5.
void CountDownSignal803D13E8_80010D50(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, SEMAPHORE_BLOCK);
    g_call(COUNT_DOWN_SIGNAL_80010BC0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80010DB4 (): OSSignalSemaphore (803D13F4). Frame 0x10. Caller: 8005F2C8 (in
// 8005F2B0). Time: 6, 5.
void SignalSemaphore803D13F4_80010DB4(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, 0x803D13F4);
    g_call(OS_SIGNAL_SEMAPHORE);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80010DDC (): OSSignalSemaphore (803D1400). Frame 0x10. Caller: 8005F418 (in
// 8005F348). Time: 6, 5.
void SignalSemaphore803D1400_80010DDC(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, 0x803D1400);
    g_call(OS_SIGNAL_SEMAPHORE);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Text

// 80027054 (value, buffer, base) -> buffer: with base 10, sprintf (buffer, the format at
// 805D6FF8, value); any other base reports through 8001520C (the format at 801FA000,
// with r5 = value and r4 = buffer as they stand) and returns 0. A number-to-text
// function by its shape (a guess); both callers pass base 10. cr1's eq bit is cleared
// before each variadic callee (no float arguments), as the original does it whatever
// the caller left there. Frame 0x10, r31 at frame + 0xC (= buffer during
// the call). Callers: 80112230 (in 80111FBC), 801243DC (in 80124364). Time: 8; 4 and 2
// for base 10, else 4 and 1; 6.
void NumberToText_80027054(void) {
    uint32_t value = g_gpr(3), buffer = g_gpr(4), base = g_gpr(5);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_set_gpr(5, value);
    save_reg(31, frame + 0xC);
    g_set_gpr(31, buffer);
    uint32_t result;
    if ((int32_t)base == 10) {
        g_charge(4);
        g_set_gpr(3, buffer);
        g_set_gpr(4, 0x805D6FF8);
        g_set_cr_bit(6, false);
        g_call(SPRINTF_80014FEC);
        g_charge(2);
        result = buffer;
    } else {
        g_charge(4);
        g_set_gpr(3, 0x801FA000);
        g_set_cr_bit(6, false);
        g_call(CALL_8001520C);
        g_charge(1);
        result = 0;
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// ---------------------------------------------------------------------------------
// Records made with 8006D044

// 8002C308 (count) -> r: r = 8006D044 (8, 0), then r's word +0 = 8006D044 (count * 12,
// 0), half +4 = count, half +6 = -1 (count taken as a signed half). Frame 0x10, r31 at
// frame + 0xC (= r during the second call), r30 at frame + 8 (= count during both); r5 =
// r at the second call. Caller: 8002C3E0 (in 8002C370). Time: 9, 8, 12.
void MakeRecord12_8002C308(void) {
    uint32_t count = g_gpr(3);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_set_gpr(4, 0);
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, count);
    g_set_gpr(3, 8);
    g_call_from(ALLOC_8006D044, 0x8002C328);
    g_charge(8);
    uint32_t r = g_gpr(3);
    g_set_gpr(5, r);
    g_set_gpr(3, (uint32_t)(int32_t)(int16_t)count * 12u);
    g_set_gpr(4, 0);
    g_set_gpr(31, r);
    g_call_from(ALLOC_8006D044, 0x8002C340);
    g_charge(12);
    g_write32(r, g_gpr(3));
    g_write16(r + 4, (uint16_t)count);
    g_write16(r + 6, 0xFFFF);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(r);
}

// 8002C46C (count) -> r: as 8002C308 with count * 8 for the second allocation (and r5
// not set). Frame alike. Caller: 8002C540 (in 8002C4D0). Time: 9, 5, 12.
void MakeRecord8_8002C46C(void) {
    uint32_t count = g_gpr(3);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_set_gpr(4, 0);
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, count);
    g_set_gpr(3, 8);
    g_call_from(ALLOC_8006D044, 0x8002C48C);
    g_charge(5);
    uint32_t r = g_gpr(3);
    g_set_gpr(31, r);
    g_set_gpr(4, 0);
    g_set_gpr(3, (uint32_t)(int32_t)(int16_t)count << 3);
    g_call_from(ALLOC_8006D044, 0x8002C4A0);
    g_charge(12);
    g_write32(r, g_gpr(3));
    g_write16(r + 4, (uint16_t)count);
    g_write16(r + 6, 0xFFFF);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(r);
}

// 8002C370 and 8002C4D0 (record, &index, count): the first slot i (0 <= i < the signed
// half at record + 2) whose signed half in the table at record's word +0xC is 0; when
// there is one, that half = kind (7 or 8), the half at &index = i, and record's word
// table at +0x10 gets make (count) at slot i (8002C308 or 8002C46C). r3 as the original
// leaves it: make's result; with no free slot, record's word +0xC when the search read
// it, else record. Frame 0x10, r31 at frame + 0xC (= i, sign-extended from 16 bits,
// during the call), r30 at frame + 8 (= record); r6 = the half table, r7 = kind, r8 = i
// at the call. Time: 10; 3 per test of i, 4 per slot read, 2 per slot passed; 3; then 7
// with no free slot, or 7, the call, 3 and 7.
static uint32_t find_free_slot(uint32_t record, uint32_t *i_out, uint32_t *r3_out) {
    uint32_t time = 10, r3 = record;
    int32_t limit = (int16_t)g_read16(record + 2);
    uint32_t i = 0, off = 0;
    for (;;) {
        time += 3;
        if (!((int32_t)(int16_t)i < limit)) break;
        time += 4;
        r3 = g_read32(record + 0xC);
        if ((int16_t)g_read16(r3 + off) == 0) break;
        time += 2;
        off += 2;
        i++;
    }
    time += 3;
    *i_out = i;
    *r3_out = r3;
    return time;
}

void TakeFreeSlotKind7_8002C370(void) {
    uint32_t record = g_gpr(3), index_at = g_gpr(4), count = g_gpr(5);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, record);
    uint32_t i, r3;
    uint32_t time = find_free_slot(record, &i, &r3);
    int32_t limit = (int16_t)g_read16(record + 2);
    int32_t slot = (int16_t)i;
    g_set_gpr(31, (uint32_t)slot);
    if (slot == limit) {
        g_charge(time + 7);
        g_set_gpr(3, r3);
    } else {
        g_charge(time + 7);
        uint32_t table = g_read32(record + 0xC);
        g_write16(table + ((uint32_t)slot << 1), 7);
        g_write16(index_at, (uint16_t)i);
        g_set_gpr(6, table);
        g_set_gpr(7, 7);
        g_set_gpr(8, i);
        g_set_gpr(3, count);
        g_call(MAKE_RECORD8_8002C308);
        g_charge(3);
        uint32_t words = g_read32(record + 0x10);
        g_write32(words + ((uint32_t)slot << 2), g_gpr(3));
        g_set_gpr(4, words);
        g_charge(7);
    }
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

void TakeFreeSlotKind8_8002C4D0(void) {
    uint32_t record = g_gpr(3), index_at = g_gpr(4), count = g_gpr(5);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, record);
    uint32_t i, r3;
    uint32_t time = find_free_slot(record, &i, &r3);
    int32_t limit = (int16_t)g_read16(record + 2);
    int32_t slot = (int16_t)i;
    g_set_gpr(31, (uint32_t)slot);
    if (slot == limit) {
        g_charge(time + 7);
        g_set_gpr(3, r3);
    } else {
        g_charge(time + 7);
        uint32_t table = g_read32(record + 0xC);
        g_write16(table + ((uint32_t)slot << 1), 8);
        g_write16(index_at, (uint16_t)i);
        g_set_gpr(6, table);
        g_set_gpr(7, 8);
        g_set_gpr(8, i);
        g_set_gpr(3, count);
        g_call(MAKE_RECORD8_8002C46C);
        g_charge(3);
        uint32_t words = g_read32(record + 0x10);
        g_write32(words + ((uint32_t)slot << 2), g_gpr(3));
        g_set_gpr(4, words);
        g_charge(7);
    }
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8002D1B4 (a, b) -> r: r = 8006D044 (0x2C, 0); half r + 2 = b, half r + 0 = a; word
// +0xC = 8006D044 (b * 2, 0), +0x10 = 8006D044 (b * 4, 0), +8 = 8006D044 (a * 12, 0),
// a and b taken as signed halves. Frame 0x20: r31 at +0x1C, r30 at +0x18, r29 at +0x14,
// r28 at +0x10; during the calls r28 = a, r29 = b, and from the second on r30 = r, r31 =
// b sign-extended. Caller: 8002D9B0 (in 8002D994). Time: 12, 7, 4, 7, 11.
void MakeRecord2C_8002D1B4(void) {
    uint32_t a = g_gpr(3), b = g_gpr(4);
    g_charge(12);
    uint32_t sp = enter_frame(0x20);
    uint32_t frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, b);
    g_set_gpr(4, 0);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, a);
    g_set_gpr(3, 0x2C);
    g_call_from(ALLOC_8006D044, 0x8002D1E0);
    g_charge(7);
    uint32_t r = g_gpr(3);
    g_write16(r + 2, (uint16_t)b);
    g_set_gpr(30, r);
    uint32_t bs = (uint32_t)(int32_t)(int16_t)b;
    g_set_gpr(31, bs);
    g_set_gpr(4, 0);
    g_write16(r, (uint16_t)a);
    g_set_gpr(3, bs << 1);
    g_call_from(ALLOC_8006D044, 0x8002D1FC);
    g_charge(4);
    g_write32(r + 0xC, g_gpr(3));
    g_set_gpr(3, bs << 2);
    g_set_gpr(4, 0);
    g_call_from(ALLOC_8006D044, 0x8002D20C);
    g_charge(7);
    g_write32(r + 0x10, g_gpr(3));
    g_set_gpr(3, (uint32_t)(int32_t)(int16_t)a * 12u);
    g_set_gpr(4, 0);
    g_call_from(ALLOC_8006D044, 0x8002D220);
    g_charge(11);
    g_write32(r + 8, g_gpr(3));
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    G_RETURN(r);
}

// 8002D854 (record): with the signed half n at record + 4 not 0: 8002D35C (record, n)
// when record's word +0x18 is 0, then 8002D420 (record, i) for i = 0 while i < the half
// at +4 (read again each time). r3: record when n is 0, else the final i sign-extended
// from 16 bits. Frame 0x10, r31 at frame + 0xC (= i during the loop's calls), r30 at
// frame + 8 (= record). Caller: 8002D8DC (in 8002D8C8). Time: 9; then 7 when n is 0;
// else 3, 1 before 8002D35C, 2, and 4 per test of i, 3 before each 8002D420 and 1 after,
// 7.
void ForEachIndex_8002D854(void) {
    uint32_t record = g_gpr(3);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, record);
    uint32_t n = (uint32_t)(int32_t)(int16_t)g_read16(record + 4);
    g_set_gpr(4, n);
    if ((int16_t)n != 0) {
        g_charge(3);
        if (g_read32(record + 0x18) == 0) {
            g_charge(1);
            g_call(CALL_8002D35C);
        }
        g_charge(2);
        uint32_t i = 0;
        g_set_gpr(31, i);
        for (;;) {
            g_charge(4);
            int32_t limit = (int16_t)g_read16(record + 4);
            uint32_t is = (uint32_t)(int32_t)(int16_t)i;
            g_set_gpr(3, is);
            if (!((int32_t)is < limit)) break;
            g_charge(3);
            g_set_gpr(3, record);
            g_set_gpr(4, i);
            g_call_from(CALL_8002D420, 0x8002D898);
            g_charge(1);
            i++;
            g_set_gpr(31, i);
        }
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8002D8C8 (record): 8002D854 (record); then the three words at record's word +8 copied
// to record + 0x20..+0x28, the single 0.0 (805D9FB0) stored at record + 0x1C, and
// 8002DE28 (record, record + 0x20, record + 0x1C) with r6, r7 as the original leaves
// them (the first source word and the source). Leaves f0 = the single 0.0 loaded from
// 805D9FB0 (both halves) at the second call; after it, as that callee leaves f0. r3 as
// 8002DE28 leaves it. Frame 0x10, r31 at frame + 0xC (= record). Callers: 80046494,
// 800464CC (in 80046454). Time: 6, 13, 6.
void ResetAndCopyFromSource_8002D8C8(void) {
    uint32_t record = g_gpr(3);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, record);
    g_call(EACH_8002D854);
    g_charge(13);
    uint32_t src = g_read32(record + 8);
    uint32_t zero_bits = g_read32(0x805D9FB0);
    g_set_fpr_single(0, load_single(0x805D9FB0));
    uint32_t w0 = g_read32(src);
    uint32_t w1 = g_read32(src + 4);
    g_write32(record + 0x20, w0);
    g_write32(record + 0x24, w1);
    uint32_t w2 = g_read32(src + 8);
    g_write32(record + 0x28, w2);
    g_write32(record + 0x1C, zero_bits);
    g_set_gpr(3, record);
    g_set_gpr(4, record + 0x20);
    g_set_gpr(5, record + 0x1C);
    g_set_gpr(6, w0);
    g_set_gpr(7, src);
    g_call(CALL_8002DE28);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8002D994 (&out, a, b): *out = 8002D1B4 (a, b), then 8002D24C (*out, read again). r3
// as 8002D24C leaves it. Frame 0x10, r31 at frame + 0xC (= &out). Callers: 8004646C,
// 800464A4 (in 80046454). Time: 8, 3, 6.
void MakeAndResetRecord_8002D994(void) {
    uint32_t out = g_gpr(3), a = g_gpr(4), b = g_gpr(5);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_call(MAKE_RECORD2C_8002D1B4);
    g_charge(3);
    g_write32(out, g_gpr(3));
    g_set_gpr(3, g_read32(out));
    g_call(RESET_8002D24C);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Files and lists

// 80030E84 (i): in the i-th 0x50-byte entry of the table at 80240078, the word +0x10 =
// -1, then DVDClose (entry + 0x14) (a DVD file info there, by the callee). r4 = -1 and
// r5 = i * 0x50 at the call, as the original leaves them; r3 as DVDClose leaves it.
// Frame 0x10. Callers: 13, the first 80050454 (in 800503C8). Time: 13, 5.
void CloseFileEntry_80030E84(void) {
    uint32_t i = g_gpr(3);
    g_charge(13);
    uint32_t sp = enter_frame(0x10);
    uint32_t offset = i * 0x50u;
    uint32_t entry = 0x80240078u + offset;
    g_set_gpr(5, offset);
    g_set_gpr(4, 0xFFFFFFFFu);
    g_write32(entry + 0x10, 0xFFFFFFFFu);
    g_set_gpr(3, entry + 0x14);
    g_call(DVD_CLOSE);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 800310C8 () -> 801FA418: 80031A88 (), then, when the word at 801FA418 is not 0, the
// words at 801FA42C, 801FA428 and 801FA430 = 0 in that order. Frame 0x10. Caller:
// 8003C698 (in 8003C624). Time: 4; 4; 4 when the word is not 0; 5.
void CallAndClearList_800310C8(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80031A88);
    g_charge(4);
    if (g_read32(LIST_801FA418) != 0) {
        g_charge(4);
        g_write32(LIST_801FA418 + 0x14, 0);
        g_write32(LIST_801FA418 + 0x10, 0);
        g_write32(LIST_801FA418 + 0x18, 0);
    }
    g_charge(5);
    g_set_gpr(1, sp);
    G_RETURN(LIST_801FA418);
}

// 80031108 (): for each node of the list whose first node is the word at 801FA41C
// (linked by the word at +0, the next one read before the node is handled): when the
// word at 805D85D0 is 0 and 8004DB58 (the node's word +0x10) returns a low byte not 0,
// 8003F834 (that word, 1). r3: 801FA418 when no call is made, else as the last callee
// leaves it. Frame 0x10, r31 at frame + 0xC (= the node), r30 at frame + 8 (= the next
// node) during the calls. Caller: 8003C694 (in 8003C624). Time: 10, 2 (either way to the
// first next node); per node 3, then 2 before 8004DB58 and 2 after, 3 before 8003F834;
// 3 and 2 (next node read) or 1 (none); 2 per test of the node; 7.
void ForEachListNode_80031108(void) {
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(3, LIST_801FA418);
    uint32_t node = g_read32(LIST_801FA418 + 4), next;
    g_set_gpr(31, node);
    g_charge(2);
    next = node != 0 ? g_read32(node) : 0;
    g_set_gpr(30, next);
    for (;;) {
        g_charge(2);
        if (node == 0) break;
        g_charge(3);
        if ((int32_t)g_read32(0x805D85D0) == 0) {
            g_charge(2);
            g_set_gpr(3, g_read32(node + 0x10));
            g_call_from(TABLE_CONTAINS_8004DB58, 0x80031150);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(3);
                g_set_gpr(3, g_read32(node + 0x10));
                g_set_gpr(4, 1);
                g_call_from(CALL_8003F834, 0x80031164);
            }
        }
        g_charge(3);
        node = next;
        g_set_gpr(31, node);
        if (next != 0) {
            g_charge(2);
            next = g_read32(next);
        } else {
            g_charge(1);
            next = 0;
        }
        g_set_gpr(30, next);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 800311A0 (value): 8003F72C (node's word +0x10, value) for each node of the list whose
// first node is the word at 801FA41C, linked by the word at +0 (read after the call). r3:
// 801FA418 with an empty list, else as the last call leaves it. Frame 0x10, r31 at
// frame + 0xC (= the node), r30 at frame + 8 (= value). Callers: 8003FDF0, 8003FE5C,
// 80040070, 80040388. Time: 10; 2 per test of the node, 3 before each call and 1 after;
// 7.
void ForEachListNodeWith_800311A0(void) {
    uint32_t value = g_gpr(3);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_set_gpr(4, 0x80200000);
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, value);
    g_set_gpr(3, LIST_801FA418);
    uint32_t node = g_read32(LIST_801FA418 + 4);
    g_set_gpr(31, node);
    for (;;) {
        g_charge(2);
        if (node == 0) break;
        g_charge(3);
        g_set_gpr(3, g_read32(node + 0x10));
        g_set_gpr(4, value);
        g_call_from(CALL_8003F72C, 0x800311D0);
        g_charge(1);
        node = g_read32(node);
        g_set_gpr(31, node);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80031D9C (b) -> 803E0000: with the byte at 803E7C0C 0, 800308B8 (0x30, the byte at
// 805D7058, 0, 0x31, -1, 0xFF, 0xFF, 0); then, when b's low byte is 0 or 12 or more,
// 80030788 (0) and 800308B8 (0x30, that byte read again, 0, 0x13, -1, 0xFF, 0xFF, 0);
// at the end the byte at 803E7C0C = b. r4 = 803E0000 from the start, as the original
// leaves it. Frame 0x10, r31 at frame + 0xC (= b). Callers: 15, the first 800322B8 (in
// 80032234). Time: 9; 9 before the first call; 2; 2 for the test against 12; 2 before
// 80030788 and 9 after; 8.
void SetByte803E7C0C_80031D9C(void) {
    uint32_t b = g_gpr(3);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_set_gpr(4, 0x803E0000);
    save_reg(31, frame + 0xC);
    g_set_gpr(31, b);
    if (g_read8(0x803E7C0C) == 0) {
        g_charge(9);
        g_set_gpr(4, g_read8(0x805D7058));
        g_set_gpr(3, 0x30);
        g_set_gpr(5, 0);
        g_set_gpr(6, 0x31);
        g_set_gpr(7, 0xFFFFFFFFu);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call_from(CALL_800308B8, 0x80031DE0);
    }
    g_charge(2);
    uint32_t low = b & 0xFF;
    int redraw = 1;
    if (low != 0) {
        g_charge(2);
        if (low < 12) redraw = 0;
    }
    if (redraw) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(CALL_80030788);
        g_charge(9);
        g_set_gpr(4, g_read8(0x805D7058));
        g_set_gpr(3, 0x30);
        g_set_gpr(5, 0);
        g_set_gpr(6, 0x13);
        g_set_gpr(7, 0xFFFFFFFFu);
        g_set_gpr(8, 0xFF);
        g_set_gpr(9, 0xFF);
        g_set_gpr(10, 0);
        g_call_from(CALL_800308B8, 0x80031E1C);
    }
    g_charge(8);
    g_write8(0x803E7C0C, (uint8_t)b);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(0x803E0000);
}

// ---------------------------------------------------------------------------------
// Mode switches

// 80032C54 (): the word at 805D84F4 = 0, then 8006D750 (), 8006D8E8 (), 8013EE58 ().
// r3 as they leave it. Frame 0x10. Callers: 80032C0C, 8003B698, 8003C14C. Time: 6, 1, 1,
// 5.
void SetMode0_80032C54(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write32(0x805D84F4, 0);
    g_call(CALL_8006D750);
    g_charge(1);
    g_call(CALL_8006D8E8);
    g_charge(1);
    g_call(SET_WORD_8013EE58);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80032C84 (): the word at 805D84F4 = 1, then 8006D794 (), 8006D910 (), 8013EE58 ().
// r3 as they leave it. Frame 0x10. Callers: 80032C14, 8003B720, 80043EAC, 801549C8.
// Time: 6, 1, 1, 5.
void SetMode1_80032C84(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write32(0x805D84F4, 1);
    g_call(CALL_8006D794);
    g_charge(1);
    g_call(CALL_8006D910);
    g_charge(1);
    g_call(SET_WORD_8013EE58);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80032E20 (): the byte at 805D85A4 = 0; when 80154C0C () returns 0 (it returns 1),
// 80030A20 (801FA270, 801FA294, 0x40010) and 80011150 (-1); then 80032F8C (). r3 as the
// last callee leaves it. Frame 0x10. Caller: 8003C0F8 (in 8003C0D0). Time: 6, 2, 7 and 2
// on the 0 path, 1, 5.
void StartCheck_80032E20(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write8(0x805D85A4, 0);
    g_call(RETURN_ONE_80154C0C);
    g_charge(2);
    if ((int32_t)g_gpr(3) == 0) {
        g_charge(7);
        g_set_gpr(3, 0x801FA270);
        g_set_gpr(4, 0x801FA294);
        g_set_gpr(5, 0x40010);
        g_call(CALL_80030A20);
        g_charge(2);
        g_set_gpr(3, 0xFFFFFFFFu);
        g_call(CALL_80011150);
    }
    g_charge(1);
    g_call(NOTHING_80032F8C);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Small records freed and made

// 800331FC (&p): the word p copied to frame + 8 (always); when not 0, 8006D160 (frame +
// 8, 1) and then that frame word = 0. &p's own word is not cleared.
// r3: &p when p is 0, else as the callee leaves it. Frame 0x10. Caller: 800579FC (in
// 800577B8). Time: 7; 3 and 2 when p is not 0; 5.
void FreeCopyOfWord_800331FC(void) {
    uint32_t at = g_gpr(3);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    uint32_t p = g_read32(at);
    g_write32(frame + 8, p);
    if (p != 0) {
        g_charge(3);
        g_set_gpr(3, frame + 8);
        g_set_gpr(4, 1);
        g_call(FREE_8006D160);
        g_charge(2);
        g_write32(frame + 8, 0);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80033460 () -> r: r = 8006D044 (0x10, 1), its words +0, +4, +8 = 0. Frame 0x10.
// Callers: 80033670, 8003374C (in 8003360C). Time: 6, 9.
void MakeZeroed10_80033460(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, 0x10);
    g_set_gpr(4, 1);
    g_call(ALLOC_8006D044);
    g_charge(9);
    uint32_t r = g_gpr(3);
    g_write32(r, 0);
    g_write32(r + 4, 0);
    g_write32(r + 8, 0);
    g_set_gpr(1, sp);
}

// 80033498 (p): 8006D160 (frame + 8, 1) with p in that frame word. r3 as the callee
// leaves it. Frame 0x10. Callers: 800335D0 (in 80033524), 80033930 (in 80033860). Time:
// 7, 5.
void FreeViaFrame_80033498(void) {
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    g_set_gpr(4, 1);
    g_write32(frame + 8, g_gpr(3));
    g_set_gpr(3, frame + 8);
    g_call(FREE_8006D160);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 800334C4 (&p): when p is 0, p = 8006D044 (0xC, 1) and its words +0, +4, +8 = 0, p read
// again from &p before each. r3: &p when p was there, else p. Frame 0x10, r31 at frame
// + 0xC (= &p). Caller: 80046D3C (in 80046ABC). Time: 8; 3 and 8 when made; 6.
void MakeZeroedCIfNone_800334C4(void) {
    uint32_t at = g_gpr(3);
    g_charge(8);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, at);
    if (g_read32(at) == 0) {
        g_charge(3);
        g_set_gpr(3, 0xC);
        g_set_gpr(4, 1);
        g_call(ALLOC_8006D044);
        g_charge(8);
        g_write32(at, g_gpr(3));
        g_write32(g_read32(at), 0);
        g_write32(g_read32(at) + 4, 0);
        uint32_t p = g_read32(at);
        g_write32(p + 8, 0);
        g_set_gpr(3, p);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 800339F0 (&first) -> 1 or 0: for each node from the word at &first, linked by the word
// at +0x18C: 80033AE4 (node), then 1 as soon as the node's byte +0x134 is not 0; 0 at
// the end of the list. Frame 0x10, r31 at frame + 0xC (= the node). Callers: 80034064
// (in 80034050), 80034464 (in 80034444), 801056D0 (in 80105680). Time: 6; 2 per test of
// the node; 2 before each call and 3 after; 2 for 1, or 1 to the next node; 1 for 0; 6.
void AnyNodeFlagged_800339F0(void) {
    uint32_t first_at = g_gpr(3);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    uint32_t node = g_read32(first_at);
    g_set_gpr(31, node);
    uint32_t result = 0;
    for (;;) {
        g_charge(2);
        if (node == 0) {
            g_charge(1);
            result = 0;
            break;
        }
        g_charge(2);
        g_set_gpr(3, node);
        g_call_from(CALL_80033AE4, 0x80033A0C);
        g_charge(3);
        if (g_read8(node + 0x134) != 0) {
            g_charge(2);
            result = 1;
            break;
        }
        g_charge(1);
        node = g_read32(node + 0x18C);
        g_set_gpr(31, node);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(result);
}
