// Round 14 batch g, first part: functions of 800D45FC-800F7544 that call other game
// functions (the second part, 801038A4-8010B7C4, is in conditions_r14g.c). What the
// records they work on are is not known unless a comment says so; names say what the
// code does, and where they say more it is a guess.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block that ends
// with a call is charged before the call, the callee passes its own time; `mtlr` counts
// 2, `mulli` 3, `lmw`/`stmw` 11, `fdivs` 17. Callers named are every direct `bl` site in
// the binary (tools/blocks.py --callers).
//
// Frames: every function builds its original's stack frame around its calls, on every
// path (the prologue runs on every path): the back chain at sp - size, the return
// address g_lr() at sp + 4, each register the original saves written to its slot, r1 at
// the frame during the calls, each callee-saved register holding during a call what the
// original has in it there, and every other word the original writes into its frame
// (temporaries whose address goes to a callee, the two words of an integer-to-float or
// float-to-integer conversion) at the original's address and in its order. At the end
// the saved registers are loaded back from their slots, as the original does, and r1 is
// put back. Argument registers are set where the original sets them and left alone
// elsewhere, so a callee sees what the original leaves in them. Every call names its
// site (g_call_from), so that the return address a callee saves in this frame is the
// original's.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    MEMCPY_800031EC = 0x800031EC,       // (to, from, size), not native
    SPRINTF_80014FEC = 0x80014FEC,      // sprintf (to, format, ...), by its symbol
    STRCPY_800186E8 = 0x800186E8,       // strcpy (to, from), by its symbol
    CALL_80033334 = 0x80033334,
    CALL_80048BF4 = 0x80048BF4,
    CALL_800493D4 = 0x800493D4,
    GET_WORD4_8006C4CC = 0x8006C4CC,    // (p) -> the word at p + 4
    CALL_8006C4DC = 0x8006C4DC,
    CALL_8006BBD4 = 0x8006BBD4,
    CALL_80075844 = 0x80075844,
    CALL_8007D8E8 = 0x8007D8E8,
    CALL_800EE758 = 0x800EE758,
    CALL_800F05C8 = 0x800F05C8,
    CALL_800F05D0 = 0x800F05D0,
    CALL_800F2A40 = 0x800F2A40,
    CALL_800F2B64 = 0x800F2B64,         // in this batch (Offset_800F2B64)
    CALL_800F3F04 = 0x800F3F04,
    CALL_800F43D4 = 0x800F43D4,
    CALL_800F45E0 = 0x800F45E0,
    CALL_800F4EFC = 0x800F4EFC,
    CALL_800FF714 = 0x800FF714,
    CALL_80100930 = 0x80100930,
    CALL_8010308C = 0x8010308C,
    CALL_80106B20 = 0x80106B20,
    CALL_80106B74 = 0x80106B74,
    CALL_8011C920 = 0x8011C920,
    CALL_80136234 = 0x80136234,
    CALL_8013756C = 0x8013756C,
    CALL_8013A9E0 = 0x8013A9E0,         // takes a float in f1
    CALL_80153898 = 0x80153898,
    CALL_80154F38 = 0x80154F38,
    CALL_8015A618 = 0x8015A618,
    CALL_80048C84 = 0x80048C84,

    K255_805DABC8 = 0x805DABC8,         // the single 255.0 (r2 - 0x6E18)
    ONE_805DABE4 = 0x805DABE4,          // the single 1.0 (r2 - 0x6DFC)
    ZERO_805DB2C8 = 0x805DB2C8,         // the single 0.0 (r2 - 0x6718)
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

static uint32_t float_bits(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    return bits;
}

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4. Returns the caller's sp; r1 is lowered by set_frame once the original's
// prologue has saved its registers (no call comes between).
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz rN back from it, as the epilogue does.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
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

// ---------------------------------------------------------------------------------

