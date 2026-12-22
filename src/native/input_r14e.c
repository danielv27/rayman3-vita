// Round 14 batch e: functions of 8006E8D4-8007326C near the game's controller code. They
// work on the 0x34-byte entries of the table at 8042F620 + 0x12E4
// and on the records at 805D8A04. What the records mean is not known unless a comment says
// so; the names say what the code does.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3, `fdivs` 17,
// `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Stack frames: a function that calls others builds its original's frame around its
// calls, on every path: the back chain at sp - size, the return address g_lr() at sp + 4,
// each register the original saves written to its slot, r1 at the frame during the
// calls, each callee-saved register holding during a call what the original has in it
// there, temporaries whose address goes to a callee at the original's address; at the end
// the saved registers are loaded back from their slots and r1 is put back. The two that
// call nothing (8006E8D4, 8007326C) build none.
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_8006FA84 = 0x8006FA84,
    CALL_800711D4 = 0x800711D4,     // ClearWord28WhereByte30IsOne_800711D4 (native)
    CALL_800713F8 = 0x800713F8,     // IsNonNullAndField28Positive (native)
    CALL_80071450 = 0x80071450,     // IsNullOrField28Negative (native)
    CALL_800715E0 = 0x800715E0,
    CALL_80071C7C = 0x80071C7C,     // CursorStart_80071C7C (native)
    CALL_80073CDC = 0x80073CDC,     // GetByte805D73CC_80073CDC (native)
    CALL_80074670 = 0x80074670,     // Table8042F620_CallEachWith8_80074670 (native)
    CALL_80010C98 = 0x80010C98,     // IsThread803D10D0_80010C98 (native)

    TABLE_8042F620 = 0x8042F620,
    CURSOR_805D8A04 = 0x805D8A04,   // a record pointer moved on by 0x18
    MASKS_801FBAF0 = 0x801FBAF0,    // + 4 x kind: the mask words, from 801FBB20 for kind 0xC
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

// stmw rFIRST..r31 at slot / lmw back.
static void save_regs_from(int first, uint32_t slot) {
    for (int r = first; r < 32; r++) g_write32(slot + 4 * (uint32_t)(r - first), g_gpr(r));
}

static void load_regs_from(int first, uint32_t slot) {
    for (int r = first; r < 32; r++) g_set_gpr(r, g_read32(slot + 4 * (uint32_t)(r - first)));
}

// ---------------------------------------------------------------------------------
// Floats

// fctiwz as the reference does it (DolRecomp's ppc_fctiw): toward zero; a NaN and values
// below the range give 0x80000000, values of 2^31 and above 0x7FFFFFFF. What the register
// holds afterwards: that word under 0xFFF80000, and bit 32 set for a result of 0 from a
// negative value. As fctiwz_bits in floats_r10f.c.
static uint64_t fctiwz_bits(double value) {
    uint32_t result;
    double t = trunc(value);
    if (isnan(value))
        result = 0x80000000u;
    else if (t >= 2147483648.0)
        result = 0x7FFFFFFFu;
    else if (t < -2147483648.0)
        result = 0x80000000u;
    else
        result = (uint32_t)(int32_t)t;
    return 0xFFF8000000000000ull | result | ((result == 0 && signbit(value)) ? 0x100000000ull : 0);
}

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// ---------------------------------------------------------------------------------

// The original's interpolation, as it does it: an unsigned word made a double through
// 0x43300000:u - 2^52 (exact) and rounded to single by that fsubs; then
// result = from + (x - start) * (to - from) / (end - start), each step a single
// (fsubs, fmuls, fdivs, fadds), truncated (fctiwz). Float registers left as the
// original leaves them: f0 = the fctiwz (first half) over the sum (second half), f1 =
// from, f2 = the product, f3 = x - start (both halves), f4 = 2^52 (first half, lfd).
static uint32_t interpolate(uint32_t x, uint32_t start, uint32_t from, uint32_t to,
                            uint32_t end) {
    float sx = g_single((double)x), sstart = g_single((double)start);
    float d = g_single((double)sx - sstart);
    float sto = g_single((double)to), sfrom = g_single((double)from);
    float range = g_single((double)sto - sfrom);
    float send = g_single((double)end);
    float product = g_single((double)d * range);
    float span = g_single((double)send - sstart);
    float quotient = g_single((double)product / span);
    float sum = g_single((double)sfrom + quotient);
    uint64_t bits = fctiwz_bits(sum);
    g_set_fpr_single(0, sum);
    g_set_fpr(0, double_from_bits(bits));
    g_set_fpr_single(1, sfrom);
    g_set_fpr_single(2, product);
    g_set_fpr_single(3, d);
    g_set_fpr(4, 4503599627370496.0);
    return (uint32_t)bits;
}

