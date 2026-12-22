// Round 13 batch f: short functions of 800C8038-8011CCB4 that call other game functions,
// most of them functions whose callees can make the thread sleep, switch to another, or
// call through a pointer (tools/g_call_check.py). Many (80105680-8011CCB4) are entries
// of a table of handlers with no direct caller: they take (r3, r4 = a node, r5 = a
// result record), evaluate an argument with 80136234 (r3, r4, r5) -> the next node, and
// store a value at result + 0 and a kind at result + 0xC (6, 7, 8, 0xB, 0x2C seen
// here). That these run the objects' scripts is a guess from their shape and from
// docs/NATIVE.md (80133F20 and its neighbours), not checked; the kinds' meanings are not
// known. What the other records and globals are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2 and `lmw`/`stmw` 11.
// Callers named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: each function builds the original's stack frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there, and
// every other word the original writes into its frame (temporaries whose address goes to
// a callee, the two words of a float conversion) at the original's address; at the end
// the saved registers are loaded back from their slots, as the original does, and r1 is
// put back. Each callee gets the argument registers as the original leaves them;
// registers the original does not set before a call are left as the previous callee
// left them. Functions whose r3 is whatever the last callee leaves, or a value the
// original computes, are declared INT and leave r3 as the original does.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    FILL_80003100 = 0x80003100,       // (to, byte, size), memset by its arguments
    COPY_800031EC = 0x800031EC,       // (to, from, size), memcpy by its arguments
    CALL_80010688 = 0x80010688,
    SPRINTF_80014FEC = 0x80014FEC,    // sprintf (named so by the symbol table)
    REPORT_8001520C = 0x8001520C,     // variadic (format at r3, ...), an error report by
                                      // its arguments (a file name and line 0x166), a guess
    CALL_80031CBC = 0x80031CBC,
    CALL_800339F0 = 0x800339F0,
    CALL_80033A48 = 0x80033A48,
    CALL_800360CC = 0x800360CC,
    CALL_8003AE18 = 0x8003AE18,
    CALL_8003AEA0 = 0x8003AEA0,
    CALL_80048CC8 = 0x80048CC8,
    CALL_8004ED44 = 0x8004ED44,
    CALL_80058388 = 0x80058388,
    GET_WORD4_8006C4CC = 0x8006C4CC,  // (p) -> the word at p + 4 (native)
    GET_WORD0_8006C4D4 = 0x8006C4D4,  // (p) -> the word at p (native)
    CALL_8006D160 = 0x8006D160,
    CALL_8007579C = 0x8007579C,
    CALL_80075844 = 0x80075844,
    CALL_80078C84 = 0x80078C84,
    CALL_800C897C = 0x800C897C,
    CALL_800C89E0 = 0x800C89E0,
    CALL_800C8AA0 = 0x800C8AA0,
    CALL_800D43B4 = 0x800D43B4,
    CALL_800D47D8 = 0x800D47D8,
    CALL_800D47E8 = 0x800D47E8,
    CALL_800D49EC = 0x800D49EC,
    CALL_800D49F0 = 0x800D49F0,
    CALL_800D4D90 = 0x800D4D90,
    CALL_800DD3AC = 0x800DD3AC,
    CLEAR_800DD768 = 0x800DD768,      // in this batch
    CALL_800DD968 = 0x800DD968,
    CALL_800EBC94 = 0x800EBC94,
    CALL_800ED27C = 0x800ED27C,
    CALL_800EE720 = 0x800EE720,
    CALL_800EE7B0 = 0x800EE7B0,
    CALL_800EE800 = 0x800EE800,
    CALL_800F05F0 = 0x800F05F0,
    CALL_800F3424 = 0x800F3424,
    CALL_800F61C8 = 0x800F61C8,
    CALL_801019FC = 0x801019FC,
    CALL_80102F48 = 0x80102F48,
    CALL_80106A80 = 0x80106A80,
    CALL_80106B20 = 0x80106B20,
    CALL_80106B74 = 0x80106B74,
    CALL_80116BB4 = 0x80116BB4,
    EVAL_8011BC18 = 0x8011BC18,       // in this batch
    CALL_8011BC94 = 0x8011BC94,       // in this batch
    CALL_8011BCC8 = 0x8011BCC8,
    CALL_8011BCFC = 0x8011BCFC,
    CALL_8011BD60 = 0x8011BD60,
    CALL_8011C90C = 0x8011C90C,
    CALL_8011C920 = 0x8011C920,
    CALL_80133360 = 0x80133360,
    CALL_8013360C = 0x8013360C,
    CALL_801336B4 = 0x801336B4,
    CALL_801355BC = 0x801355BC,
    EVAL_80136234 = 0x80136234,       // (r3, node, result) -> the next node (by its use)
    ERROR_8013756C = 0x8013756C,      // (code, 0): called on the unexpected branches
    CALL_801394D8 = 0x801394D8,       // (word) -> a single in f1

    ZERO_805DABB8 = 0x805DABB8,       // the single 0.0 (.sdata2, r2 - 0x6E28)
    STATE_803E7C0C = 0x803E7C0C,      // a block of globals; its words at +0x6C, +0x5EC read
    BUFFER_804E72A0 = 0x804E72A0,     // the text buffer the sprintf functions fill
};

// ---------------------------------------------------------------------------------
// Helpers (as in calls_r11d.c and calls_r11l.c)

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

// stfs of a register that holds a double: the bits are picked out, not rounded. As
// store_single_bits in float_matrix_vector.c.
static uint32_t store_single_bits(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    uint32_t exponent = (uint32_t)(bits >> 52) & 0x7FF;
    uint32_t picked = (uint32_t)((bits >> 32) & 0xC0000000u) | (uint32_t)((bits >> 29) & 0x3FFFFFFFu);
    if (exponent > 896 || (bits & 0x7FFFFFFFFFFFFFFFull) == 0 || exponent < 874)
        return picked;
    uint32_t significand = 0x80000000u | (uint32_t)((bits & 0x000FFFFFFFFFFFFFull) >> 21);
    return (significand >> (905 - exponent)) | (uint32_t)((bits >> 32) & 0x80000000u);
}

// fctiwz as the reference does it: toward zero; a NaN and values below the range give
// 0x80000000, values of 2^31 and above 0x7FFFFFFF; the register then holds that word
// under 0xFFF80000, with bit 32 set for a result of 0 from a negative value. As
// fctiwz_bits in floats_r10f.c.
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

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// r1 back to the caller's sp.
static void leave_frame(uint32_t sp) { g_set_gpr(1, sp); }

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

// ---------------------------------------------------------------------------------
// 800C8038-800EEA34