// 800D45FC (a): the list of records of 0x50 bytes at 804AB798, as many as the word at
// 805D9098. First the counter at 805D909C goes up by one; then for each record r (r31),
// in order: when bit 1 of its word +0x44 is set, its single +0x48 becomes
// 255 - 255 * (counter - word +0x4C - 1) / word +0x40 (unsigned words made floats
// through the frame); 8013A9E0 (f1 = single +0x48), then 80153898 (a, r, r + 0x24, word
// +0x3C); then when counter - word +0x4C >= word +0x40 (unsigned), bit 31 of +0x44 is
// set. Then every record with bit 31 set is taken out (the ones after it copied down by
// one with 800031EC (to, from, 0x50), and the count lowered). By the look of it a list
// of timed effects that fade from 255 over a number of frames and are dropped when done
// (a guess). r3 is left as the last callee or the code leaves it (VOID: the four callers,
// 800C9618, 800C9960 (in 800C9360), 800C9A48, 800C9BB4 (in 800C99AC), are read not to
// use it; declared INT all the same, r3 being exact).
// Frame 0x30: back chain, return address, r27-r31 at sp - 0x14 (stmw); the conversion's
// words at frame + 8 to frame + 0x17. During the first loop's calls r28 = a, r29 = the
// index, r30 = 804AB798, r31 = the record; during the copies r27 = the index copied,
// r28 = 804AB798, r29 = the record copied, r30 = the record taken out, r31 = its index.
// Float registers on a record with bit 1, before 8013A9E0: f0 = the result, f1 = the
// same single loaded back, f2 = 2^52 (first half, lfd), f3 = 255.0; on the others only
// f1. Time: 23; per record 3 (the test), 3, 36 more with bit 1, 2, the call, 5, the
// call, 6, 3 when done, 2; 3 for the last test; 2; per record of the second loop 3 (the
// test), 3, then 2 to step on, or 8, per copy 3 (the test) + 8 + the call + 2, 3 for the
// last test, 3; 3 for the last test; 16.
void FadeAndDropRecords_800D45FC(void) {
    enum { BASE = 0x804AB798, COUNT_805D9098 = 0x805D9098, CLOCK_805D909C = 0x805D909C };
    uint32_t a = G_ARG(0);
    g_charge(23);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(27, sp - 0x14);
    g_set_gpr(4, 0x804B0000);
    g_set_gpr(30, BASE);
    g_set_gpr(28, a);
    g_set_gpr(29, 0);
    g_set_gpr(31, BASE);
    uint32_t clock = g_read32(CLOCK_805D909C);
    g_set_gpr(5, clock);
    g_write32(CLOCK_805D909C, clock + 1);
    uint32_t i = 0, e = BASE;
    for (;;) {
        g_charge(3);
        if (!(i < g_read32(COUNT_805D9098)))
            break;
        g_charge(3);
        if (g_read32(e + 0x44) & 2) {
            g_charge(36);
            uint32_t w4C = g_read32(e + 0x4C);
            uint32_t now = g_read32(CLOCK_805D909C);
            uint32_t w40 = g_read32(e + 0x40);
            uint32_t n = now - w4C - 1;
            g_write32(frame + 8, 0x43300000u);
            g_write32(frame + 0xC, n);
            double k = load_single(K255_805DABC8);
            g_write32(frame + 0x14, w40);
            float f1 = g_single((double)n);
            g_write32(frame + 0x10, 0x43300000u);
            f1 = g_single(k * (double)f1);
            float f0 = g_single((double)w40);
            f0 = g_single((double)f1 / (double)f0);
            f0 = g_single(k - (double)f0);
            g_write32(e + 0x48, float_bits(f0));
            g_set_fpr_single(0, f0);
            g_set_fpr(2, double_from_bits(0x4330000000000000ull));
            g_set_fpr_single(3, k);
            g_set_gpr(3, 0x43300000u);
            g_set_gpr(4, n);
            g_set_gpr(5, w4C);
        }
        g_charge(2);
        g_set_fpr_single(1, load_single(e + 0x48));
        g_call_from(CALL_8013A9E0, 0x800D4690);
        g_charge(5);
        g_set_gpr(6, g_read32(e + 0x3C));
        g_set_gpr(3, a);
        g_set_gpr(4, e);
        g_set_gpr(5, e + 0x24);
        g_call_from(CALL_80153898, 0x800D46A4);
        g_charge(6);
        uint32_t w4C = g_read32(e + 0x4C);
        uint32_t since = g_read32(CLOCK_805D909C) - w4C;
        g_set_gpr(4, w4C);
        g_set_gpr(3, since);
        if (since >= g_read32(e + 0x40)) {
            g_charge(3);
            g_write32(e + 0x44, g_read32(e + 0x44) | 0x80000000u);
        }
        g_charge(2);
        e += 0x50;
        i += 1;
        g_set_gpr(31, e);
        g_set_gpr(29, i);
    }
    g_charge(2);
    uint32_t j = 0;
    e = BASE;
    g_set_gpr(31, 0);
    for (;;) {
        g_charge(3);
        if (!(j < g_read32(COUNT_805D9098)))
            break;
        g_charge(3);
        if (g_read32(e + 0x44) & 0x80000000u) {
            g_charge(8);
            uint32_t k = j + 1;
            uint32_t from = BASE + k * 0x50;
            g_set_gpr(27, k);
            g_set_gpr(28, BASE);
            g_set_gpr(29, from);
            g_set_gpr(3, 0x804B0000);
            uint32_t count;
            for (;;) {
                g_charge(3);
                count = g_read32(COUNT_805D9098);
                g_set_gpr(3, count);
                if (!(k < count))
                    break;
                g_charge(8);
                g_set_gpr(4, from);
                g_set_gpr(5, 0x50);
                g_set_gpr(3, BASE + (k - 1) * 0x50);
                g_call_from(MEMCPY_800031EC, 0x800D4720);
                g_charge(2);
                from += 0x50;
                k += 1;
                g_set_gpr(29, from);
                g_set_gpr(27, k);
            }
            g_charge(3);
            g_write32(COUNT_805D9098, count - 1);
        } else {
            g_charge(2);
            e += 0x50;
            j += 1;
            g_set_gpr(30, e);
            g_set_gpr(31, j);
        }
    }
    g_charge(16);
    load_regs_from(27, sp - 0x14);
    g_set_gpr(1, sp);
}

// 800D4930 (a) -> r3: 80154F38 (); when the word at 805D90AC (a count) is not 0:
// 8013A9E0 (f1 = 255.0); then for each of the count's entries, a byte at 804AFF78 + i
// and an entry of 0x10 bytes at 804AF618 + 0x10 i: when the byte (signed) is not 0,
// 8015A618 (the entry, the word at 805D90A4, a, 1, f1 = 1.0, f2 = 1.0); then 80154F38 ()
// again. r3 as the last callee leaves it (INT). Callers: 800C9604 (in 800C9360),
// 800C9A34 (in 800C99AC). Frame 0x20: back chain, return address, r31 at sp - 4 (the
// byte's address), r30 at sp - 8 (the entry), r29 at sp - 0xC (the index), r28 at
// sp - 0x10 (a). Float registers: f1 = 255.0 (both halves) before 8013A9E0; f1 = 1.0
// (both halves) and f2 = 1.0 (first half, fmr) before each 8015A618. Time: 9, the call,
// 3 (9 to the end when the count is 0); 2, the call, 6; per entry 3 (the test), 3, 7 and
// the call when its byte is set, 3; 3 for the last test; 1, the call, 9.
void DrawFlaggedEntries_800D4930(void) {
    enum { COUNT_805D90AC = 0x805D90AC, WORD_805D90A4 = 0x805D90A4,
           FLAGS = 0x804AFF78, ENTRIES = 0x804AF618 };
    uint32_t a = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x20);
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    save_reg(29, sp - 0xC);
    save_reg(28, sp - 0x10);
    g_set_gpr(28, a);
    g_call_from(CALL_80154F38, 0x800D4950);
    g_charge(3);
    if (g_read32(COUNT_805D90AC) != 0) {
        g_charge(2);
        g_set_fpr_single(1, load_single(K255_805DABC8));
        g_call_from(CALL_8013A9E0, 0x800D4964);
        g_charge(6);
        g_set_gpr(4, 0x804B0000);
        g_set_gpr(3, 0x804B0000);
        uint32_t flag = FLAGS, entry = ENTRIES, i = 0;
        g_set_gpr(31, flag);
        g_set_gpr(29, 0);
        g_set_gpr(30, entry);
        for (;;) {
            g_charge(3);
            if (!(i < g_read32(COUNT_805D90AC)))
                break;
            g_charge(3);
            if ((int8_t)g_read8(flag) != 0) {
                g_charge(7);
                double one = load_single(ONE_805DABE4);
                g_set_fpr_single(1, one);
                g_set_gpr(3, entry);
                g_set_gpr(4, g_read32(WORD_805D90A4));
                g_set_gpr(5, a);
                g_set_fpr(2, one);
                g_set_gpr(6, 1);
                g_call_from(CALL_8015A618, 0x800D49A4);
            }
            g_charge(3);
            flag += 1;
            entry += 0x10;
            i += 1;
            g_set_gpr(31, flag);
            g_set_gpr(30, entry);
            g_set_gpr(29, i);
        }
        g_charge(1);
        g_call_from(CALL_80154F38, 0x800D49C0);
    }
    g_charge(9);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    load_reg(28, sp - 0x10);
    g_set_gpr(1, sp);
}

