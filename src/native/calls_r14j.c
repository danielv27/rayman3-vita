// Round 14 batch j: functions of 8013D204-80166518 that call other game functions,
// some of which can make the thread sleep or switch to another (tools/g_call_check.py:
// `switch`, or `pointer` where a callee calls through a pointer). Many work on the
// world record whose address is the word at 805D9328 (called W below); what most of
// its fields are is not known. Callees not native are named by address and by what the
// calls here suggest; a name in brackets is the game's own symbol, from the binary.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block that ends with a call is
// charged before the call (other threads and interrupt handlers read the clock while
// this one is away), the callee passes its own time; `mtlr`/`mtctr` count 2, `mulli`
// 3, `lmw`/`stmw` 11, `fdivs` 17. Callers named are every direct `bl` site in the
// binary (tools/blocks.py --callers).
//
// Stack frames: every function here builds its original's frame on every path (also
// on one that makes no call): the back chain at sp - size, the return address g_lr()
// at sp + 4, each register the original saves written to its slot, r1 at the frame
// during the calls, each callee-saved register holding during a call what the original
// has in it there (they are set in the guest registers where the original sets them,
// and the callees keep them), temporaries whose address goes to a callee where the
// original writes them; at the end the saved registers are loaded back from their
// slots, as the epilogue does, and r1 is put back. Argument registers are set as the
// original sets them before each call; ones it does not set are left as they are.
// Functions whose r3 is whatever the last callee leaves are declared INT and leave it
// so; where the original's r3 at the end is a value of its own, that value is set.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    COPY_800031EC = 0x800031EC,         // (to, from, size): copies memory, not native
    ALLOC_800105E4 = 0x800105E4,        // (size) -> block: by its use, an allocator
    FREE_80010688 = 0x80010688,         // (block): by its use, frees a block
    FIND_IN_800182F0 = 0x800182F0,      // (a, b) -> where b first occurs in a, or 0
    CALL_800270B4 = 0x800270B4,         // (string): not native, not read here
    OPEN_80030B58 = 0x80030B58,         // (name) -> handle, -1 when it fails
    SIZE_80030C20 = 0x80030C20,         // (handle) -> length in bytes
    READ_80030CC4 = 0x80030CC4,         // (handle, to, length)
    CLOSE_80030E84 = 0x80030E84,        // (handle)
    CALL_80032C84 = 0x80032C84,
    CALL_80032CB4 = 0x80032CB4,
    CALL_8005E9D8 = 0x8005E9D8,         // () -> a byte tested for zero
    ALLOC_8006D044 = 0x8006D044,        // (size, 1) -> block
    CALL_8009E834 = 0x8009E834,         // (1) -> a 16-bit handle
    CALL_8009E9D0 = 0x8009E9D0,         // (handle)
    CALL_8009EE04 = 0x8009EE04,         // (handle)
    CALL_8009EF3C = 0x8009EF3C,         // (handle, &word): writes the word
    VI_FLUSH_800A3D04 = 0x800A3D04,     // [VIFlush]
    VI_SET_NEXT_FRAME_BUFFER_800A3E34 = 0x800A3E34,  // [VISetNextFrameBuffer]
    VI_SET_BLACK_800A3EA0 = 0x800A3EA0, // [VISetBlack]
    OS_PANIC_800C0FC8 = 0x800C0FC8,     // [OSPanic] (file, line, message, ...)
    OS_GET_TIME_800C5978 = 0x800C5978,  // [OSGetTime] -> r3:r4
    INDEX_8013FFFC = 0x8013FFFC,        // (a, b, &count, table) -> 16-bit index
    CALL_80141330 = 0x80141330,         // (record, index)
    CALL_8014129C = 0x8014129C,         // (word, word)
    BUILD_MATRICES_80141ACC = 0x80141ACC,  // (flag): not native (its calls reach the GPU)
    CALL_80141D8C = 0x80141D8C,         // (1 or 2, ...): not native, not read here
    RELOCATE_8015245C = 0x8015245C,     // in this batch
    CALL_801634E8 = 0x801634E8,         // (a, b, c)
    CALL_801696CC = 0x801696CC,
    CALL_8016A6EC = 0x8016A6EC,
    CALL_80174E84 = 0x80174E84,
    CALL_8017B6DC = 0x8017B6DC,         // (record, word)

    WORLD = 0x805D9328,                 // the word that holds W
};

// ---------------------------------------------------------------------------------
// Helpers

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

