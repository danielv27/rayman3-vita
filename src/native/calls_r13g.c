// Round 13 batch g: short functions of 8011D878-8013A9C0 that call other game functions.
//
// Most of them (8011D878-801326F0, 80135864) have the shape (ctx, p) -> p': p points
// into a stream of words, the word at p - 0xC is a number that tells several of these
// functions apart (an opcode, by the look of the compares on it), and 80136234 (ctx, p,
// &out) is called to take the next item of the stream into a 0x10-byte record in the
// caller's frame (a word value at +0, a type at +0xC; type 8 is read as a single by
// 80124364 and 8012CEF0) and returns the position after it. That this is a script
// interpreter taking a command's arguments is a guess from that shape; what each
// command does in the game is not known beyond what the code shows. The others: 8013666C
// runs 80136424 and its two follow-ups in a loop; 80137E68 finds two nodes in a linked
// list; 80139B04 allocates and fills a 0x188-byte record; the rest pass their arguments
// on to one or two callees.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks, as the generated code charges them (tools/blocks.py); each block with a call
// is charged before the call, the callee passes its own time; `mtlr` counts 2,
// `mulli` 3, `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers); "no direct caller" means the function is reached through
// a pointer only.
//
// Frames: every function here that calls others builds its original's frame around its
// calls, on every path: the back chain at sp - size, the return address g_lr() at sp + 4,
// each register the original saves written to its slot, r1 at the frame during the
// calls, each callee-saved register holding during a call what the original has in it,
// and the records whose address goes to a callee at the original's place; at the end the
// saved registers are loaded back from their slots and r1 is put back. Every call names
// its call site (g_call_from). r3 is left as the original leaves it on every path, so
// these are declared INT.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    TAKE_8011C920 = 0x8011C920,         // Pending805D9258_Take (byte, ctx, &out) (native)
    TABLE_BYTE4_80106B74 = 0x80106B74,  // Table8022A248_Byte4 (n) -> byte (native)
    NEXT_ITEM_80136234 = 0x80136234,    // (ctx, p, &record) -> next p: takes one item
    RECORDS8C_SET_80033398 = 0x80033398,  // Records8C_SetByte8BAndFlags (native)
    CLEAR_BYTE30_80073D64 = 0x80073D64,   // ClearByte30SetWord28Minus2 (native)
    SET_FLAG30_80073D48 = 0x80073D48,     // SetFlag30AndMinus2 (native)
    FIELD0C_OR_ZERO_8004ED44 = 0x8004ED44,  // GetField0COrZero (native)
    GET_WORD4_8006C4CC = 0x8006C4CC,    // (p) -> the word at p + 4 (native)
    GET_WORD0_8006C4D4 = 0x8006C4D4,    // (p) -> the word at p (native)
    READ_WORD0_800FF5F8 = 0x800FF5F8,   // ReadWord0_800FF5F8 (native)
    MAYBE_RESET_8011EF04 = 0x8011EF04,  // MaybeReset_8011EF04 (native)
    KEY_TABLE4_SET_8011F914 = 0x8011F914,  // KeyTable4_Set_8011F914 (native)
    SET_WORDS_80512870_80140550 = 0x80140550,  // (a, b, c) (native)
    SET_WORDS_80512B18_80140564 = 0x80140564,  // (a, b, c) (native)
    COPY_TO_80512B24_80140578 = 0x80140578,    // (&three words) (native)
    GET_FIELD2C_80090048 = 0x80090048,  // (p) -> the word at p + 0x2C (native)
    SET_FIELD2C_800919C0 = 0x800919C0,  // (p, v) (native)
    GET_WORDF8_80123C98 = 0x80123C98,   // (p) -> the word at p + 0xF8 (native)
    SET_WORDF8_80123C90 = 0x80123C90,   // (p, v) (native)
    ENTRY_AFTER_BLOCK_801206D4 = 0x801206D4,  // EntryAfterBlockCached_801206D4 (native)
    CALL_8011BC18 = 0x8011BC18,         // (ctx, p, &out) -> next p, not native
    VALUE_BY_TYPE_800F05F0 = 0x800F05F0,  // ValueByType_800F05F0 (&record) (native)
    CALL_80027054 = 0x80027054,         // (value, a, 10), not native
    CALL_WITH_TEMP_80096A54 = 0x80096A54,  // CallWithTemp_80096A54 (native)
    GET_FIELD00_8004AC4C = 0x8004AC4C,  // (p) -> the word at p (native)
    CALL_8007FADC = 0x8007FADC,         // (p, b), not native
    GET_FIELD30_80093790 = 0x80093790,  // (p) -> the word at p + 0x30 (native)
    SET_FIELD30_80093788 = 0x80093788,  // (p, v) (native)
    SET_WORDS230_80074D40 = 0x80074D40,  // Table8042F620_SetWords230Four (native)
    RESET_LIST_80138140 = 0x80138140,   // ResetListValues_80138140 (native)
    SET_FLOAT_805D92A8_80139480 = 0x80139480,  // (f1) (native)
    SET_FLOAT_805D92AC_80139488 = 0x80139488,  // (f1) (native)
    SET_BYTE1C_80123C4C = 0x80123C4C,   // (p, byte) (native)
    CALL_80073E18 = 0x80073E18,         // not native
    MARK_SLOTS_80073E88 = 0x80073E88,   // MarkSlots_80073E88 (native)
    REPORT_8013756C = 0x8013756C,       // (code, 0): called on an unknown command (code
                                        // 0x27) or a failed item (code 0xA); not native
    STORE_BYTE37_80123C54 = 0x80123C54,  // (p, byte) (native)
    SET_WORD_805D9224_80113024 = 0x80113024,  // (v) (native)
    SET_STATE_800360DC = 0x800360DC,    // SetStateResetPairs_800360DC (n) (native)
    APPEND_ENTRY_80131DA4 = 0x80131DA4,  // Table80502578_AppendEntry (n, &three words)
    CALL_801355BC = 0x801355BC,         // (word, ctx) -> byte, not native
    STEP_80136424 = 0x80136424,         // (ctx, p) -> flags, not native
    SELECT_IF_BELOW_80136610 = 0x80136610,  // SelectEntryIfBelowCount (p) (native)
    SELECT_AND_RUN_8013652C = 0x8013652C,   // SelectAndRun_8013652C (ctx, p) (native)
    PUSH_STATE_80032D0C = 0x80032D0C,   // PushStateAndSet_80032D0C (n) (native)
    POP_STATE_80032D50 = 0x80032D50,    // PopState_80032D50 (native)
    CALL_80137818 = 0x80137818,         // not native
    ALLOC_8006D044 = 0x8006D044,        // (size, 1) -> p, not native
    CLEAR_HALF5A_8013A070 = 0x8013A070,  // ClearHalf5ABit0_8013A070 (native)
    SET_HALF5A_8013A080 = 0x8013A080,   // SetHalf5ABit1_8013A080 (native)
    RESET_RECORDS48_8013A2A0 = 0x8013A2A0,  // ResetRecords48_8013A2A0 (native)
    CALL_8006D160 = 0x8006D160,         // (&word, 1), not native
    CALL_80154A94 = 0x80154A94,         // not native
    NODES_801393DC = 0x801393DC,        // in this batch

    WORD_805D9278 = 0x805D9278,         // r13 - 0x5D08: set by 8011F984 command 0xE
    COUNT_805D927C = 0x805D927C,        // r13 - 0x5D04: a count of entries at 80506130
    WORD_805D9220 = 0x805D9220,         // r13 - 0x5D60
    FLAG_805D92A1 = 0x805D92A1,         // r13 - 0x5CDF: a byte cleared before each step
    TABLE_80506130 = 0x80506130,        // words, indexed by COUNT_805D927C
    TABLE_80502578 = 0x80502578,        // 0x554-byte entries
    TENTH_805DB6FC = 0x805DB6FC,        // the single 0.1 (r2 - 0x62E4)
    BIAS_805DB680 = 0x805DB680,         // the double 2^52 + 2^31 (r2 - 0x6360)
    ZERO_805DB798 = 0x805DB798,         // the single 0.0 (r2 - 0x6248)
    TENTH_805DB79C = 0x805DB79C,        // the single 0.1 (r2 - 0x6244)
    EIGHT_TENTHS_805DB7A0 = 0x805DB7A0, // the single 0.8 (r2 - 0x6240)
    SINGLE_805D9300 = 0x805D9300,       // r13 - 0x5C80: a single copied into new records
    WORD_805D9304 = 0x805D9304,         // r13 - 0x5C7C: a word copied into new records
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

