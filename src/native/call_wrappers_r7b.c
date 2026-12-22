// Functions of round 7 batch b that call other game functions (all of them native:
// GetWord4_8006C4CC, ReadWord0_800FF5F8, Vec3TimesMatrix4x4Point_800777B0), and a
// table-driven random number in a range.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each function builds the original's
// stack frame around its calls (since round 12; docs/NATIVE.md, "The stack frame"):
// the back chain, the return address at sp + 4, the saved registers in their slots and
// holding during the calls what the original has in them, r1 at the frame.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD4_8006C4CC = 0x8006C4CC,                  // (p) -> the word at p + 4
    READ_WORD0_800FF5F8 = 0x800FF5F8,                 // (p) -> the word at p
    VEC3_TIMES_MATRIX4X4_POINT_800777B0 = 0x800777B0, // (out, m, v)
    RANDOM_STATE_80436924 = 0x80436924,               // see Random_InRange_8008E9EC
    TICK_805D8A60 = 0x805D8A60,                       // .sbss (r13 - 0x6520): a word
};

// The original's stack frame (docs/NATIVE.md, "The stack frame"), as open_frame and
// close_frame in calls_r11k.c.
typedef struct {
    uint32_t sp;        // the caller's r1
    uint32_t frame;     // sp - size
    int first;          // first saved register (r14-r31), 32 when none
    uint32_t saved[18]; // their values on entry
} Frame;

// stwu r1, -size(r1); the return address at sp + 4; registers first..31 saved at
// frame + at, upwards; r1 = the frame.
static void open_frame(Frame *f, uint32_t size, int first, uint32_t at) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->first = first;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int r = first; r < 32; r++) {
        f->saved[r - first] = g_gpr(r);
        g_write32(f->frame + at + 4 * (uint32_t)(r - first), f->saved[r - first]);
    }
    g_set_gpr(1, f->frame);
}

// The saved registers and r1 back as they came.
static void close_frame(const Frame *f) {
    for (int r = f->first; r < 32; r++) g_set_gpr(r, f->saved[r - f->first]);
    g_set_gpr(1, f->sp);
}

// 80077764 (out, m, v): Vec3TimesMatrix4x4Point_800777B0 (out, m, v), made safe for
// v == out: then v's three words are first copied to a temporary in this function's
// stack frame (r1 - 0x20 + 8, as the original has it) and the callee reads that. Only
// the same address counts, not a partial overlap. r3 is left as the callee leaves it;
// declared INT, as the callee is. The same as Vec3TimesMatrix3x3_Safe_800778A8 for the
// 4x4 multiply. Caller: 80075788 (in 8007568C).
// Time: equal 13 before the call and 6 after; otherwise 6 and 5.
// Frame 0x20 on both paths: back chain, return address, the temporary at +8 (equal
// only); the callee is called from 80077794 (equal) or 8007779C.
void Vec3TimesMatrix4x4Point_Safe_80077764(void) {
    uint32_t out = G_ARG(0), v = G_ARG(2);
    Frame f;
    open_frame(&f, 0x20, 32, 0);
    if (v == out) {
        g_charge(13);
        uint32_t temp = f.frame + 8;
        for (uint32_t i = 0; i < 3; i++)
            g_write32(temp + 4 * i, g_read32(v + 4 * i));
        g_set_gpr(5, temp);
        g_call_from(VEC3_TIMES_MATRIX4X4_POINT_800777B0, 0x80077794);
        close_frame(&f);
        g_charge(6);
    } else {
        g_charge(6);
        g_call_from(VEC3_TIMES_MATRIX4X4_POINT_800777B0, 0x8007779C);
        close_frame(&f);
        g_charge(5);
    }
}

// 8008E9EC (stream, low, high) -> a number from low to high: the structure at 80436924
// holds a limit at +0, a position per stream at +4 + 4 * stream, a divisor less one at
// +0xD0 and a pointer to a table of words at +0xD8. The result is low + (high + 1 -
// low) * table[position] / (divisor + 1) (32-bit multiply, unsigned divide; a divisor
// of 0 gives 0 as in the reference). The position then goes up by one and, read
// again, by the word at 805D8A60 modulo 255; read again, it goes back to 0 when it is
// not below the limit (unsigned). A random number in a range by the look of it (the
// table of random values, the word at 805D8A60 a running count); that reading is a
// guess. Callers: 80032F48 (in 80032F00), 800468A8 (in 800467A0), 80046D74 (in
// 80046ABC), 80109230 (in 8010918C). Time: 80, 83 when the position wraps.
void Random_InRange_8008E9EC(void) {
    uint32_t stream = G_ARG(0), low = G_ARG(1), high = G_ARG(2);
    uint32_t base = RANDOM_STATE_80436924;
    uint32_t slot = base + (stream << 2) + 4;
    uint32_t table = g_read32(base + 0xD8);
    uint32_t position = g_read32(slot);
    uint32_t divisor = g_read32(base + 0xD0) + 1;
    uint32_t sample = g_read32(table + (position << 2));
    uint32_t tick = g_read32(TICK_805D8A60);
    uint32_t product = (high + 1 - low) * sample;
    g_write32(slot, position + 1);
    position = g_read32(slot);
    uint32_t result = low + (divisor == 0 ? 0 : product / divisor);
    g_write32(slot, position + tick % 255);
    uint32_t moved = g_read32(slot);
    if (moved < g_read32(base)) {
        g_charge(80);
    } else {
        g_charge(83);
        g_write32(slot, 0);
    }
    G_RETURN(result);
}