// 8006E8D4 (p, x) -> a byte value for x on a ramp: 0 when the word at 805D89B0 is not 0.
// Else the word at p (a start) is first set to x when it is at least x and not
// 0xFFFFFFFF; then 0 when the start is 0 or 0xFFFFFFFF, the word at p + 4 (a limit) is
// 0, or x is not below the limit (all unsigned). Within start..start + the word at +0xC
// (end): the byte at +8 at the start going to the byte at +0x10 at the end, interpolated
// (`interpolate`). Outside it: the byte at +0x10 when the word at +0x14 is negative, or x
// lies within end..end + that word; else from the byte at +0x10 at end + that word going
// to the byte at +0x18 at the limit (also for x below the start, as the original does).
// A fade of a value by time, a guess. Calls nothing, so it builds no frame (the
// original's 0x50-byte frame holds only the conversions' temporaries).
// Callers: 8006EB44, 8006EB64, 8006EB98, 8006EBB8 (in 8006EADC).
// Time: 4 + 2 when off; else 3, [3, [1]], then 3, 3, 3, 2 up to the tests that fail
// (+ 2 for the result 0); 2, 4, 58 inside; 2 [4, 3], 2 or 58 outside; 2 at the end.
void RampByte_8006E8D4(void) {
    uint32_t p = G_ARG(0), x = G_ARG(1);
    g_charge(4);
    if ((int32_t)g_read32(0x805D89B0) != 0) {
        g_charge(2 + 2);
        G_RETURN(0);
        return;
    }
    g_charge(3);
    uint32_t start = g_read32(p);
    if (start >= x) {
        g_charge(3);
        if (start < 0xFFFFFFFFu) {
            g_charge(1);
            g_write32(p, x);
        }
    }
    g_charge(3);
    start = g_read32(p);
    uint32_t limit = 0;
    bool zero = start == 0;
    if (!zero) {
        g_charge(3);
        zero = start + 0x10000 == 0xFFFF;
    }
    if (!zero) {
        g_charge(3);
        limit = g_read32(p + 4);
        zero = limit == 0;
    }
    if (!zero) {
        g_charge(2);
        zero = !(limit > x);
    }
    if (zero) {
        g_charge(2 + 2);
        G_RETURN(0);
        return;
    }
    g_charge(2);
    if (x >= start) {
        g_charge(4);
        uint32_t end = start + g_read32(p + 0xC);
        if (x <= end) {
            g_charge(58 + 2);
            uint32_t from = g_read8(p + 8), to = g_read8(p + 0x10);
            G_RETURN(interpolate(x, start, from, to, end));
            return;
        }
    }
    g_charge(3);
    int32_t more = (int32_t)g_read32(p + 0x14);
    bool hold = more < 0;
    uint32_t end = start;
    if (!hold) {
        g_charge(4);
        end = start + g_read32(p + 0xC);
        if (x >= end) {
            g_charge(3);
            hold = x <= (uint32_t)more + end;
        }
    }
    if (hold) {
        g_charge(2 + 2);
        G_RETURN(g_read8(p + 0x10));
        return;
    }
    g_charge(58 + 2);
    uint32_t from = g_read8(p + 0x10), to = g_read8(p + 0x18);
    G_RETURN(interpolate(x, (uint32_t)more + end, from, to, limit));
}