// 800EE7B0 (s) -> 804E72A0: strcpy (frame + 8, s); then sprintf (804E72A0, the format
// at 805D7704, 800EE758 (), frame + 8) (cr1's eq bit cleared, as for any call of a
// function with a variable argument list). Returns the
// buffer. Caller: 800EE818 (in 800EE804). Frame 0x110: back chain, return address, the
// copy of s at frame + 8 (0x108 bytes). Time: 6, the call, 1, the call, 7, the call, 7.
void FormatName_800EE7B0(void) {
    enum { BUFFER = 0x804E72A0, FORMAT_805D7704 = 0x805D7704 };
    uint32_t s = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x110), frame = sp - 0x110;
    g_set_gpr(4, s);
    g_set_gpr(3, frame + 8);
    g_call_from(STRCPY_800186E8, 0x800EE7C4);
    g_charge(1);
    g_call_from(CALL_800EE758, 0x800EE7C8);
    g_charge(7);
    g_set_gpr(5, g_gpr(3));
    g_set_gpr(3, BUFFER);
    g_set_gpr(6, frame + 8);
    g_set_gpr(4, FORMAT_805D7704);
    g_set_cr_bit(6, false);
    g_call_from(SPRINTF_80014FEC, 0x800EE7E4);
    g_charge(7);
    g_set_gpr(3, BUFFER);
    g_set_gpr(1, sp);
}

// 800F0324 (a, b) -> r3: id = the word at b - 0xC (signed); the four words at 801F5310
// copied to frame + 0xC; h = 80106B74 (id) (r4-r7 as the copy leaves them: the third
// word, the second, the first, 801F5310); 8011C920 (h, a, frame + 8) (fills frame + 8);
// id 0x30A: n = 80136234 (a, b, frame + 0xC), then 80033334 (8006C4CC (the word at
// frame + 8), the low half of the word at frame + 0xC); id 0x30B: w = the word +0x44 of
// 8006C4DC (the word at 8006C4CC (the word at frame + 8)), and when w is not -1,
// 80033334 (8006C4CC (the word at frame + 8), the low half of w); other ids: 8013756C
// (0x27, 0). Returns b, or n for 0x30A. By its shape one of the handlers of a script's
// commands, id being the command (a guess, as for the others of this kind here and in
// conditions_r14g.c). No direct caller (through a pointer). Frame 0x30: back chain,
// return address, r31 at sp - 4 (id; the word at frame + 0xC, or w, later), r30 at sp - 8
// (b, then n), r29 at sp - 0xC (a); the copy at frame + 0xC, the callee's word at
// frame + 8. Time: 21, the call, 3, the call, 2; 0x30B: 2, the call, 2, the call, 4,
// (w = -1: 9) 2, the call, 2, the call, 1; else 1, above: 3, the call; else 2, 0x30A: 4,
// the call, 5, the call, 2, the call, 1; below: 1, 3, the call; 9.
void Command30A_800F0324(void) {
    enum { WORDS_801F5310 = 0x801F5310 };
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(21);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    g_set_gpr(7, WORDS_801F5310);
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    g_set_gpr(30, b);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, a);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(31, (uint32_t)id);
    uint32_t w0 = g_read32(WORDS_801F5310), w1 = g_read32(WORDS_801F5310 + 4);
    uint32_t w2 = g_read32(WORDS_801F5310 + 8), w3 = g_read32(WORDS_801F5310 + 0xC);
    g_set_gpr(6, w0);
    g_set_gpr(5, w1);
    g_set_gpr(3, (uint32_t)id);
    g_set_gpr(4, w2);
    g_write32(frame + 0xC, w0);
    g_write32(frame + 0x10, w1);
    g_write32(frame + 0x14, w2);
    g_write32(frame + 0x18, w3);
    g_call_from(CALL_80106B74, 0x800F0374);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x800F0380);
    g_charge(2);
    uint32_t result = b;
    if (id == 0x30B) {
        g_charge(2);
        g_set_gpr(3, g_read32(frame + 8));
        g_call_from(GET_WORD4_8006C4CC, 0x800F03D0);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3)));
        g_call_from(CALL_8006C4DC, 0x800F03D8);
        g_charge(4);
        uint32_t w = g_read32(g_gpr(3) + 0x44);
        g_set_gpr(31, w);
        if (w + 0x10000u != 0xFFFFu) {
            g_charge(2);
            g_set_gpr(3, g_read32(frame + 8));
            g_call_from(GET_WORD4_8006C4CC, 0x800F03F0);
            g_charge(2);
            g_set_gpr(4, w & 0xFFFF);
            g_call_from(CALL_80033334, 0x800F03F8);
            g_charge(1);
        }
    } else {
        g_charge(1);
        bool other = true;
        if (id < 0x30B) {
            g_charge(2);
            if (id >= 0x30A) {
                other = false;
                g_charge(4);
                g_set_gpr(3, a);
                g_set_gpr(4, b);
                g_set_gpr(5, frame + 0xC);
                g_call_from(CALL_80136234, 0x800F03A8);
                g_charge(5);
                result = g_gpr(3);
                uint32_t w = g_read32(frame + 0xC);
                g_set_gpr(31, w);
                g_set_gpr(3, g_read32(frame + 8));
                g_set_gpr(30, result);
                g_call_from(GET_WORD4_8006C4CC, 0x800F03BC);
                g_charge(2);
                g_set_gpr(4, w & 0xFFFF);
                g_call_from(CALL_80033334, 0x800F03C4);
                g_charge(1);
            } else {
                g_charge(1);
            }
        }
        if (other) {
            g_charge(3);
            g_set_gpr(3, 0x27);
            g_set_gpr(4, 0);
            g_call_from(CALL_8013756C, 0x800F0408);
        }
    }
    g_charge(9);
    g_set_gpr(3, result);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    g_set_gpr(1, sp);
}

