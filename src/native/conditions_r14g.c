// Round 14 batch g, second part: functions of 801038A4-8010B7C4 that call other game
// functions (the first part is in calls_r14g.c, whose header says how time, frames and
// calls are laid out; the same holds here). Most of them have one shape: (a, b, out),
// an id read at b - 0xC, a call of 80106A80 (or 80106B74) with it and of 8011C920, which
// fills a word at frame + 8, words read from the nodes after b with 80136234 (a, node,
// &word), which returns the next node, a result written to out (often with a type word
// 0x15 or 6 at out + 0xC), and the node reached returned. By that shape they are the
// handlers of a script interpreter's conditions and functions, the id the one handled,
// 80136234 the evaluation of an argument (a guess, not checked against the
// interpreter). None has a direct caller: each is reached through a pointer.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_80032FB0 = 0x80032FB0,
    CALL_80038DCC = 0x80038DCC,
    CALL_800392B4 = 0x800392B4,
    CALL_80039580 = 0x80039580,
    CALL_8003A994 = 0x8003A994,
    CALL_80041FF0 = 0x80041FF0,
    CALL_800473C0 = 0x800473C0,
    CALL_8005856C = 0x8005856C,
    CALL_80058C64 = 0x80058C64,
    CALL_80058C98 = 0x80058C98,
    CALL_8005E99C = 0x8005E99C,
    CALL_8005F6BC = 0x8005F6BC,
    CALL_8005F710 = 0x8005F710,
    CALL_8005F97C = 0x8005F97C,
    GET_WORD4_8006C4CC = 0x8006C4CC,    // (p) -> the word at p + 4
    GET_WORD0_8006C4D4 = 0x8006C4D4,    // (p) -> the word at p
    CALL_8006C4DC = 0x8006C4DC,
    CALL_8006BBD4 = 0x8006BBD4,
    CALL_8007579C = 0x8007579C,
    CALL_80097394 = 0x80097394,
    CALL_800F05F0 = 0x800F05F0,
    CALL_800F0A20 = 0x800F0A20,
    CALL_800FF5F8 = 0x800FF5F8,
    CALL_80103400 = 0x80103400,
    CALL_8010574C = 0x8010574C,
    CALL_80106A34 = 0x80106A34,
    CALL_80106A80 = 0x80106A80,
    CALL_8011C920 = 0x8011C920,
    CALL_80135358 = 0x80135358,
    CALL_80135F6C = 0x80135F6C,
    NEXT_ARG_80136234 = 0x80136234,     // (a, node, &word) -> the next node
    CALL_8013756C = 0x8013756C,

    ZERO_805DB538 = 0x805DB538,         // the single 0.0 (r2 - 0x64A8)
    MINUS_ONE_805DB53C = 0x805DB53C,    // the single -1.0 (r2 - 0x64A4)
};

// ---------------------------------------------------------------------------------
// Helpers (as in calls_r14g.c)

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

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// fctiwz as the reference does it (fctiwz_bits in floats_r10f.c).
static uint64_t fctiwz_bits(double value) {
    uint32_t result;
    double t = __builtin_trunc(value);
    if (value != value)
        result = 0x80000000u;
    else if (t >= 2147483648.0)
        result = 0x7FFFFFFFu;
    else if (t < -2147483648.0)
        result = 0x80000000u;
    else
        result = (uint32_t)(int32_t)t;
    return 0xFFF8000000000000ull | result |
           ((result == 0 && __builtin_signbit(value)) ? 0x100000000ull : 0);
}

static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

static void save_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_write32(slot + 4 * (uint32_t)(n - first), g_gpr(n));
}
static void load_regs_from(int first, uint32_t slot) {
    for (int n = first; n <= 31; n++)
        g_set_gpr(n, g_read32(slot + 4 * (uint32_t)(n - first)));
}

// slw: a shift of 32 or more (bit 5 of the amount set) gives 0.
static uint32_t shift_left(uint32_t value, uint32_t amount) {
    amount &= 0x3F;
    return amount >= 32 ? 0 : value << amount;
}