// 8007122C (a) -> r3: when the byte at 8042F620 is 2 and 8006FA84 (0x10, 2) gives a
// signed half not 0, a flag is set. Then, when 80073CDC gives a byte not 0: with the
// flag, 800715E0, the byte at 8042F620 + 0x12F8 = 0, and for each of the entries (count
// at + 0x12E0, unsigned; 0x34 bytes each from the word at + 0x12E4) whose byte +0x30 is
// 1: the flag = 80071C7C (entry), or-ed into the byte at + 0x12F8; then by the flag's low
// byte and two tests of the entry: flag 1 and 800713F8: word +0x28 + 1 (capped at
// 0x7FFFFFFF, signed: never reached); flag 0 and 80071450: + 0x28 - 1 (floored at
// 0x80000000: likewise); flag 0 and 800713F8: +0x28 = -1; flag 1 and 80071450: +0x28 = 1.
// Then (also without the flag) 80074670 (a), and 800711D4 when 80010C98 gives a byte not
// 0. r3 as the last callee leaves it (the byte of 80073CDC when it was 0). Frame 0x20:
// r26-r31 by stmw at +8; r26 the flag, r27 = a, and in the loop r28 the entry, r29 the
// index, r30 its offset and r31 = 8042F620. Callers: 8003CB70, 8005F9F0, 8005FA00,
// 8009D610, 80127304, 80127310, 80167338.
// Time: 20, [3, 2, [1]], 1, 2, [3, then [1, 6, loop: 3 a pass and 3 to end it; an entry:
// 5, [2, 7, then the tests], 2], 2, 1, 2, [1]]; 16.
void UpdatePadEntries_8007122C(void) {
    uint32_t a = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(26, frame + 8);
    g_set_gpr(27, a);
    uint32_t flag = 0;
    g_set_gpr(26, 0);
    g_set_gpr(4, 0x80430000);
    g_charge(20);
    if (g_read8(TABLE_8042F620) == 2) {
        g_charge(3);
        g_set_gpr(3, 0x10);
        g_set_gpr(4, 2);
        g_call(CALL_8006FA84);
        g_charge(2);
        if ((int16_t)g_gpr(3) != 0) {
            g_charge(1);
            flag = 1;
            g_set_gpr(26, 1);
        }
    }
    g_charge(1);
    g_call(CALL_80073CDC);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(3);
        if ((flag & 0xFF) == 1) {
            g_charge(1);
            g_call(CALL_800715E0);
            g_charge(6);
            uint32_t offset = 0, index = 0;
            g_set_gpr(30, 0);
            g_set_gpr(31, TABLE_8042F620);
            g_set_gpr(29, 0);
            g_write8(TABLE_8042F620 + 0x12F8, 0);
            for (;;) {
                g_charge(3);
                if (!(index < g_read32(TABLE_8042F620 + 0x12E0))) break;
                g_charge(5);
                uint32_t entry = g_read32(TABLE_8042F620 + 0x12E4) + offset;
                g_set_gpr(28, entry);
                if (g_read8(entry + 0x30) == 1) {
                    g_charge(2);
                    g_set_gpr(3, entry);
                    g_call(CALL_80071C7C);
                    g_charge(7);
                    flag = g_gpr(3);
                    g_set_gpr(26, flag);
                    uint8_t any = g_read8(TABLE_8042F620 + 0x12F8);
                    g_write8(TABLE_8042F620 + 0x12F8, (uint8_t)(any | flag));
                    bool done = false;
                    if ((flag & 0xFF) == 1) {
                        g_charge(2);
                        g_set_gpr(3, entry);
                        g_call_from(CALL_800713F8, 0x800712DC);
                        g_charge(2);
                        if ((g_gpr(3) & 0xFF) != 0) {
                            g_charge(6);
                            int32_t up = (int32_t)(g_read32(entry + 0x28) + 1);
                            int32_t value = 0x7FFFFFFF;
                            if (!(value < up)) {
                                g_charge(1);
                                value = up;
                            }
                            g_charge(2);
                            g_write32(entry + 0x28, (uint32_t)value);
                            done = true;
                        }
                    }
                    if (!done) {
                        g_charge(2);
                        if ((flag & 0xFF) == 0) {
                            g_charge(2);
                            g_set_gpr(3, entry);
                            g_call_from(CALL_80071450, 0x80071318);
                            g_charge(2);
                            if ((g_gpr(3) & 0xFF) != 0) {
                                g_charge(5);
                                int32_t down = (int32_t)(g_read32(entry + 0x28) - 1);
                                int32_t value = (int32_t)0x80000000u;
                                if (!(value > down)) {
                                    g_charge(1);
                                    value = down;
                                }
                                g_charge(2);
                                g_write32(entry + 0x28, (uint32_t)value);
                                done = true;
                            }
                        }
                    }
                    if (!done) {
                        g_charge(2);
                        if ((flag & 0xFF) == 0) {
                            g_charge(2);
                            g_set_gpr(3, entry);
                            g_call_from(CALL_800713F8, 0x80071350);
                            g_charge(2);
                            if ((g_gpr(3) & 0xFF) != 0) {
                                g_charge(3);
                                g_write32(entry + 0x28, 0xFFFFFFFF);
                                done = true;
                            }
                        }
                    }
                    if (!done) {
                        g_charge(3);
                        if ((flag & 0xFF) == 1) {
                            g_charge(2);
                            g_set_gpr(3, entry);
                            g_call_from(CALL_80071450, 0x80071378);
                            g_charge(2);
                            if ((g_gpr(3) & 0xFF) != 0) {
                                g_charge(2);
                                g_write32(entry + 0x28, 1);
                            }
                        }
                    }
                }
                g_charge(2);
                offset += 0x34;
                index += 1;
                g_set_gpr(30, offset);
                g_set_gpr(29, index);
            }
        }
        g_charge(2);
        g_set_gpr(3, a);
        g_call(CALL_80074670);
        g_charge(1);
        g_call(CALL_80010C98);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(1);
            g_call(CALL_800711D4);
        }
    }
    g_charge(16);
    load_regs_from(26, frame + 8);
    g_set_gpr(1, sp);
}