// lfd: the two words at addr, high first.
static double load_double(uint32_t addr) {
    return double_from_bits(((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4));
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

// slw: shifts of 32 to 63 give 0 (the amount is the low six bits).
static uint32_t slw(uint32_t value, uint32_t amount) {
    amount &= 0x3F;
    return amount >= 32 ? 0 : value << amount;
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

// 80136234 (ctx, p, out): one item of the stream taken into the record at out; returns
// the position after it.
static uint32_t next_item(uint32_t ctx, uint32_t p, uint32_t out, uint32_t site) {
    g_set_gpr(3, ctx);
    g_set_gpr(4, p);
    g_set_gpr(5, out);
    g_call_from(NEXT_ITEM_80136234, site);
    return g_gpr(3);
}

// ---------------------------------------------------------------------------------
// Commands that take items from the stream

// 8011D878 (ctx, p) -> 80136234 (ctx, p, frame + 8): takes one item and drops it.
// Frame 0x20, nothing saved. No direct caller. Time: 5, 5.
void SkipItem_8011D878(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x20);
    g_set_gpr(5, sp - 0x20 + 8);
    g_call_from(NEXT_ITEM_80136234, 0x8011D888);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8011E628 (ctx, p) -> next p: op = the word at p - 0xC (signed); 80106B74 (op), then
// 8011C920 (its result, ctx, frame + 8) and one item into frame + 0xC; for op 0x75 and
// 0x76, 80033398 (the word at frame + 8, the item's low half, 1 for 0x75 / 0 for 0x76).
// Frame 0x30: r31 (op) at +0x2C, r30 (p, then the next p) at +0x28, r29 (ctx) at +0x24.
// No direct caller. Time: 11, 3, 4, 5, then 0x76: 3, 2; above: 1, 1; 0x75: 1, 2, 3, 2;
// below: 1, 2, 1, 1; then 8.
void ScriptOp75_76_8011E628(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    g_set_gpr(30, p);
    save_reg(29, f + 0x24);
    g_set_gpr(29, ctx);
    int32_t op = (int32_t)g_read32(p - 0xC);
    g_set_gpr(31, (uint32_t)op);
    g_set_gpr(3, (uint32_t)op);
    g_call_from(TABLE_BYTE4_80106B74, 0x8011E650);
    g_charge(3);
    g_set_gpr(4, ctx);
    g_set_gpr(5, f + 8);
    g_call_from(TAKE_8011C920, 0x8011E65C);
    g_charge(4);
    uint32_t next = next_item(ctx, p, f + 0xC, 0x8011E66C);
    g_charge(5);
    uint32_t value = g_read32(f + 0xC);
    g_set_gpr(30, next);
    g_set_gpr(4, value & 0xFFFF);
    if (op == 0x76) {
        g_charge(3);
        g_set_gpr(3, g_read32(f + 8));
        g_set_gpr(5, 0);
        g_call_from(RECORDS8C_SET_80033398, 0x8011E6B0);
        g_charge(2);
    } else if (op > 0x76) {
        g_charge(1 + 1);
    } else if (op >= 0x75) {
        g_charge(1 + 2 + 3);
        g_set_gpr(3, g_read32(f + 8));
        g_set_gpr(5, 1);
        g_call_from(RECORDS8C_SET_80033398, 0x8011E69C);
        g_charge(2);
    } else {
        g_charge(1 + 2 + 1 + 1);
    }
    g_set_gpr(3, next);
    g_charge(8);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    g_set_gpr(1, sp);
}

// 8011EE18 (ctx, p) -> next p: one item into frame + 8; op = the word at p - 0xC
// (signed): 0x44: 80073D64 (the item's word), 0x45: 80073D48 (the item's word), any
// other: nothing. Frame 0x20: r31 (op) at +0x1C, r30 (the next p) at +0x18. No direct
// caller. Time: 8, 4, then 0x45: 2; above: 1; 0x44: 1, 2, 2, 1; below: 1, 2, 1; then 8.
void ScriptOp44_45_8011EE18(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), f = sp - 0x20;
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    int32_t op = (int32_t)g_read32(p - 0xC);
    g_set_gpr(31, (uint32_t)op);
    uint32_t next = next_item(ctx, p, f + 8, 0x8011EE34);
    g_charge(4);
    uint32_t value = g_read32(f + 8);
    g_set_gpr(30, next);
    if (op == 0x45) {
        g_charge(2);
        g_set_gpr(3, value);
        g_call_from(SET_FLAG30_80073D48, 0x8011EE68);
    } else if (op > 0x45) {
        g_charge(1);
    } else if (op >= 0x44) {
        g_charge(1 + 2 + 2);
        g_set_gpr(3, value);
        g_call_from(CLEAR_BYTE30_80073D64, 0x8011EE5C);
        g_charge(1);
    } else {
        g_charge(1 + 2 + 1);
    }
    g_charge(8);
    g_set_gpr(3, next);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    g_set_gpr(1, sp);
}

// 8011EF5C (ctx, p) -> next p: one item into frame + 8; when its word is 0, a second
// item (into frame + 8 again) and its position returned. Otherwise o = 8004ED44 (the
// word at item + 4); r = 800FF5F8 (the word at 8006C4CC (o) + 0xC); a second item; then
// 8011EF04 (the word at r + 4, the second item's word, flag), flag being 1 when o is not
// ctx or the byte at r + 0x14 is 0, else 0. Frame 0x30: r31..r28 at +0x2C..+0x20; r28 =
// ctx, r29 = the position after the first item, r30 = o then the next p, r31 = r. No
// direct caller. Time: 10, 4, then word 0: 4, 1; else 2, 2, 2, 5, 6, then o != ctx: 1,
// 2; o == ctx, byte not 0: 3, 2; byte 0: 3, 1, 2; then 1; then 9.
void ScriptOp_8011EF5C(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    save_reg(29, f + 0x24);
    save_reg(28, f + 0x20);
    g_set_gpr(28, ctx);
    uint32_t after = next_item(ctx, p, f + 8, 0x8011EF80);
    g_charge(4);
    uint32_t item = g_read32(f + 8);
    g_set_gpr(29, after);
    if (item == 0) {
        g_charge(4);
        next_item(ctx, after, f + 8, 0x8011EFA0);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(item + 4));
        g_call_from(FIELD0C_OR_ZERO_8004ED44, 0x8011EFAC);
        uint32_t o = g_gpr(3);
        g_charge(2);
        g_set_gpr(30, o);
        g_call_from(GET_WORD4_8006C4CC, 0x8011EFB4);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
        g_call_from(READ_WORD0_800FF5F8, 0x8011EFBC);
        uint32_t r = g_gpr(3);
        g_charge(5);
        g_set_gpr(31, r);
        uint32_t next = next_item(ctx, after, f + 8, 0x8011EFD0);
        g_charge(6);
        g_set_gpr(30, next);
        uint32_t a = g_read32(r + 4);
        uint32_t b = g_read32(f + 8);
        uint32_t flag;
        if (o != ctx) {
            g_charge(1);
            flag = 1;
        } else {
            g_charge(3);
            if (g_read8(r + 0x14) != 0) {
                flag = 0;
            } else {
                g_charge(1);
                flag = 1;
            }
        }
        g_charge(2);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_set_gpr(5, flag);
        g_call_from(MAYBE_RESET_8011EF04, 0x8011F000);
        g_charge(1);
        g_set_gpr(3, next);
    }
    g_charge(9);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    load_reg(28, f + 0x20);
    g_set_gpr(1, sp);
}

// The start of 8011F0D8 and 8011F158 (ctx, p): r = 800FF5F8 (the word at 8006C4CC (ctx)
// + 0xC), then one item into frame + 8. Frame 0x30: r31 (r) at +0x2C, r30 (p, then the
// next p) at +0x28, r29 (ctx) at +0x24. Time: 9, 2, 5. Returns the next p; *r_out = r.
static uint32_t record_then_item(uint32_t base, uint32_t ctx, uint32_t p, uint32_t f,
                                 uint32_t *r_out) {
    g_charge(9);
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    g_set_gpr(30, p);
    save_reg(29, f + 0x24);
    g_set_gpr(29, ctx);
    g_call_from(GET_WORD4_8006C4CC, base + 0x20);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call_from(READ_WORD0_800FF5F8, base + 0x28);
    uint32_t r = g_gpr(3);
    g_charge(5);
    g_set_gpr(31, r);
    *r_out = r;
    return next_item(ctx, p, f + 8, base + 0x3C);
}

// 8011F0D8 (ctx, p) -> next p: r as in record_then_item, one item; then 8011EF04 (the
// word at r + 4, the item's word, 1 when the byte at r + 0x14 is 0 else 0). No direct
// caller. Time: 9, 2, 5, 8, 9.
void ScriptOp_8011F0D8(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30, r;
    uint32_t next = record_then_item(0x8011F0D8, ctx, p, f, &r);
    g_charge(8);
    uint8_t byte = g_read8(r + 0x14);
    g_set_gpr(30, next);
    g_set_gpr(3, g_read32(r + 4));
    g_set_gpr(4, g_read32(f + 8));
    g_set_gpr(5, byte == 0 ? 1 : 0);
    g_call_from(MAYBE_RESET_8011EF04, 0x8011F134);
    g_charge(9);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    g_set_gpr(1, sp);
}

// 8011F158 (ctx, p) -> next p: r as in record_then_item, one item; then 8011EF04 (the
// word at r + 8, the item's word, the byte at r + 0x14). No direct caller. Time: 9, 2,
// 5, 6, 9.
void ScriptOp_8011F158(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30, r;
    uint32_t next = record_then_item(0x8011F158, ctx, p, f, &r);
    g_charge(6);
    g_set_gpr(3, g_read32(r + 8));
    g_set_gpr(4, g_read32(f + 8));
    g_set_gpr(30, next);
    g_set_gpr(5, g_read8(r + 0x14));
    g_call_from(MAYBE_RESET_8011EF04, 0x8011F1AC);
    g_charge(9);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    g_set_gpr(1, sp);
}

// 8011F1D0 (ctx, p) -> next p: r = 800FF5F8 (the word at 8006C4CC (ctx) + 0xC); two
// items a and b; then 8011EF04 (the word at r + 4, a, 0) and 8011EF04 (the word at
// r + 8, b, 0). Frame 0x30: r31..r28 at +0x2C..+0x20; r30 = ctx then the next p, r28 =
// p then the positions, r29 = a, r31 = r. No direct caller. Time: 10, 2, 5, 6, 6, 4, 10.
void ScriptOp_8011F1D0(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    g_set_gpr(30, ctx);
    save_reg(29, f + 0x24);
    save_reg(28, f + 0x20);
    g_set_gpr(28, p);
    g_call_from(GET_WORD4_8006C4CC, 0x8011F1F4);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call_from(READ_WORD0_800FF5F8, 0x8011F1FC);
    uint32_t r = g_gpr(3);
    g_charge(5);
    g_set_gpr(31, r);
    uint32_t after = next_item(ctx, p, f + 8, 0x8011F210);
    g_charge(6);
    g_set_gpr(28, after);
    uint32_t a = g_read32(f + 8);
    g_set_gpr(29, a);
    uint32_t next = next_item(ctx, after, f + 8, 0x8011F228);
    g_charge(6);
    g_set_gpr(30, next);
    uint32_t b = g_read32(f + 8);
    g_set_gpr(28, b);
    g_set_gpr(3, g_read32(r + 4));
    g_set_gpr(4, a);
    g_set_gpr(5, 0);
    g_call_from(MAYBE_RESET_8011EF04, 0x8011F240);
    g_charge(4);
    g_set_gpr(3, g_read32(r + 8));
    g_set_gpr(4, b);
    g_set_gpr(5, 0);
    g_call_from(MAYBE_RESET_8011EF04, 0x8011F250);
    g_charge(10);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    load_reg(28, f + 0x20);
    g_set_gpr(1, sp);
}

// 8011F984 (ctx, p) -> next p: op = the word at p - 0xC (signed); 80106B74 (op), then
// 8011C920 (its result, ctx, frame + 8). Op 0xE: one item into frame + 0xC, its word
// stored at 805D9278; when not 0, 8011F914 (the word at 8006C4CC (the word at frame +
// 8), the word at 805D9278, 0). Op 0xF: one item; 8011F914 (the word at 8006C4CC (the
// word at frame + 8), the word at 805D9278, the item's word sign-extended from 16 bits).
// Other ops: p returned. Frame 0x30: r31 (op, then the half for 0xF) at +0x2C, r30 (p,
// then the next p) at +0x28, r29 (ctx) at +0x24. No direct caller. Time: 11, 3, 2, then
// 0xF: 4, 6, 4; above: 1; 0xE: 1, 2, 4, 5, then (word not 0) 2, 4, 1; below: 1, 2, 1;
// then 9.
void ScriptOpE_F_8011F984(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    g_set_gpr(30, p);
    save_reg(29, f + 0x24);
    g_set_gpr(29, ctx);
    int32_t op = (int32_t)g_read32(p - 0xC);
    g_set_gpr(31, (uint32_t)op);
    g_set_gpr(3, (uint32_t)op);
    g_call_from(TABLE_BYTE4_80106B74, 0x8011F9AC);
    g_charge(3);
    g_set_gpr(4, ctx);
    g_set_gpr(5, f + 8);
    g_call_from(TAKE_8011C920, 0x8011F9B8);
    g_charge(2);
    uint32_t result = p;
    if (op == 0xF) {
        g_charge(4);
        uint32_t next = next_item(ctx, p, f + 0xC, 0x8011FA20);
        g_charge(6);
        uint32_t value = g_read32(f + 0xC);
        g_set_gpr(4, next);
        g_set_gpr(3, g_read32(f + 8));
        g_set_gpr(30, next);
        int32_t half = (int16_t)value;
        g_set_gpr(31, (uint32_t)half);
        g_call_from(GET_WORD4_8006C4CC, 0x8011FA38);
        g_charge(4);
        g_set_gpr(3, g_read32(g_gpr(3)));
        g_set_gpr(5, (uint32_t)half);
        g_set_gpr(4, g_read32(WORD_805D9278));
        g_call_from(KEY_TABLE4_SET_8011F914, 0x8011FA48);
        result = next;
    } else if (op > 0xF) {
        g_charge(1);
    } else if (op >= 0xE) {
        g_charge(1 + 2 + 4);
        uint32_t next = next_item(ctx, p, f + 0xC, 0x8011F9E0);
        g_charge(5);
        uint32_t value = g_read32(f + 0xC);
        g_set_gpr(30, next);
        g_write32(WORD_805D9278, value);
        if (value != 0) {
            g_charge(2);
            g_set_gpr(3, g_read32(f + 8));
            g_call_from(GET_WORD4_8006C4CC, 0x8011F9FC);
            g_charge(4);
            g_set_gpr(3, g_read32(g_gpr(3)));
            g_set_gpr(5, 0);
            g_set_gpr(4, g_read32(WORD_805D9278));
            g_call_from(KEY_TABLE4_SET_8011F914, 0x8011FA0C);
            g_charge(1);
        }
        result = next;
    } else {
        g_charge(1 + 2 + 1);
    }
    g_charge(9);
    g_set_gpr(3, result);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    g_set_gpr(1, sp);
}

// 801200A8 (ctx, p) -> next p: op = the word at p - 0xC (signed); a, b = two items'
// words sign-extended from 16 bits, c = a third's the same way (not taken for op 0x3A:
// c = 0). Op 0x3A and 0x3D: 80140550 (a, b, c) and 80140564 (a, b, c); 0x3E: 80140550
// alone; 0x3F: 80140564 alone. Frame 0x30, r26-r31 saved at +0x18 (stmw): r26 = ctx,
// r27 = c, r28 = b, r29 = a, r30 = op, r31 = the next p. No direct caller. Time: 18, 7,
// 7, then op not 0x3A: 4, 4; then 0x3A: 2, 4, 4, 1; 0x3D: 2, 2, 4, 4, 1; 0x3E: 2, 2, 2,
// 4, 1; 0x3F: 2, 2, 2, 2, 4; other: 2, 2, 2, 2; then 17.
void ScriptOp3A_3F_801200A8(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(18);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_regs_from(26, f + 0x18);
    g_set_gpr(26, ctx);
    int32_t op = (int32_t)g_read32(p - 0xC);
    g_set_gpr(30, (uint32_t)op);
    uint32_t pos = next_item(ctx, p, f + 8, 0x801200C4);
    g_charge(7);
    int32_t a = (int16_t)g_read32(f + 8);
    g_set_gpr(29, (uint32_t)a);
    pos = next_item(ctx, pos, f + 8, 0x801200E0);
    g_charge(7);
    int32_t b = (int16_t)g_read32(f + 8);
    int32_t c = 0;
    g_set_gpr(27, 0);
    g_set_gpr(31, pos);
    g_set_gpr(28, (uint32_t)b);
    if (op != 0x3A) {
        g_charge(4);
        pos = next_item(ctx, pos, f + 8, 0x8012010C);
        g_charge(4);
        c = (int16_t)g_read32(f + 8);
        g_set_gpr(31, pos);
        g_set_gpr(27, (uint32_t)c);
    }
    bool first = false, second = false;
    uint32_t site1 = 0, site2 = 0;
    if (op == 0x3A) {
        g_charge(2);
        first = second = true;
    } else if (op == 0x3D) {
        g_charge(2 + 2);
        first = second = true;
    } else if (op == 0x3E) {
        g_charge(2 + 2 + 2);
        first = true;
    } else if (op == 0x3F) {
        g_charge(2 + 2 + 2 + 2);
        second = true;
    } else {
        g_charge(2 + 2 + 2 + 2);
    }
    if (first && second) {
        site1 = 0x8012013C;
        site2 = 0x8012014C;
    } else {
        site1 = 0x80120168;
        site2 = 0x80120184;
    }
    if (first) {
        g_charge(4);
        g_set_gpr(3, (uint32_t)a);
        g_set_gpr(4, (uint32_t)b);
        g_set_gpr(5, (uint32_t)c);
        g_call_from(SET_WORDS_80512870_80140550, site1);
    }
    if (second) {
        g_charge(4);
        g_set_gpr(3, (uint32_t)a);
        g_set_gpr(4, (uint32_t)b);
        g_set_gpr(5, (uint32_t)c);
        g_call_from(SET_WORDS_80512B18_80140564, site2);
    }
    if (first)
        g_charge(1);
    g_charge(17);
    g_set_gpr(3, pos);
    load_regs_from(26, f + 0x18);
    g_set_gpr(1, sp);
}

// 80120230 (ctx, p) -> next p: one item into frame + 0x14; its three words copied to
// frame + 8, each read as a single, multiplied by 0.1 (fmuls) and stored back; then
// 80140578 (frame + 8). Floats left: f3 = 0.1, f2, f1, f0 = the three products (all
// singles). Frame 0x30: r31 (the next p) at +0x2C. No direct caller. Time: 6, 19, 7.
void ScriptOpScaledVector_80120230(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    uint32_t next = next_item(ctx, p, f + 0x14, 0x80120244);
    g_charge(19);
    uint32_t w0 = g_read32(f + 0x14);
    g_set_gpr(31, next);
    uint32_t w1 = g_read32(f + 0x18);
    uint32_t w2 = g_read32(f + 0x1C);
    g_write32(f + 8, w0);
    double k = load_single(TENTH_805DB6FC);
    g_write32(f + 0xC, w1);
    double x0 = load_single(f + 8);
    double x1 = load_single(f + 0xC);
    float p0 = g_single(k * x0);
    g_write32(f + 0x10, w2);
    float p1 = g_single(k * x1);
    double x2 = load_single(f + 0x10);
    g_write32(f + 8, float_bits(p0));
    float p2 = g_single(k * x2);
    g_write32(f + 0xC, float_bits(p1));
    g_write32(f + 0x10, float_bits(p2));
    g_set_fpr_single(3, k);
    g_set_fpr_single(2, p0);
    g_set_fpr_single(1, p1);
    g_set_fpr_single(0, p2);
    g_set_gpr(3, f + 8);
    g_set_gpr(4, w1);
    g_set_gpr(5, w0);
    g_call_from(COPY_TO_80512B24_80140578, 0x80120290);
    g_charge(7);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    g_set_gpr(1, sp);
}

// The end of 8012041C and 801205D4: mode 2 becomes 1 when the bit is clear in value and
// 0 when set; then mode 1 sets the bit, mode 0 clears it, any other leaves it. Charges
// the blocks from the mode compare to the call that follows (before it).
static uint32_t apply_bit_mode(uint32_t value, uint32_t bit, int32_t *mode) {
    g_charge(3);
    if (*mode == 2) {
        g_charge(3);
        *mode = (value & bit) == 0 ? 1 : 0;
    }
    g_charge(2);
    if (*mode == 1) {
        g_charge(1);
        value |= bit;
    } else if (*mode > 1) {
        g_charge(1);
    } else if (*mode >= 0) {
        g_charge(1 + 2 + 2);
        value &= ~bit;
    } else {
        g_charge(1 + 2 + 1);
    }
    return value;
}

// 8012041C (ctx, p) -> next p: three items: obj, n, mode. When obj is not 0 and n is
// 0..31 (signed), the bit 1 << n of the word at obj + 0x2C (80090048 / 800919C0) is set
// (mode 1), cleared (mode 0), toggled (mode 2) or left (other modes; 800919C0 is called
// all the same). Frame 0x30: r31..r28 at +0x2C..+0x20; r28 = ctx, then mode; r29 = n,
// then the bit; r30 = obj; r31 = the next p. No direct caller. Time: 10, 5, 5, 4, then
// obj 0: (end); 2, n < 0: (end); 2, n > 31: (end); 4, the mode blocks (apply_bit_mode),
// 2; then 10.
void ScriptOpFlag2C_8012041C(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    save_reg(29, f + 0x24);
    save_reg(28, f + 0x20);
    g_set_gpr(28, ctx);
    uint32_t pos = next_item(ctx, p, f + 8, 0x80120440);
    g_charge(5);
    uint32_t obj = g_read32(f + 8);
    g_set_gpr(30, obj);
    pos = next_item(ctx, pos, f + 8, 0x80120454);
    g_charge(5);
    int32_t n = (int32_t)g_read32(f + 8);
    g_set_gpr(29, (uint32_t)n);
    uint32_t next = next_item(ctx, pos, f + 8, 0x80120468);
    g_charge(4);
    int32_t mode = (int32_t)g_read32(f + 8);
    g_set_gpr(28, (uint32_t)mode);
    g_set_gpr(31, next);
    if (obj != 0) {
        g_charge(2);
        if (n >= 0) {
            g_charge(2);
            if (n <= 31) {
                g_charge(4);
                uint32_t bit = 1u << n;
                g_set_gpr(29, bit);
                g_set_gpr(3, obj);
                g_call_from(GET_FIELD2C_80090048, 0x80120498);
                uint32_t value = apply_bit_mode(g_gpr(3), bit, &mode);
                g_set_gpr(28, (uint32_t)mode);
                g_charge(2);
                g_set_gpr(3, obj);
                g_set_gpr(4, value);
                g_call_from(SET_FIELD2C_800919C0, 0x801204DC);
            }
        }
    }
    g_charge(10);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    load_reg(28, f + 0x20);
    g_set_gpr(1, sp);
}

// 801205D4 (ctx, p) -> next p: three items: x, n, mode; obj = 8004ED44 (the word at
// x + 4), taken right after the first item. When obj is not 0 and n is 0..31 (signed):
// q = the word at 8006C4CC (obj); the word at q + 0xF8 (80123C98) gets the bit 1 << n
// set, cleared, toggled or left by mode as in 8012041C; the result is written to obj's
// word +0x2C (800919C0) and to q's word +0xF8 (80123C90). Frame 0x30, r26-r31 saved at
// +0x18 (stmw); r26 = the first position, then q; r27 = ctx, then the value; r28 =
// mode, r29 = n then the bit, r30 = obj, r31 = the next p. No direct caller. Time: 17,
// 4, 6, 5, 4, then obj 0: (end); 2, n < 0: (end); 2, n > 31: (end); 2, 5, the mode
// blocks, 3, 3; then 17.
void ScriptOpFlagF8_801205D4(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(17);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_regs_from(26, f + 0x18);
    g_set_gpr(27, ctx);
    uint32_t pos = next_item(ctx, p, f + 8, 0x801205EC);
    g_charge(4);
    uint32_t x = g_read32(f + 8);
    g_set_gpr(26, pos);
    g_set_gpr(3, g_read32(x + 4));
    g_call_from(FIELD0C_OR_ZERO_8004ED44, 0x801205FC);
    uint32_t obj = g_gpr(3);
    g_charge(6);
    g_set_gpr(30, obj);
    pos = next_item(ctx, pos, f + 8, 0x80120614);
    g_charge(5);
    int32_t n = (int32_t)g_read32(f + 8);
    g_set_gpr(29, (uint32_t)n);
    uint32_t next = next_item(ctx, pos, f + 8, 0x80120628);
    g_charge(4);
    int32_t mode = (int32_t)g_read32(f + 8);
    g_set_gpr(28, (uint32_t)mode);
    g_set_gpr(31, next);
    if (obj != 0) {
        g_charge(2);
        if (n >= 0) {
            g_charge(2);
            if (n <= 31) {
                g_charge(2);
                g_set_gpr(3, obj);
                g_call_from(GET_WORD4_8006C4CC, 0x80120650);
                g_charge(5);
                uint32_t q = g_read32(g_gpr(3));
                g_set_gpr(26, q);
                uint32_t bit = 1u << n;
                g_set_gpr(29, bit);
                g_set_gpr(3, q);
                g_call_from(GET_WORDF8_80123C98, 0x80120664);
                uint32_t value = g_gpr(3);
                g_set_gpr(27, value);
                value = apply_bit_mode(value, bit, &mode);
                g_set_gpr(28, (uint32_t)mode);
                g_set_gpr(27, value);
                g_charge(3);
                g_set_gpr(3, obj);
                g_set_gpr(4, value);
                g_call_from(SET_FIELD2C_800919C0, 0x801206AC);
                g_charge(3);
                g_set_gpr(3, q);
                g_set_gpr(4, value);
                g_call_from(SET_WORDF8_80123C90, 0x801206B8);
            }
        }
    }
    g_charge(17);
    g_set_gpr(3, next);
    load_regs_from(26, f + 0x18);
    g_set_gpr(1, sp);
}

// 80120848 (ctx, p): one item, n; with count = the word at 805D927C (signed) at least 1,
// n is limited to count - 1 (signed), 801206D4 (the word at 80506130 + (count - n - 1)
// * 4, count) is called and count becomes count - (n + 1), the count read again after
// the call. r3 is left as the last callee leaves it. Frame 0x20: r31 (n) at +0x1C. No
// direct caller. Time: 6, 4, then count < 1: 1; else 3, (n above: 1), 7, 4; then 6.
void ScriptOpDropEntries_80120848(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x20), f = sp - 0x20;
    save_reg(31, f + 0x1C);
    next_item(ctx, p, f + 8, 0x8012085C);
    g_charge(4);
    int32_t count = (int32_t)g_read32(COUNT_805D927C);
    int32_t n = (int32_t)g_read32(f + 8);
    g_set_gpr(31, (uint32_t)n);
    g_set_gpr(4, (uint32_t)count);
    if (count < 1) {
        g_charge(1);
    } else {
        g_charge(3);
        int32_t last = (int32_t)((uint32_t)count - 1);
        if (n > last) {
            g_charge(1);
            n = last;
            g_set_gpr(31, (uint32_t)n);
        }
        g_charge(7);
        uint32_t index = ((uint32_t)count - (uint32_t)n) << 2;
        g_set_gpr(3, g_read32(TABLE_80506130 + index - 4));
        g_call_from(ENTRY_AFTER_BLOCK_801206D4, 0x8012089C);
        g_charge(4);
        uint32_t now = g_read32(COUNT_805D927C);
        g_write32(COUNT_805D927C, now - ((uint32_t)n + 1));
    }
    g_charge(6);
    load_reg(31, f + 0x1C);
    g_set_gpr(1, sp);
}