// The three singles at `from` added to the three at `to` (fadds each, written back),
// as the end of 800F289C and 800F2B64 does; returns the last sum (f0) and leaves the
// last single loaded from `to` in *last (f1).
static float add_three(uint32_t to, uint32_t from_to, uint32_t from, double *last) {
    float sum = 0;
    for (uint32_t k = 0; k < 0xC; k += 4) {
        double x = load_single(from_to + k);
        double y = load_single(from + k);
        sum = g_single(x + y);
        g_write32(to + k, float_bits(sum));
        *last = x;
    }
    return sum;
}

// 800F289C (a, b, out1, out2) -> r3: b = 0: both vectors of three singles set to 0.0.
// Otherwise: c = the low byte of 80048BF4 (the word at a + 0xC); unless c is 0xFF, b
// becomes 800F05D0 (800F05C8 (the word at 8006C4CC (b)), c); 8006BBD4 (8007D8E8 (b),
// out2). Then out1 = out2 (three words) when bit 1 of the byte at (word a + 8) + 0x74 is
// set, or bit 1 of the half at (word a + 0xC) + 0x72, or c is not 0xFF, or the word at
// 8006C4CC (b) + 8 is 0; otherwise 800493D4 (word a + 8, out1, 803F2B40, f1 = the single
// at 803F2B58). Then the three words at (word a + 0xC) + 0xC go to frame + 8, 80075844
// (frame + 8, 8007D8E8 (b), frame + 8) works on them, and they are added to out1 and
// to out2. By the look of it two positions of an object turned into world space through
// its parent (a guess). r3 = a when b = 0, else as 80075844 leaves it (INT).
// Callers: 800F2A84, 800F2AA4 (in 800F2A40). Frame 0x30: back chain, return address,
// r27-r31 at sp - 0x14 (stmw): r27 = c, r28 = a, r29 = b (or what replaced it), r30 =
// out1, r31 = out2; the temporary at frame + 8. Float registers: b = 0: f0 = 0.0;
// else f1 = the single at 803F2B58 before 800493D4, and at the end f0 = the last sum and
// f1 = out2's third single as loaded (both halves). Time: 19; b = 0: 8; else 2, the
// call, 3, (c not 0xFF: 2, the call, 2, the call, 2, the call, 1), 2, the call, 2, the
// call, 4, then (bit set: 7) or 4, (bit set: 7) or 2, c 0xFF: 2, the call, 3, (word 0:
// 7) or 2, 6, the call; c not 0xFF: 2, 7; then 9, the call, 4, the call, 24; 16.
void ParentOffsetPair_800F289C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out1 = G_ARG(2), out2 = G_ARG(3);
    g_charge(19);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(27, sp - 0x14);
    g_set_gpr(29, b);
    g_set_gpr(28, a);
    g_set_gpr(30, out1);
    g_set_gpr(31, out2);
    if (b == 0) {
        g_charge(8);
        double z = load_single(ZERO_805DB2C8);
        uint32_t zb = g_read32(ZERO_805DB2C8);
        for (uint32_t k = 0; k < 0xC; k += 4)
            g_write32(out1 + k, zb);
        for (uint32_t k = 0; k < 0xC; k += 4)
            g_write32(out2 + k, zb);
        g_set_fpr_single(0, z);
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(a + 0xC));
        g_call_from(CALL_80048BF4, 0x800F28E4);
        g_charge(3);
        uint32_t c = g_gpr(3) & 0xFF;
        g_set_gpr(27, c);
        if (c != 0xFF) {
            g_charge(2);
            g_set_gpr(3, b);
            g_call_from(GET_WORD4_8006C4CC, 0x800F28F8);
            g_charge(2);
            g_set_gpr(3, g_read32(g_gpr(3)));
            g_call_from(CALL_800F05C8, 0x800F2900);
            g_charge(2);
            g_set_gpr(4, c);
            g_call_from(CALL_800F05D0, 0x800F2908);
            g_charge(1);
            b = g_gpr(3);
            g_set_gpr(29, b);
        }
        g_charge(2);
        g_set_gpr(3, b);
        g_call_from(CALL_8007D8E8, 0x800F2914);
        g_charge(2);
        g_set_gpr(4, out2);
        g_call_from(CALL_8006BBD4, 0x800F291C);
        g_charge(4);
        uint32_t w8 = g_read32(a + 8);
        g_set_gpr(3, w8);
        bool copy = true;
        if (!(g_read8(w8 + 0x74) & 2)) {
            g_charge(4);
            uint32_t wC = g_read32(a + 0xC);
            g_set_gpr(3, wC);
            if (!(g_read16(wC + 0x72) & 2)) {
                g_charge(2);
                if (c == 0xFF) {
                    g_charge(2);
                    g_set_gpr(3, b);
                    g_call_from(GET_WORD4_8006C4CC, 0x800F294C);
                    g_charge(3);
                    if (g_read32(g_gpr(3) + 8) != 0) {
                        g_charge(2);
                        copy = false;
                    }
                } else {
                    g_charge(2);
                }
            }
        }
        if (copy) {
            g_charge(7);
            for (uint32_t k = 0; k < 0xC; k += 4)
                g_write32(out1 + k, g_read32(out2 + k));
        } else {
            g_charge(6);
            g_set_gpr(3, g_read32(a + 8));
            g_set_gpr(5, 0x803F2B40);
            g_set_gpr(4, out1);
            g_set_fpr_single(1, load_single(0x803F2B40 + 0x18));
            g_call_from(CALL_800493D4, 0x800F2994);
        }
        g_charge(9);
        uint32_t wC = g_read32(a + 0xC);
        g_set_gpr(4, wC);
        g_set_gpr(3, b);
        for (uint32_t k = 0; k < 0xC; k += 4)
            g_write32(frame + 8 + k, g_read32(wC + 0xC + k));
        g_call_from(CALL_8007D8E8, 0x800F29B8);
        g_charge(4);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, frame + 8);
        g_set_gpr(5, frame + 8);
        g_call_from(CALL_80075844, 0x800F29C8);
        g_charge(24);
        double last;
        add_three(out1, out1, frame + 8, &last);
        float sum = add_three(out2, out2, frame + 8, &last);
        g_set_fpr_single(0, sum);
        g_set_fpr_single(1, last);
    }
    g_charge(16);
    load_regs_from(27, sp - 0x14);
    g_set_gpr(1, sp);
}

