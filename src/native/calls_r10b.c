// Round 10 batch b: functions of 800347B0-80049200 that call other game functions,
// native ones (TimerClock_8009F19C, the record list of lists_r9c.c, Chain1C_FindKind2,
// the 16-byte table of Table5D8_EntryAddress, SetVec158/164/170) and four that are not
// native yet: 801947A0, 8004629C, and 80003100 and 800031EC, which by their arguments
// (an address, a byte value or a source, a size) fill and copy memory (a guess from
// the calls here).
// What the structures and their fields are is not known unless a comment says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `lmw`/`stmw` 11 and
// `fdivs` 17. Callers named are every direct `bl` site in the binary (tools/blocks.py
// --callers). Each function builds the original's stack frame around its calls (back
// chain, return address, saved registers in their slots, the callee-saved registers
// holding during each call what the original has in them; docs/NATIVE.md, "The stack
// frame"); each comment says which frame.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    STATE_803E7C0C = 0x803E7C0C,        // a large structure of globals (as in other files)
    WORD_805D934C = 0x805D934C,         // r13 - 0x5C34
    MAGIC_805DA008 = 0x805DA008,        // the double 2^52 (.sdata2, r2 - 0x79D8)
    ZERO_805DA1D8 = 0x805DA1D8,         // the single 0.0 (r2 - 0x7808)
    MINUS_ONE_805DA200 = 0x805DA200,    // the single -1.0 (r2 - 0x77E0)
    WORD_805D8574 = 0x805D8574,         // r13 - 0x6A0C
    WORD_805D8578 = 0x805D8578,         // r13 - 0x6A08
    BYTE_805D70F8 = 0x805D70F8,         // r13 - 0x7E88
    RECORD_803F0B30 = 0x803F0B30,
    RECORD_803F0B58 = 0x803F0B58,

    FILL_80003100 = 0x80003100,         // (to, byte, size), not native
    COPY_800031EC = 0x800031EC,         // (to, from, size), not native
    CALLEE_801947A0 = 0x801947A0,       // (p), not native
    CALLEE_8004629C = 0x8004629C,       // (a, b, c), not native
    TIMER_CLOCK_8009F19C = 0x8009F19C,  // () -> the time base's ticks per second
    SET_PENDING_800923DC = 0x800923DC,  // Record_SetPending195 (record, v)
    LIST_TAIL_80090240 = 0x80090240,    // () -> the last record of that list
    COMMIT_PENDING_80092528 = 0x80092528, // Record_CommitPending195 (record) -> previous
    CHAIN1C_FIND_KIND2_8003CEF4 = 0x8003CEF4,
    KIND2_RECORD28_8003D7E0 = 0x8003D7E0,
    TABLE5D8_ENTRY_WORD0_80043CD0 = 0x80043CD0,
    TABLE5D8_ENTRY_ADDRESS_80043CA0 = 0x80043CA0,
    SET_TABLE5D8_ENTRY_80043CF4 = 0x80043CF4,
    SET_WORD68_80049560 = 0x80049560,
    CLEAR_WORD10_80040618 = 0x80040618,
    WORD_TABLE_CONTAINS_8004DB58 = 0x8004DB58,
    WORD30_BY_KIND_8004A3FC = 0x8004A3FC,
    COUNT_UP_800306E8 = 0x800306E8,
    SET_VEC158_80048EAC = 0x80048EAC,
    SET_VEC164_80048ED0 = 0x80048ED0,
    SET_VEC170_80048EF4 = 0x80048EF4,
};