// 80122758 (ctx, p) -> next p: op = the word at p - 0xC (signed); q = the word at
// 8006C4CC (ctx) + 0xC; one item (dropped); op 0x2C3 sets the byte at q + 9 to 1, op
// 0x2C4 to 0. Frame 0x30: r31..r28 at +0x2C..+0x20; r31 = op, r30 = q, r29 = p then the
// next p, r28 = ctx. No direct caller. Time: 11, 5, 3, then 0x2C4: 3; above: 1, 1;
// 0x2C3: 1, 2, 3; below: 1, 2, 1, 1; then 9.
void ScriptOp2C3_2C4_80122758(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    save_reg(29, f + 0x24);
    g_set_gpr(29, p);
    save_reg(28, f + 0x20);
    g_set_gpr(28, ctx);
    int32_t op = (int32_t)g_read32(p - 0xC);
    g_set_gpr(31, (uint32_t)op);
    g_call_from(GET_WORD4_8006C4CC, 0x80122780);
    g_charge(5);
    uint32_t q = g_read32(g_gpr(3) + 0xC);
    g_set_gpr(30, q);
    uint32_t next = next_item(ctx, p, f + 8, 0x80122794);
    g_charge(3);
    g_set_gpr(29, next);
    if (op == 0x2C4) {
        g_charge(3);
        g_write8(q + 9, 0);
    } else if (op > 0x2C4) {
        g_charge(1 + 1);
    } else if (op >= 0x2C3) {
        g_charge(1 + 2 + 3);
        g_write8(q + 9, 1);
    } else {
        g_charge(1 + 2 + 1 + 1);
    }
    g_charge(9);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    load_reg(28, f + 0x20);
    g_set_gpr(1, sp);
}