// The epilogue of the four functions that save r28-r31 with stw (frame 0x30).
static void leave_r28_r31(uint32_t sp) {
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    load_reg(28, sp - 0x10);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------

// The tail shared by ids 0 and 1 of 801038A4 when they do not read another argument:
// with the half n at node + 8: n not 0: node + 12 n; n = 0: e = 80135F6C (r3 as it is,
// node), and the half at node + 8 becomes (e - node) / 12 (signed). Returns the node to
// go on from. r30 = node during the call.
static uint32_t skip_entries(uint32_t node, uint32_t site) {
    g_charge(3);
    uint32_t n = g_read16(node + 8);
    if (n != 0) {
        g_charge(5);
        node += n * 12;
        g_set_gpr(4, node);
        return node;
    }
    g_charge(2);
    g_set_gpr(30, node);
    if (site == 0x8010392C)
        g_call_from(CALL_80135F6C, 0x8010392C);
    else
        g_call_from(CALL_80135F6C, 0x801039A0);
    g_charge(14);
    uint32_t e = g_gpr(3);
    g_set_gpr(4, e);
    int32_t d = (int32_t)(e - node);
    int32_t q = (int32_t)(((int64_t)0x2AAAAAAB * d) >> 32) >> 1;
    q += (int32_t)((uint32_t)q >> 31);
    g_set_gpr(5, 0x2AAB0000);
    g_set_gpr(3, (uint32_t)q >> 31);
    g_write16(node + 8, (uint16_t)q);
    return e;
}

// 801038A4 (a, b, out) -> node: id = the word at b - 0xC (signed); node = 80136234 (a,
// b, frame + 8), out = the word it left at frame + 8. id 2: out = (out == 0). id 3:
// v = out, node = 80136234 (a, node, frame + 8) again, out = (v != the word at out read
// again). id 0: when out is not 0, node = 80136234 (a, node, frame + 8) and out = its
// word; else the entries after node are skipped (skip_entries). id 1: the same with the
// test the other way round. Other ids: out = 0. By the look of it "not", "differs",
// "and" and "or" of a script's conditions, the last two skipping the second argument
// when the first decides (a guess). No direct caller. Frame 0x30: back chain, return
// address, r31 at sp - 4 (out), r30 at sp - 8 (id; v for id 3; the node for the skip's
// call), r29 at sp - 0xC (a); the word at frame + 8. Time: 11, the call, 5; id 2: 5;
// else 1, above 2: 2, (id 4 and above: 3) else 1, 4, the call, 7; below: 2, id 0: 3,
// then the other argument 3, the call, 3, or the skip 3, (5) or (2, the call, 14), then
// 2; id 1: 1, 3, alike; below 0: 1, 1, 3; then 8.
void LogicCondition_801038A4(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(11);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, sp - 4);
    g_set_gpr(31, out);
    g_set_gpr(5, frame + 8);
    save_reg(30, sp - 8);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, a);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(30, (uint32_t)id);
    g_call_from(NEXT_ARG_80136234, 0x801038CC);
    g_charge(5);
    uint32_t node = g_gpr(3);
    g_set_gpr(4, node);
    g_write32(out, g_read32(frame + 8));
    if (id == 2) {
        g_charge(5);
        g_write32(out, g_read32(out) == 0 ? 1 : 0);
    } else {
        g_charge(1);
        if (id > 2) {
            g_charge(2);
            if (id >= 4) {
                g_charge(3);
                g_write32(out, 0);
                g_set_gpr(3, node);
            } else {
                g_charge(1);
                g_charge(4);
                uint32_t v = g_read32(out);
                g_set_gpr(30, v);
                g_set_gpr(3, a);
                g_set_gpr(5, frame + 8);
                g_call_from(NEXT_ARG_80136234, 0x80103A0C);
                g_charge(7);
                uint32_t x = v ^ g_read32(out);
                g_set_gpr(4, x);
                g_write32(out, x != 0 ? 1 : 0);
            }
        } else {
            g_charge(2);
            if (id == 0 || id > 0) {
                int first = (id == 0);
                if (!first)
                    g_charge(1);
                g_charge(3);
                uint32_t v = g_read32(out);
                // id 0 reads the other argument when out is set, id 1 when it is not.
                if ((first && v != 0) || (!first && v == 0)) {
                    g_charge(3);
                    g_set_gpr(3, a);
                    g_set_gpr(5, frame + 8);
                    if (first)
                        g_call_from(NEXT_ARG_80136234, 0x80103960);
                    else
                        g_call_from(NEXT_ARG_80136234, 0x801039D4);
                    g_charge(3);
                    node = g_gpr(3);
                    g_set_gpr(4, node);
                    g_write32(out, g_read32(frame + 8));
                } else {
                    node = skip_entries(node, first ? 0x8010392C : 0x801039A0);
                }
                g_charge(2);
                g_set_gpr(3, node);
            } else {
                g_charge(1);
                g_charge(1);
                g_charge(3);
                g_write32(out, 0);
                g_set_gpr(3, node);
            }
        }
    }
    g_charge(8);
    load_reg(31, sp - 4);
    load_reg(30, sp - 8);
    load_reg(29, sp - 0xC);
    g_set_gpr(1, sp);
}

// 80104524 (a, b, out) -> node: id = the word at b - 0xC (signed); 8011C920 (80106A80
// (id), a, frame + 8); r = 800F0A20 (the word at frame + 8); r = 0: out = 0, returns b.
// Else with f = r's word +4: node = 80136234 (a, b, frame + 0xC), r4 = the low half of
// the word it left (80103400 sees it), and with t (x) = the low byte of 80103400 (r's
// word +x): id 0x22: out = f bit 0 ? t (+0x4C) : 0; 0x23: out = f bit 2 ? t (+0x74) : 0;
// 0x24: out = 1 when f is 0, else by the first of bits 0, 2, 4 of f that is set,
// (t (+0x4C), t (+0x74), t (+0xEC)) == 0, else 1; 0x25: out = f bit 4 ? t (+0xEC) : 0;
// other ids: out = 0. Returns node. No direct caller. Frame 0x40: back chain, return
// address, r26-r31 at sp - 0x18 (stmw): r26 = a, r27 = id, r28 = f, r29 = r, r30 = b,
// then node, r31 = out; the words at frame + 8 and frame + 0xC. Time: 20, the call, 3,
// the call, 2, the call, 2; r = 0: 4; else 5, the call, 5, then by id as the blocks
// read (tools/blocks.py 80104524); 16.
void FlagCondition_80104524(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(20);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_regs_from(26, sp - 0x18);
    g_set_gpr(30, b);
    g_set_gpr(26, a);
    g_set_gpr(31, out);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(27, (uint32_t)id);
    g_set_gpr(3, (uint32_t)id);
    g_call_from(CALL_80106A80, 0x80104548);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x80104554);
    g_charge(2);
    g_set_gpr(3, g_read32(frame + 8));
    g_call_from(CALL_800F0A20, 0x8010455C);
    g_charge(2);
    uint32_t r = g_gpr(3);
    g_set_gpr(29, r);
    if (r == 0) {
        g_charge(4);
        g_set_gpr(3, b);
        g_write32(out, 0);
        goto done;
    }
    g_charge(5);
    uint32_t f = g_read32(r + 4);
    g_set_gpr(28, f);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(5, frame + 0xC);
    g_call_from(NEXT_ARG_80136234, 0x80104588);
    g_charge(5);
    uint32_t node = g_gpr(3);
    g_set_gpr(30, node);
    g_set_gpr(4, g_read32(frame + 0xC) & 0xFFFF);
    if (id == 0x24) {
        g_charge(2);
        if (f == 0) {
            g_charge(2);
            g_write32(out, 1);
        } else {
            g_charge(3);
            if (f & 1) {
                g_charge(2);
                g_set_gpr(3, g_read32(r + 0x4C));
                g_call_from(CALL_80103400, 0x80104638);
                g_charge(5);
                g_write32(out, (g_gpr(3) & 0xFF) == 0 ? 1 : 0);
            } else {
                g_charge(3);
                if (f & 4) {
                    g_charge(2);
                    g_set_gpr(3, g_read32(r + 0x74));
                    g_call_from(CALL_80103400, 0x80104660);
                    g_charge(5);
                    g_write32(out, (g_gpr(3) & 0xFF) == 0 ? 1 : 0);
                } else {
                    g_charge(3);
                    if (f & 0x10) {
                        g_charge(2);
                        g_set_gpr(3, g_read32(r + 0xEC));
                        g_call_from(CALL_80103400, 0x80104688);
                        g_charge(5);
                        g_write32(out, (g_gpr(3) & 0xFF) == 0 ? 1 : 0);
                    } else {
                        g_charge(3);
                        g_write32(out, 1);
                    }
                }
            }
        }
        g_charge(2);
    } else {
        g_charge(1);
        if (id > 0x24) {
            g_charge(2);
            if (id >= 0x26) {
                g_charge(3);
                g_write32(out, 0);
            } else {
                g_charge(1);
                g_charge(3);
                if (f & 0x10) {
                    g_charge(2);
                    g_set_gpr(3, g_read32(r + 0xEC));
                    g_call_from(CALL_80103400, 0x801046CC);
                    g_charge(3);
                    g_write32(out, g_gpr(3) & 0xFF);
                } else {
                    g_charge(2);
                    g_write32(out, 0);
                }
                g_charge(2);
            }
        } else {
            g_charge(2);
            if (id == 0x22) {
                g_charge(3);
                if (f & 1) {
                    g_charge(2);
                    g_set_gpr(3, g_read32(r + 0x4C));
                    g_call_from(CALL_80103400, 0x801045D0);
                    g_charge(3);
                    g_write32(out, g_gpr(3) & 0xFF);
                } else {
                    g_charge(2);
                    g_write32(out, 0);
                }
                g_charge(2);
            } else {
                g_charge(1);
                if (id > 0x22) {
                    g_charge(3);
                    if (f & 4) {
                        g_charge(2);
                        g_set_gpr(3, g_read32(r + 0x74));
                        g_call_from(CALL_80103400, 0x80104600);
                        g_charge(3);
                        g_write32(out, g_gpr(3) & 0xFF);
                    } else {
                        g_charge(2);
                        g_write32(out, 0);
                    }
                    g_charge(2);
                } else {
                    g_charge(1);
                    g_charge(3);
                    g_write32(out, 0);
                }
            }
        }
    }
    g_set_gpr(3, node);