// 8007326C (p) -> 0 or 1: a test read from two 0x18-byte records at p + 0x18 (q0) and
// p + 0x30 (q): 805D8A04 is set to q0, then to q, and at the end moved on by 0x18 again.
// The row is 8042F620 + 0xFC x (q0's signed half +0xC); when its byte +0x1FC is 2, by
// q's signed half +0xC (the kind): kinds 0 to 3 test bit 0x4, 0x8, 0x1, 0x2 of the half
// at +2 of the record at the row's word +0x200's word +8; kinds 0xC to 0x18 test that the
// mask word at 801FBAF0 + 4 x (kind - 0xC) is all set in that record's word +4; and then
// the row's byte +0xC + kind must lie within q's bytes +0x15 and +0x16 (unsigned, both ends in). Any
// other kind, or the byte not 2, gives 0. A condition of a scripted check, by its shape (a
// guess). Calls nothing, so it builds no frame. No direct caller (called through a
// pointer).
// Time: 16, then 3 and the kind's tests: 2 (kind 2), 1 + 2 (0), 1 + 2 + 1 (1), 1 + 2 + 1
// + 1 (below 0), 1 + 2 + 2 (4 and up), 1 + 2 + 1 (3); a bit kind 5, [5, [3, [1]]], 4; a
// mask kind 2, [2, [11, [8, [3, [1]]], 4]]; 4 at the end.
void RecordTest_8007326C(void) {
    uint32_t p = G_ARG(0);
    g_charge(16);
    uint32_t q0 = p + 0x18;
    g_write32(CURSOR_805D8A04, q0);
    uint32_t q = q0 + 0x18;
    int32_t which = (int16_t)g_read16(q0 + 0xC);
    uint32_t row = (uint32_t)which * 0xFC;
    g_write32(CURSOR_805D8A04, q);
    uint32_t result = 0;
    if (g_read8(TABLE_8042F620 + row + 0x1FC) == 2) {
        uint32_t record = g_read32(TABLE_8042F620 + row + 0x200);
        g_charge(3);
        int32_t kind = (int16_t)g_read16(q + 0xC);
        uint32_t bit = 0;
        bool mask = false;
        if (kind == 2) {
            bit = 0x1;
        } else if (kind > 2) {
            g_charge(1 + 2);
            if (kind >= 4) {
                mask = true;
            } else {
                g_charge(1);
                bit = 0x2;
            }
        } else {
            g_charge(1 + 2);
            if (kind == 0) {
                bit = 0x4;
            } else if (kind >= 0) {
                g_charge(1);
                bit = 0x8;
            } else {
                g_charge(1 + 1);
                mask = true;
            }
        }
        if (!mask) {
            g_charge(5);
            uint32_t ok = 0;
            if (g_read16(g_read32(record + 8) + 2) & bit) {
                g_charge(5);
                uint32_t low = g_read8(q + 0x15);
                uint32_t value = g_read8(TABLE_8042F620 + row + (uint32_t)kind + 0xC);
                if (value >= low) {
                    g_charge(3);
                    if (value <= g_read8(q + 0x16)) {
                        g_charge(1);
                        ok = 1;
                    }
                }
            }
            g_charge(4);
            result = ok;
        } else {
            g_charge(2);
            if (kind >= 0xC) {
                g_charge(2);
                if (kind <= 0x18) {
                    g_charge(11);
                    uint32_t want = g_read32(MASKS_801FBAF0 + ((uint32_t)kind << 2));
                    uint32_t have = g_read32(g_read32(record + 8) + 4);
                    uint32_t ok = 0;
                    if (want == (want & have)) {
                        g_charge(8);
                        uint32_t low = g_read8(q + 0x15);
                        uint32_t value = g_read8(TABLE_8042F620 + row + (uint32_t)kind + 0xC);
                        if (value >= low) {
                            g_charge(3);
                            if (value <= g_read8(q + 0x16)) {
                                g_charge(1);
                                ok = 1;
                            }
                        }
                    }
                    g_charge(4);
                    result = ok;
                }
            }
        }
    }
    g_charge(4);
    g_write32(CURSOR_805D8A04, g_read32(CURSOR_805D8A04) + 0x18);
    G_RETURN(result);
}