// 800C8038 (): resets a group of globals (words 805D9014, 805D904C, 805D9020, 805D9028,
// 805D902C, 805D9010 = 0; bytes 805D9030, 805D903D, 805D9054 = 0; singles 805D9044,
// 805D9050 = 0.0; the word 805D7638 = 1, in the original's order), then calls twelve
// functions in turn, the first with r3 = 0, the others with what the one before leaves:
// 800D47D8, 800D49F0, 800C897C, 800C89E0, 800C8AA0, 800DD768, 800D4D90, 800D43B4,
// 800D47E8, 800D49EC, 8015CD68, 8015DF00. What they reset is not known. r3 is left as
// 8015DF00 leaves it. Float registers: f0 = 0.0 (both halves, the lfs) during the first
// call, then as the callees leave them. Callers: 8003BA20 (in 8003B9FC), 8003BBD0 (in
// 8003BA34), 8003C484 (in 8003C160), 800502CC (in 80050268). Time: 19, 1 before each
// of the other calls, 5 after. Frame 0x10, no saved register.
void ResetAndCallTwelve_800C8038(void) {
    g_charge(19);
    uint32_t sp = enter_frame(0x10);
    uint32_t zero_bits = g_read32(ZERO_805DABB8);
    g_set_fpr_single(0, single_from_bits(zero_bits));
    g_set_gpr(3, 0);
    g_write32(0x805D9014, 0);
    g_write8(0x805D9030, 0);
    g_write32(0x805D9044, zero_bits);
    g_write32(0x805D904C, 0);
    g_write32(0x805D7638, 1);
    g_write32(0x805D9020, 0);
    g_write32(0x805D9028, 0);
    g_write32(0x805D902C, 0);
    g_write32(0x805D9050, zero_bits);
    g_write8(0x805D903D, 0);
    g_write32(0x805D9010, 0);
    g_write8(0x805D9054, 0);
    g_call(CALL_800D47D8);
    g_charge(1);
    g_call(CALL_800D49F0);
    g_charge(1);
    g_call(CALL_800C897C);
    g_charge(1);
    g_call(CALL_800C89E0);
    g_charge(1);
    g_call(CALL_800C8AA0);
    g_charge(1);
    g_call(CLEAR_800DD768);
    g_charge(1);
    g_call(CALL_800D4D90);
    g_charge(1);
    g_call(CALL_800D43B4);
    g_charge(1);
    g_call(CALL_800D47E8);
    g_charge(1);
    g_call(CALL_800D49EC);
    g_charge(1);
    g_call(0x8015CD68);
    g_charge(1);
    g_call(0x8015DF00);
    g_charge(5);
    leave_frame(sp);
}

// 800D5414 (): compacts the table of 0xD0-byte records at 804C1D2C, whose count is the
// word at 805D90D8 (read once at the start, compared unsigned): a record whose first
// word has bit 0 set is dropped (800DD3AC (its word at +0x70) first, when that is not
// 0), the others are moved down over the dropped ones with 800031EC (to, from, 0xD0)
// when they are not in place already; the count is then lowered by the number dropped
// (read again). r3 = 804C0000 (the lis) when nothing is called, else as the last callee
// leaves it. Caller: 800D54C8 (in 800D54B4). Frame 0x20, r27-r31 saved at frame + 0xC
// (stmw): r27 = the count, r28 = where the next kept record goes, r29 = the record,
// r30 = the number dropped, r31 = the index. Time: 22; per record 3, then dropped: 3
// (+ 1 and the call when the word is not 0), 2; kept: 2 (+ 4 and the call when it
// moves), 1; then 2, and 2 for each test of the loop; 19 at the end. Both callees are
// called in the loop: each call names its bl (g_call_from).
void CompactRecords_800D5414(void) {
    enum { COUNT = 0x805D90D8, TABLE = 0x804C1D2C };
    g_charge(22);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_regs_from(27, frame + 0xC);
    g_set_gpr(3, 0x804C0000);
    uint32_t count = g_read32(COUNT);
    uint32_t to = TABLE, from = TABLE, dropped = 0, i = 0;
    g_set_gpr(27, count);
    for (;;) {
        g_charge(2);
        if (!(i < count)) break;
        g_charge(3);
        if (g_read32(from) & 1) {
            g_charge(3);
            uint32_t p = g_read32(from + 0x70);
            g_set_gpr(3, p);
            if (p != 0) {
                g_charge(1);
                g_set_gpr(28, to);
                g_set_gpr(29, from);
                g_set_gpr(30, dropped);
                g_set_gpr(31, i);
                g_call_from(CALL_800DD3AC, 0x800D545C);
            }
            g_charge(2);
            dropped++;
        } else {
            g_charge(2);
            if (from != to) {
                g_charge(4);
                g_set_gpr(3, to);
                g_set_gpr(4, from);
                g_set_gpr(5, 0xD0);
                g_set_gpr(28, to);
                g_set_gpr(29, from);
                g_set_gpr(30, dropped);
                g_set_gpr(31, i);
                g_call_from(COPY_800031EC, 0x800D547C);
            }
            g_charge(1);
            to += 0xD0;
        }
        g_charge(2);
        from += 0xD0;
        i++;
    }
    g_charge(19);
    g_write32(COUNT, g_read32(COUNT) - dropped);
    load_regs_from(27, frame + 0xC);
    leave_frame(sp);
}

// 800DD768 (): 800DD968 (), then 80003100 (804D1150, 0, 0x2000): clears 0x2000 bytes
// there. r3 as 80003100 leaves it. Caller: 800C8094 (in 800C8038). Time: 4, 5, 5.
// Frame 0x10, no saved register.
void Clear804D1150_800DD768(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_800DD968);
    g_charge(5);
    g_set_gpr(3, 0x804D1150);
    g_set_gpr(4, 0);
    g_set_gpr(5, 0x2000);
    g_call(FILL_80003100);
    g_charge(5);
    leave_frame(sp);
}

// 800EBC30 (): when the word at 805D9150 is not 0: 800EBC94 (i) for i = 0..4, then
// 8006D160 (805D9150, 1); on both paths the words 805D9150 and 805D9158 and the byte
// 805D9154 are set to 0. r3 is left as it came when nothing is called, else as
// 8006D160 leaves it. Caller: 8003C658 (in 8003C624). Time: 7; when called: 1, then 2
// and 3 for each i, 3; 10 at the end. Frame 0x10, r31 saved at sp - 4 (= i, 5 during
// the last call).
void Release805D9150_800EBC30(void) {
    enum { WORD = 0x805D9150 };
    g_charge(7);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    if (g_read32(WORD) != 0) {
        g_charge(1);
        uint32_t i = 0;
        g_set_gpr(31, i);
        do {
            g_charge(2);
            g_set_gpr(3, i);
            g_call(CALL_800EBC94);
            g_charge(3);
            i++;
            g_set_gpr(31, i);
        } while (i < 5);
        g_charge(3);
        g_set_gpr(3, WORD);
        g_set_gpr(4, 1);
        g_call(CALL_8006D160);
    }
    g_charge(10);
    g_write32(WORD, 0);
    g_write32(0x805D9158, 0);
    g_write8(0x805D9154, 0);
    load_reg(31, frame + 0xC);
    leave_frame(sp);
}

// 800ED398 (): when the word at 805D919C is not 0: 80010688 (it), then the words at
// 805D919C and 805D9198 = 0. r3 = that word (0) when nothing is called, else as
// 80010688 leaves it. Caller: 8003C604 (in 8003C160). Time: 6; 1 + call, 3; 5. Frame
// 0x10, no saved register.
void Release805D919C_800ED398(void) {
    enum { WORD = 0x805D919C };
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    uint32_t p = g_read32(WORD);
    g_set_gpr(3, p);
    if (p != 0) {
        g_charge(1);
        g_call(CALL_80010688);
        g_charge(3);
        g_write32(WORD, 0);
        g_write32(0x805D9198, 0);
    }
    g_charge(5);
    leave_frame(sp);
}