// lfd: the two words as one double.
static double double_from_words(uint32_t high, uint32_t low) {
    uint64_t bits = (uint64_t)high << 32 | low;
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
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

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

static int32_t lha(uint32_t addr) { return (int16_t)g_read16(addr); }

// ---------------------------------------------------------------------------------
// 8013D204 (): on first use (the halfword at 805D7848 still 0xBEEF) gets a handle from
// 8009E834 (1) and keeps it there, asks 8009EF3C (handle, frame + 8) for a word n, and
// stores 1000 / n as a single at 805D9354 (by the numbers, a period in milliseconds from
// a rate, a guess). Every call then clears the words 805D935C and 805D9358 and calls
// 8009EE04 (handle) and 8009E9D0 (handle), the handle sign-extended. Frame 0x20, no
// saved register; the word at frame + 8 is the callee's, frame + 0x10 and + 0x14 hold the
// integer-to-float conversion (0x43300000, n). Float registers left as the last callee
// leaves them; on the first-use path, before the calls that follow, f0 = the quotient
// (single), f1 = 2^52 (lfd, first half), f2 = 1000.0 (single). r3 is left as 8009E9D0
// leaves it. Caller: 8013C558 (in 8013C4B4). Time: 6; first use 2, 5, 26; then 6, 3, 5.
void TimerSetup_8013D204(void) {
    enum { HANDLE = 0x805D7848, PERIOD = 0x805D9354, WORD_935C = 0x805D935C,
           WORD_9358 = 0x805D9358, TWO52 = 0x805DB7F8, THOUSAND = 0x805DB7F4 };
    g_charge(6);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    if (g_read16(HANDLE) == 0xBEEF) {
        g_charge(2);
        g_set_gpr(3, 1);
        g_call(CALL_8009E834);
        g_charge(5);
        uint32_t handle = g_gpr(3);
        g_write16(HANDLE, (uint16_t)handle);
        g_set_gpr(3, (uint32_t)(int32_t)(int16_t)handle);
        g_set_gpr(4, fr + 8);
        g_call(CALL_8009EF3C);
        g_charge(26);
        uint32_t n = g_read32(fr + 8);
        g_write32(fr + 0x10, 0x43300000);
        double two52 = double_from_words(g_read32(TWO52), g_read32(TWO52 + 4));
        g_write32(fr + 0x14, n);
        double thousand = load_single(THOUSAND);
        double converted = double_from_words(g_read32(fr + 0x10), g_read32(fr + 0x14));
        float difference = g_single(converted - two52);
        float quotient = g_single(thousand / (double)difference);
        g_write32(PERIOD, float_bits(quotient));
        g_set_fpr(1, two52);
        g_set_fpr_single(2, thousand);
        g_set_fpr_single(0, quotient);
    }
    g_charge(6);
    g_set_gpr(4, 0);
    uint16_t handle = g_read16(HANDLE);
    g_write32(WORD_935C, 0);
    g_set_gpr(3, (uint32_t)(int32_t)(int16_t)handle);
    g_write32(WORD_9358, 0);
    g_call(CALL_8009EE04);
    g_charge(3);
    g_set_gpr(3, (uint32_t)(int32_t)(int16_t)g_read16(HANDLE));
    g_call(CALL_8009E9D0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8013EF30 (): for each of the first n (the word at 805D93A0) 0x24-byte entries of the
// table at 80511A60: its word +8 is kept at 805D938C and 0x30 bytes from it are copied
// to 80515694 (800031EC); 80141ACC (0) builds from them; when the entry's word +0x10 is
// not 0, 801634E8 (word +0x18, word +0x1C, word +0x14). The byte at 805D93C1 is 0 during
// the loop and put back after. Frame 0x20: r31-r28 saved at +0x1C down to +0x10, r31 =
// 80515694, r30 = the entry, r29 = its number, r28 = the byte during the calls. r3 is left
// as the last callee leaves it, 80510000 when there is no entry. Callers: 801404D8 and
// 801404E8 (in 801404A0). Time: 16; per entry 3 (test), 5, 2, 3, [4], 2; 3 + 10 at the end.
void RunEntries80511A60_8013EF30(void) {
    enum { TABLE = 0x80511A60, DEST = 0x80515694, COUNT = 0x805D93A0, BYTE = 0x805D93C1,
           CURRENT = 0x805D938C };
    g_charge(16);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, DEST);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, TABLE);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, 0);
    save_reg(28, fr + 0x10);
    uint8_t saved = g_read8(BYTE);
    g_set_gpr(28, saved);
    g_write8(BYTE, 0);
    uint32_t entry = TABLE, i = 0;
    bool called = false;
    for (;;) {
        g_charge(3);
        if (!(i < g_read32(COUNT)))
            break;
        g_charge(5);
        uint32_t from = g_read32(entry + 8);
        g_write32(CURRENT, from);
        g_set_gpr(3, DEST);
        g_set_gpr(4, from);
        g_set_gpr(5, 0x30);
        g_call(COPY_800031EC);
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(BUILD_MATRICES_80141ACC);
        g_charge(3);
        if (g_read32(entry + 0x10) != 0) {
            g_charge(4);
            g_set_gpr(3, g_read32(entry + 0x18));
            g_set_gpr(4, g_read32(entry + 0x1C));
            g_set_gpr(5, g_read32(entry + 0x14));
            g_call(CALL_801634E8);
        }
        g_charge(2);
        entry += 0x24;
        i++;
        g_set_gpr(30, entry);
        g_set_gpr(29, i);
        called = true;
    }
    g_write8(BYTE, saved);
    g_charge(10);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    load_reg(28, fr + 0x10);
    g_set_gpr(1, sp);
    if (!called)
        G_RETURN(0x80510000);
}