// 801238E8 (ctx, p) -> the position + 0xC: 80106B74 (the word at p - 0xC), 8011C920
// (its result, ctx, frame + 0xC). When the word at p + 4 is 2, 8011BC18 (ctx, p + 0xC,
// frame + 8) and its result is the new position; otherwise ctx is written at frame + 8.
// Then 800FF5F8 (the word at 8006C4CC (the word at frame + 8) + 0xC). Returns the
// position + 0xC. Frame 0x20: r31 (the flag) at +0x1C, r30 (p, then the position) at
// +0x18, r29 (ctx) at +0x14. No direct caller. Time: 6, 4, 3, 5, then word 2: 4, 1; 2,
// then not 2: 1; 2, 2, 9.
void ScriptOp_801238E8(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(6 + 4);
    uint32_t sp = enter_frame(0x20), f = sp - 0x20;
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    g_set_gpr(30, p);
    save_reg(29, f + 0x14);
    g_set_gpr(29, ctx);
    g_set_gpr(3, g_read32(p - 0xC));
    g_call_from(TABLE_BYTE4_80106B74, 0x8012390C);
    g_charge(3);
    g_set_gpr(4, ctx);
    g_set_gpr(5, f + 0xC);
    g_call_from(TAKE_8011C920, 0x80123918);
    g_charge(5);
    uint32_t pos = p;
    uint32_t flag = g_read32(p + 4) == 2 ? 1 : 0;
    g_set_gpr(31, flag);
    if (flag != 0) {
        g_charge(4);
        g_set_gpr(3, ctx);
        g_set_gpr(4, p + 0xC);
        g_set_gpr(5, f + 8);
        g_call_from(CALL_8011BC18, 0x8012393C);
        g_charge(1);
        pos = g_gpr(3);
        g_set_gpr(30, pos);
    }
    g_charge(2);
    if (flag == 0) {
        g_charge(1);
        g_write32(f + 8, ctx);
    }
    g_charge(2);
    g_set_gpr(3, g_read32(f + 8));
    g_call_from(GET_WORD4_8006C4CC, 0x80123954);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call_from(READ_WORD0_800FF5F8, 0x8012395C);
    g_charge(9);
    g_set_gpr(3, pos + 0xC);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    g_set_gpr(1, sp);
}