// 800EE294 (): walks the list that starts at the word at 803E81F8 (803E7C0C + 0x5EC),
// linked by the word at +0: for each node, 800360CC (node, 1); when its result's low byte
// is not 0 and the word of the table at 804205C8 indexed by the node's byte at +0x4E is
// not 0, 800ED27C (that byte). r3 = 80420000 (the lis) when the list is empty, else as
// the original leaves it in the last pass (the callee's result, or the byte). Caller:
// 8003C6A0 (in 8003C624). Time: 11; per node 3 + call, 2, then 5 (+ 1 and the call when
// the word is not 0) when the result is not 0, 1; 2 for each test of the loop; 7 at the
// end. Frame 0x10, r31 at sp - 4 (= 804205C8), r30 at sp - 8 (= the node). Both
// callees are called in the loop: each call names its bl (g_call_from).
void WalkList803E81F8_800EE294(void) {
    enum { TABLE = 0x804205C8 };
    g_charge(11);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    g_set_gpr(4, STATE_803E7C0C);
    g_set_gpr(3, 0x80420000);
    save_reg(31, frame + 0xC);
    g_set_gpr(31, TABLE);
    save_reg(30, frame + 8);
    uint32_t node = g_read32(STATE_803E7C0C + 0x5EC);
    g_set_gpr(30, node);
    for (;;) {
        g_charge(2);
        if (node == 0) break;
        g_charge(3);
        g_set_gpr(3, node);
        g_set_gpr(4, 1);
        g_call_from(CALL_800360CC, 0x800EE2C8);
        g_charge(2);
        if ((g_gpr(3) & 0xFF) != 0) {
            g_charge(5);
            uint32_t index = g_read8(node + 0x4E);
            g_set_gpr(3, index);
            if (g_read32(TABLE + ((index << 2) & 0x3FC)) != 0) {
                g_charge(1);
                g_call_from(CALL_800ED27C, 0x800EE2E8);
            }
        }
        g_charge(1);
        node = g_read32(node);
        g_set_gpr(30, node);
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    leave_frame(sp);
}

// The three below: sprintf (804E72A0, format, a[, a]) -> 804E72A0, the buffer; r6 is a
// (second argument) or, where there is none, 804E0000 (the `lis` the address is built
// from), which sprintf saves in its frame. The
// formats are game data (not read here). r3 = 804E72A0. No direct caller (reached
// through pointers). Time: 10, 7. Frame 0x10, no saved register. The original clears
// cr1eq before the call (no float arguments), and so does this (g_set_cr_bit).
static void sprintf_one(uint32_t format, int twice) {
    uint32_t a = G_ARG(0);
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(5, a);
    g_set_gpr(3, BUFFER_804E72A0);
    g_set_gpr(4, format);
    g_set_gpr(6, twice ? a : 0x804E0000);
    g_set_cr_bit(6, false);  // crclr 6 before the call: no float arguments
    g_call(SPRINTF_80014FEC);
    g_charge(7);
    leave_frame(sp);
    G_RETURN(BUFFER_804E72A0);
}

// 800EE578 (a) -> 804E72A0: sprintf (804E72A0, the format at 805D7704, a, a).
void FormatInto804E72A0_800EE578(void) { sprintf_one(0x805D7704, 1); }

// 800EE5B8 (a) -> 804E72A0: sprintf (804E72A0, the format at 802286BC, a); r6 = 804E0000.
void FormatInto804E72A0_800EE5B8(void) { sprintf_one(0x802286BC, 0); }

// 800EE6A4 (a) -> 804E72A0: sprintf (804E72A0, the format at 805D7718, a, a).
void FormatInto804E72A0_800EE6A4(void) { sprintf_one(0x805D7718, 1); }

// 800EE758 () -> 8038C158: sprintf (8038C158, the format at 805D7728, s, 805D7730),
// s being 803DCC50 when the word at 805D91B8 is not 0 (signed compare with 0), else
// 802286D4. r3 = 8038C158. Callers: 80010394 (in 80010258), 8003BDAC (in 8003BD9C),
// 8009F3A4 (in 8009F268), 800EE7C8 (in 800EE7B0). Time: 11, 2 more when not 0, 3, 7.
// Frame 0x10, no saved register. cr1eq as above.
void FormatInto8038C158_800EE758(void) {
    enum { BUFFER = 0x8038C158 };
    g_charge(11);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(4, 0x805D7728);
    g_set_gpr(3, BUFFER);
    uint32_t s = 0x802286D4;
    if ((int32_t)g_read32(0x805D91B8) != 0) {
        g_charge(2);
        s = 0x803DCC50;
    }
    g_charge(3);
    g_set_gpr(5, s);
    g_set_gpr(6, 0x805D7730);
    g_set_cr_bit(6, false);  // crclr 6 before the call: no float arguments
    g_call(SPRINTF_80014FEC);
    g_charge(7);
    leave_frame(sp);
    G_RETURN(BUFFER);
}

// 800EE804 (): 800EE720 (), 800EE800 (), 800EE7B0 (), each with what the one before
// leaves. r3 as 800EE7B0 leaves it. Callers: 800EBF9C (in 800EBF84), 800EC410 (in
// 800EC3D8). Time: 4, 1, 1, 5. Frame 0x10, no saved register.
void CallThree_800EE804(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_800EE720);
    g_charge(1);
    g_call(CALL_800EE800);
    g_charge(1);
    g_call(CALL_800EE7B0);
    g_charge(5);
    leave_frame(sp);
}

// 800EEA34 (a) -> x: x = 80133360 (a); y = 801336B4 (0, a); 8013360C (0, a, y + the
// word at 803E7C78 (803E7C0C + 0x6C)); returns x. No direct caller. Time: 7, 4, 8, 8.
// Frame 0x10, r31 at sp - 4 (= x from the second call on), r30 at sp - 8 (= a).
void Call80133360Pair_800EEA34(void) {
    uint32_t a = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, a);
    g_call(CALL_80133360);
    g_charge(4);
    uint32_t x = g_gpr(3);
    g_set_gpr(31, x);
    g_set_gpr(4, a);
    g_set_gpr(3, 0);
    g_call(CALL_801336B4);
    g_charge(8);
    uint32_t y = g_gpr(3);
    g_set_gpr(4, a);
    g_set_gpr(3, 0);
    g_set_gpr(5, g_read32(STATE_803E7C0C + 0x6C) + y);
    g_call(CALL_8013360C);
    g_charge(8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    leave_frame(sp);
    G_RETURN(x);
}

// ---------------------------------------------------------------------------------
// 800F632C-80102F8C

// 800F632C (r3, node) -> the node after three arguments: k = the word at node - 0xC;
// 80106B74 (k); 8011C920 (r3, node... r4 = r3, frame + 8) fills frame + 8; q = the word
// at +0x10 of 8006C4CC (that word); three arguments are evaluated with 80136234 (r3,
// node, frame + 0xC), the first's value kept (r28), the second's (r29), the third left
// at frame + 0xC (r10 = its address); then for k = 0x23B: 800F61C8 (q, q's words +0,
// +4, +8, +0xC, first, second, ...), for k = 0x23C the same with each of q's four words
// plus 0xC; other k: nothing more. Returns the third call's result. No direct caller.
// Time: 19, 3, 2, 5, 6, 5, 4; k = 0x23C: 9, 4 + call, 1; k = 0x23B: 1, 2, 5, 4 + call,
// 1; above 0x23C: 1, 2; below 0x23B: 1, 2, 1, 2; 16 at the end. Frame 0x40, r27-r31
// saved at frame + 0x2C (stmw); temporaries at frame + 8 and frame + 0xC. 80136234 is
// called three times: each call names its bl (g_call_from).
void Handler800F632C(void) {
    uint32_t r3in = G_ARG(0), node = G_ARG(1);
    g_charge(19);
    uint32_t sp = enter_frame(0x40), frame = sp - 0x40;
    save_regs_from(27, frame + 0x2C);
    g_set_gpr(29, node);
    g_set_gpr(31, r3in);
    uint32_t k = g_read32(node - 0xC);
    g_set_gpr(27, k);
    g_set_gpr(3, k);
    g_call(CALL_80106B74);
    g_charge(3);
    g_set_gpr(4, r3in);
    g_set_gpr(5, frame + 8);
    g_call(CALL_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(frame + 8));
    g_call(GET_WORD4_8006C4CC);
    g_charge(5);
    uint32_t q = g_read32(g_gpr(3) + 0x10);
    g_set_gpr(30, q);
    g_set_gpr(3, r3in);
    g_set_gpr(4, node);
    g_set_gpr(5, frame + 0xC);
    g_call_from(EVAL_80136234, 0x800F6374);
    g_charge(6);
    uint32_t next = g_gpr(3);
    g_set_gpr(29, next);
    uint32_t first = g_read32(frame + 0xC);
    g_set_gpr(28, first);
    g_set_gpr(3, r3in);
    g_set_gpr(5, frame + 0xC);
    g_set_gpr(4, next);
    g_call_from(EVAL_80136234, 0x800F638C);
    g_charge(5);
    uint32_t second = g_read32(frame + 0xC);
    g_set_gpr(29, second);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, r3in);
    g_set_gpr(5, frame + 0xC);
    g_call_from(EVAL_80136234, 0x800F63A0);
    g_charge(4);
    uint32_t result = g_gpr(3);
    g_set_gpr(31, result);
    g_set_gpr(10, frame + 0xC);
    int call = 0;
    if ((int32_t)k == 0x23C) {
        g_charge(9);
        uint32_t w0 = g_read32(q), w1 = g_read32(q + 4), w2 = g_read32(q + 8);
        uint32_t w3 = g_read32(q + 0xC);
        g_set_gpr(4, w0 + 0xC);
        g_set_gpr(5, w1 + 0xC);
        g_set_gpr(6, w2 + 0xC);
        g_set_gpr(7, w3 + 0xC);
        call = 1;
    } else if ((int32_t)k > 0x23C) {
        g_charge(1);
    } else {
        g_charge(1 + 2);
        if ((int32_t)k >= 0x23B) {
            g_charge(5);
            g_set_gpr(4, g_read32(q));
            g_set_gpr(5, g_read32(q + 4));
            g_set_gpr(6, g_read32(q + 8));
            g_set_gpr(7, g_read32(q + 0xC));
            call = 1;
        } else {
            g_charge(1);
        }
    }
    if (call) {
        g_charge(4);
        g_set_gpr(3, q);
        g_set_gpr(8, first);
        g_set_gpr(9, second);
        g_call(CALL_800F61C8);
        g_charge(1);
    } else {
        g_charge(2);
    }
    g_charge(16);
    load_regs_from(27, frame + 0x2C);
    leave_frame(sp);
    G_RETURN(result);
}