// 80140074 (): for each part i of the record O = the word at W + 4 (count: the signed
// halfword O + 0x26) whose kind (signed halfword i of the table at O + 0x10) is 1 and
// whose record R (word i of the table at O + 0x14) has bit 0x20 in the halfword +0x5A of
// its first word's record: R + 0x20 gets a new block (8006D044 (6 * the signed halfword
// R + 4, 1)) of that many triples, each the three results of 8013FFFC (a, b, &count,
// W + 0x29820) for the pairs (0,1), (1,2), (0,2) of the signed halfwords of a triple at
// R + 0xC. By the shape, triangles' vertex pairs made into edge numbers, a guess. Then,
// when count (frame + 8, started at 0) is not 0, O + 0x3C gets a block of count words
// copied from W + 0x29820; count goes to the halfword O + 0x40. Frame 0x30: r24-r31 saved
// at +0x10 (stmw); r24 = R, r25 = the output, r26 = the input triple, r27 = its number,
// r28 = 4i, r29 = 2i, r30 = i, r31 = W + 0x29820 during the calls (each as the original
// has it, left from the previous part where not set yet). r3 = O at the end. Caller:
// 80140238 (in 801401D8). Time: 22; per part 6 (test), 4, [6, [7, 4, per triple 3 (test),
// 5, 6, 6, 4; 3 (test)]], 3; 6 (test), 3, [3, 10], 20.
void BuildEdgeLists_80140074(void) {
    g_charge(22);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_regs_from(24, fr + 0x10);
    uint32_t i2 = 0, i4 = 0, i = 0;
    g_set_gpr(29, 0);
    g_set_gpr(28, 0);
    g_set_gpr(30, 0);
    uint32_t w = g_read32(WORLD);
    g_write32(fr + 8, 0);
    uint32_t base = w + 0x29820;
    g_set_gpr(31, base);
    for (;;) {
        g_charge(6);
        w = g_read32(WORLD);
        int32_t index = (int16_t)i;
        uint32_t o = g_read32(w + 4);
        int32_t parts = lha(o + 0x26);
        g_set_gpr(3, w);
        g_set_gpr(4, (uint32_t)index);
        g_set_gpr(5, o);
        if (!(index < parts))
            break;
        g_charge(4);
        if (lha(g_read32(o + 0x10) + i2) == 1) {
            g_charge(6);
            uint32_t r = g_read32(g_read32(o + 0x14) + i4);
            g_set_gpr(24, r);
            if (g_read16(g_read32(r) + 0x5A) & 0x20) {
                g_charge(7);
                int32_t triples = lha(r + 4);
                g_set_gpr(4, 1);
                uint32_t in = g_read32(r + 0xC);
                g_set_gpr(26, in);
                g_set_gpr(3, (uint32_t)(triples * 6));
                g_call_from(ALLOC_8006D044, 0x801400DC);
                g_charge(4);
                uint32_t out = g_gpr(3);
                g_set_gpr(25, out);
                uint32_t j = 0;
                g_set_gpr(27, 0);
                g_write32(r + 0x20, out);
                for (;;) {
                    g_charge(3);
                    if (!(j < (uint32_t)lha(r + 4)))
                        break;
                    g_charge(5);
                    g_set_gpr(3, (uint32_t)lha(in));
                    g_set_gpr(6, base);
                    g_set_gpr(4, (uint32_t)lha(in + 2));
                    g_set_gpr(5, fr + 8);
                    g_call_from(INDEX_8013FFFC, 0x80140100);
                    g_charge(6);
                    g_write16(out, (uint16_t)g_gpr(3));
                    g_set_gpr(6, base);
                    g_set_gpr(5, fr + 8);
                    g_set_gpr(3, (uint32_t)lha(in + 2));
                    g_set_gpr(4, (uint32_t)lha(in + 4));
                    g_call_from(INDEX_8013FFFC, 0x80140118);
                    g_charge(6);
                    g_write16(out + 2, (uint16_t)g_gpr(3));
                    g_set_gpr(6, base);
                    g_set_gpr(5, fr + 8);
                    g_set_gpr(3, (uint32_t)lha(in));
                    g_set_gpr(4, (uint32_t)lha(in + 4));
                    g_call_from(INDEX_8013FFFC, 0x80140130);
                    g_charge(4);
                    g_write16(out + 4, (uint16_t)g_gpr(3));
                    in += 6;
                    out += 6;
                    j++;
                    g_set_gpr(26, in);
                    g_set_gpr(25, out);
                    g_set_gpr(27, j);
                }
            }
        }
        g_charge(3);
        i2 += 2;
        i4 += 4;
        i++;
        g_set_gpr(29, i2);
        g_set_gpr(28, i4);
        g_set_gpr(30, i);
    }
    g_charge(3);
    uint32_t count = g_read32(fr + 8);
    if (count != 0) {
        g_charge(3);
        g_set_gpr(3, count << 2);
        g_set_gpr(4, 1);
        g_call_from(ALLOC_8006D044, 0x80140188);
        g_charge(10);
        uint32_t block = g_gpr(3);
        g_set_gpr(4, base);
        g_write32(g_read32(g_read32(WORLD) + 4) + 0x3C, block);
        uint32_t o = g_read32(g_read32(WORLD) + 4);
        uint32_t n = g_read32(fr + 8);
        g_set_gpr(5, n << 2);
        g_set_gpr(3, g_read32(o + 0x3C));
        g_call(COPY_800031EC);
    }
    g_charge(20);
    w = g_read32(WORLD);
    uint32_t n = g_read32(fr + 8);
    uint32_t o = g_read32(w + 4);
    g_write16(o + 0x40, (uint16_t)n);
    load_regs_from(24, fr + 0x10);
    g_set_gpr(1, sp);
    G_RETURN(o);
}