// 80124364 (ctx, p) -> next p: one item into frame + 8; v = 800F05F0 (frame + 8); a
// second item into frame + 8: its value (a single made an integer toward zero, through
// frame + 0x18, when its type at frame + 0x14 is 8; its word otherwise) goes to
// 80027054 (value, v, 10). Floats left on the type-8 path: f0 = the fctiwz result in its
// first half and the loaded single in its second; none touched otherwise. Frame 0x30:
// r31 (the position) at +0x2C, r30 (ctx, then v) at +0x28. No direct caller. Time: 8,
// 4, 6, 4, then type 8: 5, else 1; 3, 8.
void ScriptOpValue_80124364(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    g_set_gpr(30, ctx);
    uint32_t pos = next_item(ctx, p, f + 8, 0x80124380);
    g_charge(4);
    g_set_gpr(31, pos);
    g_set_gpr(3, f + 8);
    g_call_from(VALUE_BY_TYPE_800F05F0, 0x80124390);
    uint32_t v = g_gpr(3);
    g_charge(6);
    g_set_gpr(30, v);
    uint32_t next = next_item(ctx, pos, f + 8, 0x801243A8);
    g_charge(4);
    g_set_gpr(31, next);
    uint32_t value;
    if ((int32_t)g_read32(f + 0x14) == 8) {
        g_charge(5);
        double x = load_single(f + 8);
        uint64_t bits = fctiwz_bits(x);
        g_write32(f + 0x18, (uint32_t)(bits >> 32));
        g_write32(f + 0x1C, (uint32_t)bits);
        g_set_fpr_single(0, x);
        g_set_fpr(0, double_from_bits(bits));
        value = g_read32(f + 0x1C);
    } else {
        g_charge(1);
        value = g_read32(f + 8);
    }
    g_charge(3);
    g_set_gpr(3, value);
    g_set_gpr(4, v);
    g_set_gpr(5, 10);
    g_call_from(CALL_80027054, 0x801243DC);
    g_charge(8);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    g_set_gpr(1, sp);
}

// 801251E0 (a, b, r5, flag): 80096A54 (a, b, r5, flag) first; then, when the low byte
// of flag is not 0, b is not 0, the word at 8006C4CC (a) + 8 is not 0 and 8004AC4C of
// it is not 0: 8007FADC (8004AC4C (the word at 8006C4CC (a) + 8), b), all read again.
// r3 is left as the last callee leaves it. Frame 0x20: r31 (flag) at +0x1C, r30 (b) at
// +0x18, r29 (a) at +0x14. Caller: 801255BC (in 80125278). Time: 10, then 2, 2, 2, 3,
// 2, 2, 2, 2, 2, 2 up to the calls each guards; then 8.
void CallThenForward_801251E0(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), flag = G_ARG(3);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), f = sp - 0x20;
    save_reg(31, f + 0x1C);
    g_set_gpr(31, flag);
    save_reg(30, f + 0x18);
    g_set_gpr(30, b);
    save_reg(29, f + 0x14);
    g_set_gpr(29, a);
    g_call_from(CALL_WITH_TEMP_80096A54, 0x80125204);
    g_charge(2);
    if ((flag & 0xFF) != 0) {
        g_charge(2);
        if (b != 0) {
            g_charge(2);
            g_set_gpr(3, a);
            g_call_from(GET_WORD4_8006C4CC, 0x8012521C);
            g_charge(3);
            if (g_read32(g_gpr(3) + 8) != 0) {
                g_charge(2);
                g_set_gpr(3, a);
                g_call_from(GET_WORD4_8006C4CC, 0x80125230);
                g_charge(2);
                g_set_gpr(3, g_read32(g_gpr(3) + 8));
                g_call_from(GET_FIELD00_8004AC4C, 0x80125238);
                g_charge(2);
                if (g_gpr(3) != 0) {
                    g_charge(2);
                    g_set_gpr(3, a);
                    g_call_from(GET_WORD4_8006C4CC, 0x80125248);
                    g_charge(2);
                    g_set_gpr(3, g_read32(g_gpr(3) + 8));
                    g_call_from(GET_FIELD00_8004AC4C, 0x80125250);
                    g_charge(2);
                    g_set_gpr(4, b);
                    g_call_from(CALL_8007FADC, 0x80125258);
                }
            }
        }
    }
    g_charge(8);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    g_set_gpr(1, sp);
}

// 80129968 (ctx, p) -> next p: 80106B74 (the word at p - 0xC), 8011C920 (its result,
// ctx, frame + 8); two items n and on; the word at frame + 8 is stored at 805D9220, and
// its word +0x30 (80093790 / 80093788) gets the bit 1 << n (slw: 0 for n of 32 and more)
// set when on is not 0, cleared when it is. Frame 0x30: r31 (ctx, then the next p) at
// +0x2C, r30 (n) at +0x28, r29 (p, the positions, then on) at +0x24. No direct caller.
// Time: 10, 3, 4, 6, 6, 5, (on not 0: 1), 2, 9.
void ScriptOpFlag30_80129968(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    g_set_gpr(31, ctx);
    save_reg(30, f + 0x28);
    save_reg(29, f + 0x24);
    g_set_gpr(29, p);
    g_set_gpr(3, g_read32(p - 0xC));
    g_call_from(TABLE_BYTE4_80106B74, 0x8012998C);
    g_charge(3);
    g_set_gpr(4, ctx);
    g_set_gpr(5, f + 8);
    g_call_from(TAKE_8011C920, 0x80129998);
    g_charge(4);
    uint32_t pos = next_item(ctx, p, f + 0xC, 0x801299A8);
    g_charge(6);
    g_set_gpr(29, pos);
    uint32_t n = g_read32(f + 0xC);
    g_set_gpr(30, n);
    uint32_t next = next_item(ctx, pos, f + 0xC, 0x801299C0);
    g_charge(6);
    uint32_t target = g_read32(f + 8);
    g_set_gpr(31, next);
    uint32_t on = g_read32(f + 0xC);
    g_set_gpr(29, on);
    g_write32(WORD_805D9220, target);
    g_set_gpr(3, target);
    g_call_from(GET_FIELD30_80093790, 0x801299D8);
    g_charge(5);
    uint32_t value = g_gpr(3);
    uint32_t bit = slw(1, n);
    uint32_t updated = value & ~bit;
    if (on != 0) {
        g_charge(1);
        updated = value | bit;
    }
    g_charge(2);
    g_set_gpr(4, updated);
    g_set_gpr(3, g_read32(f + 8));
    g_call_from(SET_FIELD30_80093788, 0x801299F8);
    g_charge(9);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    g_set_gpr(1, sp);
}

