// Functions of 80034FE0-8004A328 that call native functions: wrappers around the
// "by kind" word getters and setters of by_kind_r8b.c, a sign test of a halfword, a
// list walk, an entry of the table Table5D8_EntryAddress gives, and a copy of three
// three-word vectors. What the records are is not known unless a comment says so.
// Callers named are all the direct callers (tools/blocks.py --callers).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, and the callee passes its own time. Each function builds the original's
// stack frame (round 12): the back chain, the return address at the caller's sp + 4,
// the registers the original saves in their slots and holding the original's values
// during the calls, r1 at the frame during the calls. Each callee gets the argument
// registers the original sets and the others as they stand.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_HALF0_8002D9D4 = 0x8002D9D4,             // (p) -> the signed halfword at p
    TABLE5D8_ENTRY_80043CA0 = 0x80043CA0,        // (i) -> address of entry i, or 0
    ADDRESS_OF_158_80048EA4 = 0x80048EA4,        // (p) -> p + 0x158
    ADDRESS_OF_164_80048EC8 = 0x80048EC8,        // (p) -> p + 0x164
    ADDRESS_OF_170_80048EEC = 0x80048EEC,        // (p) -> p + 0x170
    FIELD4_14_WORD_BY_KIND_80049DF4 = 0x80049DF4,  // (kind, q) -> a word of t, or 0
    BYTE40_OR_ONE_8004A084 = 0x8004A084,         // (p) -> the byte at p + 0x40, or 1
    GET_WORD20_BY_KIND_8004A234 = 0x8004A234,    // (kind, p) -> word + 0x20.. by kind
    GET_WORD30_BY_KIND_8004A288 = 0x8004A288,    // (kind, p) -> word + 0x30.. by kind
    SET_WORD30_BY_KIND_8004A2DC = 0x8004A2DC,    // (kind, p, value)
    GET_FIELD00_8004AC4C = 0x8004AC4C,           // (p) -> the word at p
};

// The original's prologue (stwu r1, -size, and the return address saved): the back
// chain at sp - size, g_lr() at sp + 4, r1 lowered to the frame. Returns the caller's
// sp.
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

// slw: the low six bits of the amount count; 32 and up give 0.
static uint32_t slw(uint32_t value, uint32_t amount) {
    amount &= 0x3F;
    return amount >= 32 ? 0 : value << amount;
}

// 80034FE0 (p) -> 1 when the signed halfword at p (GetHalf0_8002D9D4) is above 0, else
// 0. Caller: 80035384. Time: 4 before the call, 12 after. Frame 0x10 bytes, no saved
// register.
void Half0IsPositive_80034FE0(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(GET_HALF0_8002D9D4);
    g_set_gpr(1, sp);
    g_charge(12);
    int32_t half = (int16_t)g_gpr(3);
    G_RETURN(half > 0 ? 1 : 0);
}

// 8003B584 (p, value) -> r3: q is the word at (the word at p + 4) + 8; when q is not
// null, GetField00 (q) gives o (the word at q); when o is not null, r is the word at
// o + 0x148; when r is not null, the word at r + 0xA4 = value, and when value is 0, bit
// 0x10000 of the word at r + 4 is cleared too. r3 is left at the last of q, o, r that
// was taken: 0 when the chain stops, r when it is followed to the end. Caller:
// 80129E44. Time: 9; 6 for a null q; else 1 before the call, then 2 and 6 for a null o;
// else 3, and 6 for a null r; else 3, and 6 when value is not 0, 3 + 6 when it is 0.
// Frame 0x10 bytes on every path: r31 saved at +0xC, r31 = value during the call.
void SetWordA4OfField148_8003B584(void) {
    uint32_t p = G_ARG(0), value = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, value);
    g_charge(9);
    uint32_t r = g_read32(g_read32(p + 4) + 8);  // q, then o, then r
    if (r != 0) {
        g_charge(1);
        g_set_gpr(3, r);
        g_call(GET_FIELD00_8004AC4C);
        g_charge(2);
        r = g_gpr(3);
        if (r != 0) {
            g_charge(3);
            r = g_read32(r + 0x148);
            if (r != 0) {
                g_charge(3);
                g_write32(r + 0xA4, value);
                if (value == 0) {
                    g_charge(3);
                    g_write32(r + 4, g_read32(r + 4) & 0xFFFEFFFFu);
                }
            }
        }
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    G_RETURN(r);
}

// 80043CF4 (i, value) -> e: e = Table5D8_EntryAddress (i), the address of entry i of a
// table of 16-byte entries (0 for an i out of range, which is then written through);
// the word at e = value and the byte at e + 0xC = 1 (perhaps "in use"; a guess). r3 is
// left at e. Callers: 8003B9E0, 8003BC5C, 8003BC70, 8003CACC, 8003CAEC, 8003CB24,
// 80043DB8, 800F6CE0. Time: 6 before the call, 9 after. Frame 0x10 bytes: r31 saved at
// +0xC, r31 = value during the call.
void SetTable5D8Entry_80043CF4(void) {
    uint32_t value = G_ARG(1);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, value);
    g_charge(6);
    g_call(TABLE5D8_ENTRY_80043CA0);
    g_charge(9);
    uint32_t e = g_gpr(3);
    g_write32(e, value);
    g_write8(e + 0xC, 1);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 800448FC (kind, q) -> GetWord20ByKind_8004A234 (kind, t) as it comes, t being the