// 801413F8 (O): frees what O + 0x80 holds (a record whose words +0 and +8, when not 0,
// are freed and cleared, then the record itself, 80010688), clears O + 0x80; when O + 0x3C
// is not 0 clears it and the halfword O + 0x40; then 80141330 (O, i) for each part i
// (count: the signed halfword O + 0x26) whose signed halfword i of the table at O + 0x10
// is 1. The reverse of 80140074's work, by the fields. Frame 0x20: r31, r30, r29 saved at
// +0x1C, +0x18, +0x14; r29 = O, r30 = i, r31 = 2i during the calls (entry values where
// not set yet). r3 = i sign-extended from 16 bits at the end (the loop test's). Callers:
// 80154B04 (in 80154A94), 80154BCC (in 80154B7C). Time: 10; [3, [1], 7, [1], 5, 2]; 3,
// [3]; 3; per part 4 (test), 4, then 1 or 3, 2; 4 (test); 8.
void FreeEdgeLists_801413F8(void) {
    uint32_t o = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, o);
    uint32_t held = g_read32(o + 0x80);
    g_set_gpr(3, held);
    if (held != 0) {
        g_charge(3);
        uint32_t first = g_read32(held);
        g_set_gpr(3, first);
        if (first != 0) {
            g_charge(1);
            g_call_from(FREE_80010688, 0x8014142C);
        }
        g_charge(7);
        g_write32(g_read32(o + 0x80), 0);
        uint32_t third = g_read32(g_read32(o + 0x80) + 8);
        g_set_gpr(3, third);
        if (third != 0) {
            g_charge(1);
            g_call_from(FREE_80010688, 0x8014144C);
        }
        g_charge(5);
        g_write32(g_read32(o + 0x80) + 8, 0);
        g_set_gpr(3, g_read32(o + 0x80));
        g_call_from(FREE_80010688, 0x80141460);
        g_charge(2);
        g_write32(o + 0x80, 0);
    }
    g_charge(3);
    if (g_read32(o + 0x3C) != 0) {
        g_charge(3);
        g_write32(o + 0x3C, 0);
        g_write16(o + 0x40, 0);
    }
    g_charge(3);
    uint32_t i = 0, i2 = 0;
    g_set_gpr(30, 0);
    g_set_gpr(31, 0);
    for (;;) {
        g_charge(4);
        int32_t index = (int16_t)i;
        if (!(index < lha(o + 0x26))) {
            g_set_gpr(3, (uint32_t)index);
            break;
        }
        g_charge(4);
        uint32_t kinds = g_read32(o + 0x10);
        g_set_gpr(3, kinds);
        if (lha(kinds + i2) == 1) {
            g_charge(3);
            g_set_gpr(3, o);
            g_set_gpr(4, i);
            g_call(CALL_80141330);
        } else {
            g_charge(1);
        }
        g_charge(2);
        i2 += 2;
        i++;
        g_set_gpr(31, i2);
        g_set_gpr(30, i);
    }
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// The two queues below (801419B4, 801469DC) keep their entries in blocks of 0x300 that
// are chained through a word after the last entry; Q is their header: +4 the block being
// filled, +8 the entry being filled, +0xC the blocks allocated, +0x10 the blocks in use,
// +0x14 the entries in the block. When the block is full the next block is taken, after
// allocating one when all are in use. What the entries are is not known.

// 801419B4 (from): copies 0x40 bytes from `from`, or from 8022CF08 when it is 0, into
// the next entry of the queue at Q = the word at W + 0x5A66C, plus 0x49818 (block size
// 0xC004, the chain word at +0xC000); the entry count goes up by one. Frame 0x10: r31, r30
// saved at +0xC, +8; r31 = Q - 0xC000, r30 = from during the calls. r3 = the entry count
// before the increment. Callers: 80141B80 (in 80141ACC), 80142738 (in 801425AC). Time:
// 12, [3], 4; full: 4, [3, 13 (new block)], 13; not full: 3; then 5, 11.
void QueuePush64_801419B4(void) {
    uint32_t from = G_ARG(0);
    g_charge(12);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    save_reg(30, fr + 8);
    g_set_gpr(30, from);
    uint32_t w = g_read32(WORLD);
    uint32_t r31 = g_read32(w + 0x5A66C) + 0x3D818;
    g_set_gpr(31, r31);
    if (from == 0) {
        g_charge(3);
        from = 0x8022CF08;
        g_set_gpr(30, from);
    }
    g_charge(4);
    uint32_t q = r31 + 0xC000;
    g_set_gpr(4, r31 + 0x10000);
    if (g_read32(q + 0x14) == 0x300) {
        g_charge(4);
        if (g_read32(q + 0x10) == g_read32(q + 0xC)) {
            g_charge(3);
            g_set_gpr(3, 0xC004);
            g_call(ALLOC_800105E4);
            g_charge(13);
            uint32_t block = g_gpr(3);
            g_write32(g_read32(q + 4) + 0xC000, block);
            uint32_t next = g_read32(g_read32(q + 4) + 0xC000);
            g_write32(next + 0xC000, 0);
            g_write32(q + 0xC, g_read32(q + 0xC) + 1);
        }
        g_charge(13);
        g_write32(q + 4, g_read32(g_read32(q + 4) + 0xC000));
        g_write32(q + 0x10, g_read32(q + 0x10) + 1);
        g_write32(q + 8, g_read32(q + 4));
        g_write32(q + 0x14, 0);
    } else {
        g_charge(3);
        g_write32(q + 8, g_read32(q + 8) + 0x40);
    }
    g_charge(5);
    g_set_gpr(4, from);
    g_set_gpr(3, g_read32(q + 8));
    g_set_gpr(5, 0x40);
    g_call(COPY_800031EC);
    g_charge(11);
    uint32_t count = g_read32(q + 0x14);
    g_write32(q + 0x14, count + 1);
    load_reg(31, fr + 0xC);
    load_reg(30, fr + 8);
    g_set_gpr(1, sp);
    G_RETURN(count);
}