// lfs: a single's bits widened to double exactly; a NaN keeps its payload (a
// signalling one stays signalling). As load_single in small_fields_r8f.c.
static double widen_single(uint32_t bits) {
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

static double double_from_bits(uint64_t bits) {
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

// stfs of a register that may hold a double: picks bits, does not round. As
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

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp, which the epilogue puts back
// in r1.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz rN back from it.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

// stfd fN to its slot (8 bytes) / lfd fN back from it (the first half only, as lfd).
static void save_fpr(int n, uint32_t slot) {
    double d = g_fpr(n);
    uint64_t bits;
    memcpy(&bits, &d, sizeof bits);
    g_write32(slot, (uint32_t)(bits >> 32));
    g_write32(slot + 4, (uint32_t)bits);
}
static void load_fpr(int n, uint32_t slot) {
    g_set_fpr(n, double_from_bits(((uint64_t)g_read32(slot) << 32) | g_read32(slot + 4)));
}

// 800347B0 () -> 803E7C0C: the single at 803E7CC8 (+0xBC of the globals at 803E7C0C) =
// the word at 805D934C divided by TimerClock_8009F19C (1), the time base's ticks per
// second: both unsigned words are made singles the usual way (2^52 + n as a double
// less 2^52, rounded to single), then divided (fdivs). A count of ticks per something
// turned into seconds, or the reverse (a guess). r3 is left at 803E7C0C (declared
// INT). Float registers: f0 = the quotient and f1 = the ticks as a single (both
// halves); f2 = 2^52 (the first half only, as lfd leaves it). Its 0x20-byte frame is
// built as the original's (the back chain, the return address at sp + 4, the callee run
// with r1 at the frame), and the original's conversion leaves 43300000, the ticks,
// 43300000 and the word at r1 - 0x20 + 8..0x14, written here in its order: game code
// later reads that stack and copies it (a whole run differed in 30 bytes at 80436A3C
// and 80706554 without them, tools/native_run_diff.py). Callers: 8003BF28 (in
// 8003BDE4), 8013EDF8 (in 8013EC44). Time: 5 before the call, 36 after (the divide
// counts 17).
void StoreRatioToClock_800347B0(void) {
    uint32_t sp = g_gpr(1), frame = sp - 0x20;
    g_charge(5);
    g_write32(frame, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, frame);
    g_set_gpr(3, 1);
    g_call(TIMER_CLOCK_8009F19C);
    g_set_gpr(1, sp);
    g_charge(36);
    uint32_t ticks = g_gpr(3);
    uint32_t count = g_read32(WORD_805D934C);
    g_write32(frame + 0xC, ticks);
    g_write32(frame + 0x8, 0x43300000u);
    g_write32(frame + 0x14, count);
    g_write32(frame + 0x10, 0x43300000u);
    double magic = double_from_bits(((uint64_t)g_read32(MAGIC_805DA008) << 32) | g_read32(MAGIC_805DA008 + 4));
    float t = g_single(double_from_bits(0x4330000000000000ull | ticks) - magic);
    float c = g_single(double_from_bits(0x4330000000000000ull | count) - magic);
    float q = g_single((double)c / (double)t);
    uint32_t bits;
    memcpy(&bits, &q, sizeof bits);
    g_write32(STATE_803E7C0C + 0xBC, bits);
    g_set_fpr(2, magic);
    g_set_fpr_single(1, (double)t);
    g_set_fpr_single(0, (double)q);
    G_RETURN(STATE_803E7C0C);
}

// (p, v): Record_SetPending195_800923DC (p, v), then the same for each of the records
// in the list of the object at the word at p + 4: n = its word at +0x44, node = its
// word at +0x3C; while n > 0 (signed), the record is the word at node + 0, node becomes
// the word at node + 4 after the call, n goes down by one. r3 is left as the original
// leaves it: the last callee's result, or the word at p + 4 when the list is empty
// (declared INT). The loop's call is the second bl of 800923DC (`site`). Frame: 0x10
// bytes, r31 at +0xC and r30 at +8; r30 = p and r31 as it came during the first call,
// r30 = n and r31 = node during each call of the loop. Time: 8 before the first call, 4
// after it; per record 2 (the test), 3 before the call and 2 after; 2 for the last test
// and 7 at the end.
static void set_pending_with_list(uint32_t v, uint32_t site) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_set_gpr(4, v);
    g_call(SET_PENDING_800923DC);
    g_charge(4);
    uint32_t r3 = g_read32(p + 4);
    int32_t n = (int32_t)g_read32(r3 + 0x44);
    uint32_t node = g_read32(r3 + 0x3C);
    while (g_charge(2), n > 0) {
        g_charge(3);
        g_set_gpr(30, (uint32_t)n);
        g_set_gpr(31, node);
        g_set_gpr(3, g_read32(node));
        g_set_gpr(4, v);
        g_call_from(SET_PENDING_800923DC, site);
        g_charge(2);
        r3 = g_gpr(3);
        node = g_read32(node + 4);
        n--;
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 80037F08 (p): pending state 0 for p and its list's records (above). Caller: 80037E5C
// (in 80037D60).
void SetPending0WithList_80037F08(void) { set_pending_with_list(0, 0x80037F40); }
// 80037F6C (p): pending state 1 for p and its list's records (above). Caller: 80037ECC
// (in 80037D60).
void SetPending1WithList_80037F6C(void) { set_pending_with_list(1, 0x80037FA4); }

// 80037FD0 (): r = List_Tail_80090240 (); while r is not 0, r =
// Record_CommitPending195_80092528 (r): puts the pending state of the list's records
// into effect, from the last one back (each call returns the record before it, as the
// callee's comment in lists_r9c.c has it). Each callee gets r3 only; the other
// registers are as the one before left them. r3 is left at 0 (declared INT). Frame:
// 0x10 bytes, no saved register. Caller: 80037EF0 (in 80037D60). Time: 4 before the
// first call, 1 after it; per record 2 (the test) and 1 before the call; 2 for the last
// test and 5 at the end.
void CommitAllPending_80037FD0(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(LIST_TAIL_80090240);
    g_charge(1);
    while (g_charge(2), g_gpr(3) != 0) {
        g_charge(1);
        g_call(COMMIT_PENDING_80092528);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8003D7E0 (p, out) -> 1 when found, else 0: n = Chain1C_FindKind2 (p, out); when n is
// not 0, r = the word at (the word at n + 4) + 0x28; when r is not 0, out gets its words
// at +0 and +4 and its byte at +8, in that order; when r is 0, 801947A0 (out) is called
// instead (with r4 = n, as the first callee leaves it; that callee does not read it).
// What the record is is not known. Caller: 8003D86C (in 8003D85C, below).
// Frame: 0x10 bytes, r31 at +0xC and r30 at +8; r31 = 0 and r30 = out during both
// calls. Time: 8 before the first call, 2 after it; 8 at the end for 0; else 4, then 7
// to copy or 2 before the other call, then 1 and 8.
// 801947A0 can switch threads (tools/g_call_check.py): the frame is the original's, and
// each block is charged before the call that ends it.
void Kind2Record28_Copy_8003D7E0(void) {
    uint32_t out = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, 0);
    save_reg(30, frame + 8);
    g_set_gpr(30, out);
    g_call(CHAIN1C_FIND_KIND2_8003CEF4);
    g_charge(2);
    uint32_t n = g_gpr(3);
    if (n == 0) {
        g_charge(8);
        load_reg(31, frame + 0xC);
        load_reg(30, frame + 8);
        g_set_gpr(1, sp);
        G_RETURN(0);
        return;
    }
    g_charge(4);
    uint32_t r = g_read32(g_read32(n + 4) + 0x28);
    if (r != 0) {
        g_charge(7);
        g_write32(out, g_read32(r));
        g_write32(out + 4, g_read32(r + 4));
        g_write8(out + 8, g_read8(r + 8));
    } else {
        g_charge(2);
        g_set_gpr(3, out);
        g_set_gpr(4, n);
        g_call(CALLEE_801947A0);
    }
    g_charge(1 + 8);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(1);
}

// 8003D85C (p, unused, out) -> Kind2Record28_Copy_8003D7E0 (p, out): its third argument
// moved to the second; the result as it comes. No direct caller (called through a
// pointer, by the call count). Frame: 0x10 bytes, no saved register. Time: 5 before the
// call, 5 after. 8003D7E0 can switch threads (tools/g_call_check.py).
void Kind2Record28_CopyArg3_8003D85C(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(4, G_ARG(2));
    g_call(KIND2_RECORD28_8003D7E0);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8003DF2C (i, v): nothing when the low byte of i is above the byte at 803E7CE0 (+0xD4
// of the globals at 803E7C0C; unsigned); r3 is then left at that low byte. Otherwise w =
// Table5D8_EntryWord0_80043CD0 (i & 0xFF, with r4 = v and r5 = 803E0000 as the original
// leaves them); when w is not 0, SetWord68_80049560 (the word at (the word at (the word
// at w + 4) + 0x10) + 4, v); then the word at 803E7CE4 + 4 * (i & 0xFF) (+0xD8 of the
// globals, a table of words) = v, and r3 is left at 803E7C0C + 4 * (i & 0xFF) (declared
// INT). Callers: 8003E118 (in 8003E0D0), 80122338 (in 801220C8).
// Frame (on both paths): 0x10 bytes, r31 at +0xC and r30 at +8; r31 = v and r30 = i
// during the calls. Time: 13, then 7 when above; else 1 before the first call, 2 after
// it, 5 before the second, then 5 and 7.
void SetEntryWordD8_8003DF2C(void) {
    uint32_t i = G_ARG(0), v = G_ARG(1);
    g_charge(13);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, v);
    save_reg(30, frame + 8);
    g_set_gpr(30, i);
    uint32_t limit = g_read8(STATE_803E7C0C + 0xD4);
    uint32_t low = i & 0xFF;
    if (low > limit) {
        g_charge(7);
        load_reg(31, frame + 0xC);
        load_reg(30, frame + 8);
        g_set_gpr(1, sp);
        G_RETURN(low);
        return;
    }
    g_charge(1);
    g_set_gpr(3, low);
    g_set_gpr(5, 0x803E0000);
    g_call(TABLE5D8_ENTRY_WORD0_80043CD0);
    g_charge(2);
    uint32_t w = g_gpr(3);
    if (w != 0) {
        g_charge(5);
        uint32_t x = g_read32(g_read32(g_read32(w + 4) + 0x10) + 4);
        g_set_gpr(3, x);
        g_set_gpr(4, v);
        g_call(SET_WORD68_80049560);
    }
    g_charge(5 + 7);
    uint32_t at = STATE_803E7C0C + ((i << 2) & 0x3FC);
    g_write32(at + 0xD8, v);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(at);
}

// 800406AC () -> ClearWord10_80040618 (803F0B30): the word at 803F0B40 = 0. r3 as the
// callee leaves it (declared INT). Frame: 0x10 bytes, no saved register. Caller:
// 8003C250 (in 8003C160). Time: 6, 5.
void ClearWord10Of0B30_800406AC(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, RECORD_803F0B30);
    g_call(CLEAR_WORD10_80040618);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80040734 () -> ClearWord10_80040618 (803F0B58): the word at 803F0B68 = 0. r3 as the
// callee leaves it (declared INT). Frame: 0x10 bytes, no saved register. Caller:
// 8003C254 (in 8003C160). Time: 6, 5.
void ClearWord10Of0B58_80040734(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, RECORD_803F0B58);
    g_call(CLEAR_WORD10_80040618);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80043D2C (): for i from 0 to 4, e = Table5D8_EntryAddress_80043CA0 (i), and the word
// at e + 4 = 0 and the byte at e + 0xC = 0. Then walks the list whose first node is the
// word at 803E81E8 (+0x5DC of the globals at 803E7C0C; next at +4, read before the node
// is handled): for each node, o = its word at +0, x = the word at (the word at (the word
// at o + 4) + 0x10) + 0; when x's byte at +0x79 is not 0 and its word at +0x74 is not -1,
// SetTable5D8Entry_80043CF4 (that word, o). So the table is cleared and filled again
// from the objects that ask for an entry (a reading of the code; what the objects are is
// not known). r3 is left at 0 (declared INT). Callers: 80040074 (in 80040054), 80043E04
// and 80043E9C (in 80043DF4).
// Frame: 0x10 bytes, r31 at +0xC and r30 at +8; r31 = 0 during every call, r30 = i
// during the first five and the node after the current one during the others.
// Time: 7; per entry 2 before the call and 5 after; then 5 and 2; per node 2 (the
// test), 2 and 7, then 3 when the byte is not 0, and 1 before the call when the word is
// not -1, then 3 and 2 (1 at the end of the list); 2 for the last test and 7 at the end.
void ResetTable5D8FromList_80043D2C(void) {
    g_charge(7);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, 0);
    save_reg(30, frame + 8);
    for (int32_t i = 0;;) {
        g_charge(2);
        g_set_gpr(30, (uint32_t)i);
        g_set_gpr(3, (uint32_t)i);
        g_call(TABLE5D8_ENTRY_ADDRESS_80043CA0);
        g_charge(5);
        uint32_t e = g_gpr(3);
        g_write32(e + 4, 0);
        i++;
        g_write8(e + 0xC, 0);
        if (i > 4)
            break;
    }
    g_charge(5);
    uint32_t node = g_read32(STATE_803E7C0C + 0x5DC);
    g_charge(2);
    uint32_t next = node != 0 ? g_read32(node + 4) : 0;
    while (g_charge(2), node != 0) {
        g_charge(2 + 7);
        uint32_t o = g_read32(node);
        uint32_t x = g_read32(g_read32(g_read32(o + 4) + 0x10));
        if (g_read8(x + 0x79) != 0) {
            g_charge(3);
            uint32_t index = g_read32(x + 0x74);
            if (index != 0xFFFFFFFFu) {
                g_charge(1);
                g_set_gpr(30, next);
                g_set_gpr(3, index);
                g_set_gpr(4, o);
                g_call(SET_TABLE5D8_ENTRY_80043CF4);
            }
        }
        g_charge(3);
        node = next;
        if (next != 0) {
            g_charge(2);
            next = g_read32(next + 4);
        } else {
            g_charge(1);
            next = 0;
        }
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
    G_RETURN(0);
}

// 80043EF0 (): for i from 3 down to 0, e = Table5D8_EntryAddress_80043CA0 (i); when the
// word at e (a record) is not 0, v = the record's word at +4 when its word at +0 is 2
// (else 0), and when WordTable803F057C_Contains (v) gives a low byte of 0, the byte at
// e + 0xC = 0. So entries whose value is not in the table at 803F0580 lose their flag
// (a reading of the code). r3 is left as the original leaves it: for the last entry
// (i = 0) the callee's result, or 0 when its record word was 0 (declared INT). Caller:
// 8003C6C4 (in 8003C624).
// Frame: 0x20 bytes, r31 at +0x1C, r30 at +0x18, r29 at +0x14; r31 = 0 and r29 = i
// during every call, r30 = the previous entry's e (as it came, for i = 3) during the
// first call of an entry and e during the second.
// Time: 8; per entry 2 before the first call, 4 after it, then with a record 3, 1 (kind
// 2) or 2, and 1 before the second call, 2 after it, 1 for the store; then 2; 8 at the
// end.
void ClearFlagsNotInTable_80043EF0(void) {
    g_charge(8);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, 0);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    uint32_t r3 = 0;
    for (int32_t i = 3;;) {
        g_charge(2);
        g_set_gpr(29, (uint32_t)i);
        g_set_gpr(3, (uint32_t)i);
        g_call(TABLE5D8_ENTRY_ADDRESS_80043CA0);
        g_charge(4);
        uint32_t e = g_gpr(3);
        g_set_gpr(30, e);
        r3 = g_read32(e);
        if (r3 != 0) {
            g_charge(3);
            uint32_t v;
            if (g_read32(r3) == 2) {
                g_charge(1);
                v = g_read32(r3 + 4);
            } else {
                g_charge(2);
                v = 0;
            }
            g_charge(1);
            g_set_gpr(3, v);
            g_call(WORD_TABLE_CONTAINS_8004DB58);
            g_charge(2);
            r3 = g_gpr(3);
            if ((r3 & 0xFF) == 0) {
                g_charge(1);
                g_write8(e + 0xC, 0);
            }
        }
        g_charge(2);
        i--;
        if (i < 0)
            break;
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
    G_RETURN(r3);
}

// 80046254 (a, b) -> 8004629C (a, b, the word at 805D8578), its result as it comes.
// Callers: 80035480 (in 80035434), 80095628 (in 8009536C), 80095E84 (in 80095C3C).
// Frame: 0x10 bytes, no saved register. Time: 5 before the call, 5 after.
void Call8004629CWith8578_80046254(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(5, g_read32(WORD_805D8578));
    g_call(CALLEE_8004629C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80046278 (a, b) -> 8004629C (a, b, the word at 805D8574), its result as it comes.
// Caller: 8003537C (in 800351D4). Frame: 0x10 bytes, no saved register. Time: 5 before
// the call, 5 after.
void Call8004629CWith8574_80046278(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(5, g_read32(WORD_805D8574));
    g_call(CALLEE_8004629C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800464E0 (a, b) -> w = the word at (the word at b + 4) + 0x14; 3 when w is 0, else
// Word30ByKind_TwoBitField_8004A3FC (a, w, with r5 as it came), its result as it comes.
// r4 is w on both paths. Callers: 8004461C (in 800445F4), 80045508 (in 800453B4),
// 80045BD0 (in 80045ACC), 80045E14 (in 80045DA4), 8004637C (in 8004629C).
// Frame (on both paths): 0x10 bytes, no saved register.
// Time: 7; then 1 + 1 + 5 around the call, or 1 + 5 for 3.
void StateOfWord14_800464E0(void) {
    uint32_t b = G_ARG(1);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    uint32_t w = g_read32(g_read32(b + 4) + 0x14);
    g_set_gpr(4, w);
    if (w != 0) {
        g_charge(1);
        g_call(WORD30_BY_KIND_8004A3FC);
        g_charge(1 + 5);
    } else {
        g_charge(1 + 5);
        G_RETURN(3);
    }
    g_set_gpr(1, sp);
}

// 80046670 (): when the byte at 805D70F8 is FF (not set yet), it becomes the low byte of
// CountUp805D84E0ClearFirst_800306E8 (), and r3 is left at that callee's result; else
// nothing, and r3 is left as it came (declared INT). Caller: 8003C11C (in 8003C0D0).
// Frame (on both paths): 0x10 bytes, no saved register.
// Time: 6; then 1 before the call and 1 after it; 5 at the end.
void TakeCountOnce70F8_80046670(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if (g_read8(BYTE_805D70F8) == 0xFF) {
        g_charge(1);
        g_call(COUNT_UP_800306E8);
        g_charge(1);
        g_write8(BYTE_805D70F8, (uint8_t)g_gpr(3));
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80048928 (p): nothing when the word at (the word at p + 0xC) + 0x68 is 0 (r3 is then
// left at the word at p + 0xC). Otherwise the 0x60 bytes at p + 0x78, the 0x60 at
// p + 0xD8 and the 0x20 at p + 0x138 are filled with 0 (80003100), and the three vectors
// at p + 0x158, p + 0x164 and p + 0x170 are set (SetVec158/164/170) to (0, -1, 0),
// (-1, 0, 0) and (0, 0, -1), each built in a temporary in the original's frame
// (r1 - 0x20 + 8, written in the original's order) that the callee reads; r1 is lowered
// by the frame's 0x20 for all six calls. The singles are bit copies of the constants
// at 805DA1D8 (0.0) and 805DA200 (-1.0). Axes of a reset orientation, perhaps (a
// guess). r3 is left as the last callee leaves it (p; declared INT). Float registers:
// before each of the last three calls f1 and f0 hold 0.0 and -1.0, -1.0 and 0.0, 0.0
// and -1.0 (both halves, as lfs leaves them); the callees do not change them. Frame (on
// both paths): 0x20 bytes, r31 at +0x1C, r31 = p during the calls; the three fills are
// the three bl of 80003100 (g_call_from). Callers: 800325C4 (in 80032234),
// 80032AFC (in 80032688), 80048900 (in 80048860), 800F5F04 (in 800F5EA0), 800F68D4 (in
// 800F67E4), 800F9548 (in 800F9524).
// Time: 9, then 6 at the end for nothing; else 4 before each fill, 8 before each
// vector, 6 at the end.
void ResetBlocksAndAxes_80048928(void) {
    uint32_t p = G_ARG(0);
    g_charge(9);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20, temp = frame + 8;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    uint32_t q = g_read32(p + 0xC);
    g_set_gpr(3, q);
    if (g_read32(q + 0x68) == 0) {
        g_charge(6);
        load_reg(31, frame + 0x1C);
        g_set_gpr(1, sp);
        return;
    }
    static const uint32_t fills[3][3] = {
        {0x78, 0x60, 0x80048958}, {0xD8, 0x60, 0x80048968}, {0x138, 0x20, 0x80048978}};
    for (int k = 0; k < 3; k++) {
        g_charge(4);
        g_set_gpr(3, p + fills[k][0]);
        g_set_gpr(4, 0);
        g_set_gpr(5, fills[k][1]);
        g_call_from(FILL_80003100, fills[k][2]);
    }
    uint32_t zero, minus_one;

    g_charge(8);
    zero = g_read32(ZERO_805DA1D8);
    minus_one = g_read32(MINUS_ONE_805DA200);
    g_set_fpr_single(1, widen_single(zero));
    g_set_fpr_single(0, widen_single(minus_one));
    g_write32(temp, zero);
    g_write32(temp + 4, minus_one);
    g_write32(temp + 8, zero);
    g_set_gpr(3, p);
    g_set_gpr(4, temp);
    g_call(SET_VEC158_80048EAC);

    g_charge(8);
    zero = g_read32(ZERO_805DA1D8);
    minus_one = g_read32(MINUS_ONE_805DA200);
    g_set_fpr_single(0, widen_single(zero));
    g_set_fpr_single(1, widen_single(minus_one));
    g_write32(temp + 4, zero);
    g_write32(temp, minus_one);
    g_write32(temp + 8, zero);
    g_set_gpr(3, p);
    g_set_gpr(4, temp);
    g_call(SET_VEC164_80048ED0);

    g_charge(8);
    zero = g_read32(ZERO_805DA1D8);
    minus_one = g_read32(MINUS_ONE_805DA200);
    g_set_fpr_single(1, widen_single(zero));
    g_set_fpr_single(0, widen_single(minus_one));
    g_write32(temp, zero);
    g_write32(temp + 4, zero);
    g_write32(temp + 8, minus_one);
    g_set_gpr(3, p);
    g_set_gpr(4, temp);
    g_call(SET_VEC170_80048EF4);

    g_charge(6);
    load_reg(31, frame + 0x1C);
    g_set_gpr(1, sp);
}

// 80048C84 (p): once: when bit 0 of the byte at p + 0x74 is clear, it is set and 0x7C
// bytes are copied (800031EC) from the word at p + 4 to the word at p + 0xC (the byte is
// written before the two words are read). r3 is left at that byte when the bit was
// already set, else as the callee leaves it (declared INT). A first-use copy of a
// default block, perhaps (a guess). 14 callers, all in 800F57C0-80100E18.
// Frame (on both paths): 0x10 bytes, no saved register.
// Time: 7, then 5 when set; else 6 before the call and 5 after.
void CopyDefaultsOnce_80048C84(void) {
    uint32_t p = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    uint32_t flags = g_read8(p + 0x74);
    if (flags & 1) {
        g_charge(5);
        g_set_gpr(1, sp);
        G_RETURN(flags);
        return;
    }
    g_charge(6);
    g_write8(p + 0x74, (uint8_t)(flags | 1));
    g_set_gpr(3, g_read32(p + 0xC));
    g_set_gpr(4, g_read32(p + 4));
    g_set_gpr(5, 0x7C);
    g_call(COPY_800031EC);
    g_set_gpr(1, sp);
    g_charge(5);
}

// (p, v): 800031EC (p + to, p + to + 0xC, 0x54), which moves a history of 0x54 bytes
// down by one 12-byte entry (to and from overlap; a guess from the offsets), then the
// three words at v to p + to + 0x54, word by word. r3 as the callee leaves it (declared
// INT). Frame: 0x10 bytes, r31 at +0xC and r30 at +8; r31 = v and r30 = p during the
// call. Time: 11 before the call, 13 after.
static void shift_down_and_append(uint32_t to) {
    uint32_t p = G_ARG(0), v = G_ARG(1);
    g_charge(11);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, v);
    save_reg(30, frame + 8);
    g_set_gpr(30, p);
    g_set_gpr(3, p + to);
    g_set_gpr(4, p + to + 0xC);
    g_set_gpr(5, 0x54);
    g_call(COPY_800031EC);
    g_charge(13);
    for (uint32_t k = 0; k < 12; k += 4)
        g_write32(p + to + 0x54 + k, g_read32(v + k));
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 80049148 (p, v): the block at p + 0x78 (above). Caller: 800F5FA0 (in 800F5EA0).
void ShiftDownAppend78_80049148(void) { shift_down_and_append(0x78); }
// 800491A4 (p, v): the block at p + 0xD8 (above). Caller: 800F5FB0 (in 800F5EA0).
void ShiftDownAppendD8_800491A4(void) { shift_down_and_append(0xD8); }

// 80049200 (p; f1): 800031EC (p + 0x138, p + 0x13C, 0x1C), moving seven words down by
// one, then the single at p + 0x154 = f1 as it came (its bits picked as stfs does).
// r3 as the callee leaves it (declared INT). Frame: 0x20 bytes, f31 at +0x18 (8 bytes)
// and r31 at +0x14; f31 = f1 (its first half, as fmr) and r31 = p during the call, both
// put back afterwards, so no float register is changed by this function. Caller:
// 800F5FE4 (in 800F5EA0). Time: 11 before the call, 8 after.
void ShiftDownAppendFloat138_80049200(void) {
    uint32_t p = G_ARG(0);
    g_charge(11);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_fpr(31, frame + 0x18);
    double f = g_fpr(1);
    g_set_fpr(31, f);
    save_reg(31, frame + 0x14);
    g_set_gpr(31, p);
    g_set_gpr(3, p + 0x138);
    g_set_gpr(4, p + 0x13C);
    g_set_gpr(5, 0x1C);
    g_call(COPY_800031EC);
    g_charge(8);
    g_write32(p + 0x154, store_single_bits(g_fpr(31)));
    load_fpr(31, frame + 0x18);
    load_reg(31, frame + 0x14);
    g_set_gpr(1, sp);
}