// 80101B50 (p, v, out, r6) -> 1 or 0: t = p's vector at +0x50 plus v's (fadds per
// component, at frame + 8, +0xC, +0x10); when 801019FC (p, &t, r6) returns a byte that
// is 0 (extsb), t is copied to out and 1 returned, else 0 and out is left. What the
// test means is not known. Float registers: f1 = v.z and f0 = t.z (both halves, as lfs
// and fadds leave them) during the call, then as the callee leaves them. Caller:
// 80102698 (in 80102570). Time: 20, 2, then 2 (not 0) or 7 (0), 6. Frame 0x20, r31 at
// sp - 4 (= out), t at frame + 8.
void TryMovedPosition_80101B50(void) {
    uint32_t p = G_ARG(0), v = G_ARG(1), out = G_ARG(2), r6 = G_ARG(3);
    g_charge(20);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, out);
    g_set_gpr(5, r6);
    float tx = g_single(load_single(v) + load_single(p + 0x50));
    g_write32(frame + 8, float_bits(tx));
    float ty = g_single(load_single(v + 4) + load_single(p + 0x54));
    g_write32(frame + 0xC, float_bits(ty));
    double vz = load_single(v + 8);
    g_set_gpr(4, frame + 8);
    float tz = g_single(vz + load_single(p + 0x58));
    g_write32(frame + 0x10, float_bits(tz));
    g_set_fpr_single(1, vz);
    g_set_fpr_single(0, tz);
    g_call(CALL_801019FC);
    g_charge(2);
    uint32_t result;
    if ((int8_t)g_gpr(3) != 0) {
        g_charge(2);
        result = 0;
    } else {
        g_charge(7);
        result = 1;
        g_write32(out, g_read32(frame + 8));
        g_write32(out + 4, g_read32(frame + 0xC));
        g_write32(out + 8, g_read32(frame + 0x10));
    }
    g_charge(6);
    load_reg(31, frame + 0x1C);
    leave_frame(sp);
    G_RETURN(result);
}

// 80102F8C (s, v): on the object at s + 8: byte +0x76 = 0, 80048CC8 (it); 80102F48 (s,
// v); then word +0x60 = 1 and byte +0x75 |= 4 (each time re-reading s + 8); the singles
// at +0x28, +0x30, +0x18, +0x1C of the record at s + 0xC copied from the one at s +
// 0x10 (both pointers re-read for each); 800F3424 (s, ...); then the object's words
// +0x10, +0x14, +0x18 = s's words +0x20, +0x24, +0x28 and +0x1C, +0x20, +0x24 = v's
// three words. r3 = the word at s + 8 (read last). Float registers: f0 = the single
// copied last (both halves) during 800F3424, then as it leaves it. Callers: 801027E8
// (in 80102778), 80102950 (in 80102800), 80102D58 (in 80102990), 80102E48 (in
// 80102D8C), 80103380 (in 8010329C). Time: 12, 3, 25, 25. Frame 0x10, r31 at sp - 4
// (= v), r30 at sp - 8 (= s).
void SetupObject_80102F8C(void) {
    uint32_t s = G_ARG(0), v = G_ARG(1);
    g_charge(12);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, v);
    save_reg(30, frame + 8);
    g_set_gpr(30, s);
    g_write8(g_read32(s + 8) + 0x76, 0);
    g_set_gpr(3, g_read32(s + 8));
    g_call(CALL_80048CC8);
    g_charge(3);
    g_set_gpr(3, s);
    g_set_gpr(4, v);
    g_call(CALL_80102F48);
    g_charge(25);
    g_write32(g_read32(s + 8) + 0x60, 1);
    g_set_gpr(3, s);
    uint32_t o = g_read32(s + 8);
    g_write8(o + 0x75, (uint8_t)(g_read8(o + 0x75) | 4));
    static const uint32_t offsets[4] = {0x28, 0x30, 0x18, 0x1C};
    uint32_t from = 0, to = 0, bits = 0;
    for (int i = 0; i < 4; i++) {
        from = g_read32(s + 0x10);
        to = g_read32(s + 0xC);
        bits = g_read32(from + offsets[i]);
        g_write32(to + offsets[i], bits);
    }
    g_set_gpr(5, from);
    g_set_gpr(4, to);
    g_set_fpr_single(0, single_from_bits(bits));
    g_call(CALL_800F3424);
    g_charge(25);
    uint32_t w;
    w = g_read32(s + 0x20);
    g_write32(g_read32(s + 8) + 0x10, w);
    w = g_read32(s + 0x24);
    g_write32(g_read32(s + 8) + 0x14, w);
    w = g_read32(s + 0x28);
    g_write32(g_read32(s + 8) + 0x18, w);
    w = g_read32(v);
    g_write32(g_read32(s + 8) + 0x1C, w);
    w = g_read32(v + 4);
    g_write32(g_read32(s + 8) + 0x20, w);
    w = g_read32(v + 8);
    o = g_read32(s + 8);
    g_write32(o + 0x24, w);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    leave_frame(sp);
    G_RETURN(o);
}

// ---------------------------------------------------------------------------------
// Handlers (r3, node, result) -> the next node, no direct caller