// word at (the word at q + 4) + 0x14; 0 without a call when t is null. Callers:
// 80044674, 80045408, 80045AFC, 80045DCC, 800462BC. Time: 7, then 1 before the call
// and 1 after, or 1 for a null t; 5. Frame 0x10 bytes on both paths, no saved register.
void Word20ByKindOfField4_14_800448FC(void) {
    uint32_t q = G_ARG(1);
    uint32_t sp = enter_frame(0x10);
    g_charge(7);
    uint32_t t = g_read32(g_read32(q + 4) + 0x14);
    if (t != 0) {
        g_charge(1);
        g_set_gpr(4, t);
        g_call(GET_WORD20_BY_KIND_8004A234);
        g_charge(1);
    } else {
        g_charge(1);
        G_RETURN(0);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80044FAC (kind, n, q) -> the word at node + 0xC: Field4_14_WordByKind_80049DF4 (kind,
// q) gives the address of a list head; node is the word there, followed n times (n the
// low halfword of its argument) through the word at +0 (the n-th node of a list linked
// through +0). Callers: 80045448, 80045538, 80045B3C, 80045C00, 80045E44, 80046300,
// 800463AC, 8010CF70, 8010CF8C, 8010CFA8, 8010D1DC, 8010D1F8, 8010D214, 8010D428,
// 8010D444, 8010D460, 8010DAC0, 8010DADC, 8010DAF8, 80112DF8, 80127990, 80127A68,
// 80127A84, 80127AA0, 8012F398, 8012F3B4. Time: 7 before the call; 4 and 3 after, 2
// for each step, 7. Frame 0x10 bytes: r31 saved at +0xC, r31 = n (the whole register)
// during the call.
void ListNthWordC_80044FAC(void) {
    uint32_t n = G_ARG(1) & 0xFFFF, q = G_ARG(2);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, G_ARG(1));
    g_charge(7);
    g_set_gpr(4, q);
    g_call(FIELD4_14_WORD_BY_KIND_80049DF4);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
    g_charge(7);
    uint32_t node = g_read32(g_gpr(3));
    for (uint32_t i = 0; i < n; i++) {
        g_charge(2);
        node = g_read32(node);
    }
    g_charge(7);
    G_RETURN(g_read32(node + 0xC));
}

// 80046518 (kind, q) -> 1 when GetWord30ByKind_8004A288 (kind, t) is 0, else 0; t being
// the word at (the word at q + 4) + 0x14, and 1 without a call when t is null.
// Callers: 80045418, 80045B0C, 800462CC. Time: 7, then 1 before the call and 3 after,
// or 1 for a null t; 5. Frame 0x10 bytes on both paths, no saved register.
void Word30ByKindIsZero_80046518(void) {
    uint32_t q = G_ARG(1);
    uint32_t sp = enter_frame(0x10);
    g_charge(7);
    uint32_t t = g_read32(g_read32(q + 4) + 0x14);
    uint32_t result;
    if (t != 0) {
        g_charge(1);
        g_set_gpr(4, t);
        g_call(GET_WORD30_BY_KIND_8004A288);
        g_charge(3);
        result = g_gpr(3) == 0 ? 1 : 0;
    } else {
        g_charge(1);
        result = 1;
    }
    g_set_gpr(1, sp);
    g_charge(5);
    G_RETURN(result);
}

// 80046558 (kind, q) -> the word at w + 8, w being Field4_14_WordByKind_80049DF4 (kind,
// q); 0 when w is null. Callers: 800455EC, 80045C88, 80045EB4, 8004641C, 80112DDC.
// Time: 4 before the call; 2, then 2 for a read or 1 for a null w; 5. Frame 0x10 bytes,
// no saved register.
void Field4_14_WordByKind8_80046558(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(FIELD4_14_WORD_BY_KIND_80049DF4);
    g_set_gpr(1, sp);
    g_charge(2);
    uint32_t w = g_gpr(3);
    uint32_t result;
    if (w != 0) {
        g_charge(2);
        result = g_read32(w + 8);
    } else {
        g_charge(1);
        result = 0;
    }
    g_charge(5);
    G_RETURN(result);
}

// 80048F10 (p, a, b, c) -> p + 0x170: copies the three words at AddressOf158_80048EA4
// (p) to a, those at AddressOf164_80048EC8 (p) to b and those at AddressOf170_80048EEC
// (p) to c, calling the getter again for each word, as the original does. r3 is left
// as the last call leaves it. Three vectors of three (a position and two more?) is a
// guess from the sizes. Caller: 8010017C. Time: 12 before the first call, 4 before each
// of the other eight, 11 at the end. Frame 0x20 bytes: r31, r30, r29, r28 saved at
// +0x1C, +0x18, +0x14, +0x10, holding c, b, a, p during the calls.
void CopyVecs158_164_170_80048F10(void) {
    uint32_t p = G_ARG(0);
    uint32_t outs[3] = {G_ARG(1), G_ARG(2), G_ARG(3)};
    static const uint32_t getters[3] = {ADDRESS_OF_158_80048EA4, ADDRESS_OF_164_80048EC8,
                                        ADDRESS_OF_170_80048EEC};
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, outs[2]);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, outs[1]);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, outs[0]);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, p);
    g_charge(12);
    for (int v = 0; v < 3; v++) {
        for (uint32_t w = 0; w < 3; w++) {
            if (v != 0 || w != 0) {
                g_charge(4);
                g_set_gpr(3, p);
            }
            g_call(getters[v]);
            uint32_t word = g_read32(g_gpr(3) + 4 * w);
            g_write32(outs[v] + 4 * w, word);
        }
    }
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    g_charge(11);
}