// 800F2B64 (p) -> r3: sets the three singles at p + 0xA0. q = the word at p + 0xC. When
// bit 12 of the half at q + 0x72 is set: the three words at (word p + 8) + 0x28 (the word
// at p + 8 read again for each). Else when the word at q + 0x68 (o) is 0: 0.0. Else when
// the word at q + 0x6C is not 0: the three words at p + 0x50. Else: c = the low byte of
// 80048BF4 (q); unless c is 0xFF, o becomes 800F05D0 (800F05C8 (the word at 8006C4CC
// (o)), c); the three words at (word p + 0xC) go to frame + 8, 80075844 (frame + 8,
// 8007D8E8 (o), frame + 8) works on them, and the result is p + 0x50 + those (written
// twice, as the original computes it twice). By the look of it an object's position in
// world space through its parent (a guess). r3 as left: the word at p + 8 (first case),
// q (second and third), what 80075844 leaves (last) (INT). Callers: 800F490C (in
// 800F46EC), 800F5878 (in 800F57C0), 800F5A54 (in 800F5974), 800F7834 (in 800F7738),
// 80100E74 (in 80100E18). Frame 0x30: back chain, return address, r31 at sp - 4 (p),
// r30 at sp - 8 (o), r29 at sp - 0xC (c); the temporary at frame + 8. Float registers:
// 0.0 case f0 = 0.0; last case f0 = the last sum, f1 = the single at p + 0x58 (both
// halves). Time: 11; 10; or 3, 5; or 3, 3, 7; or 3, 3, 1, the call, 3, (c not 0xFF: 2,
// the call, 2, the call, 2, the call, 1), 9, the call, 4, the call, 24; then 8.
void WorldPosition_800F2B64(void) {
    uint32_t p = G_ARG(0);
    g_charge(11);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    save_reg(30, sp - 8);
    save_reg(29, sp - 0xC);
    uint32_t q = g_read32(p + 0xC);
    g_set_gpr(3, q);
    if (g_read16(q + 0x72) & 0x1000) {
        g_charge(10);
        for (uint32_t k = 0; k < 0xC; k += 4) {
            uint32_t w8 = g_read32(p + 8);
            g_set_gpr(3, w8);
            g_write32(p + 0xA0 + k, g_read32(w8 + 0x28 + k));
        }
    } else {
        g_charge(3);
        uint32_t o = g_read32(q + 0x68);
        g_set_gpr(30, o);
        if (o == 0) {
            g_charge(5);
            double z = load_single(ZERO_805DB2C8);
            uint32_t zb = g_read32(ZERO_805DB2C8);
            for (uint32_t k = 0; k < 0xC; k += 4)
                g_write32(p + 0xA0 + k, zb);
            g_set_fpr_single(0, z);
        } else {
            g_charge(3);
            if (g_read32(q + 0x6C) != 0) {
                g_charge(7);
                for (uint32_t k = 0; k < 0xC; k += 4)
                    g_write32(p + 0xA0 + k, g_read32(p + 0x50 + k));
            } else {
                g_charge(1);
                g_call_from(CALL_80048BF4, 0x800F2C00);
                g_charge(3);
                uint32_t c = g_gpr(3) & 0xFF;
                g_set_gpr(29, c);
                if (c != 0xFF) {
                    g_charge(2);
                    g_set_gpr(3, o);
                    g_call_from(GET_WORD4_8006C4CC, 0x800F2C14);
                    g_charge(2);
                    g_set_gpr(3, g_read32(g_gpr(3)));
                    g_call_from(CALL_800F05C8, 0x800F2C1C);
                    g_charge(2);
                    g_set_gpr(4, c);
                    g_call_from(CALL_800F05D0, 0x800F2C24);
                    g_charge(1);
                    o = g_gpr(3);
                    g_set_gpr(30, o);
                }
                g_charge(9);
                uint32_t wC = g_read32(p + 0xC);
                g_set_gpr(4, wC);
                g_set_gpr(3, o);
                for (uint32_t k = 0; k < 0xC; k += 4)
                    g_write32(frame + 8 + k, g_read32(wC + k));
                g_call_from(CALL_8007D8E8, 0x800F2C4C);
                g_charge(4);
                g_set_gpr(4, g_gpr(3));
                g_set_gpr(3, frame + 8);
                g_set_gpr(5, frame + 8);
                g_call_from(CALL_80075844, 0x800F2C5C);
                g_charge(24);
                double last;
                add_three(p + 0xA0, p + 0x50, frame + 8, &last);
                float sum = add_three(p + 0xA0, p + 0x50, frame + 8, &last);
                g_set_fpr_single(0, sum);
                g_set_fpr_single(1, last);
            }
        }
    }
    g_charge(8);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    g_set_gpr(1, sp);
}

