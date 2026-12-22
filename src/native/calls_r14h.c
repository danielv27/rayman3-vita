// Round 14 batch h, part 1: functions of 8010BBA8-8011BE5C that call other game
// functions. Most of them have one shape: (r3 = a context, r4 = a pointer into a list
// of 0xC-byte items whose word at -0xC is a number, r5 = a 0x10-byte value record) ->
// r3. The value record has the value in its first one to three words and a type number
// at +0xC; the numbers written here are 6 (an integer), 8 (a single), 0xB (an address)
// and 0x15 (three singles). They fetch their arguments with 80136234 (context, item,
// record) -> the next item, and report a number they do not handle with 8013756C (0x27,
// 0). That they are the handlers of a script interpreter, one per opcode (the number at
// item - 0xC), is a guess from that shape; that the type numbers mean what is said
// above is shown by what each path writes next to them.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block with a
// call is charged before it, the callee passes its own time; `mtlr` counts 2 and
// `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers); none of these has one (they are reached through tables).
//
// Frames: each function builds the original's stack frame around its calls on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each saved
// register in its slot, r1 at the frame during the calls, the callee-saved registers
// holding during each call what the original has in them, and the temporaries whose
// addresses go to callees at the original's addresses. At the end the saved registers
// and r1 are put back. Each callee gets the argument registers the original sets;
// those it does not set are left as the previous callee left them. A callee called from
// more than one place is called with g_call_from at every place.
#include <math.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD4_8006C4CC = 0x8006C4CC,    // GetWord4_8006C4CC (p) -> word at p + 4 (native)
    GET_WORD0_8006C4D4 = 0x8006C4D4,    // GetWord0_8006C4D4 (p) -> word at p (native)
    READ_WORD0_800FF5F8 = 0x800FF5F8,   // ReadWord0_800FF5F8 (native)
    VALUE_BY_TYPE_800F05F0 = 0x800F05F0,  // ValueByType_800F05F0 (record) (native)
    GET_FIELD00_8004AC4C = 0x8004AC4C,  // native
    GET_FIELD0C_OR_ZERO_8004ED44 = 0x8004ED44,  // native
    GET_BYTE6C_80049C5C = 0x80049C5C,   // native
    GET_WORD44_BY_INDEX_80049C64 = 0x80049C64,  // (p, index) (native)
    COPY_VEC_BY_INDEX_80049CA4 = 0x80049CA4,    // (out, p, index) (native)
    GET_FLOAT64_BY_INDEX_80049D24 = 0x80049D24,  // (p, index) -> f1 (native)
    CALL_8004EE00 = 0x8004EE00,         // (p, index) -> f1, not native
    CALL_8004EE58 = 0x8004EE58,         // (p, index) -> r3, not native
    COPY_CHAIN_ENTRY_8004EEB0 = 0x8004EEB0,  // (p, index, out) (native)
    GET_FIELD20_8007D8F0 = 0x8007D8F0,  // native
    COPY_VEC34_8006BBD4 = 0x8006BBD4,   // (p, out) (native)
    COPY_VEC24_8006CC08 = 0x8006CC08,   // (p, out) (native)
    COPY_VEC14_8006CC34 = 0x8006CC34,   // (p, out) (native)
    GET_FIELD1C_8008B24C = 0x8008B24C,  // native
    HANDLER_TABLE_B_80106B20 = 0x80106B20,  // HandlerTableB_Byte4 (number) (native)
    CALL_80111F74 = 0x80111F74,         // not native
    CALL_80111F7C = 0x80111F7C,         // not native
    GET_BYTE37_80111F84 = 0x80111F84,   // native
    CALL_80112DAC = 0x80112DAC,         // (context, half, code, 0, record), not native
    COPY_THREE_WORDS_80116BD4 = 0x80116BD4,  // (p, out) (native)
    CALL_8011BC18 = 0x8011BC18,         // (context, item, &out) -> item, not native
    CALL_8011BC94 = 0x8011BC94,         // not native
    LOOKUP_8011BCFC = 0x8011BCFC,       // LookupWithWordOfP_8011BCFC (native)
    PENDING_TAKE_8011C920 = 0x8011C920,  // Pending805D9258_Take (r3, context, &out) (native)
    NEXT_ARG_80136234 = 0x80136234,     // (context, item, record) -> next item, not native
    REPORT_8013756C = 0x8013756C,       // (0x27 or 0x28, 0) for an unhandled number, not native
    CALL_80010258 = 0x80010258,         // fn_vCallVidDll by the disassembler's symbol, not native
    CALL_8002C448 = 0x8002C448,         // RowEntry_SetFloat0_8002C448 (native)
    CHAIN_GET_FIELD7C_8003AF68 = 0x8003AF68,  // native
    CALL_80040088 = 0x80040088,         // not native
    CALL_800407C0 = 0x800407C0,         // not native
    COPY_ENTRIES14_800408EC = 0x800408EC,  // native
    GET_WORD10_80040920 = 0x80040920,   // native
    LIST_NTH_WORDC_80044FAC = 0x80044FAC,  // ListNthWordC_80044FAC (native)
    SET_LIMIT156_800472B4 = 0x800472B4,  // native
    CALL_80047350 = 0x80047350,         // not native
    GET_BYTE6D_80049C54 = 0x80049C54,   // native
    SET_BYTE6D_80049D64 = 0x80049D64,   // native
    SET_BYTE6C_80049D6C = 0x80049D6C,   // native
    SET_VEC4C_BY_INDEX_80049D74 = 0x80049D74,  // native
    SET_WORD44_BY_INDEX_80049DAC = 0x80049DAC,  // native
    SET_FLOAT64_SLOT_80049DD0 = 0x80049DD0,  // native
    CALL_8004A07C = 0x8004A07C,         // not native
    CALL_8004EE30 = 0x8004EE30,         // (e, i) with a single in f1, not native
    SET_WORD44_8004EE88 = 0x8004EE88,   // SetWord44OfField04_04_8004EE88 (native)
    SET_TRIPLE4C_8004EEF8 = 0x8004EEF8,  // SetTriple4CThrough4_4_8004EEF8 (native)
    CALL_80054C08 = 0x80054C08,         // not native
    CALL_80058224 = 0x80058224,         // not native
    SET_STATE2_AND_VEC4_8007D8B0 = 0x8007D8B0,  // native
    GET_FIELD24_8007D8E8 = 0x8007D8E8,  // native
    SET_WORD4_AFTER_CALL_8007DE8C = 0x8007DE8C,  // native
    SET_TRANSFORMS_8007FD54 = 0x8007FD54,  // SetTransformsAndClearSpeeds_8007FD54 (native)
    CALL_8008E484 = 0x8008E484,         // not native
    FIELD20_SET_80094FF0 = 0x80094FF0,  // Field20_Set (p, v) (native)
    CALL_WITH_TEMP_80096A54 = 0x80096A54,  // native
    FIELD20_GET_80097394 = 0x80097394,  // Field20_Get (p) (native)
    SELECT_ENTRY_8009F4C0 = 0x8009F4C0,  // SelectEntryByName80475E9C_8009F4C0 (native)
    SET_BYTE17_8009F550 = 0x8009F550,   // SetByte17Of80475E9C_8009F550 (native)
    READ_WORD24_8010574C = 0x8010574C,  // ReadWord24_8010574C (p) (native)
    TABLE_BYTE4_80106B74 = 0x80106B74,  // Table8022A248_Byte4 (number) (native)
    STORE_WORD24_80123C44 = 0x80123C44,  // StoreWord24_80123C44 (p, v) (native)
    STORE_WORD10_80123C6C = 0x80123C6C,  // native
    CALL_80125BF0 = 0x80125BF0,         // (entry), not native
    CALL_80125D60 = 0x80125D60,         // (entry), not native
    CALL_80125EBC = 0x80125EBC,         // (entry), not native
    CLEAR_ALL_SLOTS_80133DE4 = 0x80133DE4,  // native
    SET_BYTE805D92A0_80135EC8 = 0x80135EC8,  // native
    SET_BYTE805D93C1_80140520 = 0x80140520,  // native
    CALL_80140530 = 0x80140530,         // not native
    CALL_80140538 = 0x80140538,         // not native

    WORD_805D775C = 0x805D775C,         // r13 - 0x7824
    WORD_805D927C = 0x805D927C,         // r13 - 0x5D04
    COUNT_805D9288 = 0x805D9288,        // r13 - 0x5CF8, a halfword: entries at 8038C2C0
    ENTRIES_8038C2C0 = 0x8038C2C0,      // 0x24-byte entries, a kind byte at +0x20
    INT_BIAS_805DB680 = 0x805DB680,     // the double 0x4330000080000000 (r2 - 0x6360)

    ZERO_805DB558 = 0x805DB558,         // the single 0.0 (r2 - 0x6488)
    ZERO_805DB660 = 0x805DB660,         // the single 0.0 (r2 - 0x6380)
    MINUS_TWO_805DB5BC = 0x805DB5BC,    // the single -2.0 (r2 - 0x6424)
    INT_BIAS_805DB568 = 0x805DB568,     // the double 0x4330000080000000 (r2 - 0x6478)
};

// ---------------------------------------------------------------------------------
// Floats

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

static double load_double(uint32_t addr) {
    uint64_t bits = ((uint64_t)g_read32(addr) << 32) | g_read32(addr + 4);
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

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

// slw: a shift by the low six bits of n; 32 and more give 0.
static uint32_t shift_left(uint32_t value, uint32_t n) {
    n &= 0x3F;
    return n >= 32 ? 0 : value << n;
}

// fneg: the sign bit turned over (also of a zero or a NaN).
static double negate(double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    bits ^= 0x8000000000000000ull;
    memcpy(&value, &bits, sizeof value);
    return value;
}

// lfs fN from addr, fneg fN, stfs fN back to dst: dst gets the word with its sign bit
// turned over; fN is left with the negated value in its first half and the loaded one in
// its second.
static void negate_single_via(int n, uint32_t addr, uint32_t dst) {
    uint32_t bits = g_read32(addr);
    double loaded = single_from_bits(bits);
    g_write32(dst, bits ^ 0x80000000u);
    g_set_fpr_single(n, loaded);
    g_set_fpr(n, negate(loaded));
}

// ---------------------------------------------------------------------------------
// Frames

typedef struct {
    uint32_t sp;        // the caller's r1
    uint32_t frame;     // sp - size
    int first;          // first saved register (r14-r31), 32 when none
    uint32_t at;        // offset of its slot in the frame
} Frame;

// stwu r1, -size(r1); the return address at sp + 4; registers first..31 saved at
// frame + at, upwards (as stmw or a run of stw leaves them); r1 = the frame.
static void open_frame(Frame *f, uint32_t size, int first, uint32_t at) {
    f->sp = g_gpr(1);
    f->frame = f->sp - size;
    f->first = first;
    f->at = at;
    g_write32(f->frame, f->sp);
    g_write32(f->sp + 4, g_lr());
    for (int r = first; r < 32; r++)
        g_write32(f->frame + at + 4 * (uint32_t)(r - first), g_gpr(r));
    g_set_gpr(1, f->frame);
}

// The epilogue: the saved registers loaded back from their slots, r1 put back.
static void close_frame(const Frame *f) {
    for (int r = f->first; r < 32; r++)
        g_set_gpr(r, g_read32(f->frame + f->at + 4 * (uint32_t)(r - f->first)));
    g_set_gpr(1, f->sp);
}

// 8013756C (code, 0): the report of an unhandled number (code 0x27 or 0x28), from the
// bl at site.
static void report_unhandled_from(uint32_t code, uint32_t site) {
    g_set_gpr(3, code);
    g_set_gpr(4, 0);
    g_call_from(REPORT_8013756C, site);
}

// ---------------------------------------------------------------------------------

// 8010BBA8 (context, item, record) -> the item after the argument + 0xC: fetches an
// argument into a temporary record at frame + 0xC (80136234), passes that to
// ValueByType_800F05F0, and takes the item it returns; when that item's word at +4 is 2,
// 8011BC18 (context, item + 0xC, frame + 8) fills frame + 8 and gives the next item,
// otherwise frame + 8 = context. Then ReadWord0_800FF5F8 (the word at +0xC of what
// GetWord4_8006C4CC (the word at frame + 8) returns), whose result is dropped; record =
// 0 with type 6. Returns that item + 0xC (INT).
// Frame 0x30: r28-r31 at +0x20..+0x2C (r28 = context, r30 = record from the first call,
// r29 = the item from the second, r31 = the "word +4 is 2" flag from the third).
// Time: 11, 4, 5, then 4 + the call + 3 (word 2) or 3; 2, 2, 14.
void ScriptOp_8010BBA8(void) {
    uint32_t context = G_ARG(0), record = G_ARG(2);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x30, 28, 0x20);
    g_set_gpr(30, record);
    g_set_gpr(28, context);
    g_set_gpr(5, f.frame + 0xC);
    g_call(NEXT_ARG_80136234);
    uint32_t item = g_gpr(3);
    g_set_gpr(29, item);
    g_set_gpr(3, f.frame + 0xC);
    g_charge(4);
    g_call(VALUE_BY_TYPE_800F05F0);
    g_charge(5);
    uint32_t flag = g_read32(item + 4) == 2;
    g_set_gpr(31, flag);
    if (flag) {
        g_charge(4);
        g_set_gpr(3, context);
        g_set_gpr(4, item + 0xC);
        g_set_gpr(5, f.frame + 8);
        g_call(CALL_8011BC18);
        item = g_gpr(3);
        g_set_gpr(29, item);
        g_charge(3);
    } else {
        g_charge(3);
        g_write32(f.frame + 8, context);
    }
    g_charge(2);
    g_set_gpr(3, g_read32(f.frame + 8));
    g_call(GET_WORD4_8006C4CC);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call(READ_WORD0_800FF5F8);
    g_charge(14);
    g_write32(record, 0);
    g_write32(record + 0xC, 6);
    close_frame(&f);
    G_RETURN(item + 0xC);
}