// 8014241C (O, n): for each of the slots of the record E = word n (n sign-extended from
// 16 bits) of the table at O + 0x14 (count: the word +0x64 of E's first word's record;
// the slots are 0x48 bytes apart from +0x68 there), whose record S is not 0: decides a
// flag f (1 when the record at W + 0x5A650 is 0 or its byte +0xD8 is 0, else 0), passes
// the string S + 0x4A to 800270B4, then looks in it (800182F0) for the strings at
// 8022CF48, 8022CF54, 805D7890 and 805D7878: on the first 80141D8C (1, O, E, the word at
// W + 0x5A5A0, 80515694, f) and goes on; on the second 80141D8C (2, ...) and returns 0;
// on the third returns 1; on the fourth, unless the string E + 0x4C holds the one at
// 805D7880, 8017B6DC (E, the word at W + 0x5A5A0). Returns 1 when every slot is done.
// What the strings name is not known. Frame 0x30: r25-r31 saved at +0x14 (stmw); r25 =
// O, r26 = S, r27 = E, r28 = f, r29 = the slot count, r30 = the slot, r31 = 0x48 times it
// during the calls (r28 the entry value until set). Caller: 80142620 (in 801425AC).
// Time: 24; per slot 2 (test), 3, [4, [5, [3], 2 or 1, 2, 4, 2, [10], 4, 2, [10, 2 ->
// return 0], 3, 2, [2 -> return 1], 3, 2, [3, 2, [5]]]], 2; at the end 2 (test), 1; 16.
void MatchSlotNames_8014241C(void) {
    uint32_t o = G_ARG(0);
    int32_t n = (int16_t)G_ARG(1);
    g_charge(24);
    uint32_t sp = enter_frame(0x30), fr = sp - 0x30;
    save_regs_from(25, fr + 0x14);
    g_set_gpr(25, o);
    uint32_t slot = 0, offset = 0;
    g_set_gpr(30, 0);
    g_set_gpr(31, 0);
    uint32_t e = g_read32(g_read32(o + 0x14) + ((uint32_t)n << 2));
    g_set_gpr(27, e);
    uint32_t slots = g_read32(g_read32(e) + 0x64);
    g_set_gpr(29, slots);
    uint32_t result = 1;
    for (;;) {
        g_charge(2);
        if (!(slot < slots)) {
            g_charge(1);
            break;
        }
        g_charge(3);
        uint32_t first = g_read32(e);
        if (first != 0) {
            g_charge(4);
            uint32_t s = g_read32(first + offset + 0x68);
            if (s != 0) {
                g_set_gpr(26, s);
                g_charge(5);
                uint32_t other = g_read32(g_read32(WORLD) + 0x5A650);
                uint32_t f;
                if (other != 0) {
                    g_charge(3);
                    if (g_read8(other + 0xD8) != 0) {
                        g_charge(1);
                        f = 0;
                    } else {
                        g_charge(2);
                        f = 1;
                    }
                } else {
                    g_charge(2);
                    f = 1;
                }
                g_set_gpr(28, f);
                g_charge(2);
                g_set_gpr(3, s + 0x4A);
                g_call(CALL_800270B4);
                g_charge(4);
                g_set_gpr(3, s + 0x4A);
                g_set_gpr(4, 0x8022CF48);
                g_call_from(FIND_IN_800182F0, 0x801424B0);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(10);
                    uint32_t w = g_read32(WORLD);
                    g_set_gpr(7, 0x80515694);
                    g_set_gpr(4, o);
                    g_set_gpr(5, e);
                    g_set_gpr(6, g_read32(w + 0x5A5A0));
                    g_set_gpr(8, f);
                    g_set_gpr(3, 1);
                    g_call_from(CALL_80141D8C, 0x801424E0);
                }
                g_charge(4);
                g_set_gpr(4, 0x8022CF54);
                g_set_gpr(3, s + 0x4A);
                g_call_from(FIND_IN_800182F0, 0x801424F0);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(10);
                    uint32_t w = g_read32(WORLD);
                    g_set_gpr(7, 0x80515694);
                    g_set_gpr(4, o);
                    g_set_gpr(5, e);
                    g_set_gpr(6, g_read32(w + 0x5A5A0));
                    g_set_gpr(8, f);
                    g_set_gpr(3, 2);
                    g_call_from(CALL_80141D8C, 0x80142520);
                    g_charge(2);
                    result = 0;
                    break;
                }
                g_charge(3);
                g_set_gpr(3, s + 0x4A);
                g_set_gpr(4, 0x805D7890);
                g_call_from(FIND_IN_800182F0, 0x80142534);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(2);
                    result = 1;
                    break;
                }
                g_charge(3);
                g_set_gpr(3, s + 0x4A);
                g_set_gpr(4, 0x805D7878);
                g_call_from(FIND_IN_800182F0, 0x80142550);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(3);
                    g_set_gpr(3, e + 0x4C);
                    g_set_gpr(4, 0x805D7880);
                    g_call_from(FIND_IN_800182F0, 0x80142564);
                    g_charge(2);
                    if (g_gpr(3) == 0) {
                        g_charge(5);
                        g_set_gpr(3, e);
                        g_set_gpr(4, g_read32(g_read32(WORLD) + 0x5A5A0));
                        g_call(CALL_8017B6DC);
                    }
                }
            }
        }
        g_charge(2);
        offset += 0x48;
        slot++;
        g_set_gpr(31, offset);
        g_set_gpr(30, slot);
    }
    g_charge(16);
    load_regs_from(25, fr + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(result);
}

