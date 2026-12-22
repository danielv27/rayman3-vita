// Four functions that call other functions (a test after a field getter, two plain
// wrappers and a lookup passed on to a store), a float read through a global pointer,
// and one entry of a table of four floats made from four integers.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each function builds the original's
// stack frame around its calls (since round 12; docs/NATIVE.md, "The stack frame"):
// the back chain, the return address at sp + 4, r31 saved in its slot and holding
// during the calls what the original has in it, r1 at the frame.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    GET_HALF_5A_8013A0A8 = 0x8013A0A8,         // (p) -> the halfword at p + 0x5A
    SET_WORD_805D9330_8013B338 = 0x8013B338,   // (value): low byte of value to 805D9330
    TREE_FIND_8018A29C = 0x8018A29C,           // (out, tree, key) -> out
    TREE_LOWER_BOUND_8018DA50 = 0x8018DA50,    // (tree, key) -> node
    STORE_WORD_RETURN_SELF_8018D6E4 = 0x8018D6E4,  // (p, value) -> p
    BASE_805D9328 = 0x805D9328,                // a word (.sbss, r13 - 0x5C58): a pointer
    TO_FLOAT_MAGIC_805DBB70 = 0x805DBB70,      // the double 2^52 + 2^31 (.sdata2)
    ONE_256TH_805DBB68 = 0x805DBB68,           // the single 1/256 (.sdata2)
    TABLE_805C67E8 = 0x805C67E8,               // 16-byte entries of four floats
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

// lfs: a single widened to double exactly; a NaN keeps its payload. As load_single in
// float_fields_r2e.c.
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

static double load_double(uint32_t addr) {
    uint64_t bits = ((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

static void store_float(uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(addr, bits);
}

// 8013A6F4 (p) -> 1 or 0: calls GetHalf5A_8013A0A8 (p) first, whatever p is; returns 1
// when p is not null and bits 2 and 3 (mask 0xC) of that halfword are both set, else
// 0. Caller: 80160460 (the only direct one). Time: 6 before the call; after it 9 for a
// null p, 13 for 1, 12 for 0. Frame 0x10: r31 saved at +0xC, r31 = p during the call.
void Half5AHasBits0C_8013A6F4(void) {
    uint32_t p = G_ARG(0);
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, p);
    g_call(GET_HALF_5A_8013A0A8);
    close_frame(&f);
    uint32_t half = g_gpr(3);
    if (p == 0) {
        g_charge(9);
        G_RETURN(0);
    } else if ((half & 0xC) == 0xC) {
        g_charge(13);
        G_RETURN(1);
    } else {
        g_charge(12);
        G_RETURN(0);
    }
}

// 8013AA94 () -> the float at (the word at 805D9328) + 0x5A6D0, in f1; r3 is left
// holding that word + 0x60000, and that is what the only direct caller (80158420)
// reads: it makes r3 a float and never reads f1, which it sets again before any use.
// So declared INT, and f1 is set as well. What the word points to is not known.
// Time: 4.
void FloatAt5A6D0_8013AA94(void) {
    g_charge(4);
    uint32_t base = g_read32(BASE_805D9328) + 0x60000;
    G_RETURN(base);
    g_set_fpr_single(1, load_single(base - 0x5930));
}

// 8013EE58 (value): calls SetWord805D9330FromByte_8013B338 (value) and returns; r3 and
// the other argument registers are passed on as they come. 10 direct callers, the
// first 80032C70; those read in the scripted run do not read r3 afterwards, but r3 is
// left as the callee leaves it anyway, as in the original. Time: 4 before the call, 5
// after. Frame 0x10: back chain and return address.
void CallSetWord805D9330_8013EE58(void) {
    Frame f;
    g_charge(4);
    open_frame(&f, 0x10, 32, 0);
    g_call(SET_WORD_805D9330_8013B338);
    close_frame(&f);
    g_charge(5);
}

// 8018AB40 (out, tree, key) -> out: calls TreeFind_8018A29C with the arguments as they
// come and returns its result. Callers (all direct): 801881E4, 80188384. Time: 6 before
// the call, 6 after. Frame 0x10: r31 saved at +0xC, r31 = out during the call.
void CallTreeFind_8018AB40(void) {
    Frame f;
    g_charge(6);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, G_ARG(0));
    g_call(TREE_FIND_8018A29C);
    close_frame(&f);
    g_charge(6);
}

// 8018DA10 (out, tree, key) -> out: node = TreeLowerBound_8018DA50 (tree, key), called
// with r5 still holding key; then StoreWordReturnSelf_8018D6E4 (out, node) as it comes,
// called with the other registers as the first callee leaves them. Caller: 8018D940
// (the only direct one). Time: 8 before the first call, 3 before the second, 6 after.
// Frame 0x10: r31 saved at +0xC, r31 = out during the calls.
void LowerBoundToOut_8018DA10(void) {
    uint32_t out = G_ARG(0), tree = G_ARG(1), key = G_ARG(2);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x10, 31, 0xC);
    g_set_gpr(31, out);
    g_set_gpr(3, tree);
    g_set_gpr(4, key);
    g_call(TREE_LOWER_BOUND_8018DA50);
    uint32_t node = g_gpr(3);
    g_charge(3);
    g_set_gpr(4, node);
    g_set_gpr(3, out);
    g_call(STORE_WORD_RETURN_SELF_8018D6E4);
    close_frame(&f);
    g_charge(6);
}

// 801638EC (index_ptr, a, b, c, d): the 16-byte entry at 805C67E8 + 16 * (the byte at
// index_ptr) gets a / 256, b / 256, c / 256, d / 256 as singles, in that order; a to d
// are signed integers. Each is made a double exactly (as the original does, through
// 2^52 + 2^31), rounded to single by fsubs, then multiplied by the single 1/256 read
// from 805DBB68 (fmuls). Called 148 times from 801639A8 with constants (0-255 in the
// calls read), which suggests a colour table of RGBA from bytes; a guess. Leaves no
// result in r3, but the float registers it used are left as the original leaves them
// (f0 = d / 256, f1 = c / 256, f2 = b / 256, f3 = a / 256, f4 = 1/256, f5 = the
// conversion constant): code that runs after its caller reads one of them before
// setting it. The differential test does not look at scratch registers; the whole-run
// comparison showed it, as 32 table entries at 805C97B8 that got another first value.
// Which register is read, and where, has not been traced. Time: 39.
void SetTableEntry4Floats_801638EC(void) {
    uint32_t index_ptr = G_ARG(0);
    int32_t v[4] = {(int32_t)G_ARG(1), (int32_t)G_ARG(2), (int32_t)G_ARG(3),
                    (int32_t)G_ARG(4)};
    g_charge(39);
    double magic = load_double(TO_FLOAT_MAGIC_805DBB70);
    double scale = load_single(ONE_256TH_805DBB68);
    float r[4];
    for (int k = 0; k < 4; k++) {
        uint64_t bits = 0x4330000000000000ull | (uint32_t)(v[k] ^ (int32_t)0x80000000);
        double wide;
        memcpy(&wide, &bits, sizeof wide);
        float whole = g_single(wide - magic);
        r[k] = g_single((double)whole * scale);
    }
    uint32_t entry = TABLE_805C67E8 + ((uint32_t)g_read8(index_ptr) << 4);
    for (int k = 0; k < 4; k++)
        store_float(entry + 4 * k, r[k]);
    g_set_fpr(5, magic);
    g_set_fpr_single(4, scale);
    for (int k = 0; k < 4; k++)
        g_set_fpr_single(3 - k, (double)r[k]);
}