// 8010E2B0 (context, item, record) -> the next item: numbers 0x120-0x123 (the word at
// item - 0xC). Each first takes a pending entry with HandlerTableB_Byte4 (number) and
// Pending805D9258_Take (that, context, frame + 8); p = the word at +0x14 of what
// GetWord4_8006C4CC (the word at frame + 8) returns.
//   0x120: record = the byte GetByte6C_80049C5C (p) returns (0 when p is null), type 6.
//   0x121: an argument (80136234) gives an index i (the halfword at record + 2, signed);
//     record = GetWord4_8006C4CC (q) when q = GetWord44ByIndex_80049C64 (p, i) is not
//     null and GetWord0_8006C4D4 (q) is 2 (q is fetched anew for each), else 0; type
//     0xB. Null p: 0, type 0xB.
//   0x122: an argument gives i; CopyVecByIndexOrDefault_80049CA4 (frame + 0xC, p, i)
//     fills a temporary that is copied to the record; null p: three 0.0; type 0x15.
//   0x123: an argument gives i; record = the single GetFloat64ByIndex_80049D24 (p, i)
//     returns (0.0 for a null p), type 8.
//   Others: nothing more.
// Returns the item 80136234 returned, or the item given when no argument was fetched
// (INT). Float registers: f0 = 0.0 (both halves) on 0x122 with p null; f1 = 0.0 (both
// halves) on 0x123 with p null; otherwise as the callees leave them.
// Frame 0x30: r26-r31 by stmw at +0x18 (r26 = context, r27 = p from the third call on,
// r28 = 0 then the byte, r29 = the number, then i on 0x121, r30 = item then the next
// item, r31 = record); temporaries at +8 and +0xC..+0x14.
// Time: 21, 3, 2, 3, then by the number (below), 17 at the end.
void ScriptOp_8010E2B0(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1), record = G_ARG(2);
    Frame f;
    g_charge(21);
    open_frame(&f, 0x30, 26, 0x18);
    g_set_gpr(30, item);
    g_set_gpr(26, context);
    g_set_gpr(31, record);
    g_set_gpr(28, 0);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(29, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(HANDLER_TABLE_B_80106B20);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(f.frame + 8));
    g_call_from(GET_WORD4_8006C4CC, 0x8010E2EC);
    g_charge(3);
    uint32_t p = g_read32(g_gpr(3) + 0x14);
    g_set_gpr(27, p);
    uint32_t result = item;
    if (number == 0x122) {
        g_charge(4);
        g_set_gpr(3, context);
        g_set_gpr(4, item);
        g_set_gpr(5, record);
        g_call_from(NEXT_ARG_80136234, 0x8010E3E4);
        g_charge(5);
        uint32_t word = g_read32(record);
        result = g_gpr(3);
        g_set_gpr(30, result);
        uint32_t index = (uint32_t)(int32_t)(int16_t)word;
        g_set_gpr(5, index);
        if (p != 0) {
            g_charge(3);
            g_set_gpr(4, p);
            g_set_gpr(3, f.frame + 0xC);
            g_call(COPY_VEC_BY_INDEX_80049CA4);
            g_charge(7);
            uint32_t x = g_read32(f.frame + 0xC);
            uint32_t y = g_read32(f.frame + 0x10);
            g_write32(record, x);
            g_write32(record + 4, y);
            g_write32(record + 8, g_read32(f.frame + 0x14));
        } else {
            g_charge(4);
            uint32_t zero = g_read32(ZERO_805DB558);
            g_set_fpr_single(0, single_from_bits(zero));
            g_write32(record, zero);
            g_write32(record + 4, zero);
            g_write32(record + 8, zero);
        }
        g_charge(3);
        g_write32(record + 0xC, 0x15);
    } else if (number > 0x122) {
        g_charge(1 + 2);
        if (number < 0x124) {  // 0x123
            g_charge(1);
            g_charge(4);
            g_set_gpr(3, context);
            g_set_gpr(4, item);
            g_set_gpr(5, record);
            g_call_from(NEXT_ARG_80136234, 0x8010E44C);
            g_charge(5);
            uint32_t word = g_read32(record);
            result = g_gpr(3);
            g_set_gpr(30, result);
            uint32_t index = (uint32_t)(int32_t)(int16_t)word;
            g_set_gpr(4, index);
            uint32_t bits;
            if (p != 0) {
                g_charge(2);
                g_set_gpr(3, p);
                g_call(GET_FLOAT64_BY_INDEX_80049D24);
                g_charge(1);
                bits = store_single_bits(g_fpr(1));
            } else {
                g_charge(1);
                bits = g_read32(ZERO_805DB558);
                g_set_fpr_single(1, single_from_bits(bits));
            }
            g_charge(3);
            g_write32(record, bits);
            g_write32(record + 0xC, 8);
        }
    } else {
        g_charge(1 + 2);
        if (number == 0x120) {
            g_charge(2);
            uint32_t byte = 0;
            if (p != 0) {
                g_charge(2);
                g_set_gpr(3, p);
                g_call(GET_BYTE6C_80049C5C);
                g_charge(1);
                byte = g_gpr(3) & 0xFF;
                g_set_gpr(28, byte);
            }
            g_charge(5);
            g_write32(record, (uint32_t)(int32_t)(int16_t)byte);
            g_write32(record + 0xC, 6);
        } else if (number > 0x120) {  // 0x121
            g_charge(1);
            g_charge(4);
            g_set_gpr(3, context);
            g_set_gpr(4, item);
            g_set_gpr(5, record);
            g_call_from(NEXT_ARG_80136234, 0x8010E350);
            g_charge(5);
            uint32_t word = g_read32(record);
            result = g_gpr(3);
            g_set_gpr(30, result);
            uint32_t index = (uint32_t)(int32_t)(int16_t)word;
            g_set_gpr(29, index);
            if (p != 0) {
                g_charge(3);
                g_set_gpr(3, p);
                g_set_gpr(4, index);
                g_call_from(GET_WORD44_BY_INDEX_80049C64, 0x8010E370);
                g_charge(2);
                uint32_t value;
                if (g_gpr(3) == 0) {
                    g_charge(2);
                    value = 0;
                } else {
                    g_charge(3);
                    g_set_gpr(3, p);
                    g_set_gpr(4, index);
                    g_call_from(GET_WORD44_BY_INDEX_80049C64, 0x8010E38C);
                    g_charge(1);
                    g_call(GET_WORD0_8006C4D4);
                    g_charge(2);
                    if (g_gpr(3) != 2) {
                        g_charge(2);
                        value = 0;
                    } else {
                        g_charge(3);
                        g_set_gpr(3, p);
                        g_set_gpr(4, index);
                        g_call_from(GET_WORD44_BY_INDEX_80049C64, 0x8010E3AC);
                        g_charge(1);
                        g_call_from(GET_WORD4_8006C4CC, 0x8010E3B0);
                        value = g_gpr(3);
                    }
                }
                g_charge(4);
                g_write32(record, value);
                g_write32(record + 0xC, 0xB);
            } else {
                g_charge(5);
                g_write32(record, 0);
                g_write32(record + 0xC, 0xB);
            }
        } else {
            g_charge(1 + 1);
        }
    }
    g_charge(17);
    close_frame(&f);
    G_RETURN(result);
}

// 8010FB20 (context, item, record) -> the next item: three arguments fetched into the
// record (80136234 three times); the first two, three singles each, are copied to
// b = frame + 0x14 and c = frame + 0x20 as they come; the third is a scale s (a single
// when its type is 8, else an integer made a single). record = s * (b + c * k) with
// k = -2.0 * (b . c) (the dot product by fused multiply-adds), type 0x15: b reflected
// about c, when c has length 1 (a guess at the purpose). Returns the third call's item
// (INT). Float registers: f0 = s * z, f1 = s * y, f2 = s * x (x, y, z of the sum), f3 =
// the sum's z, f4 its y, f5 = k * c.z, f6 = s, f7 = b.y, f8 = b.z; all singles (both
// halves). The products k * c and the sums go through frame + 8..+0x10 on the way.
// Frame 0x40: r30 = context, r31 = record at +0x38, +0x3C; temporaries at +8..+0x10,
// +0x14..+0x28, and +0x30 (the integer conversion's two words).
// Time: 8, 10, 10, 3, then 2 (single) or 8 (integer), 44.
void ScriptOp_8010FB20(void) {
    uint32_t context = G_ARG(0), record = G_ARG(2);
    Frame f;
    g_charge(8);
    open_frame(&f, 0x40, 30, 0x38);
    g_set_gpr(31, record);
    g_set_gpr(30, context);
    g_call_from(NEXT_ARG_80136234, 0x8010FB3C);
    uint32_t b = f.frame + 0x14, c = f.frame + 0x20;
    for (int i = 0; i < 2; i++) {
        uint32_t to = i == 0 ? b : c;
        g_charge(10);
        uint32_t w0 = g_read32(record);
        g_set_gpr(4, g_gpr(3));
        uint32_t w1 = g_read32(record + 4);
        g_set_gpr(3, context);
        uint32_t w2 = g_read32(record + 8);
        g_write32(to, w0);
        g_write32(to + 4, w1);
        g_write32(to + 8, w2);
        g_set_gpr(5, record);
        g_set_gpr(6, w1);
        g_call_from(NEXT_ARG_80136234, i == 0 ? 0x8010FB64 : 0x8010FB8C);
    }
    uint32_t result = g_gpr(3);
    g_charge(3);
    double s;
    if (g_read32(record + 0xC) == 8) {
        g_charge(2);
        s = load_single(record);
    } else {
        g_charge(8);
        uint32_t value = g_read32(record);
        g_write32(f.frame + 0x30, 0x43300000);
        g_write32(f.frame + 0x34, value ^ 0x80000000u);
        double bias = load_double(INT_BIAS_805DB568);
        double wide = load_double(f.frame + 0x30);
        s = g_single(wide - bias);
    }
    g_charge(44);
    double f7 = load_single(b + 4);
    double f4 = load_single(c + 4);
    double f3 = load_single(b);
    float f0 = g_single(f7 * f4);
    double f1 = load_single(c);
    double f8 = load_single(b + 8);
    double f5 = load_single(c + 8);
    f0 = g_fmadds((float)f3, (float)f1, f0);
    double f2 = load_single(MINUS_TWO_805DB5BC);
    f0 = g_fmadds((float)f8, (float)f5, f0);
    float k = g_single(f2 * f0);
    float kx = g_single((double)k * f1);
    float ky = g_single((double)k * f4);
    float kz = g_single((double)k * f5);
    float sx = g_single((double)kx + f3);
    g_write32(f.frame + 8, float_bits(kx));
    float sy = g_single((double)ky + f7);
    g_write32(f.frame + 0xC, float_bits(ky));
    float sz = g_single((double)kz + f8);
    float rx = g_single(s * sx);
    g_write32(f.frame + 8, float_bits(sx));
    float ry = g_single(s * sy);
    float rz = g_single(s * sz);
    g_write32(f.frame + 0x10, float_bits(kz));
    g_write32(f.frame + 0xC, float_bits(sy));
    g_write32(f.frame + 8, float_bits(rx));
    g_write32(f.frame + 0x10, float_bits(sz));
    g_write32(f.frame + 0xC, float_bits(ry));
    g_write32(f.frame + 0x10, float_bits(rz));
    g_write32(record, g_read32(f.frame + 8));
    g_write32(record + 4, g_read32(f.frame + 0xC));
    g_write32(record + 8, g_read32(f.frame + 0x10));
    g_write32(record + 0xC, 0x15);
    g_set_fpr_single(0, rz);
    g_set_fpr_single(1, ry);
    g_set_fpr_single(2, rx);
    g_set_fpr_single(3, sz);
    g_set_fpr_single(4, sy);
    g_set_fpr_single(5, kz);
    g_set_fpr_single(6, s);
    g_set_fpr_single(7, f7);
    g_set_fpr_single(8, f8);
    close_frame(&f);
    G_RETURN(result);
}