// 801469DC (): when bit 0 of the word Q + 0x18 is set, takes the next entry (0x30 bytes)
// of the queue at Q = the word at W + 0x5A66C, plus 0x52830 (block size 0x9004, the chain
// word at +0x9000), as 801419B4 does; then, on every call, on the current entry: byte +0
// = 0, word +0x24 = 0, the flag word Q + 0x18 = 0, word +0x28 = 1.0 when bit 3 of the word
// W + 0xC is set, else the single at W + 0x5A6D0, word +0x2C = the word W + 0xC. Frame
// 0x10, built on every path: r31 saved at +0xC and = Q - 0x9000 during the call. r3 = the
// entry at the end; f0 = the single stored at +0x28 (both halves). Callers: 27, in
// 80142F44-8016CC24. Time: 13; flag set: 3, full: 4, [3, 13 (new block)], 13; not full:
// 3; then 11, 4 (either way), 11.
void QueueNext48_801469DC(void) {
    g_charge(13);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    uint32_t w = g_read32(WORLD);
    uint32_t r31 = g_read32(w + 0x5A66C) + 0x49830;
    g_set_gpr(31, r31);
    uint32_t q = r31 + 0x9000;
    if (g_read32(q + 0x18) & 1) {
        g_charge(3);
        if (g_read32(q + 0x14) == 0x300) {
            g_charge(4);
            if (g_read32(q + 0x10) == g_read32(q + 0xC)) {
                g_charge(3);
                g_set_gpr(4, r31 + 0x10000);
                g_set_gpr(3, 0x9004);
                g_call(ALLOC_800105E4);
                g_charge(13);
                uint32_t block = g_gpr(3);
                g_write32(g_read32(q + 4) + 0x9000, block);
                uint32_t next = g_read32(g_read32(q + 4) + 0x9000);
                g_write32(next + 0x9000, 0);
                g_write32(q + 0xC, g_read32(q + 0xC) + 1);
            }
            g_charge(13);
            g_write32(q + 4, g_read32(g_read32(q + 4) + 0x9000));
            g_write32(q + 0x10, g_read32(q + 0x10) + 1);
            g_write32(q + 8, g_read32(q + 4));
            g_write32(q + 0x14, 0);
        } else {
            g_charge(3);
            g_write32(q + 8, g_read32(q + 8) + 0x30);
        }
    }
    g_charge(11);
    g_write8(g_read32(q + 8), 0);
    g_write32(g_read32(q + 8) + 0x24, 0);
    g_write32(q + 0x18, 0);
    w = g_read32(WORLD);
    uint32_t value;
    if (g_read32(w + 0xC) & 8) {
        g_charge(4);
        value = g_read32(0x805DB94C);
        g_write32(g_read32(q + 8) + 0x28, value);
    } else {
        g_charge(4);
        uint32_t entry = g_read32(q + 8);
        value = g_read32(w + 0x5A6D0);
        g_write32(entry + 0x28, value);
    }
    g_set_fpr_single(0, single_from_bits(value));
    g_charge(11);
    w = g_read32(WORLD);
    uint32_t entry = g_read32(q + 8);
    g_write32(entry + 0x2C, g_read32(w + 0xC));
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(entry);
}