done:
    g_charge(16);
    load_regs_from(26, sp - 0x18);
    g_set_gpr(1, sp);
}

// 8010511C (a, b, out) -> node: id = the word at b - 0xC (signed); ids other than 0x2A
// to 0x2C return b at once. Else node = 80136234 (a, b, frame + 0x20), k = the low byte
// of the word it left; ids 0x2B and 0x2C take m1 = the low byte of the word at node and
// step node by 0xC; id 0x2C also m2 alike. k above 7: out = 0. Else out = 800473C0 (the
// word at 8006C4CC (a), k, frame + 0x30) (a vector at frame + 0x30); when out is not 0
// and id is 0x2B or 0x2C: 8006BBD4 (frame + 0x30, frame + 0x14), its three words copied
// to frame + 0x20 with 0x15 at frame + 0x2C, and out = 0 when 80135358 (m1, 0, 800FF5F8
// (the word +0xC of 8006C4CC (a)), frame + 0x20) returns a low byte of 0; then when out
// is still not 0 and id is 0x2C: (0, -1, 0) at frame + 8, 8007579C (frame + 8, frame +
// 0x30, frame + 8), the result copied to frame + 0x20 with 0x15, and out = 0 when
// 80135358 (m2, 0, 800FF5F8 (...), frame + 0x20) returns 0. Returns node. No direct
// caller. Frame 0xB0: back chain, return address, r25-r31 at sp - 0x1C (stmw): r25 = m1
// (0 before), r26 = k, r27 = a, r28 = b, then node, r29 = out, r30 = id, r31 = m2 (0
// before); temporaries at frame + 8 to frame + 0x3F. Float registers: f1 = 0.0, f0 =
// -1.0 (both halves) before 8007579C. Time: as the blocks read (tools/blocks.py
// 8010511C); 22 first, 16 last.
void VectorCondition_8010511C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(22);
    uint32_t sp = enter_frame(0xB0), frame = sp - 0xB0;
    save_regs_from(25, sp - 0x1C);
    g_set_gpr(28, b);
    g_set_gpr(27, a);
    g_set_gpr(29, out);
    g_set_gpr(25, 0);
    g_set_gpr(31, 0);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(30, (uint32_t)id);
    uint32_t node = b;
    if (id >= 0x2D) {
        g_charge(2);
        g_set_gpr(3, b);
        goto done;
    }
    g_charge(2);
    if (id < 0x2A) {
        g_charge(2);
        g_set_gpr(3, b);
        goto done;
    }
    g_charge(2);
    g_set_gpr(5, frame + 0x20);
    g_call_from(NEXT_ARG_80136234, 0x80105160);
    g_charge(5);
    node = g_gpr(3);
    g_set_gpr(28, node);
    uint32_t k = g_read32(frame + 0x20) & 0xFF;
    g_set_gpr(26, k);
    uint32_t m1 = 0, m2 = 0;
    bool take = (id == 0x2B);
    if (!take) {
        g_charge(2);
        take = (id == 0x2C);
    }
    if (take) {
        g_charge(3);
        m1 = g_read32(node) & 0xFF;
        node += 0xC;
        g_set_gpr(25, m1);
        g_set_gpr(28, node);
    }
    g_charge(2);
    if (id == 0x2C) {
        g_charge(3);
        m2 = g_read32(node) & 0xFF;
        node += 0xC;
        g_set_gpr(31, m2);
        g_set_gpr(28, node);
    }
    g_charge(2);
    if (k > 7) {
        g_charge(2);
        g_write32(out, 0);
    } else {
        g_charge(2);
        g_set_gpr(3, a);
        g_call_from(GET_WORD4_8006C4CC, 0x801051AC);
        g_charge(4);
        g_set_gpr(3, g_read32(g_gpr(3)));
        g_set_gpr(4, k);
        g_set_gpr(5, frame + 0x30);
        g_call_from(CALL_800473C0, 0x801051BC);
        g_charge(4);
        g_write32(out, g_gpr(3));
        if ((int32_t)g_read32(out) != 0) {
            g_charge(2);
            bool both = (id == 0x2B);
            if (!both) {
                g_charge(2);
                both = (id == 0x2C);
            }
            if (both) {
                g_charge(3);
                g_set_gpr(3, frame + 0x30);
                g_set_gpr(4, frame + 0x14);
                g_call_from(CALL_8006BBD4, 0x801051E8);
                g_charge(10);
                uint32_t w0 = g_read32(frame + 0x14), w1 = g_read32(frame + 0x18);
                g_set_gpr(3, a);
                uint32_t w2 = g_read32(frame + 0x1C);
                g_set_gpr(6, w0);
                g_set_gpr(5, w1);
                g_set_gpr(4, w2);
                g_write32(frame + 0x20, w0);
                g_write32(frame + 0x24, w1);
                g_write32(frame + 0x28, w2);
                g_write32(frame + 0x2C, 0x15);
                g_call_from(GET_WORD4_8006C4CC, 0x80105210);
                g_charge(2);
                g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
                g_call_from(CALL_800FF5F8, 0x80105218);
                g_charge(5);
                g_set_gpr(5, g_gpr(3));
                g_set_gpr(3, m1);
                g_set_gpr(6, frame + 0x20);
                g_set_gpr(4, 0);
                g_call_from(CALL_80135358, 0x8010522C);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) == 0) {
                    g_charge(2);
                    g_write32(out, 0);
                }
            }
        }
        g_charge(3);
        if ((int32_t)g_read32(out) != 0) {
            g_charge(2);
            if (id == 0x2C) {
                g_charge(9);
                double z = load_single(ZERO_805DB538);
                double m = load_single(MINUS_ONE_805DB53C);
                g_set_fpr_single(1, z);
                g_set_fpr_single(0, m);
                g_set_gpr(3, frame + 8);
                g_set_gpr(5, frame + 8);
                g_write32(frame + 8, g_read32(ZERO_805DB538));
                g_set_gpr(4, frame + 0x30);
                g_write32(frame + 0xC, g_read32(MINUS_ONE_805DB53C));
                g_write32(frame + 0x10, g_read32(ZERO_805DB538));
                g_call_from(CALL_8007579C, 0x80105274);
                g_charge(10);
                uint32_t w0 = g_read32(frame + 8), w1 = g_read32(frame + 0xC);
                g_set_gpr(3, a);
                uint32_t w2 = g_read32(frame + 0x10);
                g_set_gpr(6, w0);
                g_set_gpr(5, w1);
                g_set_gpr(4, w2);
                g_write32(frame + 0x20, w0);
                g_write32(frame + 0x24, w1);
                g_write32(frame + 0x28, w2);
                g_write32(frame + 0x2C, 0x15);
                g_call_from(GET_WORD4_8006C4CC, 0x8010529C);
                g_charge(2);
                g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
                g_call_from(CALL_800FF5F8, 0x801052A4);
                g_charge(5);
                g_set_gpr(5, g_gpr(3));
                g_set_gpr(3, m2);
                g_set_gpr(6, frame + 0x20);
                g_set_gpr(4, 0);
                g_call_from(CALL_80135358, 0x801052B8);
                g_charge(2);
                if ((g_gpr(3) & 0xFF) == 0) {
                    g_charge(3);
                    g_write32(out, 0);
                }
            }
        }
    }
    g_charge(1);
    g_set_gpr(3, node);