// 80110584 (context, item, record) -> item: takes a pending entry (HandlerTableB_Byte4
// (number), Pending805D9258_Take (that, context, frame + 8)); q = the word at +8 of what
// GetWord4_8006C4CC (the word at frame + 8) returns. When q is null or GetField00 (q) is
// 0: nothing more. Else GetField00 (q) again (its result dropped); then for number
// 0x147: starting from the word at frame + 8, steps r = GetField1C_8008B24C (r) until r
// is null or GetWord0_8006C4D4 (r) is 2; record = GetWord4_8006C4CC (r) when r is not
// null and GetWord0_8006C4D4 (r) (asked again) is 2, else 0; type 0xB. For any other
// number, 8013756C (0x27, 0). Returns item (INT).
// Frame 0x20: r28-r31 at +0x10..+0x1C (r28 = item, r29 = record, r30 = the number,
// r31 = context, then q, then r); temporary at +8.
// Time: 13, 3, 2, 3, then (q not null) 2 and 2; 2 to the end when nothing more; else 2,
// 2, then 0x147: 1, each pass 2 + 2 (+ 1 + 2 when r is not null), 2, then 2 + 2 (+ 2)
// or 2; 5; other numbers: 1, 3, 1; 9 at the end.
void ScriptOp_80110584(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1), record = G_ARG(2);
    Frame f;
    g_charge(13);
    open_frame(&f, 0x20, 28, 0x10);
    g_set_gpr(31, context);
    g_set_gpr(29, record);
    g_set_gpr(28, item);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(30, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(HANDLER_TABLE_B_80106B20);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(f.frame + 8));
    g_call_from(GET_WORD4_8006C4CC, 0x801105C8);
    g_charge(3);
    uint32_t q = g_read32(g_gpr(3) + 8);
    g_set_gpr(31, q);
    int go_on = 0;
    if (q != 0) {
        g_charge(2);
        g_set_gpr(3, q);
        g_call_from(GET_FIELD00_8004AC4C, 0x801105DC);
        g_charge(2);
        go_on = g_gpr(3) != 0;
    }
    if (!go_on) {
        g_charge(2);
    } else {
        g_charge(2);
        g_set_gpr(3, q);
        g_call_from(GET_FIELD00_8004AC4C, 0x801105F4);
        g_charge(2);
        if (number == 0x147) {
            g_charge(1);
            uint32_t r = g_read32(f.frame + 8);
            g_set_gpr(31, r);
            for (;;) {
                g_charge(2);
                g_set_gpr(3, r);
                g_call(GET_FIELD1C_8008B24C);
                g_charge(2);
                r = g_gpr(3);
                g_set_gpr(31, r);
                if (r == 0) break;
                g_charge(1);
                g_call_from(GET_WORD0_8006C4D4, 0x80110618);
                g_charge(2);
                if (g_gpr(3) == 2) break;
            }
            g_charge(2);
            uint32_t value;
            if (r == 0) {
                g_charge(2);
                value = 0;
            } else {
                g_charge(2);
                g_set_gpr(3, r);
                g_call_from(GET_WORD0_8006C4D4, 0x80110638);
                g_charge(2);
                if (g_gpr(3) != 2) {
                    g_charge(2);
                    value = 0;
                } else {
                    g_charge(2);
                    g_set_gpr(3, r);
                    g_call_from(GET_WORD4_8006C4CC, 0x80110650);
                    value = g_gpr(3);
                }
            }
            g_charge(5);
            g_write32(record, value);
            g_write32(record + 0xC, 0xB);
        } else {
            g_charge(1);
            g_charge(3);
            report_unhandled_from(0x27, 0x80110670);
            g_charge(1);
        }
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(item);
}

// 801108FC (context, item, record) -> the next item: numbers 0x152-0x154. Takes a
// pending entry (HandlerTableB_Byte4 (number), Pending805D9258_Take (that, context,
// frame + 8)), fetches an argument into a temporary record at frame + 0x18 (80136234);
// i = its first halfword, signed; e = the word at frame + 8.
//   0x152: record = the single 8004EE00 (e, i) returns, type 8.
//   0x153: record = 8004EE58 (e, i), type 6.
//   0x154: CopyChainEntry4C_8004EEB0 (e, i, frame + 0xC) fills a temporary that is
//     copied to the record, type 0x15.
//   Others: 8013756C (0x27, 0).
// Returns the item 80136234 returned (INT).
// Frame 0x40: r28-r31 at +0x30..+0x3C (r28 = context, r29 = item then the next item,
// r30 = record, r31 = the number); temporaries at +8, +0xC..+0x14, +0x18..+0x24.
// Time: 13, 3, 4, 5, then 0x152: 1, 2, 2, 4, 1; 0x153: 2, 4, 1; 0x154: 1, 2, 1, 3, 9,
// 1; others below 0x152: 1, 2, 1, 3, 2; above 0x154: 1, 2, 3, 2; 9 at the end.
void ScriptOp_801108FC(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1), record = G_ARG(2);
    Frame f;
    g_charge(13);
    open_frame(&f, 0x40, 28, 0x30);
    g_set_gpr(30, record);
    g_set_gpr(29, item);
    g_set_gpr(28, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(31, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(HANDLER_TABLE_B_80106B20);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(4);
    g_set_gpr(3, context);
    g_set_gpr(4, item);
    g_set_gpr(5, f.frame + 0x18);
    g_call(NEXT_ARG_80136234);
    g_charge(5);
    uint32_t word = g_read32(f.frame + 0x18);
    uint32_t result = g_gpr(3);
    g_set_gpr(29, result);
    uint32_t index = (uint32_t)(int32_t)(int16_t)word;
    g_set_gpr(4, index);
    int handled = 1;
    if (number == 0x153) {
        g_charge(2);
        g_set_gpr(3, g_read32(f.frame + 8));
        g_call(CALL_8004EE58);
        g_charge(4);
        g_write32(record, g_gpr(3));
        g_write32(record + 0xC, 6);
    } else if (number > 0x153) {
        g_charge(1 + 2);
        if (number >= 0x155) {
            handled = 0;
        } else {
            g_charge(1);
            g_charge(3);
            g_set_gpr(3, g_read32(f.frame + 8));
            g_set_gpr(5, f.frame + 0xC);
            g_call(COPY_CHAIN_ENTRY_8004EEB0);
            g_charge(9);
            uint32_t x = g_read32(f.frame + 0xC);
            g_write32(record, x);
            g_write32(record + 4, g_read32(f.frame + 0x10));
            g_write32(record + 8, g_read32(f.frame + 0x14));
            g_write32(record + 0xC, 0x15);
        }
    } else {
        g_charge(1 + 2);
        if (number >= 0x152) {
            g_charge(2);
            g_set_gpr(3, g_read32(f.frame + 8));
            g_call(CALL_8004EE00);
            g_charge(4);
            g_write32(record, store_single_bits(g_fpr(1)));
            g_write32(record + 0xC, 8);
        } else {
            g_charge(1);
            handled = 0;
        }
    }
    if (handled) {
        g_charge(1);
    } else {
        g_charge(3);
        report_unhandled_from(0x27, 0x801109E4);
        g_charge(2);
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(result);
}

// 8011139C (context, item, record) -> item: numbers 0x164-0x166. Takes a pending entry
// (HandlerTableB_Byte4 (number), Pending805D9258_Take (that, context, frame + 8));
// w = the word at +4 of what GetWord4_8006C4CC (the word at frame + 8) returns. When w
// is null: record = 0. Else record = the low byte of GetByte37_80111F84 (w) for 0x164,
// 80111F7C (w) for 0x165, 80111F74 (w) for 0x166; 0 after 8013756C (0x27, 0) for any
// other number. Type 6 in every case. Returns item (INT).
// Frame 0x30: r27-r31 by stmw at +0x1C (r27 = context, r28 = item, r29 = record, r30 =
// 0 then the byte, r31 = the number); temporary at +8.
// Time: 21, 3, 2, 3, then (w not null) 2 and 0x164: 1, 2, 1, 2; 0x165: 1, 2; 0x166: 1,
// 2, 1, 1, 2; others: below 1, 2, 1, 3; above 1, 2, 3; 20 at the end.
void ScriptOp_8011139C(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1), record = G_ARG(2);
    Frame f;
    g_charge(21);
    open_frame(&f, 0x30, 27, 0x1C);
    g_set_gpr(28, item);
    g_set_gpr(27, context);
    g_set_gpr(29, record);
    g_set_gpr(30, 0);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(31, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(HANDLER_TABLE_B_80106B20);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(f.frame + 8));
    g_call(GET_WORD4_8006C4CC);
    g_charge(3);
    uint32_t w = g_read32(g_gpr(3) + 4);
    g_set_gpr(3, w);
    uint32_t value = 0;
    if (w != 0) {
        g_charge(2);
        uint32_t callee = 0;
        if (number == 0x165) {
            callee = CALL_80111F7C;
        } else if (number > 0x165) {
            g_charge(1 + 2);
            if (number < 0x167) {
                g_charge(1);
                callee = CALL_80111F74;
            }
        } else {
            g_charge(1 + 2);
            if (number >= 0x164) callee = GET_BYTE37_80111F84;
            else g_charge(1);
        }
        if (callee == GET_BYTE37_80111F84) {
            g_charge(1);
            g_call(GET_BYTE37_80111F84);
            g_charge(2);
            value = g_gpr(3) & 0xFF;
            g_set_gpr(30, value);
        } else if (callee == CALL_80111F7C) {
            g_charge(1);
            g_call(CALL_80111F7C);
            g_charge(2);
            value = g_gpr(3) & 0xFF;
            g_set_gpr(30, value);
        } else if (callee == CALL_80111F74) {
            g_charge(1);
            g_call(CALL_80111F74);
            g_charge(2);
            value = g_gpr(3) & 0xFF;
            g_set_gpr(30, value);
        } else {
            g_charge(3);
            report_unhandled_from(0x27, 0x80111438);
        }
    }
    g_charge(20);
    g_write32(record, value);
    g_write32(record + 0xC, 6);
    close_frame(&f);
    G_RETURN(item);
}

// 80115DDC (context, item, record) -> the next item: numbers 0xD9-0xDC. Fetches an
// argument into a temporary record at frame + 0x14 (80136234); v = frame + 8..+0x10 is
// set to three 0.0. When the argument's first word p is not null, q = GetField20_8007D8F0
// (p) and:
//   0xD9: CopyVec34_8006BBD4 (q, v);
//   0xDA: CopyVec14_8006CC34 (q, v), then the three singles of v negated in place;
//   0xDB: CopyThreeWordsFrom4_80116BD4 (q, v);
//   0xDC: CopyVec24_8006CC08 (q, v);
//   others: 8013756C (0x27, 0).
// record = v, type 0x15. Returns the item 80136234 returned (INT). Float registers:
// f0 = 0.0 (both halves) before the calls; on 0xDA f2, f1, f0 = the x, y, z of v negated
// (first half), as copied (second half).
// Frame 0x40: r29-r31 at +0x34..+0x3C (r29 = the next item, r30 = record, r31 = the
// number); temporaries at +8..+0x10 and +0x14..+0x20.
// Time: 10, 8, then (p not null) 0xD9: 2, 2, 1, 2, 2, 1; 0xDA: 2, 1, 2, 1, 2, 2, 10;
// 0xDB: 2, 2, 2, 1; 0xDC: 2, 1, 2, 1, 2, 2, 1; others below: 2, 1, 2, 1, 1, 3; above:
// 2, 1, 2, 3; 17 at the end.
void ScriptOp_80115DDC(void) {
    uint32_t item = G_ARG(1), record = G_ARG(2);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x40, 29, 0x34);
    g_set_gpr(30, record);
    g_set_gpr(5, f.frame + 0x14);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(31, (uint32_t)number);
    g_call(NEXT_ARG_80136234);
    g_charge(8);
    uint32_t p = g_read32(f.frame + 0x14);
    uint32_t result = g_gpr(3);
    g_set_gpr(29, result);
    uint32_t zero = g_read32(ZERO_805DB558);
    g_set_fpr_single(0, single_from_bits(zero));
    uint32_t v = f.frame + 8;
    g_write32(v, zero);
    g_write32(v + 4, zero);
    g_write32(v + 8, zero);
    if (p != 0) {
        uint32_t copy = 0, site = 0;
        int negate_after = 0;
        g_charge(2);
        if (number == 0xDB) {
            copy = COPY_THREE_WORDS_80116BD4;
            site = 0x80115E9C;
        } else if (number > 0xDB) {
            g_charge(1 + 2);
            if (number < 0xDD) {
                g_charge(1);
                copy = COPY_VEC24_8006CC08;
                site = 0x80115EB0;
            }
        } else {
            g_charge(1 + 2);
            if (number == 0xD9) {
                copy = COPY_VEC34_8006BBD4;
                site = 0x80115E50;
            } else {
                g_charge(1);
                if (number > 0xD9) {
                    copy = COPY_VEC14_8006CC34;
                    site = 0x80115E64;
                    negate_after = 1;
                } else {
                    g_charge(1);
                }
            }
        }
        if (copy != 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call_from(GET_FIELD20_8007D8F0, site);
            g_charge(2);
            g_set_gpr(4, v);
            if (copy == COPY_VEC34_8006BBD4) g_call(COPY_VEC34_8006BBD4);
            else if (copy == COPY_VEC14_8006CC34) g_call(COPY_VEC14_8006CC34);
            else if (copy == COPY_THREE_WORDS_80116BD4) g_call(COPY_THREE_WORDS_80116BD4);
            else g_call(COPY_VEC24_8006CC08);
            if (negate_after) {
                g_charge(10);
                negate_single_via(2, v, v);
                negate_single_via(1, v + 4, v + 4);
                negate_single_via(0, v + 8, v + 8);
            } else {
                g_charge(1);
            }
        } else {
            g_charge(3);
            report_unhandled_from(0x27, 0x80115EC8);
        }
    }
    g_charge(17);
    uint32_t x = g_read32(v);
    g_write32(record, x);
    g_write32(record + 4, g_read32(v + 4));
    g_write32(record + 8, g_read32(v + 8));
    g_write32(record + 0xC, 0x15);
    close_frame(&f);
    G_RETURN(result);
}