// 800F45E4 (p) -> r3: nothing when bit 1 of the byte at (word p + 8) + 0x74 is set, or
// bit 13 of the half at (word p + 0xC) + 0x72, or the word at (word p + 0xC) + 0x68 is
// 0. Otherwise: when 8010308C (p, p + 0x2C) returns a byte that is not 0, bit 3 of the
// byte at (word p + 8) + 0x75 is cleared; then with b = the word at p + 8: bit 3 of
// b + 0x75 set: 800F3F04 (p), done; else when the byte at p + 0x74 is not 0 and bit 2 of
// the half at (word p + 0xC) + 0x72 is clear: 800F43D4 (p); else the byte at b + 0x76 =
// 0; then when the word at (word p + 8) + 0x60 is 1: 800F45E0 (p, p + 0x2C). r3 as the
// code or the last callee leaves it (INT). Callers: 800F4B10, 800F4B24 (in 800F46EC).
// Frame 0x10: back chain, return address, r31 at sp - 4 (p). Time: 9, 4, 3, 1 (the
// nothing paths stop at the first that holds, then 6); 2, the call, 2, (4), 4; bit 3: 2,
// the call, 1; else 3, (byte set: 4, (bit clear: 2, the call, 1)), 2 when not called;
// 4, (3, the call); 6.
void UpdateObjectState_800F45E4(void) {
    uint32_t p = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x10);
    save_reg(31, sp - 4);
    g_set_gpr(31, p);
    uint32_t w8 = g_read32(p + 8);
    g_set_gpr(4, w8);
    if (g_read8(w8 + 0x74) & 2)
        goto done;
    g_charge(4);
    uint32_t wC = g_read32(p + 0xC);
    g_set_gpr(4, wC);
    if (g_read16(wC + 0x72) & 0x2000)
        goto done;
    g_charge(3);
    if (g_read32(wC + 0x68) == 0) {
        g_charge(1);
        goto done;
    }
    g_charge(2);
    g_set_gpr(4, p + 0x2C);
    g_call_from(CALL_8010308C, 0x800F462C);
    g_charge(2);
    if ((int8_t)g_gpr(3) != 0) {
        g_charge(4);
        uint32_t o = g_read32(p + 8);
        g_set_gpr(3, o);
        g_write8(o + 0x75, g_read8(o + 0x75) & 0xF7);
    }
    g_charge(4);
    w8 = g_read32(p + 8);
    g_set_gpr(4, w8);
    if (g_read8(w8 + 0x75) & 8) {
        g_charge(2);
        g_set_gpr(3, p);
        g_call_from(CALL_800F3F04, 0x800F465C);
        g_charge(1);
        goto done;
    }
    g_charge(3);
    bool called = false;
    if ((int8_t)g_read8(p + 0x74) != 0) {
        g_charge(4);
        uint32_t q = g_read32(p + 0xC);
        g_set_gpr(3, q);
        if (!(g_read16(q + 0x72) & 4)) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call_from(CALL_800F43D4, 0x800F4684);
            g_charge(1);
            called = true;
        }
    }
    if (!called) {
        g_charge(2);
        g_write8(w8 + 0x76, 0);
    }
    g_charge(4);
    uint32_t o = g_read32(p + 8);
    g_set_gpr(3, o);
    if ((int32_t)g_read32(o + 0x60) == 1) {
        g_charge(3);
        g_set_gpr(3, p);
        g_set_gpr(4, p + 0x2C);
        g_call_from(CALL_800F45E0, 0x800F46AC);
    }
done:
    g_charge(6);
    load_reg(31, sp - 4);
    g_set_gpr(1, sp);
}

// 800F4F4C (a, b, out) -> r3: id = the word at b - 0xC (signed); 8011C920 (80106B20
// (id), a, frame + 8); m = the word +0x10 of 8006C4CC (the word at frame + 8);
// n = 80136234 (a, b, out); then with the four words of m at +0, +4, +0xC, +8 (each plus
// 0xC for id 0x178; as they are for 0x177; zeros for other ids) and out's first word:
// out's words +0, +4, +8 = the words +0, +4, +8 of three calls of 800F4EFC (m, the four,
// out's first word as it was), out's word +0xC = 0x15. Returns n. A script command, by
// its shape (a guess). No direct caller (through a pointer). Frame 0x40: back chain,
// return address, r23-r31 at sp - 0x24 (stmw): r23 = b (n after 80136234), r24 = out,
// r25 = id, r26-r29 the four (0 before), r30 = a (out's first word after 80136234),
// r31 = m (after 8006C4CC). Time: 24, the call, 3, the call, 2, the call, 5, the call,
// 4; 0x178: 8; else 1, above: nothing; else 2, 0x177: 5; else 1; then 7, the call, 9,
// the call, 9, the call, 21.
void Command177_800F4F4C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(24);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_regs_from(23, sp - 0x24);
    g_set_gpr(23, b);
    g_set_gpr(30, a);
    g_set_gpr(24, out);
    g_set_gpr(29, 0);
    g_set_gpr(28, 0);
    g_set_gpr(27, 0);
    g_set_gpr(26, 0);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(25, (uint32_t)id);
    g_set_gpr(3, (uint32_t)id);
    g_call_from(CALL_80106B20, 0x800F4F80);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x800F4F8C);
    g_charge(2);
    g_set_gpr(3, g_read32(frame + 8));
    g_call_from(GET_WORD4_8006C4CC, 0x800F4F94);
    g_charge(5);
    uint32_t m = g_read32(g_gpr(3) + 0x10);
    g_set_gpr(31, m);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(5, out);
    g_call_from(CALL_80136234, 0x800F4FA8);
    g_charge(4);
    uint32_t first = g_read32(out);
    uint32_t n = g_gpr(3);
    g_set_gpr(30, first);
    g_set_gpr(23, n);
    uint32_t v0 = 0, v1 = 0, v2 = 0, v3 = 0;
    if (id == 0x178) {
        g_charge(8);
        uint32_t x0 = g_read32(m), x1 = g_read32(m + 4), x2 = g_read32(m + 0xC);
        g_set_gpr(3, x0);
        g_set_gpr(5, x1);
        g_set_gpr(4, x2);
        uint32_t x3 = g_read32(m + 8);
        g_set_gpr(3, x3);
        v0 = x0 + 0xC, v1 = x1 + 0xC, v2 = x2 + 0xC, v3 = x3 + 0xC;
    } else {
        g_charge(1);
        if (id < 0x178) {
            g_charge(2);
            if (id >= 0x177) {
                g_charge(5);
                v0 = g_read32(m), v1 = g_read32(m + 4), v2 = g_read32(m + 0xC);
                v3 = g_read32(m + 8);
            } else {
                g_charge(1);
            }
        }
    }
    g_set_gpr(29, v0);
    g_set_gpr(28, v1);
    g_set_gpr(27, v2);
    g_set_gpr(26, v3);
    g_charge(7);
    for (int k = 0; k < 3; k++) {
        g_set_gpr(3, m);
        g_set_gpr(4, v0);
        g_set_gpr(5, v1);
        g_set_gpr(6, v2);
        g_set_gpr(7, v3);
        g_set_gpr(8, first);
        if (k == 0)
            g_call_from(CALL_800F4EFC, 0x800F5018);
        else if (k == 1)
            g_call_from(CALL_800F4EFC, 0x800F503C);
        else
            g_call_from(CALL_800F4EFC, 0x800F5060);
        uint32_t w = g_read32(g_gpr(3) + 4 * (uint32_t)k);
        if (k < 2) {
            g_charge(9);
            g_write32(out + 4 * (uint32_t)k, w);
        } else {
            g_charge(21);
            g_set_gpr(4, w);
            g_write32(out + 8, w);
            g_write32(out + 0xC, 0x15);
        }
    }
    g_set_gpr(3, n);
    load_regs_from(23, sp - 0x24);
    g_set_gpr(1, sp);
}