// 8012A5F0 (ctx, p) -> next p: 80106B74 (the word at p - 0xC), 8011C920 (its result,
// ctx, frame + 8); one item into frame + 0xC; bit 0 of the word +0x30 of the word at
// frame + 8 (80093790 / 80093788, the word read again for each call) is cleared when the
// item's word is not 0 and set when it is. Frame 0x30: r31 (p, then the next p) at
// +0x2C, r30 (ctx) at +0x28. No direct caller. Time: 9, 3, 4, 4, then not 0: 2, 3, 1;
// 0: 2, 3; then 8.
void ScriptOpFlag30Bit0_8012A5F0(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(9);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    g_set_gpr(31, p);
    save_reg(30, f + 0x28);
    g_set_gpr(30, ctx);
    g_set_gpr(3, g_read32(p - 0xC));
    g_call_from(TABLE_BYTE4_80106B74, 0x8012A610);
    g_charge(3);
    g_set_gpr(4, ctx);
    g_set_gpr(5, f + 8);
    g_call_from(TAKE_8011C920, 0x8012A61C);
    g_charge(4);
    uint32_t next = next_item(ctx, p, f + 0xC, 0x8012A62C);
    g_charge(4);
    uint32_t item = g_read32(f + 0xC);
    g_set_gpr(31, next);
    if (item != 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(f + 8));
        g_call_from(GET_FIELD30_80093790, 0x8012A644);
        g_charge(3);
        g_set_gpr(4, g_gpr(3) & ~1u);
        g_set_gpr(3, g_read32(f + 8));
        g_call_from(SET_FIELD30_80093788, 0x8012A650);
        g_charge(1);
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(f + 8));
        g_call_from(GET_FIELD30_80093790, 0x8012A65C);
        g_charge(3);
        g_set_gpr(4, g_gpr(3) | 1u);
        g_set_gpr(3, g_read32(f + 8));
        g_call_from(SET_FIELD30_80093788, 0x8012A668);
    }
    g_charge(8);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    g_set_gpr(1, sp);
}

// 8012CEF0 (ctx, p) -> next p: one item, made an integer toward zero (a single when its
// type at frame + 0x14 is 8; otherwise its word, signed, made a single first through
// frame + 0x18 with the 2^52 + 2^31 bias), through frame + 0x20; i = that integer, or 0
// when its low byte is above 15. Four more items a, b, c, d; then 80074D40 (i, a, b, c,
// d in r7). Floats left: type 8: f0 = the fctiwz result in its first half and the
// loaded single in its second; other: f1 = the bias (first half), f0 = the fctiwz
// result in its first half and the single in its second. Frame 0x40, r27-r31 saved at
// +0x2C (stmw): r31 = ctx then the next p, r30 = i, r29 = a, r28 = b, r27 = c. No
// direct caller. Time: 17, 4, then type 8: 2, else 8; 6, (above 15: 1), 3, 5, 5, 5, 7,
// 17.
void ScriptOpSetWords_8012CEF0(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(17);
    uint32_t sp = enter_frame(0x40), f = sp - 0x40;
    save_regs_from(27, f + 0x2C);
    g_set_gpr(31, ctx);
    uint32_t pos = next_item(ctx, p, f + 8, 0x8012CF08);
    g_charge(4);
    double value;
    if ((int32_t)g_read32(f + 0x14) == 8) {
        g_charge(2);
        value = load_single(f + 8);
        g_set_fpr_single(0, value);
    } else {
        g_charge(8);
        uint32_t word = g_read32(f + 8);
        g_write32(f + 0x18, 0x43300000u);
        double bias = load_double(BIAS_805DB680);
        g_write32(f + 0x1C, word ^ 0x80000000u);
        double biased = load_double(f + 0x18);
        g_set_fpr(1, bias);
        value = g_single(biased - bias);
        g_set_fpr_single(0, value);
    }
    g_charge(6);
    uint64_t bits = fctiwz_bits(value);
    g_write32(f + 0x20, (uint32_t)(bits >> 32));
    g_write32(f + 0x24, (uint32_t)bits);
    g_set_fpr(0, double_from_bits(bits));
    uint32_t i = g_read32(f + 0x24);
    if ((i & 0xFF) > 15) {
        g_charge(1);
        i = 0;
    }
    g_set_gpr(30, i);
    g_charge(3);
    pos = next_item(ctx, pos, f + 8, 0x8012CF68);
    g_charge(5);
    uint32_t a = g_read32(f + 8);
    g_set_gpr(29, a);
    pos = next_item(ctx, pos, f + 8, 0x8012CF7C);
    g_charge(5);
    uint32_t b = g_read32(f + 8);
    g_set_gpr(28, b);
    pos = next_item(ctx, pos, f + 8, 0x8012CF90);
    g_charge(5);
    uint32_t c = g_read32(f + 8);
    g_set_gpr(27, c);
    uint32_t next = next_item(ctx, pos, f + 8, 0x8012CFA4);
    g_charge(7);
    g_set_gpr(7, g_read32(f + 8));
    g_set_gpr(31, next);
    g_set_gpr(3, i);
    g_set_gpr(4, a);
    g_set_gpr(5, b);
    g_set_gpr(6, c);
    g_call_from(SET_WORDS230_80074D40, 0x8012CFC0);
    g_charge(17);
    g_set_gpr(3, next);
    load_regs_from(27, f + 0x2C);
    g_set_gpr(1, sp);
}

// 8012DF20 (ctx, p) -> next p: one item; 80138140 (its word). Frame 0x20: r31 (the
// next p) at +0x1C. No direct caller. Time: 6, 4, 7.
void ScriptOpResetList_8012DF20(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x20), f = sp - 0x20;
    save_reg(31, f + 0x1C);
    uint32_t next = next_item(ctx, p, f + 8, 0x8012DF34);
    g_charge(4);
    g_set_gpr(3, g_read32(f + 8));
    g_set_gpr(31, next);
    g_call_from(RESET_LIST_80138140, 0x8012DF44);
    g_charge(7);
    g_set_gpr(3, next);
    load_reg(31, f + 0x1C);
    g_set_gpr(1, sp);
}

// 8012E9C8 (ctx, p) -> next p: two items, each read as a single into f1 (lfs) and passed
// to 80139480 and 80139488 (which store it at 805D92A8 and 805D92AC). f1 is left as the
// last callee leaves it. Frame 0x20: r31 (the positions) at +0x1C, r30 (ctx) at +0x18.
// No direct caller. Time: 8, 3, 4, 3, 8.
void ScriptOpTwoFloats_8012E9C8(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), f = sp - 0x20;
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    g_set_gpr(30, ctx);
    uint32_t pos = next_item(ctx, p, f + 8, 0x8012E9E4);
    g_charge(3);
    g_set_fpr_single(1, load_single(f + 8));
    g_set_gpr(31, pos);
    g_call_from(SET_FLOAT_805D92A8_80139480, 0x8012E9F0);
    g_charge(4);
    uint32_t next = next_item(ctx, pos, f + 8, 0x8012EA00);
    g_charge(3);
    g_set_fpr_single(1, load_single(f + 8));
    g_set_gpr(31, next);
    g_call_from(SET_FLOAT_805D92AC_80139488, 0x8012EA0C);
    g_charge(8);
    g_set_gpr(3, next);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    g_set_gpr(1, sp);
}

// The start of 8012EBA4 and 8012F810 after 80106B74 and 8011C920: o = 8006C4CC (the
// word at frame + 8) when 8006C4D4 (that word) is 2 (unsigned), else 0; r31 = o.
// `base` is the function's address, `at` the offset of the 8006C4D4 call.
static uint32_t object_if_kind2(uint32_t f, uint32_t at, uint32_t base) {
    g_set_gpr(3, g_read32(f + 8));
    g_call_from(GET_WORD0_8006C4D4, base + at);
    g_charge(2);
    uint32_t o;
    if (g_gpr(3) != 2) {
        g_charge(2);
        o = 0;
    } else {
        g_charge(2);
        g_set_gpr(3, g_read32(f + 8));
        g_call_from(GET_WORD4_8006C4CC, base + at + 0x18);
        g_charge(1);
        o = g_gpr(3);
    }
    g_set_gpr(31, o);
    return o;
}

// 8012EBA4 (ctx, p) -> next p: op = the word at p - 0xC (signed); 80106B74 (op),
// 8011C920 (its result, ctx, frame + 8); o as in object_if_kind2; one item into frame +
// 0xC; op 0x20E: 80123C4C (the word at o + 4, the item's low byte). Frame 0x30: r31..r28
// at +0x2C..+0x20; r31 = o, r30 = op, r29 = p then the next p, r28 = ctx. No direct
// caller. Time: 12, 3, 2, 2, then kind 2: 2, 1; else 2; 4, 5, then 0x20E: 2, 1; else 1;
// then 9.
void ScriptOp20E_8012EBA4(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(12);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    save_reg(29, f + 0x24);
    g_set_gpr(29, p);
    save_reg(28, f + 0x20);
    g_set_gpr(28, ctx);
    int32_t op = (int32_t)g_read32(p - 0xC);
    g_set_gpr(30, (uint32_t)op);
    g_set_gpr(3, (uint32_t)op);
    g_call_from(TABLE_BYTE4_80106B74, 0x8012EBD0);
    g_charge(3);
    g_set_gpr(4, ctx);
    g_set_gpr(5, f + 8);
    g_call_from(TAKE_8011C920, 0x8012EBDC);
    g_charge(2);
    uint32_t o = object_if_kind2(f, 0x40, 0x8012EBA4);
    g_charge(4);
    uint32_t next = next_item(ctx, p, f + 0xC, 0x8012EC10);
    g_charge(5);
    uint32_t item = g_read32(f + 0xC);
    g_set_gpr(29, next);
    g_set_gpr(4, item & 0xFF);
    if (op == 0x20E) {
        g_charge(2);
        g_set_gpr(3, g_read32(o + 4));
        g_call_from(SET_BYTE1C_80123C4C, 0x8012EC30);
        g_charge(1);
    } else {
        g_charge(1);
    }
    g_charge(9);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    load_reg(28, f + 0x20);
    g_set_gpr(1, sp);
}