// 801052F0 (r3, node, out) -> the next node: 80106A80 (0x3D); 8011C920 (r3... r4 = r3,
// frame + 8) fills frame + 8; next = 80136234 (r3, node, frame + 0xC); when the word e
// at frame + 0xC is not 0 and its word +4 is not 0: out = the low byte of 80031CBC
// (8004ED44 (e's word +4), the word at frame + 8), else out = 0. Time: 11, 3, 4, 5;
// e not 0: 3, its word not 0: 1; 2; then 2 + call, 2 + call, 2; or 1; 10 at the end.
// Frame 0x30, r31 at sp - 4 (= out), r30 at sp - 8 (= node, then next), r29 at
// sp - 0xC (= r3); temporaries at frame + 8 and frame + 0xC.
void Handler801052F0(void) {
    uint32_t r3in = G_ARG(0), node = G_ARG(1), out = G_ARG(2);
    g_charge(11);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, out);
    save_reg(30, frame + 0x28);
    g_set_gpr(30, node);
    save_reg(29, frame + 0x24);
    g_set_gpr(29, r3in);
    g_set_gpr(3, 0x3D);
    g_call(CALL_80106A80);
    g_charge(3);
    g_set_gpr(4, r3in);
    g_set_gpr(5, frame + 8);
    g_call(CALL_8011C920);
    g_charge(4);
    g_set_gpr(3, r3in);
    g_set_gpr(4, node);
    g_set_gpr(5, frame + 0xC);
    g_call(EVAL_80136234);
    g_charge(5);
    uint32_t e = g_read32(frame + 0xC);
    g_set_gpr(4, e);
    uint32_t next = g_gpr(3);
    g_set_gpr(30, next);
    int flag = 0;
    if (e != 0) {
        g_charge(3);
        if (g_read32(e + 4) != 0) {
            g_charge(1);
            flag = 1;
        }
    }
    g_charge(2);
    uint32_t value;
    if (flag) {
        g_charge(2);
        g_set_gpr(3, g_read32(e + 4));
        g_call(CALL_8004ED44);
        g_charge(2);
        g_set_gpr(4, g_read32(frame + 8));
        g_call(CALL_80031CBC);
        g_charge(2);
        value = g_gpr(3) & 0xFF;
    } else {
        g_charge(1);
        value = 0;
    }
    g_charge(10);
    g_write32(out, value);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    load_reg(29, frame + 0x24);
    leave_frame(sp);
    G_RETURN(next);
}

// 80105680 (r3, node, out) -> the next node: for a node whose word at -0xC is 0x95
// (signed): next = 80136234 (r3, node, frame + 8); p = 80033A48 (800F05F0 (frame + 8));
// out = the low byte of 800339F0 (p) when p is not 0, else 0. Other nodes: out = 0 and
// the node itself is returned. Time: 10; 0x95: 2, 4, 1, 2, then 1 + call, 3 or 2; 2;
// other: 1, 3; 7 at the end. Frame 0x20, r31 at sp - 4 (= out), r30 at sp - 8 (= node,
// then next); temporary at frame + 8.
void Handler80105680(void) {
    uint32_t node = G_ARG(1), out = G_ARG(2);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, out);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, node);
    uint32_t next = node;
    if ((int32_t)g_read32(node - 0xC) == 0x95) {
        g_charge(2);
        g_set_gpr(5, frame + 8);
        g_call(EVAL_80136234);
        g_charge(4);
        next = g_gpr(3);
        g_set_gpr(30, next);
        g_set_gpr(3, frame + 8);
        g_call(CALL_800F05F0);
        g_charge(1);
        g_call(CALL_80033A48);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(1);
            g_call(CALL_800339F0);
            g_charge(3);
            g_write32(out, g_gpr(3) & 0xFF);
        } else {
            g_charge(2);
            g_write32(out, 0);
        }
        g_charge(2);
    } else {
        g_charge(1 + 3);
        g_write32(out, 0);
    }
    g_charge(7);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    leave_frame(sp);
    G_RETURN(next);
}