// 800F57C0 (a, b, out) -> b: 8011C920 (80106B20 (the word at b - 0xC), a, frame + 8);
// 80048C84 (the word +0x10 of 8006C4CC (the word at frame + 8)); 80100930 (the word at
// frame + 8, frame + 0xC) fills a record at frame + 0xC. When the word +0x68 of the
// record's word +0x10 (frame + 0x1C) is 0, out's three words are read from addresses 0,
// 4, 8 (a null pointer followed, as the original does; outside RAM, so read as 0) and
// out's word +0xC = 0x15. Otherwise, with h the half at (record word +0xC) + 0x72: bit 0
// set, bit 12 cleared (two writes, the word read again for each), 800F2A40 (record),
// 800F2B64 (record), the half put back as it was; out's three words = the record's words
// at +0xA0 (frame + 0xAC) and out's word +0xC = 0x15. Returns b. A script command by its
// shape (a guess). No direct caller (through a pointer). Frame 0xF0: back chain,
// return address, r31 at sp - 4 (out), r30 at sp - 8 (a, then h), r29 at sp - 0xC (b);
// the callee's word at frame + 8, the record at frame + 0xC (filled by the callees).
// Time: 11, the call, 3, the call, 2, the call, 2, the call, 3, the call, 4; then 10;
// or 10, the call, 2, the call, 11; 8.
void Command_800F57C0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(11);
    uint32_t sp = enter_frame(0xF0), frame = sp - 0xF0;
    save_reg(31, sp - 4);
    g_set_gpr(31, out);
    save_reg(30, sp - 8);
    g_set_gpr(30, a);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, b);
    g_set_gpr(3, g_read32(b - 0xC));
    g_call_from(CALL_80106B20, 0x800F57E8);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x800F57F4);
    g_charge(2);
    g_set_gpr(3, g_read32(frame + 8));
    g_call_from(GET_WORD4_8006C4CC, 0x800F57FC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0x10));
    g_call_from(CALL_80048C84, 0x800F5804);
    g_charge(3);
    g_set_gpr(3, g_read32(frame + 8));
    g_set_gpr(4, frame + 0xC);
    g_call_from(CALL_80100930, 0x800F5810);
    g_charge(4);
    uint32_t w1C = g_read32(frame + 0x1C);
    g_set_gpr(3, w1C);
    if (g_read32(w1C + 0x68) == 0) {
        g_charge(10);
        g_set_gpr(3, b);
        uint32_t w = g_read32(0);
        g_write32(out, w);
        w = g_read32(4);
        g_write32(out + 4, w);
        w = g_read32(8);
        g_write32(out + 8, w);
        g_set_gpr(4, w);
        g_write32(out + 0xC, 0x15);
    } else {
        g_charge(10);
        uint32_t r = g_read32(frame + 0x18);
        uint16_t h = g_read16(r + 0x72);
        g_set_gpr(30, h);
        g_write16(r + 0x72, (uint16_t)(h | 1));
        r = g_read32(frame + 0x18);
        g_write16(r + 0x72, (uint16_t)(g_read16(r + 0x72) & 0xEFFF));
        g_set_gpr(4, r);
        g_set_gpr(3, frame + 0xC);
        g_call_from(CALL_800F2A40, 0x800F5870);
        g_charge(2);
        g_set_gpr(3, frame + 0xC);
        g_call_from(CALL_800F2B64, 0x800F5878);
        g_charge(11);
        r = g_read32(frame + 0x18);
        g_set_gpr(3, b);
        g_write16(r + 0x72, h);
        uint32_t w = 0;
        for (uint32_t k = 0; k < 0xC; k += 4) {
            w = g_read32(frame + 0xAC + k);
            g_write32(out + k, w);
        }
        g_set_gpr(4, w);
        g_write32(out + 0xC, 0x15);
    }
    g_charge(8);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    g_set_gpr(1, sp);
}