done:
    g_charge(16);
    load_regs_from(25, sp - 0x1C);
    g_set_gpr(1, sp);
}

// 80105760 (a, b, out) -> node: id = the word at b - 0xC (signed); 8011C920 (80106A80
// (id), a, frame + 8); when the low byte of 8005E99C () is not 0: out = 0, returns b.
// r = 800F0A20 (the word at frame + 8); r = 0: out = 0, returns b. Else node =
// 80136234 (a, b, frame + 0xC), r4 = the low half of its word, f = r's word +4, out = 0;
// then with t (x) = the low byte of 80103400 (r's word +x): id 0x49: f not 0: out =
// t (+0x28); 0x4A: f bit 2: t (+0x78); 0x4B: f bit 0: t (+0x50); 0x4C: f bit 4:
// t (+0xF0). Returns node. No direct caller. Frame 0x40: back chain, return address,
// r27-r31 at sp - 0x14 (stmw): r27 = a, r28 = id, r29 = r, r30 = b, then node, r31 =
// out; the words at frame + 8 and frame + 0xC. Time: 20, the call, 3, the call, 1, the
// call, 2, (4), 2, the call, 2, (4), 4, the call, 8, then by id as the blocks read
// (tools/blocks.py 80105760), 1; 16.
void FlagCondition_80105760(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(20);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_regs_from(27, sp - 0x14);
    g_set_gpr(30, b);
    g_set_gpr(27, a);
    g_set_gpr(31, out);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(28, (uint32_t)id);
    g_set_gpr(3, (uint32_t)id);
    g_call_from(CALL_80106A80, 0x80105784);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x80105790);
    g_charge(1);
    g_call_from(CALL_8005E99C, 0x80105794);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(4);
        g_set_gpr(3, b);
        g_write32(out, 0);
        goto done;
    }
    g_charge(2);
    g_set_gpr(3, g_read32(frame + 8));
    g_call_from(CALL_800F0A20, 0x801057B4);
    g_charge(2);
    uint32_t r = g_gpr(3);
    g_set_gpr(29, r);
    if (r == 0) {
        g_charge(4);
        g_set_gpr(3, b);
        g_write32(out, 0);
        goto done;
    }
    g_charge(4);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(5, frame + 0xC);
    g_call_from(NEXT_ARG_80136234, 0x801057DC);
    g_charge(8);
    uint32_t node = g_gpr(3);
    uint32_t w = g_read32(frame + 0xC);
    uint32_t f = g_read32(r + 4);
    g_set_gpr(5, f);
    g_set_gpr(30, node);
    g_set_gpr(4, w & 0xFFFF);
    g_write32(out, 0);
    if (id == 0x4B) {
        g_charge(2);
        if (f & 1) {
            g_charge(2);
            g_set_gpr(3, g_read32(r + 0x50));
            g_call_from(CALL_80103400, 0x80105864);
            g_charge(3);
            g_write32(out, g_gpr(3) & 0xFF);
        }
    } else {
        g_charge(1);
        if (id > 0x4B) {
            g_charge(2);
            if (id < 0x4D) {
                g_charge(1);
                g_charge(2);
                if (f & 0x10) {
                    g_charge(2);
                    g_set_gpr(3, g_read32(r + 0xF0));
                    g_call_from(CALL_80103400, 0x80105880);
                    g_charge(2);
                    g_write32(out, g_gpr(3) & 0xFF);
                }
            }
        } else {
            g_charge(2);
            if (id == 0x49) {
                g_charge(2);
                if (f != 0) {
                    g_charge(2);
                    g_set_gpr(3, g_read32(r + 0x28));
                    g_call_from(CALL_80103400, 0x8010582C);
                    g_charge(3);
                    g_write32(out, g_gpr(3) & 0xFF);
                }
            } else {
                g_charge(1);
                if (id > 0x49) {
                    g_charge(2);
                    if (f & 4) {
                        g_charge(2);
                        g_set_gpr(3, g_read32(r + 0x78));
                        g_call_from(CALL_80103400, 0x80105848);
                        g_charge(3);
                        g_write32(out, g_gpr(3) & 0xFF);
                    }
                } else {
                    g_charge(1);
                }
            }
        }
    }
    g_charge(1);
    g_set_gpr(3, node);