// 8015245C and 80166124 (P): make a loaded block's offsets into addresses. P's first
// word must be 0020AF30 (else OSPanic (file, line, message), with cr1's eq bit cleared
// for the variadic call as the original does: that path no run takes); P + 8
// becomes P plus itself, the table of P + 4 pairs of words there; each word of a pair
// that is not 0 becomes P plus itself, and the record it then points at, unless its flag
// byte (+0x23 for the first word of the pair, +2 for the second) is set, has its word +8
// made P plus itself and the flag set. 80152570 does the reverse. The loop counter is
// compared on its low 16 bits. Frame 0x10: r31 saved at +0xC and = P during the call.
// r3 = the pair count reached at the end. Time: 9, [7], 5; per pair 4 (test), 5, [7,
// [7]], 5, [7, [7]], 1; 4 (test); 6.
static void relocate(uint32_t panic_file, uint32_t panic_line, uint32_t panic_message,
                     uint32_t panic_site) {
    uint32_t p = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    if (g_read32(p) - 0x200000 != 0xAF30) {
        g_charge(7);
        g_set_gpr(3, panic_file);
        g_set_gpr(4, panic_line);
        g_set_gpr(5, panic_message);
        g_set_cr_bit(6, false);
        g_call_from(OS_PANIC_800C0FC8, panic_site);
    }
    g_charge(5);
    g_write32(p + 8, g_read32(p + 8) + p);
    uint32_t i = 0;
    for (;; i++) {
        g_charge(4);
        if (!((i & 0xFFFF) < g_read32(p + 4)))
            break;
        g_charge(5);
        uint32_t at = (i << 3) & 0x7FFF8;
        for (int half = 0; half < 2; half++, at += 4) {
            if (half)
                g_charge(5);
            uint32_t table = g_read32(p + 8);
            uint32_t word = g_read32(table + at);
            if (word == 0)
                continue;
            g_charge(7);
            g_write32(table + at, p + word);
            uint32_t record = g_read32(g_read32(p + 8) + at);
            uint32_t flag = half ? 2 : 0x23;
            if (g_read8(record + flag) != 0)
                continue;
            g_charge(7);
            g_write32(record + 8, p + g_read32(record + 8));
            g_write8(g_read32(g_read32(p + 8) + at) + flag, 1);
        }
        g_charge(1);
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(i);
}

// 8015245C: the panic names 8022D148, line 0x403, 8022D154. Callers: 80151E3C (in
// 80151E28), 80152724 (in 801526AC), 80165998 (in 8016596C).
void RelocateBlock_8015245C(void) { relocate(0x8022D148, 0x403, 0x8022D154, 0x80152498); }

// 80166124: the panic names 80236090, line 0xA7, 802360A8. Caller: 80166294 (in
// 80166238).
void RelocateBlock_80166124(void) { relocate(0x80236090, 0xA7, 0x802360A8, 0x80166160); }

// 80152570 (P): the reverse of 8015245C: for each pair of the table at P + 8, a word that
// is not 0 has, when the flag of the record it points at is set (+0x23 for the first word
// of the pair, +2 for the second), the record's word +8 made itself minus P and the flag
// cleared; the word itself becomes itself minus P; at the end P + 8 becomes itself minus
// P. Magic check and panic as 8015245C (line 0x423). Frame 0x10: r31 saved at +0xC and =
// P during the call. r3 = the pair count reached. Caller: 80151F04 (in 80151EB8). Time:
// 9, [7], 2; per pair 4 (test), 5, [3, [7], 4], 5, [3, [7], 5], 1; 4 (test); 9.
void UnrelocateBlock_80152570(void) {
    uint32_t p = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    if (g_read32(p) - 0x200000 != 0xAF30) {
        g_charge(7);
        g_set_gpr(3, 0x8022D148);
        g_set_gpr(4, 0x423);
        g_set_gpr(5, 0x8022D154);
        g_set_cr_bit(6, false);
        g_call(OS_PANIC_800C0FC8);
    }
    g_charge(2);
    uint32_t i = 0;
    for (;; i++) {
        g_charge(4);
        if (!((i & 0xFFFF) < g_read32(p + 4)))
            break;
        g_charge(5);
        uint32_t at = (i << 3) & 0x7FFF8;
        for (int half = 0; half < 2; half++, at += 4) {
            if (half)
                g_charge(5);
            uint32_t record = g_read32(g_read32(p + 8) + at);
            if (record == 0)
                continue;
            g_charge(3);
            uint32_t flag = half ? 2 : 0x23;
            if (g_read8(record + flag) != 0) {
                g_charge(7);
                g_write32(record + 8, g_read32(record + 8) - p);
                g_write8(g_read32(g_read32(p + 8) + at) + flag, 0);
            }
            g_charge(half ? 5 : 4);
            uint32_t table = g_read32(p + 8);
            g_write32(table + at, g_read32(table + at) - p);
        }
        g_charge(1);
    }
    g_charge(9);
    g_write32(p + 8, g_read32(p + 8) - p);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(i);
}

// 801526AC (&holder, name): opens the file `name` (80030B58); when it opens, takes its
// length n (80030C20), allocates n rounded up to 32 bytes into *holder, and when that
// worked reads the file into it (80030CC4 (file, block, n)), closes it and relocates the
// block (8015245C); when the allocation failed it only closes the file. Frame 0x20: r31,
// r30, r29 saved at +0x1C, +0x18, +0x14; r29 = &holder, r30 = n, r31 = the file during the
// calls (entry values until set). r3 is left as the last callee leaves it (-1 when the
// file does not open). Callers: 9, in 800973F4-8016596C. Time: 9, 3, [1, 4, 4, then
// 2, 1 or 3, 2, 2], 8.
void LoadRelocatedFile_801526AC(void) {
    uint32_t holder = G_ARG(0), name = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, holder);
    g_set_gpr(3, name);
    g_call(OPEN_80030B58);
    g_charge(3);
    uint32_t file = g_gpr(3);
    g_set_gpr(31, file);
    if ((int32_t)file != -1) {
        g_charge(1);
        g_call(SIZE_80030C20);
        g_charge(4);
        uint32_t n = g_gpr(3);
        g_set_gpr(30, n);
        g_set_gpr(3, (n + 0x1F) & ~0x1Fu);
        g_call(ALLOC_800105E4);
        g_charge(4);
        g_write32(holder, g_gpr(3));
        uint32_t block = g_read32(holder);
        g_set_gpr(4, block);
        if (block == 0) {
            g_charge(2);
            g_set_gpr(3, file);
            g_call_from(CLOSE_80030E84, 0x80152704);
            g_charge(1);
        } else {
            g_charge(3);
            g_set_gpr(3, file);
            g_set_gpr(5, n);
            g_call(READ_80030CC4);
            g_charge(2);
            g_set_gpr(3, file);
            g_call_from(CLOSE_80030E84, 0x8015271C);
            g_charge(2);
            g_set_gpr(3, g_read32(holder));
            g_call(RELOCATE_8015245C);
        }
    }
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 801548B0 (): shows the frame buffer at 805D842C next (VISetNextFrameBuffer), turns the
// black screen off once when the byte at 805D78B0 is set (VISetBlack (0), byte cleared),
// VIFlush, then swaps 805D842C between the buffers at 805D8424 and 805D8428 and stores
// the time (OSGetTime) at 805D9408 (high word) and 805D940C. Frame 0x10, no saved
// register. r3 is left as OSGetTime leaves it (the time's high word). Caller: 80154870
// (in 80154770). Time: 5, 3, [2, 2], 1, 4, [1], 2, 7.
void SwapFrameBuffers_801548B0(void) {
    enum { CURRENT = 0x805D842C, FIRST = 0x805D8424, SECOND = 0x805D8428, BLACK = 0x805D78B0,
           TIME = 0x805D9408 };
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, g_read32(CURRENT));
    g_call(VI_SET_NEXT_FRAME_BUFFER_800A3E34);
    g_charge(3);
    if (g_read8(BLACK) != 0) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(VI_SET_BLACK_800A3EA0);
        g_charge(2);
        g_write8(BLACK, 0);
    }
    g_charge(1);
    g_call(VI_FLUSH_800A3D04);
    g_charge(4);
    uint32_t current = g_read32(CURRENT);
    uint32_t next = g_read32(FIRST);
    if (current == next) {
        g_charge(1);
        next = g_read32(SECOND);
    }
    g_charge(2);
    g_write32(CURRENT, next);
    g_set_gpr(3, next);
    g_call(OS_GET_TIME_800C5978);
    g_charge(7);
    g_write32(TIME + 4, g_gpr(4));
    g_write32(TIME, g_gpr(3));
    g_set_gpr(1, sp);
}