// 801160A8 (context, item, record) -> the item after the second argument: numbers
// 0xDE-0xE1. Fetches an argument (80136234 into the record); a = GetField0COrZero (the
// word at +4 of the record's first word); fetches a second argument; h = the record's
// first word's low halfword; record = three 0.0, type 0x15; then 80112DAC (a, h, code,
// 0, record) with code 2 for 0xDE, 1 for 0xDF, 3 for 0xE0, 0 for 0xE1 and 0xFF for any
// other number. Returns the second call's item (INT). Float registers: f0 = 0.0 (both
// halves) before the last call.
// Frame 0x20: r28-r31 at +0x10..+0x1C (r28 = record, r29 = context then a, r30 = the
// number, r31 = the items as they come).
// Time: 11, 4, 6, 9, then 0xDE: 1, 2, 2; 0xDF: 1, 2, 1, 2; 0xE0: 2; 0xE1: 1, 2, 1, 2;
// below 0xDE: 1, 2, 1, 1, 1; above 0xE1: 1, 2, 1; 6 and 10.
void ScriptOp_801160A8(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1), record = G_ARG(2);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 28, 0x10);
    g_set_gpr(29, context);
    g_set_gpr(28, record);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(30, (uint32_t)number);
    g_call_from(NEXT_ARG_80136234, 0x801160D0);
    g_charge(4);
    uint32_t first = g_read32(record);
    g_set_gpr(4, first);
    g_set_gpr(31, g_gpr(3));
    g_set_gpr(3, g_read32(first + 4));
    g_call(GET_FIELD0C_OR_ZERO_8004ED44);
    g_charge(6);
    uint32_t a = g_gpr(3);
    g_set_gpr(3, context);
    g_set_gpr(29, a);
    g_set_gpr(4, g_gpr(31));
    g_set_gpr(5, record);
    g_call_from(NEXT_ARG_80136234, 0x801160F8);
    g_charge(9);
    uint32_t word = g_read32(record);
    uint32_t zero = g_read32(ZERO_805DB558);
    g_set_fpr_single(0, single_from_bits(zero));
    uint32_t result = g_gpr(3);
    g_set_gpr(31, result);
    g_set_gpr(4, word & 0xFFFF);
    g_write32(record, zero);
    g_write32(record + 4, zero);
    g_write32(record + 8, zero);
    uint32_t code;
    if (number == 0xE0) {
        g_charge(2);
        code = 3;
    } else if (number > 0xE0) {
        g_charge(1 + 2);
        if (number >= 0xE2) {
            g_charge(1);
            code = 0xFF;
        } else {
            g_charge(1 + 2);
            code = 0;
        }
    } else {
        g_charge(1 + 2);
        if (number == 0xDE) {
            g_charge(2);
            code = 2;
        } else if (number > 0xDE) {
            g_charge(1 + 2);
            code = 1;
        } else {
            g_charge(1 + 1 + 1);
            code = 0xFF;
        }
    }
    g_charge(6);
    g_write32(record + 0xC, 0x15);
    g_set_gpr(3, a);
    g_set_gpr(5, code);
    g_set_gpr(6, 0);
    g_set_gpr(7, record);
    g_call(CALL_80112DAC);
    g_charge(10);
    close_frame(&f);
    G_RETURN(result);
}

// 8011BAC8 (context, item, record) -> the next item: numbers 0x11-0x14 on three singles.
// a = an argument fetched into a temporary record at frame + 0x18 (80136234); for every
// number but 0x13 a second one b is fetched into frame + 8. record, type 0x15 (written
// first) = a + b for 0x11, a - b for 0x12, -a for 0x13 (each word's sign bit turned
// over), three 0.0 for any other number. Returns the last item 80136234 returned (INT).
// Float registers: 0x11, 0x12: f0 = the z sum or difference, f1 = a.z (singles, both
// halves); 0x13: f0 = -a.z (first half), a.z (second); others: f0 = 0.0 (both halves).
// Frame 0x40: r28-r31 at +0x30..+0x3C (r28 = context, r29 = record, r30 = 0 then
// frame + 8, r31 = the number); temporaries at +8..+0x14 and +0x18..+0x24.
// Time: 13, 3, then (not 0x13) 3, 2; 4, then 0x11: 1, 2, 14; 0x12: 14; 0x13: 1, 2, 1,
// 11; below 0x11: 1, 2, 1, 5; above 0x13: 1, 2, 5; 9 at the end.
void ScriptOp_8011BAC8(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1), record = G_ARG(2);
    Frame f;
    g_charge(13);
    open_frame(&f, 0x40, 28, 0x30);
    g_set_gpr(30, 0);
    g_set_gpr(29, record);
    g_set_gpr(5, f.frame + 0x18);
    g_set_gpr(28, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(31, (uint32_t)number);
    g_call_from(NEXT_ARG_80136234, 0x8011BAF8);
    g_charge(3);
    uint32_t result = g_gpr(3);
    g_set_gpr(4, result);
    uint32_t b = 0;
    if (number != 0x13) {
        g_charge(3);
        g_set_gpr(3, context);
        g_set_gpr(5, f.frame + 8);
        g_call_from(NEXT_ARG_80136234, 0x8011BB10);
        g_charge(2);
        b = f.frame + 8;
        g_set_gpr(30, b);
        result = g_gpr(3);
        g_set_gpr(4, result);
    }
    g_charge(4);
    g_write32(record + 0xC, 0x15);
    uint32_t a = f.frame + 0x18;
    int op;  // 1 add, 2 subtract, 3 negate, 0 zero
    if (number == 0x12) {
        op = 2;
    } else if (number > 0x12) {
        g_charge(1 + 2);
        if (number >= 0x14) {
            op = 0;
        } else {
            g_charge(1);
            op = 3;
        }
    } else {
        g_charge(1 + 2);
        if (number >= 0x11) {
            op = 1;
        } else {
            g_charge(1);
            op = 0;
        }
    }
    if (op == 1 || op == 2) {
        g_charge(14);
        double x = 0, y = 0;
        float r = 0;
        for (uint32_t i = 0; i < 3; i++) {
            x = load_single(a + 4 * i);
            y = load_single(b + 4 * i);
            r = op == 1 ? g_single(x + y) : g_single(x - y);
            g_write32(record + 4 * i, float_bits(r));
        }
        g_set_fpr_single(1, x);
        g_set_fpr_single(0, r);
    } else if (op == 3) {
        g_charge(11);
        for (uint32_t i = 0; i < 3; i++) negate_single_via(0, a + 4 * i, record + 4 * i);
    } else {
        g_charge(5);
        uint32_t zero = g_read32(ZERO_805DB660);
        g_set_fpr_single(0, single_from_bits(zero));
        g_write32(record, zero);
        g_write32(record + 4, zero);
        g_write32(record + 8, zero);
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(result);
}

// 8011BE5C (context, item, out) -> an item: n = 8011BC18 (context, item, frame + 8),
// which gives an item and fills frame + 8 (r4 left as the caller gave it); by the word
// at n + 4:
//   0xB: LookupWithWordOfP_8011BCFC (the low byte of the word at n, 0, the word at
//     frame + 8, out); returns n + 0xC.
//   9: 8011BC94 (the word at n, the word at frame + 8, out); returns n + 0xC.
//   2, when the word at n is 0x1A: returns 80136234 (context, n, out).
//   Otherwise returns n.
// (INT.) Frame 0x20: r29-r31 at +0x14..+0x1C (r29 = context, r30 = n, then n + 0xC,
// r31 = out); temporary at +8.
// Time: 10, 4, then 0xB: 7, 1; 9: 2, 5, 1; 2 with 0x1A: 2, 2, 3, 4, 1; 2 without: 2, 2,
// 3; others: 2, 2, 2; 9 at the end.
void ScriptOp_8011BE5C(void) {
    uint32_t context = G_ARG(0), out = G_ARG(2);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, out);
    g_set_gpr(5, f.frame + 8);
    g_set_gpr(29, context);
    g_call(CALL_8011BC18);
    g_charge(4);
    uint32_t n = g_gpr(3);
    uint32_t kind = g_read32(n + 4);
    g_set_gpr(30, n);
    uint32_t result = n;
    if (kind == 0xB) {
        g_charge(7);
        uint32_t w = g_read32(n);
        g_set_gpr(6, out);
        g_set_gpr(5, g_read32(f.frame + 8));
        g_set_gpr(4, 0);
        g_set_gpr(3, w & 0xFF);
        result = n + 0xC;
        g_set_gpr(30, result);
        g_call(LOOKUP_8011BCFC);
        g_charge(1);
    } else {
        g_charge(2);
        if (kind == 9) {
            g_charge(5);
            g_set_gpr(3, g_read32(n));
            g_set_gpr(5, out);
            g_set_gpr(4, g_read32(f.frame + 8));
            result = n + 0xC;
            g_set_gpr(30, result);
            g_call(CALL_8011BC94);
            g_charge(1);
        } else {
            g_charge(2);
            if (kind == 2) {
                g_charge(3);
                if (g_read32(n) == 0x1A) {
                    g_charge(4);
                    g_set_gpr(3, context);
                    g_set_gpr(4, n);
                    g_set_gpr(5, out);
                    g_call(NEXT_ARG_80136234);
                    g_charge(1);
                    result = g_gpr(3);
                    g_set_gpr(30, result);
                }
            }
        }
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(result);
}

// ---------------------------------------------------------------------------------
// Part 2: 8011CFC4-8012F31C.

// 8011CFC4 (context, item) -> item: numbers 0x5C-0x5F (the word at item - 0xC).
//   0x5C: 80040088 (context, item).
//   0x5D: q = the word at +8 of GetWord4_8006C4CC (context); when q is not null, a =
//     GetField00 (q), and when a is not null, b = ChainGetField7C_8003AF68 (context);
//     when b is not null too, SetWord4AfterCall_8007DE8C (a, b).
//   0x5E: o = the word at +4 (when the byte at +0x14 of ReadWord0_800FF5F8 (the word at
//     +0xC of GetWord4_8006C4CC (context)) is not 0) or +8 (when it is) of the same
//     chain asked again; owner = the word at o + 8; ClearAllSlots_80133DE4 (o); the word
//     at o + 4 = the word at the word at owner + 0x104 (0 when that is null); the word
//     at 805D927C = 0; SetByte805D92A0_80135EC8 (0xB).
//   0x5F: the word at 805D775C = 0.
// Others: nothing. (INT; r3 = item.)
// Frame 0x20: r29-r31 at +0x14..+0x1C (r29 = item, r30 = a or owner, r31 = context,
// then o). Time: 11, then 0x5C: 1, 2, 2; 0x5D: 1, 2, 1, 1, 3, 1, 2, 2, 2, 2 and 2 at the
// end (fewer where a value is null); 0x5E: 1, 2, 3, 2, 2, 2 (or 2, 2, 1), 3, 3, 3 or
// 2, 4, 2; 0x5F: 1, 2, 4; others 1, 2, 1, 1 or 1, 2, 1; 8 at the end.
void ScriptOp_8011CFC4(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x20, 29, 0x14);
    g_set_gpr(31, context);
    g_set_gpr(29, item);
    int32_t number = (int32_t)g_read32(item - 0xC);
    if (number == 0x5E) {
        g_charge(1);
        g_call_from(GET_WORD4_8006C4CC, 0x8011D01C);
        g_charge(2);
        g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
        g_call_from(READ_WORD0_800FF5F8, 0x8011D024);
        g_charge(3);
        uint32_t o;
        if (g_read8(g_gpr(3) + 0x14) != 0) {
            g_charge(2);
            g_set_gpr(3, context);
            g_call_from(GET_WORD4_8006C4CC, 0x8011D038);
            g_charge(2);
            g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
            g_call_from(READ_WORD0_800FF5F8, 0x8011D040);
            g_charge(2);
            o = g_read32(g_gpr(3) + 4);
        } else {
            g_charge(2);
            g_set_gpr(3, context);
            g_call_from(GET_WORD4_8006C4CC, 0x8011D050);
            g_charge(2);
            g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
            g_call_from(READ_WORD0_800FF5F8, 0x8011D058);
            g_charge(1);
            o = g_read32(g_gpr(3) + 8);
        }
        g_set_gpr(31, o);
        g_charge(3);
        uint32_t owner = g_read32(o + 8);
        g_set_gpr(30, owner);
        g_set_gpr(3, o);
        g_call(CLEAR_ALL_SLOTS_80133DE4);
        g_charge(3);
        uint32_t q = g_read32(owner + 0x104);
        if (q == 0) {
            g_charge(3);
            g_write32(o + 4, 0);
        } else {
            g_charge(2);
            g_write32(o + 4, g_read32(q));
        }
        g_charge(4);
        g_write32(WORD_805D927C, 0);
        g_set_gpr(3, 0xB);
        g_call(SET_BYTE805D92A0_80135EC8);
        g_charge(2);
    } else if (number > 0x5E) {
        g_charge(1 + 2);
        if (number < 0x60) {
            g_charge(4);
            g_write32(WORD_805D775C, 0);
        } else {
            g_charge(1);
        }
    } else {
        g_charge(1 + 2);
        if (number == 0x5C) {
            g_charge(1);
            g_call(CALL_80040088);
            g_charge(2);
        } else if (number > 0x5C) {
            g_charge(1);
            g_charge(1);
            g_call_from(GET_WORD4_8006C4CC, 0x8011D0A4);
            g_charge(3);
            uint32_t q = g_read32(g_gpr(3) + 8);
            g_set_gpr(3, q);
            if (q != 0) {
                g_charge(1);
                g_call(GET_FIELD00_8004AC4C);
                g_charge(2);
                uint32_t a = g_gpr(3);
                g_set_gpr(30, a);
                if (a != 0) {
                    g_charge(2);
                    g_set_gpr(3, context);
                    g_call(CHAIN_GET_FIELD7C_8003AF68);
                    g_charge(2);
                    uint32_t b = g_gpr(3);
                    g_set_gpr(4, b);
                    if (b != 0) {
                        g_charge(2);
                        g_set_gpr(3, a);
                        g_call(SET_WORD4_AFTER_CALL_8007DE8C);
                    }
                }
            }
            g_charge(2);
        } else {
            g_charge(1 + 1);
        }
    }
    g_charge(8);
    close_frame(&f);
    G_RETURN(item);
}