done:
    g_charge(16);
    load_regs_from(27, sp - 0x14);
    g_set_gpr(1, sp);
}

// 801058A4 (a, b, out) -> node: id = the word at b - 0xC (signed); 8011C920 (80106A80
// (id), a, frame + 8); node = 80136234 (a, b, frame + 0xC), w = the word it left.
// id 0x57: n = (w - 1) as a signed half; n below 32: out = bit n of 80097394 (the word
// +4 of 8006C4CC (the word at frame + 8)) is set; else bit n - 32 of 8010574C (the
// same). id 0x5A: out = 1 when 80106A34 (the word at 8006C4CC (the word at frame + 8))
// is not 0 and w & the low byte of 80041FF0 () is not 0, else 0. Other ids: out = 0.
// Returns node. No direct caller. Frame 0x30: back chain, return address, r31 at sp - 4
// (out), r30 at sp - 8 (b, then node), r29 at sp - 0xC (id; n for 0x57; 0, then the
// result, for 0x5A), r28 at sp - 0x10 (a; w for 0x5A); the words at frame + 8 and
// frame + 0xC. Time: 13, the call, 3, the call, 4, the call, 3; 0x5A: 3, the call, 2,
// the call, 3, (1, the call, 3, (1)), 5; else 1, above: 2; else 2, 0x57: 5, 2, the call,
// 2, the call, 8 or 9; else 1, 2; then 10.
void BitCondition_801058A4(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(13);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, sp - 4);
    g_set_gpr(31, out);
    save_reg(30, sp - 8);
    g_set_gpr(30, b);
    save_reg(29, sp - 0xC);
    save_reg(28, sp - 0x10);
    g_set_gpr(28, a);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(29, (uint32_t)id);
    g_set_gpr(3, (uint32_t)id);
    g_call_from(CALL_80106A80, 0x801058D4);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x801058E0);
    g_charge(4);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(5, frame + 0xC);
    g_call_from(NEXT_ARG_80136234, 0x801058F0);
    g_charge(3);
    uint32_t node = g_gpr(3);
    g_set_gpr(30, node);
    if (id == 0x5A) {
        g_charge(3);
        uint32_t w = g_read32(frame + 0xC);
        g_set_gpr(28, w);
        g_set_gpr(3, g_read32(frame + 8));
        g_call_from(GET_WORD4_8006C4CC, 0x80105990);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3)));
        g_call_from(CALL_80106A34, 0x80105998);
        g_charge(3);
        uint32_t result = 0;
        g_set_gpr(29, 0);
        if (g_gpr(3) != 0) {
            g_charge(1);
            g_call_from(CALL_80041FF0, 0x801059A8);
            g_charge(3);
            if ((w & (g_gpr(3) & 0xFF)) != 0) {
                g_charge(1);
                result = 1;
                g_set_gpr(29, 1);
            }
        }
        g_charge(5);
        g_write32(out, result);
    } else {
        g_charge(1);
        bool zero = true;
        if (id < 0x5A) {
            g_charge(2);
            if (id == 0x57) {
                zero = false;
                g_charge(5);
                int32_t n = (int16_t)(g_read32(frame + 0xC) - 1);
                g_set_gpr(29, (uint32_t)n);
                if (n < 0x20) {
                    g_charge(2);
                    g_set_gpr(3, g_read32(frame + 8));
                    g_call_from(GET_WORD4_8006C4CC, 0x80105928);
                    g_charge(2);
                    g_set_gpr(3, g_read32(g_gpr(3) + 4));
                    g_call_from(CALL_80097394, 0x80105930);
                    g_charge(8);
                    uint32_t x = shift_left(1, (uint32_t)n) & g_gpr(3);
                    g_set_gpr(3, x);
                    g_write32(out, x != 0 ? 1 : 0);
                } else {
                    g_charge(2);
                    g_set_gpr(3, g_read32(frame + 8));
                    g_call_from(GET_WORD4_8006C4CC, 0x80105958);
                    g_charge(2);
                    g_set_gpr(3, g_read32(g_gpr(3) + 4));
                    g_call_from(CALL_8010574C, 0x80105960);
                    g_charge(9);
                    uint32_t x = shift_left(1, (uint32_t)(n - 0x20)) & g_gpr(3);
                    g_set_gpr(4, 1);
                    g_set_gpr(3, x);
                    g_write32(out, x != 0 ? 1 : 0);
                }
            } else {
                g_charge(1);
            }
        }
        if (zero) {
            g_charge(2);
            g_write32(out, 0);
        }
    }
    g_charge(10);
    g_set_gpr(3, node);
    leave_r28_r31(sp);
}