// 80090248 (p) -> the word at +0x188 of GetWord4 (p). Caller: 800382D8 (in 80038280).
// Time: 4 before the call, 6 after. Frame 0x10: back chain and return address.
void Word4Field188_80090248(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(GET_WORD4_8006C4CC);
    close_frame(&f);
    g_charge(6);
    G_RETURN(g_read32(g_gpr(3) + 0x188));
}

// 80092490 (p) -> 1 or 0: q = GetWord4 (p); 1 when the signed byte at q + 0x195 is 1
// and the signed byte at q + 0x194 is not 1, else 0. What the two bytes are (a state
// and the one before it?) is not known. Callers: 800382A4 (in 80038280), 80092568 (in
// 80092528). Time: 4 before the call; after it 11 when +0x195 is not 1, 15 when both
// are 1, 16 when 1 is returned. Frame 0x10: back chain and return address.
void Byte195IsOneNot194_80092490(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(GET_WORD4_8006C4CC);
    close_frame(&f);
    uint32_t q = g_gpr(3);
    int32_t now = (int8_t)g_read8(q + 0x195);
    if (now != 1) {
        g_charge(11);
        G_RETURN(0);
        return;
    }
    int32_t before = (int8_t)g_read8(q + 0x194);
    if (before == now) {
        g_charge(15);
        G_RETURN(0);
    } else {
        g_charge(16);
        G_RETURN(1);
    }
}

// 800924DC (p) -> 1 or 0: q = GetWord4 (p); 1 when the signed byte at q + 0x195 is 0
// and the signed byte at q + 0x194 is not 0, else 0. The counterpart of 80092490.
// Callers: 80038090 (in 8003803C), 80092584 (in 80092528). Time: 4 before the call;
// after it 10 when +0x195 is not 0, 15 when both are 0, 16 when 1 is returned.
// Frame 0x10: back chain and return address.
void Byte195IsZeroNot194_800924DC(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(GET_WORD4_8006C4CC);
    close_frame(&f);
    uint32_t q = g_gpr(3);
    int32_t now = (int8_t)g_read8(q + 0x195);
    if (now != 0) {
        g_charge(10);
        G_RETURN(0);
        return;
    }
    int32_t before = (int8_t)g_read8(q + 0x194);
    if (before == now) {
        g_charge(15);
        G_RETURN(0);
    } else {
        g_charge(16);
        G_RETURN(1);
    }
}

// 8013360C (index, obj, value): y = ReadWord0 (the word at +0xC of GetWord4 (obj)); by
// the byte at y + 0x14 (not zero: the word at +4 of y, zero: the word at +8, y being
// fetched again by the same two calls first), t; s = the word at t + 0x10; then value
// is stored at the word s points to + (byte at s + 6) * 0x68 + (low byte of index) *
// 0xC: an entry of 12 bytes in a row of 0x68 bytes, by the look of it (as the table of
// Record68_RowWord_801336B4). What the objects are is not known. r3 is left as the
// original leaves it, (byte at s + 6) * 0x68; declared INT for that. 12 direct callers,
// in 800EE82C, 800EEA34, 800F1330 and 80133360.
// Time: 11 before the first call, 2 before the second; then 3, and on either branch 2
// before each of its two calls; after the last 2 + 20 (byte not zero) or 1 + 20.
// Frame 0x20: r29-r31 saved at +0x14 to +0x1C, holding index, obj and value during the
// calls; the second pair of calls is the one at 80133650/58 (byte not zero) or
// 80133668/70.
void SetRow68Entry_8013360C(void) {
    uint32_t index = G_ARG(0), obj = G_ARG(1), value = G_ARG(2);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, value);
    g_set_gpr(30, obj);
    g_set_gpr(29, index);
    g_set_gpr(3, obj);
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call(READ_WORD0_800FF5F8);
    g_charge(3);
    int nonzero = g_read8(g_gpr(3) + 0x14) != 0;
    g_charge(2);
    g_set_gpr(3, obj);
    g_call_from(GET_WORD4_8006C4CC, nonzero ? 0x80133650 : 0x80133668);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call_from(READ_WORD0_800FF5F8, nonzero ? 0x80133658 : 0x80133670);
    close_frame(&f);
    uint32_t t;
    if (nonzero) {
        g_charge(2 + 20);
        t = g_read32(g_gpr(3) + 4);
    } else {
        g_charge(1 + 20);
        t = g_read32(g_gpr(3) + 8);
    }
    uint32_t s = g_read32(t + 0x10);
    uint32_t row = (uint32_t)g_read8(s + 6) * 0x68;
    uint32_t entries = g_read32(s + 0);
    g_write32(entries + row + (index & 0xFF) * 0xC, value);
    G_RETURN(row);
}