// 80107A7C (r3, node, out) -> the next node: next = 80136234 (r3, node, out); the
// single f1 of 801394D8 (out's word +0) is stored at out + 0 (stfs) and the kind 8 at
// out + 0xC. Float registers: as 801394D8 leaves them. Time: 7, 4, 11. Frame 0x10, r31
// at sp - 4 (= out), r30 at sp - 8 (= next, during the second call).
void Handler80107A7C(void) {
    uint32_t out = G_ARG(2);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    save_reg(30, frame + 8);
    g_call(EVAL_80136234);
    g_charge(4);
    uint32_t next = g_gpr(3);
    g_set_gpr(3, g_read32(out));
    g_set_gpr(30, next);
    g_call(CALL_801394D8);
    g_charge(11);
    g_write32(out, store_single_bits(g_fpr(1)));
    g_write32(out + 0xC, 8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    leave_frame(sp);
    G_RETURN(next);
}

// The start of 80109728 and 801097B0: 80106B20 (the word at node - 0xC); 8011C920 (r3...
// r4 = r3, frame + 8) fills frame + 8; next = 80136234 (r3, node, out). Frame `size`,
// r31 at sp - 4 (= out), r30 at sp - 8 (= node, then next), r29 at sp - 0xC (= r3).
// Time: 11, 3, 4.
static uint32_t handler_start(uint32_t size, uint32_t *next) {
    uint32_t r3in = G_ARG(0), node = G_ARG(1), out = G_ARG(2);
    g_charge(11);
    uint32_t sp = enter_frame(size), frame = sp - size;
    save_reg(31, frame + size - 4);
    g_set_gpr(31, out);
    save_reg(30, frame + size - 8);
    g_set_gpr(30, node);
    save_reg(29, frame + size - 0xC);
    g_set_gpr(29, r3in);
    g_set_gpr(3, g_read32(node - 0xC));
    g_call(CALL_80106B20);
    g_charge(3);
    g_set_gpr(4, r3in);
    g_set_gpr(5, frame + 8);
    g_call(CALL_8011C920);
    g_charge(4);
    g_set_gpr(3, r3in);
    g_set_gpr(4, node);
    g_set_gpr(5, out);
    g_call(EVAL_80136234);
    *next = g_gpr(3);
    g_set_gpr(30, *next);
    return sp;
}

static void handler_end(uint32_t sp, uint32_t size, uint32_t next) {
    uint32_t frame = sp - size;
    g_charge(9);
    load_reg(31, frame + size - 4);
    load_reg(30, frame + size - 8);
    load_reg(29, frame + size - 0xC);
    leave_frame(sp);
    G_RETURN(next);
}

// 80109728 (r3, node, out) -> the next node: the start above, then 80075844 (out, the
// word at +0x24 of the record at frame + 8, out): by its arguments an operation on out
// in place with a matrix or vector of that record (a guess). Time: 11, 3, 4, 6, 9.
// Frame 0x20.
void Handler80109728(void) {
    uint32_t next;
    uint32_t sp = handler_start(0x20, &next), frame = sp - 0x20;
    uint32_t out = g_gpr(31);
    g_charge(6);
    uint32_t m = g_read32(g_read32(frame + 8) + 0x24);
    g_set_gpr(3, out);
    g_set_gpr(5, out);
    g_set_gpr(4, m);
    g_call(CALL_80075844);
    handler_end(sp, 0x20, next);
}

// 801097B0 (r3, node, out) -> the next node: the start above, then 80078C84 (frame +
// 0xC, the word at +0x24 of the record at frame + 8) fills a temporary at frame + 0xC,
// and 8007579C (out, frame + 0xC, out). Time: 11, 3, 4, 5, 4, 9. Frame 0x70.
void Handler801097B0(void) {
    uint32_t next;
    uint32_t sp = handler_start(0x70, &next), frame = sp - 0x70;
    uint32_t out = g_gpr(31);
    g_charge(5);
    uint32_t m = g_read32(g_read32(frame + 8) + 0x24);
    g_set_gpr(3, frame + 0xC);
    g_set_gpr(4, m);
    g_call(CALL_80078C84);
    g_charge(4);
    g_set_gpr(3, out);
    g_set_gpr(5, out);
    g_set_gpr(4, frame + 0xC);
    g_call(CALL_8007579C);
    handler_end(sp, 0x70, next);
}

// 8010A170 (r3, node, out) -> the next node: x = the word at 803E7C78 (803E7C0C +
// 0x6C); for a node whose word at -0xC is 0x43 (signed): next = 80136234 (r3, node,
// out) and x becomes |x - out's word +0| (unsigned compare: x - w when x >= w, else
// w - x); other nodes: the node itself is returned. Then out + 0 = x and the kind 7 at
// out + 0xC. r6 = 803E7C0C during the call. Time: 12; 0x43: 1, 4, 2; above: 1; below:
// 1, 1; 11 at the end. Frame 0x10, r31 at sp - 4 (= x), r30 at sp - 8 (= out).
void Handler8010A170(void) {
    uint32_t node = G_ARG(1), out = G_ARG(2);
    g_charge(12);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    g_set_gpr(6, STATE_803E7C0C);
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, out);
    int32_t kind = (int32_t)g_read32(node - 0xC);
    uint32_t x = g_read32(STATE_803E7C0C + 0x6C);
    g_set_gpr(31, x);
    uint32_t next = node;
    if (kind == 0x43) {
        g_charge(1);
        g_call(EVAL_80136234);
        g_charge(4);
        uint32_t w = g_read32(out);
        next = g_gpr(3);
        if (x < w) {
            g_charge(2);
            x = w - x;
        } else {
            g_charge(2);
            x = x - w;
        }
    } else if (kind > 0x43) {
        g_charge(1);
    } else {
        g_charge(2);
    }
    g_charge(11);
    g_write32(out, x);
    g_write32(out + 0xC, 7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    leave_frame(sp);
    G_RETURN(next);
}

// 80111460 (r3, node, out) -> node: k = the word at node - 0xC; 80106B20 (k); 8011C920
// (r3... r4 = r3, frame + 8) fills frame + 8; w = the word at 8006C4CC (the word at
// frame + 8); value = 0, and when w is not 0: for k = 0x167, value = the low half of
// 80116BB4 (w); for other k, 8013756C (0x27, 0). out + 0 = value, kind 6 at out + 0xC.
// Time: 21, 3, 2, 3; w not 0: 2, then 1 + call, 2 (0x167) or 1, 3 + call; 20 at the
// end. Frame 0x30, r27-r31 saved at frame + 0x1C (stmw): r27 = r3, r28 = node, r29 =
// out, r30 = value (0 during the calls), r31 = k; temporary at frame + 8.
void Handler80111460(void) {
    uint32_t r3in = G_ARG(0), node = G_ARG(1), out = G_ARG(2);
    g_charge(21);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_regs_from(27, frame + 0x1C);
    g_set_gpr(28, node);
    g_set_gpr(27, r3in);
    g_set_gpr(29, out);
    g_set_gpr(30, 0);
    uint32_t k = g_read32(node - 0xC);
    g_set_gpr(31, k);
    g_set_gpr(3, k);
    g_call(CALL_80106B20);
    g_charge(3);
    g_set_gpr(4, r3in);
    g_set_gpr(5, frame + 8);
    g_call(CALL_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(frame + 8));
    g_call(GET_WORD4_8006C4CC);
    g_charge(3);
    uint32_t w = g_read32(g_gpr(3));
    g_set_gpr(3, w);
    uint32_t value = 0;
    if (w != 0) {
        g_charge(2);
        if ((int32_t)k == 0x167) {
            g_charge(1);
            g_call(CALL_80116BB4);
            g_charge(2);
            value = g_gpr(3) & 0xFFFF;
        } else {
            g_charge(1 + 3);
            g_set_gpr(3, 0x27);
            g_set_gpr(4, 0);
            g_call(ERROR_8013756C);
        }
    }
    g_charge(20);
    g_write32(out, value);
    g_write32(out + 0xC, 6);
    load_regs_from(27, frame + 0x1C);
    leave_frame(sp);
    G_RETURN(node);
}

// 80115664 (r3, node, out) -> the node after two arguments: a = 80136234 (r3, node,
// out); list = out's word +0 (the first argument's value); next = 80136234 (r3, a,
// out); key = out's word +0 (the second's); the list's first node is the word at list +
// 0, linked by +0; the first node whose word +0xC is key (unsigned) gives out + 0 = its
// word +0x10, none gives 0; kind 0x2C at out + 0xC. Time: 9, 5, 4; per node 2 for the
// test, 3, then 2 (found) or 1; 3, 1 more when found; 11 at the end. Frame 0x20, r31 at
// sp - 4 (= list during the second call), r30 at sp - 8 (= out), r29 at sp - 0xC
// (= r3). 80136234 is called twice: each call names its bl (g_call_from).
void Handler80115664(void) {
    uint32_t r3in = G_ARG(0), out = G_ARG(2);
    g_charge(9);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, out);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, r3in);
    g_call_from(EVAL_80136234, 0x80115684);
    g_charge(5);
    uint32_t list = g_read32(out);
    g_set_gpr(31, list);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, r3in);
    g_set_gpr(5, out);
    g_call_from(EVAL_80136234, 0x80115698);
    g_charge(4);
    uint32_t key = g_read32(out);
    uint32_t found = 0;
    uint32_t n = g_read32(list);
    for (;;) {
        g_charge(2);
        if (n == 0) break;
        g_charge(3);
        if (g_read32(n + 0xC) == key) {
            g_charge(2);
            found = n;
            break;
        }
        g_charge(1);
        n = g_read32(n);
    }
    g_charge(3);
    uint32_t value = 0;
    if (found != 0) {
        g_charge(1);
        value = g_read32(found + 0x10);
    }
    g_charge(11);
    g_write32(out, value);
    g_write32(out + 0xC, 0x2C);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    leave_frame(sp);
}

// 80115990 (r3, node, out) -> the next node: next = 80136234 (r3, node, out); then out
// + 0 = 1 << (the low byte of out's word +0) (slw: 0 for a shift of 32 or more) and kind
// 0x2C at out + 0xC. Time: 6, 13. Frame 0x10, r31 at sp - 4 (= out).
void Handler80115990(void) {
    uint32_t out = G_ARG(2);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, out);
    g_call(EVAL_80136234);
    g_charge(13);
    uint32_t shift = g_read32(out) & 0xFF;
    g_write32(out, (shift & 0x20) ? 0 : (1u << (shift & 0x1F)));
    g_write32(out + 0xC, 0x2C);
    load_reg(31, frame + 0xC);
    leave_frame(sp);
}

// 80115B68 (r3, node, out) -> node: k = the word at node - 0xC; 80106B20 (k); 8011C920
// (r3... r4 = r3, frame + 8) fills frame + 8; for k = 0xD5 (signed): out + 0 = the low
// half of 80058388 (the word at frame + 8), kind 6 at out + 0xC; other k: 8013756C
// (0x27, 0) and out is left. Time: 13, 3, 2; 0xD5: 2, 6; else 3, 1; 9 at the end.
// Frame 0x20, r31 at sp - 4 (= k), r30 at sp - 8 (= out), r29 at sp - 0xC (= node), r28
// at sp - 0x10 (= r3); temporary at frame + 8.
void Handler80115B68(void) {
    uint32_t r3in = G_ARG(0), node = G_ARG(1), out = G_ARG(2);
    g_charge(13);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, out);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, node);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, r3in);
    uint32_t k = g_read32(node - 0xC);
    g_set_gpr(31, k);
    g_set_gpr(3, k);
    g_call(CALL_80106B20);
    g_charge(3);
    g_set_gpr(4, r3in);
    g_set_gpr(5, frame + 8);
    g_call(CALL_8011C920);
    g_charge(2);
    if ((int32_t)k == 0xD5) {
        g_charge(2);
        g_set_gpr(3, g_read32(frame + 8));
        g_call(CALL_80058388);
        g_charge(6);
        g_write32(out, g_gpr(3) & 0xFFFF);
        g_write32(out + 0xC, 6);
    } else {
        g_charge(3);
        g_set_gpr(3, 0x27);
        g_set_gpr(4, 0);
        g_call(ERROR_8013756C);
        g_charge(1);
    }
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    leave_frame(sp);
    G_RETURN(node);
}