// 80105F14 (a, b, out) -> node: id = the word at b - 0xC (signed); 8011C920 (80106A80
// (id), a, frame + 8); with w = the word it left: id 0x59: out = 80058C64 (w); 0x76:
// out = 80058C98 (w); 0x52: node = 80136234 (a, b, frame + 0xC), out = 8005856C (w, the
// word left at frame + 0xC); other ids: 8013756C (0x2B, 0). Returns b, or node for 0x52.
// No direct caller. Frame 0x30: back chain, return address, r31 at sp - 4 (id), r30 at
// sp - 8 (out), r29 at sp - 0xC (b, then node), r28 at sp - 0x10 (a); the words at
// frame + 8 and frame + 0xC. Time: 13, the call, 3, the call, 2; 0x59: 2, the call, 3;
// else 1, above: 2, 0x76: 2, the call, 3, else 1, 3, the call, 1; below: 2, 0x52: 4,
// the call, 5, the call, 3, else 1, 3, the call, 1; then 9.
void Function52_80105F14(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(13);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    g_set_gpr(30, out);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, b);
    save_reg(28, sp - 0x10);
    g_set_gpr(28, a);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(31, (uint32_t)id);
    g_set_gpr(3, (uint32_t)id);
    g_call_from(CALL_80106A80, 0x80105F44);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x80105F50);
    g_charge(2);
    uint32_t result = b;
    bool other = false;
    if (id == 0x59) {
        g_charge(2);
        g_set_gpr(3, g_read32(frame + 8));
        g_call_from(CALL_80058C64, 0x80105F90);
        g_charge(3);
        g_write32(out, g_gpr(3));
    } else {
        g_charge(1);
        if (id > 0x59) {
            g_charge(2);
            if (id == 0x76) {
                g_charge(2);
                g_set_gpr(3, g_read32(frame + 8));
                g_call_from(CALL_80058C98, 0x80105F7C);
                g_charge(3);
                g_write32(out, g_gpr(3));
            } else {
                g_charge(1);
                other = true;
            }
        } else {
            g_charge(2);
            if (id == 0x52) {
                g_charge(4);
                g_set_gpr(3, a);
                g_set_gpr(4, b);
                g_set_gpr(5, frame + 0xC);
                g_call_from(NEXT_ARG_80136234, 0x80105FAC);
                g_charge(5);
                result = g_gpr(3);
                g_set_gpr(3, g_read32(frame + 8));
                g_set_gpr(4, g_read32(frame + 0xC));
                g_set_gpr(29, result);
                g_call_from(CALL_8005856C, 0x80105FC0);
                g_charge(3);
                g_write32(out, g_gpr(3));
            } else {
                g_charge(1);
                other = true;
            }
        }
    }
    if (other) {
        g_charge(3);
        g_set_gpr(3, 0x2B);
        g_set_gpr(4, 0);
        g_call_from(CALL_8013756C, 0x80105FD8);
        g_charge(1);
    }
    g_charge(9);
    g_set_gpr(3, result);
    leave_r28_r31(sp);
}

// 8010618C (a, b, out) -> node: id = the word at b - 0xC (signed); 8011C920 (80106A80
// (id), a, frame + 8); out = 0; then x and y (0 before) from the arguments: ids 0x78,
// 0x79: x = the first argument's word, y = the second's (80136234 twice); 0x7A: x = the
// first, y = 1 << the low byte of the second (when that byte is 32 or more the function
// returns there, out left 0); 0x7B, 0x7C: x = 80032FB0 (the word at 8006C4CC (the word
// at frame + 8) when 8006C4D4 (that word) is 2, else 0), y = the next argument's word;
// 0x7D: the same x, y = 1 << the low byte of the next argument (the same early return).
// Then ids 0x79 and 0x7C: out = (x & y) != 0; the others: out = (x & y) == y. Returns
// the node reached. No direct caller. Frame 0x40: back chain, return address, r26-r31 at
// sp - 0x18 (stmw): r26 = a, r27 = y, r28 = x, r29 = b, then the node, r30 = out,
// r31 = id; the words at frame + 8 and frame + 0xC. Time: as the blocks read
// (tools/blocks.py 8010618C); 22 first, 16 last.
void MaskCondition_8010618C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(22);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_regs_from(26, sp - 0x18);
    g_set_gpr(29, b);
    g_set_gpr(26, a);
    g_set_gpr(30, out);
    g_set_gpr(28, 0);
    g_set_gpr(27, 0);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(31, (uint32_t)id);
    g_set_gpr(3, (uint32_t)id);
    g_call_from(CALL_80106A80, 0x801061B8);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x801061C4);
    g_charge(4);
    g_write32(out, 0);
    uint32_t node = b, x = 0, y = 0;
    if (id == 0x7A) {
        g_charge(4);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_set_gpr(5, frame + 0xC);
        g_call_from(NEXT_ARG_80136234, 0x80106238);
        g_charge(5);
        x = g_read32(frame + 0xC);
        g_set_gpr(28, x);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, a);
        g_set_gpr(5, frame + 0xC);
        g_call_from(NEXT_ARG_80136234, 0x8010624C);
        g_charge(5);
        node = g_gpr(3);
        g_set_gpr(29, node);
        uint32_t s = g_read32(frame + 0xC) & 0xFF;
        g_set_gpr(4, s);
        if (s >= 0x20) {
            g_charge(1);
            goto done;
        }
        g_charge(3);
        y = 1u << s;
        g_set_gpr(27, y);
    } else {
        g_charge(1);
        if (id > 0x7A) {
            g_charge(2);
            if (id == 0x7D || id < 0x7D) {
                bool shifted = (id == 0x7D);
                if (!shifted) {
                    g_charge(1);
                    g_charge(1);
                }
                g_charge(2);
                g_set_gpr(3, g_read32(frame + 8));
                if (shifted)
                    g_call_from(GET_WORD0_8006C4D4, 0x801062C0);
                else
                    g_call_from(GET_WORD0_8006C4D4, 0x80106278);
                g_charge(2);
                if (g_gpr(3) == 2) {
                    g_charge(2);
                    g_set_gpr(3, g_read32(frame + 8));
                    if (shifted)
                        g_call_from(GET_WORD4_8006C4CC, 0x801062D8);
                    else
                        g_call_from(GET_WORD4_8006C4CC, 0x80106290);
                } else {
                    g_charge(2);
                    g_set_gpr(3, 0);
                }
                g_charge(1);
                if (shifted)
                    g_call_from(CALL_80032FB0, 0x801062DC);
                else
                    g_call_from(CALL_80032FB0, 0x80106294);
                g_charge(6);
                x = g_gpr(3);
                g_set_gpr(28, x);
                g_set_gpr(3, a);
                g_set_gpr(4, b);
                g_set_gpr(5, frame + 0xC);
                if (shifted)
                    g_call_from(NEXT_ARG_80136234, 0x801062F4);
                else
                    g_call_from(NEXT_ARG_80136234, 0x801062AC);
                node = g_gpr(3);
                g_set_gpr(29, node);
                if (shifted) {
                    g_charge(5);
                    uint32_t s = g_read32(frame + 0xC) & 0xFF;
                    g_set_gpr(4, s);
                    if (s >= 0x20) {
                        g_charge(1);
                        goto done;
                    }
                    g_charge(2);
                    y = 1u << s;
                } else {
                    g_charge(3);
                    y = g_read32(frame + 0xC);
                }
                g_set_gpr(27, y);
            } else {
                g_charge(1);
            }
        } else {
            g_charge(2);
            if (id >= 0x78) {
                g_charge(4);
                g_set_gpr(3, a);
                g_set_gpr(4, b);
                g_set_gpr(5, frame + 0xC);
                g_call_from(NEXT_ARG_80136234, 0x80106204);
                g_charge(6);
                node = g_gpr(3);
                g_set_gpr(29, node);
                x = g_read32(frame + 0xC);
                g_set_gpr(28, x);
                g_set_gpr(3, a);
                g_set_gpr(5, frame + 0xC);
                g_set_gpr(4, node);
                g_call_from(NEXT_ARG_80136234, 0x8010621C);
                g_charge(3);
                y = g_read32(frame + 0xC);
                g_set_gpr(27, y);
                node = g_gpr(3);
                g_set_gpr(29, node);
            } else {
                g_charge(1);
            }
        }
    }
    g_charge(2);
    bool any = (id == 0x79);
    if (!any) {
        g_charge(2);
        any = (id == 0x7C);
    }
    if (any) {
        g_charge(6);
        uint32_t v = x & y;
        g_set_gpr(3, v);
        g_write32(out, v != 0 ? 1 : 0);
    } else {
        g_charge(5);
        g_write32(out, (y & x) == y ? 1 : 0);
    }
    g_charge(1);
    g_set_gpr(3, node);