// 8012F2AC (ctx, p) -> p: op = the word at p - 0xC (signed). 0x212: 80073E18 (ctx, p)
// then 80073E88; 0x213: 80073E18 (ctx, p); other: 8013756C (0x27, 0). Frame 0x10: r31
// (p) at +0xC. No direct caller. Time: 8, then 0x213: 1, 2; above: 1, 3, 1; 0x212: 1,
// 2, 1, 1, 2; below: 1, 2, 1, 3, 1; then 6.
void ScriptOp212_213_8012F2AC(void) {
    uint32_t p = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, p);
    int32_t op = (int32_t)g_read32(p - 0xC);
    bool other = false;
    if (op == 0x213) {
        g_charge(1);
        g_call_from(CALL_80073E18, 0x8012F2EC);
        g_charge(2);
    } else if (op > 0x213) {
        g_charge(1);
        other = true;
    } else if (op >= 0x212) {
        g_charge(1 + 2 + 1);
        g_call_from(CALL_80073E18, 0x8012F2DC);
        g_charge(1);
        g_call_from(MARK_SLOTS_80073E88, 0x8012F2E0);
        g_charge(2);
    } else {
        g_charge(1 + 2 + 1);
        other = true;
    }
    if (other) {
        g_charge(3);
        g_set_gpr(3, 0x27);
        g_set_gpr(4, 0);
        g_call_from(REPORT_8013756C, 0x8012F300);
        g_charge(1);
    }
    g_charge(6);
    g_set_gpr(3, p);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// 8012F810 (ctx, p) -> next p: 80106B74 (the word at p - 0xC), 8011C920 (its result,
// ctx, frame + 8); o as in object_if_kind2; one item into frame + 0xC; when o is not 0
// and the word at o + 4 is not 0, 80123C54 (that word, the item's low byte). Frame 0x30:
// r31 (o) at +0x2C, r30 (p, then the next p) at +0x28, r29 (ctx) at +0x24. No direct
// caller. Time: 10, 3, 2, 2, then kind 2: 2, 1; else 2; 4, 4, (o not 0: 3, (word not 0:
// 2)), 9.
void ScriptOpByte37_8012F810(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    save_reg(30, f + 0x28);
    g_set_gpr(30, p);
    save_reg(29, f + 0x24);
    g_set_gpr(29, ctx);
    g_set_gpr(3, g_read32(p - 0xC));
    g_call_from(TABLE_BYTE4_80106B74, 0x8012F834);
    g_charge(3);
    g_set_gpr(4, ctx);
    g_set_gpr(5, f + 8);
    g_call_from(TAKE_8011C920, 0x8012F840);
    g_charge(2);
    uint32_t o = object_if_kind2(f, 0x38, 0x8012F810);
    g_charge(4);
    uint32_t next = next_item(ctx, p, f + 0xC, 0x8012F874);
    g_charge(4);
    uint32_t item = g_read32(f + 0xC);
    g_set_gpr(30, next);
    if (o != 0) {
        g_charge(3);
        uint32_t target = g_read32(o + 4);
        if (target != 0) {
            g_charge(2);
            g_set_gpr(3, target);
            g_set_gpr(4, item & 0xFF);
            g_call_from(STORE_BYTE37_80123C54, 0x8012F898);
        }
    }
    g_charge(9);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    load_reg(29, f + 0x24);
    g_set_gpr(1, sp);
}

// 80131594 (ctx, p) -> next p: one item into frame + 8; 80113024 (8004ED44 (the word at
// item + 4)), which stores it at 805D9224. Frame 0x20: r31 (the next p) at +0x1C. No
// direct caller. Time: 6, 4, 1, 7.
void ScriptOpSet805D9224_80131594(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(6);
    uint32_t sp = enter_frame(0x20), f = sp - 0x20;
    save_reg(31, f + 0x1C);
    uint32_t next = next_item(ctx, p, f + 8, 0x801315A8);
    g_charge(4);
    uint32_t item = g_read32(f + 8);
    g_set_gpr(4, item);
    g_set_gpr(31, next);
    g_set_gpr(3, g_read32(item + 4));
    g_call_from(FIELD0C_OR_ZERO_8004ED44, 0x801315B8);
    g_charge(1);
    g_call_from(SET_WORD_805D9224_80113024, 0x801315BC);
    g_charge(7);
    g_set_gpr(3, next);
    load_reg(31, f + 0x1C);
    g_set_gpr(1, sp);
}

// 80131BBC (ctx, p) -> p: op = the word at p - 0xC (signed). 0x236: 800360DC (1); 0x237:
// 800360DC (0); other: 8013756C (0x27, 0). Frame 0x10: r31 (p) at +0xC. No direct
// caller. Time: 8, then 0x237: 2, 1; above: 1, 3; 0x236: 1, 2, 2, 1; below: 1, 2, 1, 3;
// then 7.
void ScriptOp236_237_80131BBC(void) {
    uint32_t p = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, p);
    int32_t op = (int32_t)g_read32(p - 0xC);
    bool other = false;
    if (op == 0x237) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call_from(SET_STATE_800360DC, 0x80131BFC);
        g_charge(1);
    } else if (op > 0x237) {
        g_charge(1);
        other = true;
    } else if (op >= 0x236) {
        g_charge(1 + 2 + 2);
        g_set_gpr(3, 1);
        g_call_from(SET_STATE_800360DC, 0x80131BF0);
        g_charge(1);
    } else {
        g_charge(1 + 2 + 1);
        other = true;
    }
    if (other) {
        g_charge(3);
        g_set_gpr(3, 0x27);
        g_set_gpr(4, 0);
        g_call_from(REPORT_8013756C, 0x80131C0C);
    }
    g_charge(7);
    g_set_gpr(3, p);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// 80132504 (ctx, p) -> next p: two items n and v; the byte at 80502578 + n * 0x554 +
// 0x550 = v's low byte. r3 is the next p, as the second item leaves it. Frame 0x20: r31
// (n) at +0x1C, r30 (ctx) at +0x18. No direct caller. Time: 8, 5, 15.
void ScriptOpSetEntryByte_80132504(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x20), f = sp - 0x20;
    save_reg(31, f + 0x1C);
    save_reg(30, f + 0x18);
    g_set_gpr(30, ctx);
    uint32_t pos = next_item(ctx, p, f + 8, 0x80132520);
    g_charge(5);
    uint32_t n = g_read32(f + 8);
    g_set_gpr(31, n);
    next_item(ctx, pos, f + 8, 0x80132534);
    g_charge(15);
    uint32_t entry = TABLE_80502578 + n * 0x554u;
    g_write8(entry + 0x550, (uint8_t)g_read32(f + 8));
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    g_set_gpr(1, sp);
}

// 801326F0 (ctx, p) -> next p: two items into frame + 0x14; the first's word n, the
// second's three words copied to frame + 8; then 80131DA4 (n, frame + 8, the second
// word in r5). Frame 0x30: r31 (ctx, then the next p) at +0x2C, r30 (n) at +0x28. No
// direct caller. Time: 8, 5, 10, 8.
void ScriptOpAppendEntry_801326F0(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x30), f = sp - 0x30;
    save_reg(31, f + 0x2C);
    g_set_gpr(31, ctx);
    save_reg(30, f + 0x28);
    uint32_t pos = next_item(ctx, p, f + 0x14, 0x8013270C);
    g_charge(5);
    uint32_t n = g_read32(f + 0x14);
    g_set_gpr(30, n);
    uint32_t next = next_item(ctx, pos, f + 0x14, 0x80132720);
    g_charge(10);
    uint32_t w0 = g_read32(f + 0x14);
    g_set_gpr(31, next);
    uint32_t w1 = g_read32(f + 0x18);
    uint32_t w2 = g_read32(f + 0x1C);
    g_write32(f + 8, w0);
    g_write32(f + 0xC, w1);
    g_write32(f + 0x10, w2);
    g_set_gpr(3, n);
    g_set_gpr(4, f + 8);
    g_set_gpr(5, w1);
    g_call_from(APPEND_ENTRY_80131DA4, 0x80132748);
    g_charge(8);
    g_set_gpr(3, next);
    load_reg(31, f + 0x2C);
    load_reg(30, f + 0x28);
    g_set_gpr(1, sp);
}

// 80135864 (ctx, p) -> p + 0xC: 801355BC (the word at p, ctx); when its low byte is 0,
// 8013756C (0xA, 0). Frame 0x10: r31 (p) at +0xC. No direct caller. Time: 8, 2, (0: 3),
// 7.
void ScriptCheckItem_80135864(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(4, ctx);
    g_set_gpr(3, g_read32(p));
    g_call_from(CALL_801355BC, 0x80135880);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(3);
        g_set_gpr(3, 0xA);
        g_set_gpr(4, 0);
        g_call_from(REPORT_8013756C, 0x80135894);
    }
    g_charge(7);
    g_set_gpr(3, p + 0xC);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// 8013666C (ctx, p) -> the bytes at 805D92A1 or-ed together: repeatedly clears the byte