// 8011E170 (context, item) -> an item: numbers 0x6C-0x6E. Fetches an argument into a
// temporary record at frame + 8 (80136234); w = its first word.
//   0x6C: fetches a second argument; 800407C0 (context, the low byte of w, the low
//     halfword of the second's first word); returns the second call's item.
//   0x6D: when GetWord10_80040920 (w) is not 0: CopyEntries14_800408EC (w),
//     80054C08 (context), 8008E484 (context).
//   0x6E: StoreWord10_80123C6C (the word at GetWord4_8006C4CC (context), w).
// Returns the first call's item otherwise (INT).
// Frame 0x30: r28-r31 at +0x20..+0x2C (r28 = context, r29 = the first item, r30 = w or
// its low byte, r31 = the number, then the second item); temporary record at +8.
// Time: 11, 3, then 0x6C: 1, 2, 6, 6, 2; 0x6D: 3, 2 (then 2, 2, 2), 2; 0x6E: 1, 2, 1,
// 2, 3, 2; below 0x6C: 1, 2, 1, 1; above 0x6E: 1, 2, 1; 9 at the end.
void ScriptOp_8011E170(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x30, 28, 0x20);
    g_set_gpr(5, f.frame + 8);
    g_set_gpr(28, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(31, (uint32_t)number);
    g_call_from(NEXT_ARG_80136234, 0x8011E198);
    g_charge(3);
    uint32_t next = g_gpr(3);
    g_set_gpr(29, next);
    uint32_t result = next;
    if (number == 0x6D) {
        g_charge(3);
        uint32_t w = g_read32(f.frame + 8);
        g_set_gpr(3, w);
        g_set_gpr(30, w);
        g_call(GET_WORD10_80040920);
        g_charge(2);
        if (g_gpr(3) != 0) {
            g_charge(2);
            g_set_gpr(3, w);
            g_call(COPY_ENTRIES14_800408EC);
            g_charge(2);
            g_set_gpr(3, context);
            g_call(CALL_80054C08);
            g_charge(2);
            g_set_gpr(3, context);
            g_call(CALL_8008E484);
        }
        g_charge(2);
    } else if (number > 0x6D) {
        g_charge(1 + 2);
        if (number >= 0x6F) {
            g_charge(1);
        } else {
            g_charge(1);
            g_charge(2);
            g_set_gpr(3, context);
            g_call(GET_WORD4_8006C4CC);
            g_charge(3);
            g_set_gpr(3, g_read32(g_gpr(3)));
            g_set_gpr(4, g_read32(f.frame + 8));
            g_call(STORE_WORD10_80123C6C);
            g_charge(2);
        }
    } else {
        g_charge(1 + 2);
        if (number >= 0x6C) {
            g_charge(6);
            uint32_t w = g_read32(f.frame + 8);
            g_set_gpr(3, context);
            g_set_gpr(4, next);
            g_set_gpr(5, f.frame + 8);
            g_set_gpr(30, w & 0xFF);
            g_call_from(NEXT_ARG_80136234, 0x8011E1D8);
            g_charge(6);
            uint32_t w2 = g_read32(f.frame + 8);
            result = g_gpr(3);
            g_set_gpr(31, result);
            g_set_gpr(3, context);
            g_set_gpr(4, w & 0xFF);
            g_set_gpr(5, w2 & 0xFFFF);
            g_call(CALL_800407C0);
            g_charge(2);
        } else {
            g_charge(1 + 1);
        }
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(result);
}

// 80120368 (context, item) -> the next item: fetches an argument into a temporary
// record at frame + 8 (80136234); v = the low byte of its first word, signed. Below
// 0x40: SetByte805D93C1_80140520 (v). Otherwise b = 80140538 (r3 as 80136234 left it);
// for 0x40 b loses bit 1, 0x41 gains it, 0x42 loses bit 2, 0x43 gains it (each then the
// low byte signed), other values leave b; then 80140530 (b). (Bits that turn something
// on and off, a guess.) Returns the item (INT).
// Frame 0x20: r30 = the item, r31 = v at +0x18, +0x1C; temporary record at +8.
// Time: 7, 5, then below 0x40: 2, 1; else 1, 2, then 0x40: 1, 2, 3; 0x41: 1, 2, 1, 3;
// 0x42: 3; 0x43: 1, 2, 1, 2; above: 1, 2; then 1; 8 at the end.
void ScriptOp_80120368(void) {
    Frame f;
    g_charge(7);
    open_frame(&f, 0x20, 30, 0x18);
    g_set_gpr(5, f.frame + 8);
    g_call(NEXT_ARG_80136234);
    g_charge(5);
    uint32_t w = g_read32(f.frame + 8);
    uint32_t result = g_gpr(3);
    g_set_gpr(30, result);
    int32_t v = (int8_t)(w & 0xFF);
    g_set_gpr(31, (uint32_t)v);
    if (v < 0x40) {
        g_charge(2);
        g_set_gpr(3, (uint32_t)v);
        g_call(SET_BYTE805D93C1_80140520);
        g_charge(1);
    } else {
        g_charge(1);
        g_call(CALL_80140538);
        g_charge(2);
        uint32_t b = g_gpr(3);
        if (v == 0x42) {
            g_charge(3);
            b = (uint32_t)(int32_t)(int8_t)(b & ~2u);
        } else if (v > 0x42) {
            g_charge(1 + 2);
            if (v < 0x44) {
                g_charge(1 + 2);
                b = (uint32_t)(int32_t)(int8_t)(b | 2u);
            }
        } else {
            g_charge(1 + 2);
            if (v == 0x40) {
                g_charge(3);
                b = (uint32_t)(int32_t)(int8_t)(b & ~1u);
            } else {
                g_charge(1 + 3);
                b = (uint32_t)(int32_t)(int8_t)(b | 1u);
            }
        }
        g_charge(1);
        g_set_gpr(3, b);
        g_call(CALL_80140530);
    }
    g_charge(8);
    close_frame(&f);
    G_RETURN(result);
}

// 801225EC (context, item) -> an item: numbers 0x2BE-0x2C1.
//   0x2BE: fetches an argument into a temporary record at frame + 8, takes
//     ValueByType_800F05F0 of it, fetches two more arguments into the same record;
//     SelectEntryByName80475E9C_8009F4C0 (the value, 1, 0), then
//     SetByte17Of80475E9C_8009F550 (r3 as that left it). Returns the third item.
//   0x2C0: SetByte17Of80475E9C_8009F550 (context). Returns item.
//   0x2C1: fetches an argument; n = its first word (truncated from a single when its
//     type is 8, through frame + 0x18); 80010258 (5, 0, 0x20, the low byte of n, 0).
//     Returns the item fetched.
//   Others: returns item.
// (INT.) Float registers: on 0x2C1 with a single, f0 = the fctiwz result (first half)
// and the single (second half).
// Frame 0x30: r29-r31 at +0x24..+0x2C (r29 = context, r30 = the value, r31 = item, then
// the items fetched); temporary record at +8, the conversion's two words at +0x18.
// Time: 11, then 0x2BE: 1, 2, 2, 4, 6, 4, 5, 1, 2; 0x2BF: 1, 2, 1, 2; 0x2C0: 1, 2;
// 0x2C1: 1, 2, 1, 2, 7, 5 or 1, 3, 2; others below: 1, 2, 1, 1, 1; above: 1, 2, 1; 8.
void ScriptOp_801225EC(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x30, 29, 0x24);
    g_set_gpr(31, item);
    g_set_gpr(29, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    uint32_t result = item;
    if (number == 0x2C0) {
        g_charge(1);
        g_call_from(SET_BYTE17_8009F550, 0x801226F0);
        g_charge(2);
    } else if (number > 0x2C0) {
        g_charge(1 + 2);
        if (number >= 0x2C2) {
            g_charge(1);
        } else {
            g_charge(1);
            g_charge(2);
            g_set_gpr(5, f.frame + 8);
            g_call_from(NEXT_ARG_80136234, 0x8012269C);
            g_charge(7);
            uint32_t type = g_read32(f.frame + 0x14);
            result = g_gpr(3);
            g_set_gpr(31, result);
            g_set_gpr(3, 5);
            g_set_gpr(4, 0);
            g_set_gpr(5, 0x20);
            uint32_t n;
            if (type == 8) {
                g_charge(5);
                double x = load_single(f.frame + 8);
                uint64_t bits = fctiwz_bits(x);
                g_set_fpr_single(0, x);
                g_set_fpr(0, double_from_bits(bits));
                g_write32(f.frame + 0x18, (uint32_t)(bits >> 32));
                g_write32(f.frame + 0x1C, (uint32_t)bits);
                n = g_read32(f.frame + 0x1C);
            } else {
                g_charge(1);
                n = g_read32(f.frame + 8);
            }
            g_charge(3);
            g_set_gpr(7, 0);
            g_set_gpr(6, n & 0xFF);
            g_call(CALL_80010258);
            g_charge(2);
        }
    } else {
        g_charge(1 + 2);
        if (number == 0x2BE) {
            g_charge(2);
            g_set_gpr(5, f.frame + 8);
            g_call_from(NEXT_ARG_80136234, 0x8012263C);
            g_charge(4);
            uint32_t first = g_gpr(3);
            g_set_gpr(3, f.frame + 8);
            g_set_gpr(31, first);
            g_call(VALUE_BY_TYPE_800F05F0);
            g_charge(6);
            uint32_t value = g_gpr(3);
            g_set_gpr(3, context);
            g_set_gpr(30, value);
            g_set_gpr(4, first);
            g_set_gpr(5, f.frame + 8);
            g_call_from(NEXT_ARG_80136234, 0x80122664);
            g_charge(4);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(3, context);
            g_set_gpr(5, f.frame + 8);
            g_call_from(NEXT_ARG_80136234, 0x80122674);
            g_charge(5);
            result = g_gpr(3);
            g_set_gpr(31, result);
            g_set_gpr(3, value);
            g_set_gpr(4, 1);
            g_set_gpr(5, 0);
            g_call(SELECT_ENTRY_8009F4C0);
            g_charge(1);
            g_call_from(SET_BYTE17_8009F550, 0x8012268C);
            g_charge(2);
        } else if (number > 0x2BE) {
            g_charge(1);
            g_charge(2);
        } else {
            g_charge(1);
            g_charge(1);
            g_charge(1);
        }
    }
    g_charge(8);
    close_frame(&f);
    G_RETURN(result);
}

// 80123CA0 (context, item) -> an item: numbers 0xBC-0xBE, on the flags of an object o
// (the word at +4 of GetWord4_8006C4CC (the pending entry taken with
// Table8022A248_Byte4 (number) and Pending805D9258_Take (that, context, frame + 8))).
// Field20_Get (o) is asked first (its result dropped), then an argument fetched into a
// temporary record at frame + 0xC (80136234).
//   0xBC: a second argument; bit = (the first's first word - 1), a signed halfword;
//     the bit is set when the second's first word is not 0, cleared otherwise: bits
//     0-31 in Field20_Get (o) / Field20_Set (o, v), bits 32 and up in
//     ReadWord24_8010574C (o) / StoreWord24_80123C44 (o, v).
//   0xBD, 0xBE: mask = the first's first word, bits = the second's: v = (old & ~mask) |
//     (bits & mask), in Field20 (0xBD) or Word24 (0xBE).
// Returns the last item fetched (INT).
// Frame 0x40: r27-r31 by stmw at +0x2C (r27 = context, then the second word & mask on
// 0xBD/0xBE; r28 = the number, then bit, then the mask on 0xBC; r29 = set flag or mask;
// r30 = item, then the items fetched; r31 = o); temporaries at +8 and +0xC..+0x18.
// Time: 19, 3, 2, 3, 4, 3, then 0xBC: 7, 7, then (bit < 32) 4, 3, (1), 2, 1 or 5, 3,
// (1), 2, 1; 0xBD: 1, 2, 1, 5, 4, 2, 1, 5, 2, 1; 0xBE: 1, 2, 1, 5, 4, 2, 5, 2; below
// 0xBC: 1; above 0xBE: 1, 2; 17 at the end.
void ScriptOp_80123CA0(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(19);
    open_frame(&f, 0x40, 27, 0x2C);
    g_set_gpr(30, item);
    g_set_gpr(27, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(28, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(TABLE_BYTE4_80106B74);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(f.frame + 8));
    g_call(GET_WORD4_8006C4CC);
    g_charge(3);
    uint32_t o = g_read32(g_gpr(3) + 4);
    g_set_gpr(31, o);
    g_set_gpr(3, o);
    g_call_from(FIELD20_GET_80097394, 0x80123CE0);
    g_charge(4);
    g_set_gpr(3, context);
    g_set_gpr(4, item);
    g_set_gpr(5, f.frame + 0xC);
    g_call_from(NEXT_ARG_80136234, 0x80123CF0);
    g_charge(3);
    uint32_t result = g_gpr(3);
    g_set_gpr(30, result);
    if (number == 0xBC) {
        g_charge(7);
        uint32_t w = g_read32(f.frame + 0xC);
        g_set_gpr(6, w);
        g_set_gpr(3, context);
        g_set_gpr(4, result);
        g_set_gpr(5, f.frame + 0xC);
        int32_t bit = (int16_t)(w - 1);
        g_set_gpr(28, (uint32_t)bit);
        g_call_from(NEXT_ARG_80136234, 0x80123D28);
        g_charge(7);
        uint32_t on = g_read32(f.frame + 0xC);
        g_set_gpr(4, on);
        result = g_gpr(3);
        g_set_gpr(30, result);
        uint32_t set = on != 0;
        g_set_gpr(29, set);
        if (bit < 0x20) {
            g_charge(4);
            uint32_t mask = shift_left(1, (uint32_t)bit);
            g_set_gpr(3, o);
            g_set_gpr(28, mask);
            g_call_from(FIELD20_GET_80097394, 0x80123D54);
            g_charge(3);
            uint32_t old = g_gpr(3);
            uint32_t v = old & ~mask;
            if (set) {
                g_charge(1);
                v = old | mask;
            }
            g_charge(2);
            g_set_gpr(4, v);
            g_set_gpr(3, o);
            g_call_from(FIELD20_SET_80094FF0, 0x80123D6C);
            g_charge(1);
        } else {
            g_charge(5);
            uint32_t mask = shift_left(1, (uint32_t)(bit - 0x20));
            g_set_gpr(4, 1);
            g_set_gpr(3, o);
            g_set_gpr(28, mask);
            g_call_from(READ_WORD24_8010574C, 0x80123D84);
            g_charge(3);
            uint32_t old = g_gpr(3);
            uint32_t v = old & ~mask;
            if (set) {
                g_charge(1);
                v = old | mask;
            }
            g_charge(2);
            g_set_gpr(4, v);
            g_set_gpr(3, o);
            g_call_from(STORE_WORD24_80123C44, 0x80123D9C);
            g_charge(1);
        }
    } else if (number < 0xBC) {
        g_charge(1);
    } else {
        g_charge(1 + 2);
        if (number < 0xBF) {
            g_charge(1);
            g_charge(5);
            uint32_t mask = g_read32(f.frame + 0xC);
            g_set_gpr(29, mask);
            g_set_gpr(3, context);
            g_set_gpr(4, result);
            g_set_gpr(5, f.frame + 0xC);
            g_call_from(NEXT_ARG_80136234, 0x80123DB4);
            g_charge(4);
            uint32_t bits = g_read32(f.frame + 0xC);
            g_set_gpr(27, bits);
            result = g_gpr(3);
            g_set_gpr(30, result);
            g_set_gpr(3, o);
            if (number == 0xBD) {
                g_charge(2);
                g_call_from(FIELD20_GET_80097394, 0x80123DCC);
                g_charge(1);
            } else {
                g_charge(2);
                g_call_from(READ_WORD24_8010574C, 0x80123DD8);
            }
            g_charge(5);
            uint32_t old = g_gpr(3);
            g_set_gpr(27, bits & mask);
            g_set_gpr(4, (old & ~mask) | (bits & mask));
            g_set_gpr(3, o);
            if (number == 0xBD) {
                g_charge(2);
                g_call_from(FIELD20_SET_80094FF0, 0x80123DF4);
                g_charge(1);
            } else {
                g_charge(2);
                g_call_from(STORE_WORD24_80123C44, 0x80123E00);
            }
        }
    }
    g_charge(17);
    close_frame(&f);
    G_RETURN(result);
}

// 80123E1C (context, item) -> an item: numbers 0xBF-0xC1. Takes a pending entry
// (Table8022A248_Byte4 (number), Pending805D9258_Take (that, context, frame + 8)); e =
// the word at frame + 8. Two arguments are fetched into a temporary record at
// frame + 0x18 (80136234); i = the first's first halfword, signed.
//   0xBF: 8004EE30 (e, i) with the second's single in f1.
//   0xC0: SetWord44OfField04_04_8004EE88 (e, i, the second's first word).
//   0xC1: the second's three words copied to frame + 0xC; SetTriple4CThrough4_4_8004EEF8
//     (e, i, frame + 0xC) (r6 = its second word).
//   Others: nothing; returns item.
// Returns the second item (INT). Float registers: on 0xBF f1 = the single (both
// halves) as passed.
// Frame 0x40: r29-r31 at +0x34..+0x3C (r29 = context, r30 = item, then the items
// fetched (on 0xC0 the second only), r31 = the number, then i); temporaries at +8,
// +0xC..+0x14, +0x18..+0x24.
// Time: 11, 3, 2, then 0xBF: 1, 2, 4, 7, 6, 1; 0xC0: 4, 6, 6, 1; 0xC1: 1, 2, 1, 4, 6,
// 11; below 0xBF: 1, 2, 1; above 0xC1: 1, 2; 9 at the end.
void ScriptOp_80123E1C(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x40, 29, 0x34);
    g_set_gpr(30, item);
    g_set_gpr(29, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(31, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(TABLE_BYTE4_80106B74);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    uint32_t result = item, rec = f.frame + 0x18;
    if (number == 0xC0) {
        g_charge(4);
        g_set_gpr(3, context);
        g_set_gpr(4, item);
        g_set_gpr(5, rec);
        g_call_from(NEXT_ARG_80136234, 0x80123ECC);
        g_charge(6);
        uint32_t w = g_read32(rec);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, context);
        g_set_gpr(5, rec);
        int32_t index = (int16_t)w;
        g_set_gpr(31, (uint32_t)index);
        g_call_from(NEXT_ARG_80136234, 0x80123EE4);
        g_charge(6);
        result = g_gpr(3);
        g_set_gpr(3, g_read32(f.frame + 8));
        g_set_gpr(5, g_read32(rec));
        g_set_gpr(30, result);
        g_set_gpr(4, (uint32_t)index);
        g_call(SET_WORD44_8004EE88);
        g_charge(1);
    } else if (number > 0xC0) {
        g_charge(1 + 2);
        if (number < 0xC2) {
            g_charge(1);
            g_charge(4);
            g_set_gpr(3, context);
            g_set_gpr(4, item);
            g_set_gpr(5, rec);
            g_call_from(NEXT_ARG_80136234, 0x80123F10);
            g_charge(6);
            uint32_t w = g_read32(rec);
            g_set_gpr(4, g_gpr(3));
            g_set_gpr(3, context);
            g_set_gpr(5, rec);
            int32_t index = (int16_t)w;
            g_set_gpr(31, (uint32_t)index);
            g_call_from(NEXT_ARG_80136234, 0x80123F28);
            g_charge(11);
            uint32_t x = g_read32(rec);
            result = g_gpr(3);
            g_set_gpr(30, result);
            uint32_t y = g_read32(rec + 4);
            g_set_gpr(4, (uint32_t)index);
            uint32_t z = g_read32(rec + 8);
            g_write32(f.frame + 0xC, x);
            g_set_gpr(5, f.frame + 0xC);
            g_set_gpr(3, g_read32(f.frame + 8));
            g_write32(f.frame + 0x10, y);
            g_write32(f.frame + 0x14, z);
            g_set_gpr(6, y);
            g_call(SET_TRIPLE4C_8004EEF8);
        }
    } else {
        g_charge(1 + 2);
        if (number >= 0xBF) {
            g_charge(4);
            g_set_gpr(3, context);
            g_set_gpr(4, item);
            g_set_gpr(5, rec);
            g_call_from(NEXT_ARG_80136234, 0x80123E84);
            g_charge(7);
            uint32_t w = g_read32(rec);
            uint32_t first = g_gpr(3);
            g_set_gpr(30, first);
            g_set_gpr(3, context);
            g_set_gpr(5, rec);
            g_set_gpr(4, first);
            int32_t index = (int16_t)w;
            g_set_gpr(31, (uint32_t)index);
            g_call_from(NEXT_ARG_80136234, 0x80123EA0);
            g_charge(6);
            result = g_gpr(3);
            g_set_gpr(3, g_read32(f.frame + 8));
            g_set_fpr_single(1, load_single(rec));
            g_set_gpr(30, result);
            g_set_gpr(4, (uint32_t)index);
            g_call(CALL_8004EE30);
            g_charge(1);
        } else {
            g_charge(1);
        }
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(result);
}

// 80124508 (context, item) -> an item: numbers 0xFF-0x102, on a slot table p (the word
// at +0x14 of GetWord4_8006C4CC (the pending entry taken with Table8022A248_Byte4
// (number) and Pending805D9258_Take (that, context, frame + 8); frame + 8 = context
// before)). Fetches two arguments into a temporary record at frame + 0xC (80136234):
// s = the low byte of the first's first word; for 0x100-0x102 a third, i = the
// second's first halfword, signed (-1 otherwise). Then, when p is not null and s is at
// least the low byte of GetByte6D_80049C54 (p): SetByte6D_80049D64 (p, s), and
//   0xFF: SetByte6C_80049D6C (p, the low byte of the last argument's first word);
//   0x100: SetWord44ByIndex_80049DAC (p, i, GetField0COrZero (the word at +4 of the
//     last argument's first word), or 0 when that word is null);
//   0x101: SetVec4CByIndex_80049D74 (p, i, frame + 0xC);
//   0x102: SetFloat64Slot_80049DD0 (p, i) with f1 = the last argument as a single (an
//     integer made a single, through frame + 0x20, unless its type is 8).
// Other numbers: nothing after the two arguments. Returns the last item fetched (INT).
// Float registers: on 0x102 f1 = the single (both halves) and, for an integer, f0 = the
// conversion's double (first half); as the callee leaves them.
// Frame 0x40: r26-r31 by stmw at +0x28 (r26 = context, r27 = i, r28 = item then s, r29
// = the number, r30 = p, r31 = the items fetched); temporaries at +8, +0xC..+0x18,
// +0x20..+0x24.
// Time: 21, 3, 2, 5, 7, 3, then (0x100-0x102) 1, 2, 6, 2; others 1 (and 2) and 2, 16;
// then 2, (p) 2, 3, (s) 3, 2 and 0xFF: 1, 2, 4, 1; 0x100: 1, 2, 1, 3, 2, 2 or 1, 3, 1;
// 0x101: 4, 1; 0x102: 1, 2, 1, 5, 2 or 8, 1; then 1 and 16.
void ScriptOp_80124508(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(21);
    open_frame(&f, 0x40, 26, 0x28);
    g_set_gpr(26, context);
    g_set_gpr(28, item);
    g_set_gpr(27, 0xFFFFFFFFu);
    g_write32(f.frame + 8, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(29, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(TABLE_BYTE4_80106B74);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    g_set_gpr(3, g_read32(f.frame + 8));
    g_call(GET_WORD4_8006C4CC);
    g_charge(5);
    uint32_t p = g_read32(g_gpr(3) + 0x14);
    g_set_gpr(30, p);
    g_set_gpr(3, context);
    g_set_gpr(4, item);
    g_set_gpr(5, f.frame + 0xC);
    g_call_from(NEXT_ARG_80136234, 0x80124558);
    g_charge(7);
    uint32_t w = g_read32(f.frame + 0xC);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, context);
    uint32_t s = w & 0xFF;
    g_set_gpr(28, s);
    g_set_gpr(5, f.frame + 0xC);
    g_call_from(NEXT_ARG_80136234, 0x80124574);
    g_charge(3);
    uint32_t result = g_gpr(3);
    g_set_gpr(31, result);
    uint32_t index = 0xFFFFFFFFu;
    int go = 0;
    if (number == 0xFF) {
        go = 1;
    } else if (number < 0xFF) {
        g_charge(1);
    } else {
        g_charge(1 + 2);
        if (number < 0x103) {
            g_charge(6);
            uint32_t w2 = g_read32(f.frame + 0xC);
            g_set_gpr(3, context);
            g_set_gpr(4, result);
            g_set_gpr(5, f.frame + 0xC);
            index = (uint32_t)(int32_t)(int16_t)w2;
            g_set_gpr(27, index);
            g_call_from(NEXT_ARG_80136234, 0x801245A4);
            g_charge(2);
            result = g_gpr(3);
            g_set_gpr(31, result);
            go = 1;
        }
    }
    if (!go) {
        g_charge(2);
    } else {
        g_charge(2);
        if (p != 0) {
            g_charge(2);
            g_set_gpr(3, p);
            g_call(GET_BYTE6D_80049C54);
            g_charge(3);
            if (!(s < (g_gpr(3) & 0xFF))) {
                g_charge(3);
                g_set_gpr(3, p);
                g_set_gpr(4, s);
                g_call(SET_BYTE6D_80049D64);
                g_charge(2);
                if (number == 0x101) {
                    g_charge(4);
                    g_set_gpr(3, p);
                    g_set_gpr(4, index);
                    g_set_gpr(5, f.frame + 0xC);
                    g_call(SET_VEC4C_BY_INDEX_80049D74);
                    g_charge(1);
                } else if (number > 0x101) {
                    g_charge(1 + 2);
                    if (number < 0x103) {
                        g_charge(1);
                        g_charge(5);
                        uint32_t type = g_read32(f.frame + 0x18);
                        g_set_gpr(3, p);
                        g_set_gpr(4, index);
                        if (type == 8) {
                            g_charge(2);
                            g_set_fpr_single(1, load_single(f.frame + 0xC));
                        } else {
                            g_charge(8);
                            uint32_t v = g_read32(f.frame + 0xC);
                            g_set_gpr(5, v);
                            g_write32(f.frame + 0x20, 0x43300000);
                            g_write32(f.frame + 0x24, v ^ 0x80000000u);
                            double bias = load_double(INT_BIAS_805DB680);
                            double wide = load_double(f.frame + 0x20);
                            g_set_fpr(0, wide);
                            g_set_fpr_single(1, g_single(wide - bias));
                        }
                        g_charge(1);
                        g_call(SET_FLOAT64_SLOT_80049DD0);
                    }
                } else {
                    g_charge(1 + 2);
                    if (number == 0xFF) {
                        g_charge(4);
                        uint32_t v = g_read32(f.frame + 0xC);
                        g_set_gpr(3, p);
                        g_set_gpr(4, v & 0xFF);
                        g_call(SET_BYTE6C_80049D6C);
                        g_charge(1);
                    } else {
                        g_charge(1);
                        if (number > 0xFF) {
                            g_charge(3);
                            uint32_t q = g_read32(f.frame + 0xC);
                            uint32_t value;
                            if (q != 0) {
                                g_charge(2);
                                g_set_gpr(3, g_read32(q + 4));
                                g_call(GET_FIELD0C_OR_ZERO_8004ED44);
                                g_charge(2);
                                value = g_gpr(3);
                            } else {
                                g_charge(1);
                                value = 0;
                            }
                            g_charge(3);
                            g_set_gpr(5, value);
                            g_set_gpr(3, p);
                            g_set_gpr(4, index);
                            g_call(SET_WORD44_BY_INDEX_80049DAC);
                            g_charge(1);
                        } else {
                            g_charge(1);
                        }
                    }
                }
            }
        }
        g_charge(1);
    }
    g_charge(16);
    close_frame(&f);
    G_RETURN(result);
}

// 80125FA8 () -> the count's low halfword at the end (r3 as the loop's last test
// leaves it): for each of the first n 0x24-byte entries at 8038C2C0 (n = the halfword
// at 805D9288, read again after each), by the kind byte at +0x20: 0 80125BF0 (entry),
// 1 80125D60 (entry), 2 80125EBC (entry), others nothing; then n = 0. (A queue of
// pending actions flushed once a frame, a guess.) Caller: 80035CB8 (in 80035BD4), all.
// Frame 0x10: r30 = the index at +8, r31 = 8038C2C0 at +0xC.
// Time: 9; per entry 4 for the test and 8, then kind 0: 1, 2, 1, 1; 1: 1, 1; 2: 1, 2,
// 1, 1; others 1, 2 (above 2) or 1, 2, 1 (impossible below 0); then 1; 4 for the last
// test and 9.
void FlushEntries_80125FA8(void) {
    Frame f;
    g_charge(9);
    open_frame(&f, 0x10, 30, 8);
    g_set_gpr(3, 0x80390000);
    g_set_gpr(31, ENTRIES_8038C2C0);
    uint32_t i = 0;
    g_set_gpr(30, i);
    for (;;) {
        g_charge(4);
        uint32_t n = g_read16(COUNT_805D9288);
        uint32_t low = i & 0xFFFF;
        g_set_gpr(3, low);
        if (!(low < n)) break;
        g_charge(8);
        uint32_t e = ENTRIES_8038C2C0 + low * 0x24;
        g_set_gpr(3, e);
        int32_t kind = g_read8(e + 0x20);
        if (kind == 1) {
            g_charge(1);
            g_call(CALL_80125D60);
            g_charge(1);
        } else if (kind > 1) {
            g_charge(1 + 2);
            if (kind < 3) {
                g_charge(1 + 1);
                g_call(CALL_80125EBC);
            }
        } else {
            g_charge(1 + 2);
            if (kind >= 0) {
                g_charge(1);
                g_call(CALL_80125BF0);
                g_charge(1);
            } else {
                g_charge(1);
            }
        }
        g_charge(1);
        i++;
        g_set_gpr(30, i);
    }
    g_charge(9);
    g_write16(COUNT_805D9288, 0);
    uint32_t r3 = g_gpr(3);
    close_frame(&f);
    G_RETURN(r3);
}

// 8012764C (context, item) -> the second item: numbers 0xDA and 0xDC. Fetches an
// argument into a temporary record at frame + 8 (80136234); a = GetField0COrZero (the
// word at +4 of its first word); fetches a second into the same record. q = the word
// at +8 of GetWord4_8006C4CC (a); when q is not null and GetField00 (q) is not 0:
// SetTransformsAndClearSpeeds_8007FD54 (GetField00 (q) asked again, a, frame + 8);
// otherwise SetState2AndVec4_8007D8B0 (GetField24_8007D8E8 (a), frame + 8) and
// CallWithTemp_80096A54 (a). Other numbers (0xDB included): 8013756C (0x28, 0).
// Returns the second item (INT).
// Frame 0x30: r28-r31 at +0x20..+0x2C (r28 = the number, then q; r29 = the first item,
// then frame + 8; r30 = context, then a; r31 = the second item); temporary at +8.
// Time: 11, 4, 6, 4, then 0xDA: 1, 2; 0xDC: 1, 2; then 2, 3, (2, 2), 2, 3, 1 or 2, 2,
// 2; 2; others 3, 1 (with 1, 2 (, 1) before them unless 0xDB); 9 at the end.
void ScriptOp_8012764C(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x30, 28, 0x20);
    g_set_gpr(5, f.frame + 8);
    g_set_gpr(30, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(28, (uint32_t)number);
    g_call_from(NEXT_ARG_80136234, 0x80127674);
    g_charge(4);
    uint32_t w = g_read32(f.frame + 8);
    g_set_gpr(4, w);
    uint32_t first = g_gpr(3);
    g_set_gpr(29, first);
    g_set_gpr(3, g_read32(w + 4));
    g_call(GET_FIELD0C_OR_ZERO_8004ED44);
    g_charge(6);
    uint32_t a = g_gpr(3);
    g_set_gpr(3, context);
    g_set_gpr(30, a);
    g_set_gpr(4, first);
    g_set_gpr(5, f.frame + 8);
    g_call_from(NEXT_ARG_80136234, 0x8012769C);
    g_charge(4);
    uint32_t result = g_gpr(3);
    g_set_gpr(31, result);
    g_set_gpr(29, f.frame + 8);
    int handled = 0;
    if (number == 0xDB) {
        handled = 0;
    } else if (number > 0xDB) {
        g_charge(1 + 2);
        handled = number < 0xDD;
    } else {
        g_charge(1 + 2);
        if (number >= 0xDA) handled = 1;
        else g_charge(1);
    }
    if (handled) {
        g_charge(2);
        g_set_gpr(3, a);
        g_call(GET_WORD4_8006C4CC);
        g_charge(3);
        uint32_t q = g_read32(g_gpr(3) + 8);
        g_set_gpr(28, q);
        int has = 0;
        if (q != 0) {
            g_charge(2);
            g_set_gpr(3, q);
            g_call_from(GET_FIELD00_8004AC4C, 0x801276E0);
            g_charge(2);
            has = g_gpr(3) != 0;
        }
        if (has) {
            g_charge(2);
            g_set_gpr(3, q);
            g_call_from(GET_FIELD00_8004AC4C, 0x801276F0);
            g_charge(3);
            g_set_gpr(4, a);
            g_set_gpr(5, f.frame + 8);
            g_call(SET_TRANSFORMS_8007FD54);
            g_charge(1);
        } else {
            g_charge(2);
            g_set_gpr(3, a);
            g_call(GET_FIELD24_8007D8E8);
            g_charge(2);
            g_set_gpr(4, f.frame + 8);
            g_call(SET_STATE2_AND_VEC4_8007D8B0);
            g_charge(2);
            g_set_gpr(3, a);
            g_call(CALL_WITH_TEMP_80096A54);
        }
        g_charge(2);
    } else {
        g_charge(3);
        report_unhandled_from(0x28, 0x8012772C);
        g_charge(1);
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(result);
}

// 8012A4FC (context, item) -> the item fetched: numbers 0x174-0x176. Takes a pending
// entry (Table8022A248_Byte4 (number), Pending805D9258_Take (that, context, frame + 8)),
// fetches an argument into a temporary record at frame + 0xC (80136234); b = the low
// byte of its first word; g = GetWord4_8006C4CC (the word at frame + 8):
// 0x174 8004A07C (the word at g + 0x14, b); 0x175 SetLimit156_800472B4 (the word at g,
// b); 0x176 80047350 (the word at g, b); others 8013756C (0x28, 0). (INT.)
// Frame 0x30: r29-r31 at +0x24..+0x2C (r29 = item, then the item fetched; r30 = the
// number; r31 = context, then b); temporaries at +8 and +0xC.
// Time: 11, 3, 4, 5, then 0x174: 1, 2, 2, 3, 1; 0x175: 2, 3, 1; 0x176: 1, 2, 1, 2, 3, 1;
// then 1; others: 1, 2, (1), 3, 2; 8 at the end.
void ScriptOp_8012A4FC(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x30, 29, 0x24);
    g_set_gpr(31, context);
    g_set_gpr(29, item);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(30, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(TABLE_BYTE4_80106B74);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(4);
    g_set_gpr(3, context);
    g_set_gpr(4, item);
    g_set_gpr(5, f.frame + 0xC);
    g_call(NEXT_ARG_80136234);
    g_charge(5);
    uint32_t b = g_read32(f.frame + 0xC) & 0xFF;
    uint32_t result = g_gpr(3);
    g_set_gpr(29, result);
    g_set_gpr(31, b);
    int which = 0;  // 0x174..0x176, or 0
    if (number == 0x175) {
        which = 0x175;
    } else if (number > 0x175) {
        g_charge(1 + 2);
        if (number < 0x177) {
            g_charge(1);
            which = 0x176;
        }
    } else {
        g_charge(1 + 2);
        if (number >= 0x174) which = 0x174;
        else g_charge(1);
    }
    if (which == 0x175) {
        g_charge(2);
        g_set_gpr(3, g_read32(f.frame + 8));
        g_call_from(GET_WORD4_8006C4CC, 0x8012A578);
        g_charge(3);
        g_set_gpr(3, g_read32(g_gpr(3)));
        g_set_gpr(4, b);
        g_call(SET_LIMIT156_800472B4);
        g_charge(1 + 1);
    } else if (which == 0x174) {
        g_charge(2);
        g_set_gpr(3, g_read32(f.frame + 8));
        g_call_from(GET_WORD4_8006C4CC, 0x8012A590);
        g_charge(3);
        g_set_gpr(3, g_read32(g_gpr(3) + 0x14));
        g_set_gpr(4, b);
        g_call(CALL_8004A07C);
        g_charge(1 + 1);
    } else if (which == 0x176) {
        g_charge(2);
        g_set_gpr(3, g_read32(f.frame + 8));
        g_call_from(GET_WORD4_8006C4CC, 0x8012A5A8);
        g_charge(3);
        g_set_gpr(3, g_read32(g_gpr(3)));
        g_set_gpr(4, b);
        g_call(CALL_80047350);
        g_charge(1 + 1);
    } else {
        g_charge(3);
        report_unhandled_from(0x28, 0x8012A5C4);
        g_charge(2);
    }
    g_charge(8);
    close_frame(&f);
    G_RETURN(result);
}

// 8012E22C (context, item) -> an item: numbers 0x1C7 and 0x1C8. Takes a pending entry
// (Table8022A248_Byte4 (number), Pending805D9258_Take (that, context, frame + 8)); e =
// the word at frame + 8.
//   0x1C7: fetches an argument into a temporary record at frame + 0xC; v = its first
//     halfword, signed; 80058224 (e, v), or (e, -1) when v is -0x8000. Returns the item
//     fetched.
//   0x1C8: 80058224 (e, -0x8000). Returns item.
//   Others: 8013756C (0x27, 0); returns item.
// (INT.) Frame 0x30: r29-r31 at +0x24..+0x2C (r29 = context, r30 = item, then the item
// fetched, r31 = the number); temporaries at +8 and +0xC.
// Time: 11, 3, 2, then 0x1C7: 1, 2, 4, 8, (1), 2, 2; 0x1C8: 3, 2; others: 1 (above), or
// 1, 2, 1 (below), then 3, 1; 8 at the end.
void ScriptOp_8012E22C(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(11);
    open_frame(&f, 0x30, 29, 0x24);
    g_set_gpr(30, item);
    g_set_gpr(29, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(31, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(TABLE_BYTE4_80106B74);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(2);
    uint32_t result = item;
    int handled = 1;
    if (number == 0x1C8) {
        g_charge(3);
        g_set_gpr(3, g_read32(f.frame + 8));
        g_set_gpr(4, 0xFFFF8000u);
        g_call_from(CALL_80058224, 0x8012E2C8);
        g_charge(2);
    } else if (number > 0x1C8) {
        g_charge(1);
        handled = 0;
    } else {
        g_charge(1 + 2);
        if (number >= 0x1C7) {
            g_charge(4);
            g_set_gpr(3, context);
            g_set_gpr(4, item);
            g_set_gpr(5, f.frame + 0xC);
            g_call(NEXT_ARG_80136234);
            g_charge(8);
            uint32_t w = g_read32(f.frame + 0xC);
            result = g_gpr(3);
            g_set_gpr(3, g_read32(f.frame + 8));
            g_set_gpr(30, result);
            int32_t v = (int16_t)w;
            int32_t arg = -1;
            if (v != -0x8000) {
                g_charge(1);
                arg = v;
            }
            g_charge(2);
            g_set_gpr(4, (uint32_t)(int32_t)(int16_t)arg);
            g_call_from(CALL_80058224, 0x8012E2B4);
            g_charge(2);
        } else {
            g_charge(1);
            handled = 0;
        }
    }
    if (!handled) {
        g_charge(3);
        report_unhandled_from(0x27, 0x8012E2DC);
        g_charge(1);
    }
    g_charge(8);
    close_frame(&f);
    G_RETURN(result);
}

// 8012EA2C (context, item) -> the fourth item: fetches four arguments into one
// temporary record at frame + 8 (80136234), keeping the first word of each: l (a list
// head's address), key, mask and op (its low byte). The list (the word at l, linked by
// the word at +0) is searched for the first node whose word at +0xC is key. op 2 first
// clears mask in the word at +0x10 of every node, op 3 sets it to 0 in every node; then
// in the node found, the word at +0x10 becomes: | mask (op 0, 2), = mask (1, 3), & ~mask
// (4), 0 (5); nothing for other ops or when no node has the key. (INT; r3 as the last
// 80136234 leaves it.)
// Frame 0x30: r28-r31 at +0x20..+0x2C (r28 = context, r29 = key, r30 = l, r31 =
// mask); temporary record at +8.
// Time: 10, 5, 5, 5; after the last call, all of it charged at the end (nothing is
// called): 6; per node searched 2 + 3 + 1 (2 instead of 1 on the match), 2 at the end
// of the list; 2; op 2: 2 + 2 + 4 per node; 2; op 3: 3 + 2 + 2 per node; 2; then no
// node 1, else 2 and 0: 1, 2, 1, 2, 4; 1: 1, 2, 2; 2: 1, 2, 1, 4; 3: 2; 4: 1, 2, 1, 1,
// 4; 5: 1, 2, 2; above 5: 1, 2, 1; 9.
void ScriptOp_8012EA2C(void) {
    uint32_t context = G_ARG(0);
    Frame f;
    g_charge(10);
    open_frame(&f, 0x30, 28, 0x20);
    g_set_gpr(5, f.frame + 8);
    g_set_gpr(28, context);
    g_call_from(NEXT_ARG_80136234, 0x8012EA50);
    g_charge(5);
    uint32_t list = g_read32(f.frame + 8);
    g_set_gpr(30, list);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, context);
    g_set_gpr(5, f.frame + 8);
    g_call_from(NEXT_ARG_80136234, 0x8012EA64);
    g_charge(5);
    uint32_t key = g_read32(f.frame + 8);
    g_set_gpr(29, key);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, context);
    g_set_gpr(5, f.frame + 8);
    g_call_from(NEXT_ARG_80136234, 0x8012EA78);
    g_charge(5);
    uint32_t mask = g_read32(f.frame + 8);
    g_set_gpr(31, mask);
    g_set_gpr(4, g_gpr(3));
    g_set_gpr(3, context);
    g_set_gpr(5, f.frame + 8);
    g_call_from(NEXT_ARG_80136234, 0x8012EA8C);
    uint32_t result = g_gpr(3);
    unsigned t = 6;
    int32_t op = (int32_t)(g_read32(f.frame + 8) & 0xFF);
    uint32_t head = g_read32(list);
    uint32_t found = 0;
    for (uint32_t n = head;;) {
        t += 2;
        if (n == 0) break;
        t += 3;
        if (g_read32(n + 0xC) == key) {
            t += 2;
            found = n;
            break;
        }
        t += 1;
        n = g_read32(n);
    }
    t += 2;
    if (op == 2) {
        t += 2 + 2;
        for (uint32_t n = head; n != 0; n = g_read32(n)) {
            t += 4;
            g_write32(n + 0x10, g_read32(n + 0x10) & ~mask);
        }
    }
    t += 2;
    if (op == 3) {
        t += 3 + 2;
        for (uint32_t n = g_read32(list); n != 0; n = g_read32(n)) {
            t += 2;
            g_write32(n + 0x10, 0);
        }
    }
    t += 2;
    if (found == 0) {
        t += 1;
    } else {
        t += 2;
        if (op == 3) {
            t += 2;
            g_write32(found + 0x10, mask);
        } else if (op > 3) {
            t += 1 + 2;
            if (op == 5) {
                t += 2;
                g_write32(found + 0x10, 0);
            } else if (op > 5) {
                t += 1;
            } else {
                t += 1 + 1 + 4;
                g_write32(found + 0x10, g_read32(found + 0x10) & ~mask);
            }
        } else {
            t += 1 + 2;
            if (op == 1) {
                t += 2;
                g_write32(found + 0x10, mask);
            } else {
                t += 1;
                if (op > 1) {
                    t += 4;
                    g_write32(found + 0x10, g_read32(found + 0x10) | mask);
                } else {
                    t += 2;
                    if (op >= 0) {
                        t += 4;
                        g_write32(found + 0x10, g_read32(found + 0x10) | mask);
                    } else {
                        t += 1;
                    }
                }
            }
        }
    }
    t += 9;
    g_charge(t);
    close_frame(&f);
    G_RETURN(result);
}

// 8012F31C (context, item) -> an item: numbers 0x214 and 0x215. Takes a pending entry
// (Table8022A248_Byte4 (number), Pending805D9258_Take (that, context, frame + 8)),
// fetches an argument into a temporary record at frame + 0xC (80136234); o =
// ListNthWordC_80044FAC (1 for 0x214, 0 for 0x215, the argument's first word - 1 as a
// halfword, the word at frame + 8). When o is not null: for 0x215, 8013756C (0x27, 0);
// for 0x214, when the signed halfword at the word at o + 0xC is 7, a second argument is
// fetched and RowEntry_SetFloat0_8002C448 (o, 0, 0) is called with its single in f1.
// Other numbers: 8013756C (0x28, 0). Returns the last item fetched (INT). Float
// registers: f1 = that single (both halves) as passed, on that path.
// Frame 0x30: r28-r31 at +0x20..+0x2C (r28 = context, r29 = item, then the items
// fetched, r30 = the number, r31 = o); temporaries at +8 and +0xC.
// Time: 12, 3, 4, 4, then 0x214: 1, 2, 5, 2; 0x215: 5, 2; then 2 and (o null) 1, or
// 0x215: 2, 3, 2; 0x214: 2, 1, 2, 4, (4, 6,) 2; others: 1 (above) or 1, 2, 1 (below),
// 3, 2; 9 at the end.
void ScriptOp_8012F31C(void) {
    uint32_t context = G_ARG(0), item = G_ARG(1);
    Frame f;
    g_charge(12);
    open_frame(&f, 0x30, 28, 0x20);
    g_set_gpr(29, item);
    g_set_gpr(28, context);
    int32_t number = (int32_t)g_read32(item - 0xC);
    g_set_gpr(30, (uint32_t)number);
    g_set_gpr(3, (uint32_t)number);
    g_call(TABLE_BYTE4_80106B74);
    g_charge(3);
    g_set_gpr(4, context);
    g_set_gpr(5, f.frame + 8);
    g_call(PENDING_TAKE_8011C920);
    g_charge(4);
    g_set_gpr(3, context);
    g_set_gpr(4, item);
    g_set_gpr(5, f.frame + 0xC);
    g_call_from(NEXT_ARG_80136234, 0x8012F364);
    g_charge(4);
    uint32_t w = g_read32(f.frame + 0xC);
    g_set_gpr(4, w);
    uint32_t result = g_gpr(3);
    g_set_gpr(29, result);
    int which = -1;  // 1 for 0x214, 0 for 0x215
    if (number == 0x215) {
        which = 0;
    } else if (number > 0x215) {
        g_charge(1);
    } else {
        g_charge(1 + 2);
        if (number >= 0x214) which = 1;
        else g_charge(1);
    }
    if (which < 0) {
        g_charge(3);
        report_unhandled_from(0x28, 0x8012F3C8);
        g_charge(2);
    } else {
        g_charge(5);
        g_set_gpr(5, g_read32(f.frame + 8));
        g_set_gpr(4, (w - 1) & 0xFFFF);
        g_set_gpr(3, (uint32_t)which);
        if (which) g_call_from(LIST_NTH_WORDC_80044FAC, 0x8012F398);
        else g_call_from(LIST_NTH_WORDC_80044FAC, 0x8012F3B4);
        g_charge(2);
        uint32_t o = g_gpr(3);
        g_set_gpr(31, o);
        g_charge(2);
        if (o == 0) {
            g_charge(1);
        } else {
            g_charge(2);
            if (number == 0x215) {
                g_charge(3);
                report_unhandled_from(0x27, 0x8012F43C);
                g_charge(2);
            } else {  // 0x214
                g_charge(1 + 2);
                g_charge(4);
                uint32_t h = g_read32(o + 0xC);
                g_set_gpr(3, h);
                if ((int16_t)g_read16(h) == 7) {
                    g_charge(4);
                    g_set_gpr(3, context);
                    g_set_gpr(4, result);
                    g_set_gpr(5, f.frame + 0xC);
                    g_call_from(NEXT_ARG_80136234, 0x8012F410);
                    g_charge(6);
                    g_set_fpr_single(1, load_single(f.frame + 0xC));
                    result = g_gpr(3);
                    g_set_gpr(29, result);
                    g_set_gpr(3, o);
                    g_set_gpr(4, 0);
                    g_set_gpr(5, 0);
                    g_call(CALL_8002C448);
                }
                g_charge(2);
            }
        }
    }
    g_charge(9);
    close_frame(&f);
    G_RETURN(result);
}