done:
    g_charge(16);
    load_regs_from(26, sp - 0x18);
    g_set_gpr(1, sp);
}

// 801064C0 (a, b, out) -> node: id = the word at b - 0xC (signed); 8011C920 (80106A80
// (id), a, frame + 8); node = 80136234 (a, b, frame + 0xC), w = the word it left; with
// p = 8006C4CC (the word at frame + 8): id 0x84: out = (8006C4DC (the word at p) == w);
// 0x85: out = 1 when the word at p + 0xC is not 0 and the word at 800FF5F8 (it) equals
// w (unsigned), else 0; other ids: 8013756C (0x2B, 0). Returns node. No direct caller.
// Frame 0x30: back chain, return address, r31 at sp - 4 (id; the result for 0x85), r30
// at sp - 8 (out), r29 at sp - 0xC (b, then node), r28 at sp - 0x10 (a); the words at
// frame + 8 and frame + 0xC. Time: 13, the call, 3, the call, 4, the call, 3; 0x85: 2,
// the call, 4, (1, the call, 4, (1)), 3; else 1, above: 3, the call, 1; else 2, 0x84: 2,
// the call, 2, the call, 7; below: 1, 3, the call, 1; then 9.
void ObjectCondition_801064C0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(13);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    g_set_gpr(30, out);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, b);
    save_reg(28, sp - 0x10);
    g_set_gpr(28, a);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(31, (uint32_t)id);
    g_set_gpr(3, (uint32_t)id);
    g_call_from(CALL_80106A80, 0x801064F0);
    g_charge(3);
    g_set_gpr(4, a);
    g_set_gpr(5, frame + 8);
    g_call_from(CALL_8011C920, 0x801064FC);
    g_charge(4);
    g_set_gpr(3, a);
    g_set_gpr(4, b);
    g_set_gpr(5, frame + 0xC);
    g_call_from(NEXT_ARG_80136234, 0x8010650C);
    g_charge(3);
    uint32_t node = g_gpr(3);
    g_set_gpr(29, node);
    bool other = false;
    if (id == 0x85) {
        g_charge(2);
        g_set_gpr(3, g_read32(frame + 8));
        g_call_from(GET_WORD4_8006C4CC, 0x8010655C);
        g_charge(4);
        uint32_t q = g_read32(g_gpr(3) + 0xC);
        g_set_gpr(3, q);
        uint32_t result = 0;
        g_set_gpr(31, 0);
        if (q != 0) {
            g_charge(1);
            g_call_from(CALL_800FF5F8, 0x80106570);
            g_charge(4);
            uint32_t v = g_read32(g_gpr(3));
            g_set_gpr(3, v);
            if (v == g_read32(frame + 0xC)) {
                g_charge(1);
                result = 1;
                g_set_gpr(31, 1);
            }
        }
        g_charge(3);
        g_write32(out, result);
    } else {
        g_charge(1);
        if (id > 0x85) {
            other = true;
        } else {
            g_charge(2);
            if (id >= 0x84) {
                g_charge(2);
                g_set_gpr(3, g_read32(frame + 8));
                g_call_from(GET_WORD4_8006C4CC, 0x80106530);
                g_charge(2);
                g_set_gpr(3, g_read32(g_gpr(3)));
                g_call_from(CALL_8006C4DC, 0x80106538);
                g_charge(7);
                uint32_t d = g_read32(frame + 0xC) - g_gpr(3);
                g_write32(out, d == 0 ? 1 : 0);
            } else {
                g_charge(1);
                other = true;
            }
        }
    }
    if (other) {
        g_charge(3);
        g_set_gpr(3, 0x2B);
        g_set_gpr(4, 0);
        g_call_from(CALL_8013756C, 0x8010659C);
        g_charge(1);
    }
    g_charge(9);
    g_set_gpr(3, node);
    leave_r28_r31(sp);
}