// 80154954 (): for each of the n (the word at 805D92EC) words of the table at 805D92E8,
// paired with the words of the table at 805D92F0, whose byte (by number, sign-extended
// from 16 bits) in the table at 805D92FC is not 0: when 8005E9D8 () returns a byte that
// is not 0, 80032CB4 () before and 80032C84 () after; 8014129C (the word, its pair's
// word) between. Frame 0x20: r27-r31 saved at +0xC (stmw); r27 = whether 80032CB4 ran,
// r28 = the number, r29 = the pair, r30 = the end, r31 = the word's address during the
// calls. r3 at the end: the last callee's, or the word 805D92FC when the last entry made
// no call, or the word at 805D92E8 with no entry. Caller: 8003C500 (in 8003C160). Time: 22; per
// entry 2 (test), 7, [1, 2, [1, 1], 3, 2, [1]], 2; 2 (test); 16.
void RunEntries805D92E8_80154954(void) {
    enum { COUNT = 0x805D92EC, TABLE = 0x805D92E8, PAIRS = 0x805D92F0, FLAGS = 0x805D92FC };
    g_charge(22);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_regs_from(27, fr + 0xC);
    uint32_t number = 0;
    g_set_gpr(28, 0);
    uint32_t n = g_read32(COUNT);
    uint32_t at = g_read32(TABLE);
    uint32_t r3 = at;
    uint32_t pair = g_read32(PAIRS);
    g_set_gpr(29, pair);
    uint32_t end = at + (n << 2);
    g_set_gpr(31, at);
    g_set_gpr(30, end);
    bool from_callee = false;
    for (;;) {
        g_charge(2);
        if (!(at < end))
            break;
        g_charge(7);
        uint32_t flags = g_read32(FLAGS);
        int32_t index = (int16_t)number;
        g_set_gpr(27, 0);
        number++;
        g_set_gpr(28, number);
        if (g_read8(flags + (uint32_t)index) == 0) {
            r3 = flags;
            from_callee = false;
        } else {
            g_charge(1);
            g_call(CALL_8005E9D8);
            g_charge(2);
            bool around = (g_gpr(3) & 0xFF) != 0;
            if (around) {
                g_charge(1);
                g_call(CALL_80032CB4);
                g_charge(1);
                g_set_gpr(27, 1);
            }
            g_charge(3);
            g_set_gpr(3, g_read32(at));
            g_set_gpr(4, g_read32(pair));
            g_call(CALL_8014129C);
            g_charge(2);
            if (around) {
                g_charge(1);
                g_call(CALL_80032C84);
            }
            from_callee = true;
        }
        g_charge(2);
        at += 4;
        pair += 4;
        g_set_gpr(31, at);
        g_set_gpr(29, pair);
    }
    g_charge(16);
    load_regs_from(27, fr + 0xC);
    g_set_gpr(1, sp);
    if (!from_callee)
        G_RETURN(r3);
}

// 801549F0 (): clears the word 805D9598, calls 80174E84 (), then 8014129C (the word, its
// pair's word) for each entry of the tables of 80154954 whose byte in the table at
// 805D92FC IS 0 (the ones 80154954 skips), then 801696CC () and 8016A6EC (). Frame 0x20:
// r31-r28 saved at +0x1C down to +0x10; r28 = the number, r29 = the pair, r30 = the end,
// r31 = the word's address during the calls. r3 is left as 8016A6EC leaves it. Caller:
// 8003C510 (in 8003C160). Time: 17, 1; per entry 2 (test), 6, [3], 2; 2 (test); 1, 1, 9.
void RunOtherEntries805D92E8_801549F0(void) {
    enum { COUNT = 0x805D92EC, TABLE = 0x805D92E8, PAIRS = 0x805D92F0, FLAGS = 0x805D92FC };
    g_charge(17);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    save_reg(30, fr + 0x18);
    save_reg(29, fr + 0x14);
    save_reg(28, fr + 0x10);
    uint32_t number = 0;
    g_set_gpr(28, 0);
    uint32_t n = g_read32(COUNT);
    uint32_t at = g_read32(TABLE);
    g_write32(0x805D9598, 0);
    uint32_t pair = g_read32(PAIRS);
    g_set_gpr(29, pair);
    uint32_t end = at + (n << 2);
    g_set_gpr(31, at);
    g_set_gpr(30, end);
    g_set_gpr(3, n << 2);
    g_set_gpr(4, at);
    g_call(CALL_80174E84);
    g_charge(1);
    for (;;) {
        g_charge(2);
        if (!(at < end))
            break;
        g_charge(6);
        uint32_t flags = g_read32(FLAGS);
        int32_t index = (int16_t)number;
        number++;
        g_set_gpr(28, number);
        g_set_gpr(3, flags);
        if (g_read8(flags + (uint32_t)index) == 0) {
            g_charge(3);
            g_set_gpr(3, g_read32(at));
            g_set_gpr(4, g_read32(pair));
            g_call(CALL_8014129C);
        }
        g_charge(2);
        at += 4;
        pair += 4;
        g_set_gpr(31, at);
        g_set_gpr(29, pair);
    }
    g_charge(1);
    g_call(CALL_801696CC);
    g_charge(1);
    g_call(CALL_8016A6EC);
    g_charge(9);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    load_reg(28, fr + 0x10);
    g_set_gpr(1, sp);
}