// 80115F74 (r3, node, out) -> the next node: for a node whose word at -0xC is 0xEA
// (signed): next = 80136234 (r3, node, frame + 8); p = 80033A48 (800F05F0 (frame + 8));
// when p is not 0, out + 0 = p's word +0x1C, which is then cleared; else out + 0 = 0;
// kind 6 at out + 0xC. Other nodes: 8013756C (0x27, 0), out is left and the node itself
// is returned. Time: 10; 0xEA: 2, 4, 1, 2, then 4 or 1, 5; other: 3, 1; 7 at the end.
// Frame 0x20, r31 at sp - 4 (= out), r30 at sp - 8 (= node, then next); temporary at
// frame + 8.
void Handler80115F74(void) {
    uint32_t node = G_ARG(1), out = G_ARG(2);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, out);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, node);
    uint32_t next = node;
    if ((int32_t)g_read32(node - 0xC) == 0xEA) {
        g_charge(2);
        g_set_gpr(5, frame + 8);
        g_call(EVAL_80136234);
        g_charge(4);
        next = g_gpr(3);
        g_set_gpr(30, next);
        g_set_gpr(3, frame + 8);
        g_call(CALL_800F05F0);
        g_charge(1);
        g_call(CALL_80033A48);
        g_charge(2);
        uint32_t p = g_gpr(3), value;
        if (p != 0) {
            g_charge(4);
            value = g_read32(p + 0x1C);
            g_write32(p + 0x1C, 0);
        } else {
            g_charge(1);
            value = 0;
        }
        g_charge(5);
        g_write32(out, value);
        g_write32(out + 0xC, 6);
    } else {
        g_charge(3);
        g_set_gpr(3, 0x27);
        g_set_gpr(4, 0);
        g_call(ERROR_8013756C);
        g_charge(1);
    }
    g_charge(7);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    leave_frame(sp);
    G_RETURN(next);
}

// 80116450 (r3, node, out) -> the node after two arguments: a = 80136234 (r3, node,
// out); the vector u at out (three singles) is kept at frame + 8; next = 80136234 (r3,
// a, out) leaves a second vector w at out; out + 0 = u.x * w.x + u.y * w.y + u.z * w.z
// (fmuls of the y terms, then two fmadds: a dot product) and kind 8 at out + 0xC.
// Float registers left: f0 = the result, f1 = w.x, f2 = u.x, f3 = w.z, f4 = u.z (all
// both halves). Time: 8, 10, 19. Frame 0x20, r31 at sp - 4 (= out), r30 at sp - 8
// (= r3); u at frame + 8. 80136234 is called twice: each call names its bl.
void DotHandler_80116450(void) {
    uint32_t r3in = G_ARG(0), out = G_ARG(2);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, out);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, r3in);
    g_call_from(EVAL_80136234, 0x8011646C);
    g_charge(10);
    uint32_t ux = g_read32(out);
    g_set_gpr(4, g_gpr(3));
    uint32_t uy = g_read32(out + 4);
    g_set_gpr(3, r3in);
    uint32_t uz = g_read32(out + 8);
    g_write32(frame + 8, ux);
    g_set_gpr(5, out);
    g_write32(frame + 0xC, uy);
    g_write32(frame + 0x10, uz);
    g_set_gpr(6, uy);
    g_call_from(EVAL_80136234, 0x80116494);
    g_charge(19);
    double f1 = load_single(frame + 0xC);
    double f0 = load_single(out + 4);
    double f2 = load_single(frame + 8);
    float t = g_single(f1 * f0);
    f1 = load_single(out);
    double f4 = load_single(frame + 0x10);
    double f3 = load_single(out + 8);
    t = g_fmadds((float)f2, (float)f1, t);
    t = g_fmadds((float)f4, (float)f3, t);
    g_write32(out, float_bits(t));
    g_write32(out + 0xC, 8);
    g_set_fpr_single(0, t);
    g_set_fpr_single(1, f1);
    g_set_fpr_single(2, f2);
    g_set_fpr_single(3, f3);
    g_set_fpr_single(4, f4);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    leave_frame(sp);
}

// ---------------------------------------------------------------------------------
// 8011BC18-8011CCB4: the evaluator's helpers

// 8011BC18 (r3, node, out) -> the next node: next = 80136234 (r3, node, frame + 8);
// e = the word at frame + 8; out + 0 = 8004ED44 (e's word +4) when e is not 0, else
// 8001520C (8022C350, 8022C378, 0x166) reports it and out + 0 = 0. Callers: 36 direct
// ones (800F8AF4 and on). Time: 8, 4; e: 2 + call, 1; none: 7 + call, 1; 9 at the end.
// Frame 0x20, r31 at sp - 4 (= out), r30 at sp - 8 (= next, from the second call on);
// temporary at frame + 8. The original clears cr1eq before 8001520C; so does this.
void EvalObject_8011BC18(void) {
    uint32_t out = G_ARG(2);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, out);
    g_set_gpr(5, frame + 8);
    save_reg(30, frame + 0x18);
    g_call(EVAL_80136234);
    g_charge(4);
    uint32_t e = g_read32(frame + 8);
    g_set_gpr(4, e);
    uint32_t next = g_gpr(3);
    g_set_gpr(30, next);
    uint32_t value;
    if (e != 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(e + 4));
        g_call(CALL_8004ED44);
        g_charge(1);
        value = g_gpr(3);
    } else {
        g_charge(7);
        g_set_gpr(3, 0x8022C350);
        g_set_gpr(4, 0x8022C378);
        g_set_gpr(5, 0x166);
        g_set_cr_bit(6, false);  // crclr 6 at 8011BC68: no float arguments
        g_call(REPORT_8001520C);
        g_charge(1);
        value = 0;
    }
    g_charge(9);
    g_write32(out, value);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    leave_frame(sp);
    G_RETURN(next);
}

// 8011BC94 (a, b, c): 801355BC (a, b, c); when the low byte of its result is 0,
// 8013756C (0x22, 0). r3 as the last callee leaves it. Callers: 8011BECC (in 8011BE5C),
// 8011C004 (in 8011BFC0). Time: 4, 2, 3 + call when 0, 5. Frame 0x10, no saved
// register.
void CheckOrError22_8011BC94(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_801355BC);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(3);
        g_set_gpr(3, 0x22);
        g_set_gpr(4, 0);
        g_call(ERROR_8013756C);
    }
    g_charge(5);
    leave_frame(sp);
}

// 8011BDC4 (r3, node, out) -> the next node: the word at frame + 8 = r3; when node's
// word +4 is 2 (signed), node = 8011BC18 (r3, node + 0xC, frame + 8) (which may set
// frame + 8); b = the low byte of node's word +0; next = 80136234 (r3, node + 0xC, out);
// 8011BCFC (b, the low byte of out's word +0, the word at frame + 8, out). Time: 13;
// 3 + call, 1 when 2; 6, 7, 9. Frame 0x20, r31 at sp - 4 (= r3, then b), r30 at sp - 8
// (= out), r29 at sp - 0xC (= node, then next).
void Handler8011BDC4(void) {
    uint32_t r3in = G_ARG(0), node = G_ARG(1), out = G_ARG(2);
    g_charge(13);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, r3in);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, out);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, node);
    g_write32(frame + 8, r3in);
    if ((int32_t)g_read32(node + 4) == 2) {
        g_charge(3);
        g_set_gpr(4, node + 0xC);
        g_set_gpr(5, frame + 8);
        g_call(EVAL_8011BC18);
        g_charge(1);
        node = g_gpr(3);
        g_set_gpr(29, node);
    }
    g_charge(6);
    uint32_t b = g_read32(node) & 0xFF;
    g_set_gpr(3, r3in);
    g_set_gpr(5, out);
    g_set_gpr(4, node + 0xC);
    g_set_gpr(31, b);
    g_call(EVAL_80136234);
    g_charge(7);
    uint32_t w = g_read32(out);
    uint32_t next = g_gpr(3);
    g_set_gpr(29, next);
    g_set_gpr(5, g_read32(frame + 8));
    g_set_gpr(3, b);
    g_set_gpr(6, out);
    g_set_gpr(4, w & 0xFF);
    g_call(CALL_8011BCFC);
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    leave_frame(sp);
    G_RETURN(next);
}