// at 805D92A1 and calls 80136424 (ctx, p) for flags; unless bit 3 of them is set, either
// 80136610 (p) (bit 0 set, or the byte at 805D92A1 set by then) or 8013652C (ctx, p),
// whose result replaces the flags; the byte at 805D92A1 is then or-ed into the result.
// Repeats while bit 3 of the flags is set and bit 0 clear. Frame 0x20: r31..r28 at
// +0x1C..+0x10; r31 = the result, r30 = the flags, r29 = p, r28 = ctx. Callers:
// 80133F58 (in 80133F20), 80133FB0 (in 80133F78). Time: 10, then each pass 5, 5, then
// bit 3: (nothing); bit 0: 3, 2, 1; byte set: 3, 3, 2, 1; else 3, 3, 3, 1; then 6, and
// 3 to go on; at the end 10.
void StepUntilDone_8013666C(void) {
    uint32_t ctx = G_ARG(0), p = G_ARG(1);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), f = sp - 0x20;
    save_reg(31, f + 0x1C);
    uint32_t result = 0;
    g_set_gpr(31, 0);
    save_reg(30, f + 0x18);
    save_reg(29, f + 0x14);
    g_set_gpr(29, p);
    save_reg(28, f + 0x10);
    g_set_gpr(28, ctx);
    for (;;) {
        g_charge(5);
        g_write8(FLAG_805D92A1, 0);
        g_set_gpr(3, ctx);
        g_set_gpr(4, p);
        g_call_from(STEP_80136424, 0x801366A4);
        uint32_t flags = g_gpr(3);
        g_charge(5);
        g_set_gpr(30, flags);
        if ((flags & 8) != 8) {
            g_charge(3);
            bool select = (flags & 1) == 1;
            if (!select) {
                g_charge(3);
                select = g_read8(FLAG_805D92A1) != 0;
            }
            if (select) {
                g_charge(2);
                g_set_gpr(3, p);
                g_call_from(SELECT_IF_BELOW_80136610, 0x801366D8);
                g_charge(1);
            } else {
                g_charge(3);
                g_set_gpr(3, ctx);
                g_set_gpr(4, p);
                g_call_from(SELECT_AND_RUN_8013652C, 0x801366E8);
                g_charge(1);
                flags = g_gpr(3);
                g_set_gpr(30, flags);
            }
        }
        g_charge(6);
        result |= g_read8(FLAG_805D92A1);
        g_set_gpr(31, result);
        if ((flags & 8) != 8)
            break;
        g_charge(3);
        if ((flags & 1) == 1)
            break;
    }
    g_charge(10);
    g_set_gpr(3, result);
    load_reg(31, f + 0x1C);
    load_reg(30, f + 0x18);
    load_reg(29, f + 0x14);
    load_reg(28, f + 0x10);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// Other functions

// 80137BA8 () -> 80032D0C (2). Frame 0x10. Callers: 801376AC, 8013771C, 80137AFC,
// 80137B70, 80137BFC, 80137C6C, 8013930C, 8013939C. Time: 5, 5.
void PushState2_80137BA8(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, 2);
    g_call_from(PUSH_STATE_80032D0C, 0x80137BB8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80137BCC () -> 80032D50 (). Frame 0x10. Callers: 801376D4, 80137800, 80137B38,
// 80137B94, 80137C24, 80137D48, 80139350, 801393C8. Time: 4, 5.
void PopState_80137BCC(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call_from(POP_STATE_80032D50, 0x80137BD8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80137E68 (list, b, c, r6, r7) -> 0 or -1: with list, b and c not 0, finds in the
// chain from the word at list (next at +0, key at +0xC, compared unsigned) the first
// node keyed c, and, when there is one, the first node of the same chain keyed b; then
// 801393DC (the b node, the c node, r7, r6) and 0. -1 when any is 0 or a node is not
// found. Frame 0x10 (back chain and return address only). Callers: 801387C0 (in
// 801383E4), 80138BC4 and 80138C30 (in 80138A30), 801391C8 and 80139204 (in 80138D40).
// Time: 5, 2, 2 for the null checks (1 + 5 when one fails); 3, then 2 per node visited
// plus 3 per node compared and 1 per step on; 2 at the end of the first search (then 1
// + 5 when nothing found); 1, then per node 2 + 3 (+ 1 to step on); found: 3, the call,
// 2, 5; not found: 2, 1, 5.
void LinkNodes_80137E68(void) {
    uint32_t list = G_ARG(0), b = G_ARG(1), c = G_ARG(2), r7 = G_ARG(4);
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    int32_t result = -1;
    if (list != 0) {
        g_charge(2);
        if (b != 0) {
            g_charge(2);
            if (c != 0) {
                g_charge(3);
                uint32_t head = g_read32(list);
                uint32_t cnode = head;
                for (;;) {
                    g_charge(2);
                    if (cnode == 0)
                        break;
                    g_charge(3);
                    if (g_read32(cnode + 0xC) == c)
                        break;
                    g_charge(1);
                    cnode = g_read32(cnode);
                }
                g_set_gpr(8, cnode);
                g_charge(2);
                if (cnode != 0) {
                    g_charge(1);
                    uint32_t node = head;
                    for (;;) {
                        g_charge(2);
                        if (node == 0)
                            break;
                        g_charge(3);
                        if (g_read32(node + 0xC) == b) {
                            g_charge(3);
                            g_set_gpr(3, node);
                            g_set_gpr(4, cnode);
                            g_set_gpr(5, r7);
                            g_call_from(NODES_801393DC, 0x80137ED0);
                            g_charge(2);
                            result = 0;
                            break;
                        }
                        g_charge(1);
                        node = g_read32(node);
                    }
                }
            }
        }
    }
    if (result != 0)
        g_charge(1);
    g_charge(5);
    G_RETURN((uint32_t)result);
    g_set_gpr(1, sp);
}

// 801393DC (a, b, r5, r6): when a and b are not 0, 80137818 (the word at a + 0x18, b,
// r6, r5), the last two swapped; r3 is then as 80137818 leaves it, else as it came. Frame
// 0x10. Caller: 80137ED0 (in 80137E68). Time: 6, (a not 0: 2, (b not 0: 4)), 5.
void NodesCall_801393DC(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), r5 = G_ARG(2), r6 = G_ARG(3);
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (a != 0) {
        g_charge(2);
        if (b != 0) {
            g_charge(4);
            g_set_gpr(3, g_read32(a + 0x18));
            g_set_gpr(5, r6);
            g_set_gpr(6, r5);
            g_call_from(CALL_80137818, 0x80139408);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80139B04 (p): q = 8006D044 (0x188, 1), stored at p; then, the word at p read again for
// each store: q + 4 = 0.0, q + 8 and +0xC = 0.1, q + 0x14, +0x18, +0x1C = 0.8 (singles,
// copied from 805DB798-805DB7A0), q + 0 = -1, q + 0x5C, +0x60, +0x48, +0x4C = 0, the half
// at q + 0x50 = 0, q + 0x54 = the single at 805D9300, q + 0x44 = the word at 805D9304;
// then 8013A070 (q), 8013A080 (q, 1) and 8013A2A0 (q), q read again for each. r3 is as
// 8013A2A0 leaves it. Floats left: f1 = 0.1, f0 = the single at 805D9300 (both singles,
// lfs). What the record is is not known. Frame 0x10: r31 (p) at +0xC. Callers:
// 8003C08C, 8005FFBC, 8006004C, 800600F0, 8009270C, 8013ED0C, 8015F010, 80161090,
// 80161420, 80161A30. Time: 8, 38, 3, 2, 6.
void NewRecord188_80139B04(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), f = sp - 0x10;
    save_reg(31, f + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(4, 1);
    g_set_gpr(3, 0x188);
    g_call_from(ALLOC_8006D044, 0x80139B20);
    g_charge(38);
    g_write32(p, g_gpr(3));
    uint32_t zero = g_read32(ZERO_805DB798);
    uint32_t tenth = g_read32(TENTH_805DB79C);
    g_write32(g_read32(p) + 4, zero);
    uint32_t eight = g_read32(EIGHT_TENTHS_805DB7A0);
    g_write32(g_read32(p) + 8, tenth);
    g_write32(g_read32(p) + 0xC, tenth);
    g_write32(g_read32(p) + 0x14, eight);
    g_write32(g_read32(p) + 0x18, eight);
    g_write32(g_read32(p) + 0x1C, eight);
    g_write32(g_read32(p), 0xFFFFFFFFu);
    g_write32(g_read32(p) + 0x5C, 0);
    g_write32(g_read32(p) + 0x60, 0);
    g_write32(g_read32(p) + 0x48, 0);
    g_write32(g_read32(p) + 0x4C, 0);
    g_write16(g_read32(p) + 0x50, 0);
    uint32_t single = g_read32(SINGLE_805D9300);
    g_write32(g_read32(p) + 0x54, single);
    uint32_t word = g_read32(WORD_805D9304);
    g_write32(g_read32(p) + 0x44, word);
    g_set_fpr_single(1, single_from_bits(tenth));
    g_set_fpr_single(0, single_from_bits(single));
    g_set_gpr(4, 0xFFFFFFFFu);
    g_set_gpr(3, g_read32(p));
    g_call_from(CLEAR_HALF5A_8013A070, 0x80139BB8);
    g_charge(3);
    g_set_gpr(3, g_read32(p));
    g_set_gpr(4, 1);
    g_call_from(SET_HALF5A_8013A080, 0x80139BC4);
    g_charge(2);
    g_set_gpr(3, g_read32(p));
    g_call_from(RESET_RECORDS48_8013A2A0, 0x80139BCC);
    g_charge(6);
    load_reg(31, f + 0xC);
    g_set_gpr(1, sp);
}

// 80139BE4 (x) -> 8006D160 (frame + 8, 1), x written at frame + 8 first (so the callee
// gets the address of a word holding x). Frame 0x10. Callers: 800606A4 (in 80060660),
// 80154B3C (in 80154A94). Time: 7, 5.
void CallWithWord_80139BE4(void) {
    uint32_t x = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), f = sp - 0x10;
    g_set_gpr(4, 1);
    g_write32(f + 8, x);
    g_set_gpr(3, f + 8);
    g_call_from(CALL_8006D160, 0x80139BFC);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8013A9C0 (...) -> 80154A94 (...), the arguments as they came. Frame 0x10. Callers:
// 8003C650 (in 8003C624), 800EE420 (in 800EE3AC). Time: 4, 5.
void Forward80154A94_8013A9C0(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call_from(CALL_80154A94, 0x8013A9CC);
    g_charge(5);
    g_set_gpr(1, sp);
}