// 8004A0A0 (p) -> Byte40OrOne_8004A084 (t) as a byte, t being the word at (the word at
// p + 4) + 0x14; 1 without a call when p or t is null. Callers: 8007ECA4, 8007EDD0,
// 8007F430, 80081BA8, 800833DC, 80084A1C. Time: 5; 3 for a read of t or 1 for a null p;
// 2; 1 before the call and 2 after, or 1 for a null t; 6. Frame 0x10 bytes on every
// path, no saved register.
void Byte40OfField4_14OrOne_8004A0A0(void) {
    uint32_t p = G_ARG(0);
    uint32_t t;
    uint32_t sp = enter_frame(0x10);
    g_charge(5);
    if (p != 0) {
        g_charge(3);
        t = g_read32(g_read32(p + 4) + 0x14);
    } else {
        g_charge(1);
        t = 0;
    }
    g_charge(2);
    uint32_t result;
    if (t != 0) {
        g_charge(1);
        g_set_gpr(3, t);
        g_call(BYTE40_OR_ONE_8004A084);
        g_charge(2);
        result = g_gpr(3) & 0xFF;
    } else {
        g_charge(1);
        result = 1;
    }
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(result);
}

// 8004A328 (kind, p, slot, mode): sets the two-bit field slot (a signed halfword; the
// field at bit 2 * slot, the shift taking 2 * slot modulo 64, and a shift of 32 to 63
// clearing and setting nothing) of the word GetWord30ByKind_8004A288 (kind, p) reads,
// and stores it back with SetWord30ByKind_8004A2DC (kind, p, value). Mode (its low
// byte) 0 clears the field, 1 makes it 1, 2 makes it 2, 3 and up store the word unchanged.
// The first call gets r5 and r6 as they came (slot, mode). r3 is left as the second
// call leaves it. Callers: 8012A270, 8012A28C, 8012A2A8, 8012A2C4, 8012A2E0, 8012A2FC,
// 8012A318, 8012A334, 8012A350, 8012A36C, 8012A388, 8012A3A4 (twelve two-line
// functions, one per slot or mode, perhaps).
// Time: 14 before the first call; 4; mode 1, 7; mode 0, 1 + 2 + 4; mode 2, 1 + 2 + 1 +
// 6; mode 3 and up, 1 + 2; 3 before the second call; 9 after it. Frame 0x20 bytes:
// r31, r30, r29, r28 saved at +0x1C, +0x18, +0x14, +0x10, holding p, kind, the shift and
// mode (the whole register) during the calls.
void SetTwoBitsOfWord30ByKind_8004A328(void) {
    uint32_t kind = G_ARG(0), p = G_ARG(1);
    uint32_t shift = (uint32_t)(int32_t)(int16_t)((uint32_t)(int32_t)(int16_t)G_ARG(2) << 1);
    uint32_t mode = G_ARG(3) & 0xFF;
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, p);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, kind);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, shift);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, G_ARG(3));
    g_charge(14);
    g_call(GET_WORD30_BY_KIND_8004A288);
    g_charge(4);
    uint32_t value = g_gpr(3);
    if (mode == 1) {
        g_charge(7);
        value = (value & ~slw(3, shift)) | slw(1, shift);
    } else if (mode < 1) {
        g_charge(3);
        g_charge(4);
        value &= ~slw(3, shift);
    } else {
        g_charge(3);
        if (mode < 3) {
            g_charge(7);
            value = (value & ~slw(3, shift)) | slw(2, shift);
        }
    }
    g_charge(3);
    g_set_gpr(3, kind);
    g_set_gpr(4, p);
    g_set_gpr(5, value);
    g_call(SET_WORD30_BY_KIND_8004A2DC);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
    g_charge(9);
}