// 8010760C (a, b, out) -> node: id = the word at b - 0xC (signed); node = 80136234 (a,
// b, frame + 8), w = the word it left; v = 8005F6BC (w) for id 0x1B1, 8005F710 (w) for
// 0x1B2, 8005F97C (w) for 0x1B3, 0 for other ids; out = v, out's word +0xC = 6. Returns
// node. No direct caller. Frame 0x30: back chain, return address, r31 at sp - 4 (id),
// r30 at sp - 8 (v, 0 before), r29 at sp - 0xC (out), r28 at sp - 0x10 (node, after the
// call); the word at frame + 8. Time: 12, the call, 4; 0x1B2: 2, the call, 2; else 1,
// above: 2, (0x1B4 and above: nothing) else 1, 2, the call, 1; below: 2, 0x1B1: 2, the
// call, 2; else 1; then 13.
void Function1B1_8010760C(void) {
    uint32_t out = G_ARG(2), b = G_ARG(1);
    g_charge(12);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, sp - 4);
    save_reg(30, sp - 8);
    g_set_gpr(30, 0);
    save_reg(29, sp - 0xC);
    g_set_gpr(29, out);
    g_set_gpr(5, frame + 8);
    save_reg(28, sp - 0x10);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(31, (uint32_t)id);
    g_call_from(NEXT_ARG_80136234, 0x80107638);
    g_charge(4);
    uint32_t node = g_gpr(3);
    uint32_t w = g_read32(frame + 8);
    g_set_gpr(28, node);
    uint32_t v = 0;
    if (id == 0x1B2) {
        g_charge(2);
        g_set_gpr(3, w);
        g_call_from(CALL_8005F710, 0x8010767C);
        g_charge(2);
        v = g_gpr(3);
    } else {
        g_charge(1);
        if (id > 0x1B2) {
            g_charge(2);
            if (id < 0x1B4) {
                g_charge(1);
                g_charge(2);
                g_set_gpr(3, w);
                g_call_from(CALL_8005F97C, 0x8010768C);
                g_charge(1);
                v = g_gpr(3);
            }
        } else {
            g_charge(2);
            if (id >= 0x1B1) {
                g_charge(2);
                g_set_gpr(3, w);
                g_call_from(CALL_8005F6BC, 0x8010766C);
                g_charge(2);
                v = g_gpr(3);
            } else {
                g_charge(1);
            }
        }
    }
    g_set_gpr(30, v);
    g_charge(13);
    g_write32(out, v);
    g_set_gpr(3, node);
    g_write32(out + 0xC, 6);
    leave_r28_r31(sp);
}

// 8010B7C4 (a, b, out) -> node: id = the word at b - 0xC (signed); unless id is 0x7D:
// node = 80136234 (a, b, frame + 8), o = 800F05F0 (frame + 8) (0 for 0x7D). id 0x7B:
// 80039580 (o, out), then 80038DCC (o). 0x7C: node = 80136234 (a, node, frame + 8)
// again; 800392B4 (o, n, out), n being the single at frame + 8 truncated (through
// frame + 0x18) when the word at frame + 0x14 is 8, else the word at frame + 8. 0x7D:
// out = the low byte of 8003A994 () (r3-r5 as they came: a, b, out), out's word +0xC =
// 6. Other ids: nothing more. Returns node (b when no argument was read). By the shape,
// 0x7C sets something on o from a number that may come as a float or an integer (type 8
// taken for a float, a guess). No direct caller. Frame 0x40: back chain, return address,
// r27-r31 at sp - 0x14 (stmw): r27 = a, r28 = b, then node, r29 = out, r30 = o (0
// before), r31 = id; the argument at frame + 8 (16 bytes), the conversion at frame +
// 0x18. Float registers: id 0x7C with type 8: f0 = the truncation (first half) over the
// loaded single (second). Time: 21, (2, the call, 4, the call, 1), 2; 0x7D: 1, the call,
// 4; else 1, above: nothing; else 2, 0x7B: 3, the call, 2, the call, 1; else 1, 0x7C: 4,
// the call, 5, 5 or 1, 2, the call, 1; below: 1; then 17.
void ObjectFunction_8010B7C4(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), out = G_ARG(2);
    g_charge(21);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_regs_from(27, sp - 0x14);
    g_set_gpr(28, b);
    g_set_gpr(27, a);
    g_set_gpr(29, out);
    g_set_gpr(30, 0);
    int32_t id = (int32_t)g_read32(b - 0xC);
    g_set_gpr(31, (uint32_t)id);
    uint32_t node = b, o = 0;
    if (id != 0x7D) {
        g_charge(2);
        g_set_gpr(5, frame + 8);
        g_call_from(NEXT_ARG_80136234, 0x8010B7F4);
        g_charge(4);
        node = g_gpr(3);
        g_set_gpr(3, frame + 8);
        g_set_gpr(28, node);
        g_call_from(CALL_800F05F0, 0x8010B804);
        g_charge(1);
        o = g_gpr(3);
        g_set_gpr(30, o);
    }
    g_charge(2);
    if (id == 0x7D) {
        g_charge(1);
        g_call_from(CALL_8003A994, 0x8010B88C);
        g_charge(4);
        g_write32(out, g_gpr(3) & 0xFF);
        g_write32(out + 0xC, 6);
    } else {
        g_charge(1);
        if (id < 0x7D) {
            g_charge(2);
            if (id == 0x7B) {
                g_charge(3);
                g_set_gpr(3, o);
                g_set_gpr(4, out);
                g_call_from(CALL_80039580, 0x8010B834);
                g_charge(2);
                g_set_gpr(3, o);
                g_call_from(CALL_80038DCC, 0x8010B83C);
                g_charge(1);
            } else {
                g_charge(1);
                if (id > 0x7B) {
                    g_charge(4);
                    g_set_gpr(3, a);
                    g_set_gpr(4, node);
                    g_set_gpr(5, frame + 8);
                    g_call_from(NEXT_ARG_80136234, 0x8010B850);
                    g_charge(5);
                    node = g_gpr(3);
                    g_set_gpr(28, node);
                    g_set_gpr(3, o);
                    uint32_t n;
                    if ((int32_t)g_read32(frame + 0x14) == 8) {
                        g_charge(5);
                        double s = load_single(frame + 8);
                        uint64_t bits = fctiwz_bits(s);
                        g_write32(frame + 0x18, (uint32_t)(bits >> 32));
                        g_write32(frame + 0x1C, (uint32_t)bits);
                        g_set_fpr_single(0, s);
                        g_set_fpr(0, double_from_bits(bits));
                        n = g_read32(frame + 0x1C);
                    } else {
                        g_charge(1);
                        n = g_read32(frame + 8);
                    }
                    g_charge(2);
                    g_set_gpr(4, n);
                    g_set_gpr(5, out);
                    g_call_from(CALL_800392B4, 0x8010B884);
                    g_charge(1);
                } else {
                    g_charge(1);
                }
            }
        }
    }
    g_charge(17);
    g_set_gpr(3, node);
    load_regs_from(27, sp - 0x14);
    g_set_gpr(1, sp);
}