// 8011BFC0 and 8011C018 (a, kind, c, d, e, _, f): kind 0xB: `on_b` (c, d, a, f); kind
// 9: `on_9` (e, a, f); any other kind (signed compares): nothing. r3 as the callee
// leaves it, or as it came. Time: 6; 0xB: 5 + call, 1; else 2, then 4 + call for 9; 5.
// Frame 0x10, no saved register.
static void dispatch_b_or_9(uint32_t on_b, uint32_t on_9) {
    uint32_t a = G_ARG(0), c = G_ARG(2), d = G_ARG(3), e = G_ARG(4), f = G_ARG(5);
    int32_t kind = (int32_t)G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (kind == 0xB) {
        g_charge(5);
        g_set_gpr(3, c);
        g_set_gpr(4, d);
        g_set_gpr(5, a);
        g_set_gpr(6, f);
        g_call(on_b);
        g_charge(1);
    } else {
        g_charge(2);
        if (kind == 9) {
            g_charge(4);
            g_set_gpr(3, e);
            g_set_gpr(4, a);
            g_set_gpr(5, f);
            g_call(on_9);
        }
    }
    g_charge(5);
    leave_frame(sp);
}

// 8011BFC0: 8011BCFC for kind 0xB, 8011BC94 for kind 9. Callers: 8011C29C, 8011C3AC
// (in 8011C0F4).
void DispatchBor9_8011BFC0(void) { dispatch_b_or_9(CALL_8011BCFC, CALL_8011BC94); }

// 8011C018: 8011BD60 for kind 0xB, 8011BCC8 for kind 9. Caller: 8011C8E0 (in
// 8011C730).
void DispatchBor9_8011C018(void) { dispatch_b_or_9(CALL_8011BD60, CALL_8011BCC8); }

// 8011C94C (r3, node, out) -> what 80136234 returns: a = 8011BC18 (r3, node, frame + 8);
// 8011C90C (r3, the word at frame + 8); then 80136234 (r3, a, out). Time: 10, 4, 4, 8.
// Frame 0x20, r31 at sp - 4 (= out), r30 at sp - 8 (= a), r29 at sp - 0xC (= r3);
// temporary at frame + 8.
void Handler8011C94C(void) {
    uint32_t r3in = G_ARG(0), out = G_ARG(2);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, out);
    g_set_gpr(5, frame + 8);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, r3in);
    g_call(EVAL_8011BC18);
    g_charge(4);
    g_set_gpr(4, g_read32(frame + 8));
    uint32_t a = g_gpr(3);
    g_set_gpr(30, a);
    g_set_gpr(3, r3in);
    g_call(CALL_8011C90C);
    g_charge(4);
    g_set_gpr(3, r3in);
    g_set_gpr(4, a);
    g_set_gpr(5, out);
    g_call(EVAL_80136234);
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    leave_frame(sp);
}

// 8011C9B0 (r3, node, out) -> the node after two arguments: a = 80136234 (r3, node,
// out); next = 8011BC18 (r3, a, frame + 8); e = the word at frame + 8; out + 0 =
// 8006C4CC (e) when e is not 0 and 8006C4D4 (e) is 2, else 0; kind 0xB at out + 0xC.
// Time: 8, 5, 4; e = 0: 2; else 2 + call, 2, then 2 + call or 2; 11 at the end. Frame
// 0x20, r31 at sp - 4 (= r3, then next), r30 at sp - 8 (= out); temporary at frame + 8.
void Handler8011C9B0(void) {
    uint32_t r3in = G_ARG(0), out = G_ARG(2);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, r3in);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, out);
    g_call(EVAL_80136234);
    g_charge(5);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, r3in);
    g_set_gpr(5, frame + 8);
    g_call(EVAL_8011BC18);
    g_charge(4);
    uint32_t e = g_read32(frame + 8);
    uint32_t next = g_gpr(3);
    g_set_gpr(31, next);
    uint32_t value;
    if (e == 0) {
        g_charge(2);
        value = 0;
    } else {
        g_charge(2);
        g_set_gpr(3, e);
        g_call(GET_WORD0_8006C4D4);
        g_charge(2);
        if (g_gpr(3) == 2) {
            g_charge(2);
            g_set_gpr(3, g_read32(frame + 8));
            g_call(GET_WORD4_8006C4CC);
            value = g_gpr(3);
        } else {
            g_charge(2);
            value = 0;
        }
    }
    g_charge(11);
    g_write32(out, value);
    g_write32(out + 0xC, 0xB);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    leave_frame(sp);
    G_RETURN(next);
}

// 8011CB64 and 8011CCB4 (r3, node, out) -> the next node: next = 80136234 (r3, node,
// frame + 8) leaves a result record at frame + 8 (value +0, kind +0xC); n = its value
// truncated to an integer (fctiwz, through frame + 0x18) when the kind is 8 (signed),
// else its word; then `callee` (out, the low byte of n). Float registers: on kind 8,
// f0 = the conversion (first half) over the loaded single (second half) during the
// call, then as the callee leaves them. Time: 8, 5, then 5 (kind 8) or 1, 2, 8. Frame
// 0x30, r31 at sp - 4 (= out), r30 at sp - 8 (= next, from the second call on); the
// record at frame + 8, the conversion's two words at frame + 0x18.
static void eval_byte_then(uint32_t callee) {
    uint32_t out = G_ARG(2);
    g_charge(8);
    uint32_t sp = enter_frame(0x30), frame = sp - 0x30;
    save_reg(31, frame + 0x2C);
    g_set_gpr(31, out);
    g_set_gpr(5, frame + 8);
    save_reg(30, frame + 0x28);
    g_call(EVAL_80136234);
    g_charge(5);
    uint32_t kind = g_read32(frame + 0x14);
    uint32_t next = g_gpr(3);
    g_set_gpr(30, next);
    g_set_gpr(3, out);
    uint32_t n;
    if ((int32_t)kind == 8) {
        g_charge(5);
        double x = load_single(frame + 8);
        uint64_t bits = fctiwz_bits(x);
        g_set_fpr_single(0, x);
        g_set_fpr(0, double_from_bits(bits));
        g_write32(frame + 0x18, (uint32_t)(bits >> 32));
        g_write32(frame + 0x1C, (uint32_t)bits);
        n = g_read32(frame + 0x1C);
    } else {
        g_charge(1);
        n = g_read32(frame + 8);
    }
    g_charge(2);
    g_set_gpr(4, n & 0xFF);
    g_call(callee);
    g_charge(8);
    load_reg(31, frame + 0x2C);
    load_reg(30, frame + 0x28);
    leave_frame(sp);
    G_RETURN(next);
}

// 8011CB64: then 8003AE18 (out, n). Caller: 8011D90C (in 8011D89C).
void EvalByteThen8003AE18_8011CB64(void) { eval_byte_then(CALL_8003AE18); }

// 8011CCB4: then 8003AEA0 (out, n). Caller: 8011DA14 (in 8011D9B0).
void EvalByteThen8003AEA0_8011CCB4(void) { eval_byte_then(CALL_8003AEA0); }