// 800F7544 (a, b) -> r3: id = the word at b - 0xC (signed); m = the word +0x10 of
// 8006C4CC (the word at frame + 8), frame + 8 filled by 8011C920 (80106B74 (id), a,
// frame + 8); then 80136234 (a, node, frame + 0x18) three times, each from the node the
// last returned (b first), keeping x = the first word it leaves at frame + 0x18 the first
// time and y = that word the second; the third's three words at frame + 0x18 are copied
// to frame + 0xC. id 0x26D: when y is 1, m's words +0x28..+0x30 = the three; flag 0x1000.
// 0x26E: the same at +0x34; flag 0x2000. 0x26F: a fourth 80136234, and when y is 1 m's
// words +0x40..+0x54 = the six words at frame + 0xC; flag 0x4000. Other ids: flag 0.
// Then 800FF714 (m, (word m + 4) + 0x72, (word m + 8) + 0x72, (word m + 0xC) + 0x72, x,
// y, flag). Returns the node the last 80136234 returned. A script command by its shape
// (a guess). No direct caller (through a pointer). Frame 0x50: back chain, return
// address, r25-r31 at sp - 0x1C (stmw): r25 = a, r26 = id, r27 = the flag (0 until the
// end), r28 = x, r29 = b, then the node, then y, r30 = m, r31 = the node; the
// temporaries at frame + 8 and frame + 0xC to frame + 0x23. Time: 20, the call, 3, the
// call, 2, the call, 5, the call, 6, the call, 5, the call, 10; 0x26E: 2, (y = 1: 5), 2;
// else 1, above: 2, (0x270 and above: nothing) else 1, 3, the call, 3, (y = 1: 12), 1;
// below: 2, 0x26D: 2, (y = 1: 5), 2; else 1; then 11, the call, 17.
void Command26D_800F7544(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    g_charge(20);
    uint32_t sp = enter_frame(0x50), frame = sp - 0x50;
    save_regs_from(25, sp - 0x1C);
    g_set_gpr(29, b);
    g_set_gpr(25, a);
    g_set_gpr(27, 0);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(26, (uint32_t)id);
    g_set_gpr(3, (uint32_t)id);
    g_call_from(CALL_80106B74, 0x800F7568);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x800F7574);
    g_charge(2);
    g_set_gpr(3, g_read32(frame + 8));
    g_call_from(GET_WORD4_8006C4CC, 0x800F757C);
    g_charge(5);
    uint32_t m = g_read32(g_gpr(3) + 0x10);
    g_set_gpr(30, m);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(5, frame + 0x18);
    g_call_from(CALL_80136234, 0x800F7590);
    g_charge(6);
    uint32_t node = g_gpr(3);
    g_set_gpr(29, node);
    uint32_t x = g_read32(frame + 0x18);
    g_set_gpr(28, x);
    g_set_gpr(3, a);
    g_set_gpr(5, frame + 0x18);
    g_set_gpr(4, node);
    g_call_from(CALL_80136234, 0x800F75A8);
    g_charge(5);
    int32_t y = (int32_t)g_read32(frame + 0x18);
    g_set_gpr(29, (uint32_t)y);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, a);
    g_set_gpr(5, frame + 0x18);
    g_call_from(CALL_80136234, 0x800F75BC);
    g_charge(10);
    uint32_t r6 = g_read32(frame + 0x18);
    uint32_t r4 = g_read32(frame + 0x1C);
    node = g_gpr(3);
    g_set_gpr(31, node);
    uint32_t r0 = g_read32(frame + 0x20);
    g_set_gpr(6, r6);
    g_set_gpr(4, r4);
    g_set_gpr(5, frame + 0x18);
    g_write32(frame + 0xC, r6);
    g_write32(frame + 0x10, r4);
    g_write32(frame + 0x14, r0);
    uint32_t flag = 0;
    if (id == 0x26E) {
        g_charge(2);
        if (y == 1) {
            g_charge(5);
            g_write32(m + 0x34, r6);
            g_write32(m + 0x38, g_read32(frame + 0x1C));
            g_write32(m + 0x3C, g_read32(frame + 0x20));
        }
        g_charge(2);
        flag = 0x2000;
    } else {
        g_charge(1);
        if (id > 0x26E) {
            g_charge(2);
            if (id < 0x270) {
                g_charge(1);
                g_charge(3);
                g_set_gpr(3, a);
                g_set_gpr(4, node);
                g_call_from(CALL_80136234, 0x800F7654);
                g_charge(3);
                node = g_gpr(3);
                g_set_gpr(31, node);
                if (y == 1) {
                    g_charge(12);
                    uint32_t w0 = g_read32(frame + 0xC);
                    uint32_t w1 = g_read32(frame + 0x10);
                    g_write32(m + 0x40, w0);
                    g_write32(m + 0x44, w1);
                    g_write32(m + 0x48, g_read32(frame + 0x14));
                    g_write32(m + 0x4C, g_read32(frame + 0x18));
                    g_write32(m + 0x50, g_read32(frame + 0x1C));
                    g_write32(m + 0x54, g_read32(frame + 0x20));
                    g_set_gpr(3, w1);
                }
                g_charge(1);
                flag = 0x4000;
            }
        } else {
            g_charge(2);
            if (id >= 0x26D) {
                g_charge(2);
                if (y == 1) {
                    g_charge(5);
                    g_write32(m + 0x28, r6);
                    g_write32(m + 0x2C, g_read32(frame + 0x1C));
                    g_write32(m + 0x30, g_read32(frame + 0x20));
                }
                g_charge(2);
                flag = 0x1000;
            } else {
                g_charge(1);
            }
        }
    }
    g_set_gpr(27, flag);
    g_charge(11);
    g_set_gpr(3, m);
    g_set_gpr(4, g_read32(m + 4) + 0x72);
    g_set_gpr(5, g_read32(m + 8) + 0x72);
    g_set_gpr(7, x);
    g_set_gpr(6, g_read32(m + 0xC) + 0x72);
    g_set_gpr(8, (uint32_t)y);
    g_set_gpr(9, flag);
    g_call_from(CALL_800FF714, 0x800F76C0);
    g_charge(17);
    g_set_gpr(3, node);
    load_regs_from(25, sp - 0x1C);
    g_set_gpr(1, sp);
}
