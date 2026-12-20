// Round 11 batch b: functions of 8003DEA4-8004DF7C that call other game functions.
// Several work on the large structure of globals at 803E7C0C: a count byte at +0xD4
// (at most 4 here), a second byte at +0xD5, a half at +0xE8 and halves from +0xEA and
// +0x338 per entry, words from +0x324; others on records reached through pointers. What
// the structures and their fields are is not known unless a comment says so; names
// say what the code does, not what it is for.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with the call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3, `lmw`/`stmw`
// 11. Callers named are every direct `bl` site in the binary (tools/blocks.py
// --callers).
//
// Stack frames (since round 11): every function here builds the original's frame
// around its calls, as StoreWordBehindViaHelpers_80195C48 (calls_r10k.c) does: the back
// chain at sp - size, the return address (g_lr) at sp + 4, each register the original
// saves written to its slot in the original's order, r1 at the frame during the calls,
// and every callee-saved register the original has changed holding, during each call,
// what the original has in it; r1 and those registers are put back before returning.
// Each function's comment gives its frame. Temporaries and stack arguments the original
// writes in its frame are written at the original's addresses.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    G_803E7C0C = 0x803E7C0C,            // a large structure of globals (as in other files)
    LIST_803E7BD8 = 0x803E7BD8,         // first record of a list linked by word 0
    TABLE_803F27E4 = 0x803F27E4,        // 30 records of 0x14 bytes
    TABLE_803F2A3C = 0x803F2A3C,        // 30 words
    TABLE_803F2AB4 = 0x803F2AB4,        // 30 words (keys)
    WORD_805D859C = 0x805D859C,         // r13 - 0x69E4
    NAME_805D70E0 = 0x805D70E0,         // r13 - 0x7EA0, passed to StrICmp (a string)
    WORD_805D8B10 = 0x805D8B10,         // r13 - 0x6470
    FLAG_805D8580 = 0x805D8580,         // r13 - 0x6A00, a byte
    ZERO_805DA1D8 = 0x805DA1D8,         // the single 0.0 (r2 - 0x7808)

    FILL_80003100 = 0x80003100,         // (to, byte, size), not native
    COPY_800031EC = 0x800031EC,         // (to, from, size), not native
    STRICMP_800270F0 = 0x800270F0,      // StrICmp_800270F0 (a, b) -> 0 when equal
    CALLEE_80028874 = 0x80028874,       // (vec, p), not native
    GET_WORD_803E8210_8003CE2C = 0x8003CE2C,  // () -> the word at 803E8210 (native)
    GET_FIELD04_8003CE24 = 0x8003CE24,  // (p) -> the word at p + 4 (native)
    GET_FIELD08_8003CE3C = 0x8003CE3C,  // (p) -> the word at p + 8 (native)
    SET_COUNTS_8003DEA4 = 0x8003DEA4,   // SetCountsD4D5_8003DEA4 (this file)
    SET_ENTRY_WORD_D8_8003DF2C = 0x8003DF2C,  // (i, v) (native)
    FOR_EACH_SET_D8_8003E0D0 = 0x8003E0D0,    // ForEachEntry_SetD8_8003E0D0 (this file)
    CALLEE_8003E1C8 = 0x8003E1C8,       // (count), not native
    CALLEE_8003ECEC = 0x8003ECEC,       // eight register arguments and three on the stack,
                                        // not native
    FIND_BY_NAME_800409C4 = 0x800409C4, // FindLastIndexByName_800409C4 (this file)
    CALLEE_80041A18 = 0x80041A18,       // (p), not native
    UPDATE_80041B4C = 0x80041B4C,       // UpdateObjectMatrix_80041B4C (this file)
    STATE_OF_WORD14_800464E0 = 0x800464E0,            // (b, a, c) (native)
    WORD20_BY_KIND_800448FC = 0x800448FC,             // (b, a) (native)
    GET_HALF0C_80044FA4 = 0x80044FA4,                 // (p) -> the half at p + 0xC (native)
    RETURN_1B8_800470C0 = 0x800470C0,                 // () -> 0x1B8 (native)
    RESET_BLOCKS_AND_AXES_80048928 = 0x80048928,      // (p) (native)
    COPY_BLOCK_7C_80048C04 = 0x80048C04,              // CopyBlock7C_80048C04 (this file)
    GET_FIELD68_80048BEC = 0x80048BEC,                // (p) -> the word at p + 0x68 (native)
    CLEAR_RECORDS_180_80049568 = 0x80049568,          // (p) (native)
    SET_WORD68_80049560 = 0x80049560,                 // (p, v) (native)
    FIELD4_14_WORD_BY_KIND_80049DF4 = 0x80049DF4,     // (b, a) (native)
    ID_LIST_FIND_8004B0A0 = 0x8004B0A0,               // IdList803F2CC0_Find (native)
    CALLEE_8004C528 = 0x8004C528,       // (p), not native
    CALLEE_8004C538 = 0x8004C538,       // (p) -> a byte, not native
    GET_FIELD0C_OR_ZERO_8004ED44 = 0x8004ED44,        // (p) (native)
    CALLEE_8004DF7C = 0x8004DF7C,       // (a, b), not native
    CALLEE_8004E02C = 0x8004E02C,       // (record), not native
    CALLEE_80075964 = 0x80075964,       // (p): fills the 0x54-byte temporary, not native
    VEC3_THROUGH_TRANSFORM_8007568C = 0x8007568C,     // (out, m, v) (native)
    CALLEE_80075F08 = 0x80075F08,       // (r3, r4, r5), not native
    CALLEE_80078AC8 = 0x80078AC8,       // (p), not native
    CALLEE_80079644 = 0x80079644,       // (m, out1, out2, out3): three 12-byte vectors,
                                        // not native
    CALLEE_80079EB0 = 0x80079EB0,       // (p, a, b, c), not native
    LIST_UNLINK_80091F10 = 0x80091F10,  // ListNode_Unlink_80091F10 (native)
    LIST_MOVE_TO_TAIL_80091F94 = 0x80091F94,          // (native)
    LIST_MOVE_TO_FRONT_800920BC = 0x800920BC,         // (native)
    FIELD14_OR_NULL_8009681C = 0x8009681C,            // (p) (native)
    CALLEE_80096A54 = 0x80096A54,       // (p), not native
    CALLEE_80134748 = 0x80134748,       // (a, b), not native
    CALLEE_8013DDAC = 0x8013DDAC,       // (h, h, w), not native
    COPY_SLOT_WORD68_8013DE20 = 0x8013DE20,           // (h, h, &out) (native)
    CALLEE_8013DF38 = 0x8013DF38,       // (h, h, w), not native
};

// The original's prologue: the back chain at sp - size and the return address at
// sp + 4. Returns sp; r1 is lowered by the caller once the saved registers are written.
static uint32_t enter(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    return sp;
}

// stw rN, off(frame): the value is returned, to be put back at the end.
static uint32_t save(uint32_t frame, uint32_t off, int n) {
    uint32_t v = g_gpr(n);
    g_write32(frame + off, v);
    return v;
}

// lfs: a single widened to double exactly; a NaN keeps its payload (a signalling one
// stays signalling). As load_single in small_fields_r8f.c.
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

static float read_float(uint32_t addr) {
    uint32_t bits = g_read32(addr);
    float f;
    memcpy(&f, &bits, sizeof f);
    return f;
}

static void write_float(uint32_t addr, float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof bits);
    g_write32(addr, bits);
}

// 8003DEA4 (a, b) -> 8003E1C8 (the byte at +0xD4): the low bytes of a and b, each made
// at least 1 (unsigned), are stored as the byte at +0xD4 of the globals (a capped at 4,
// unsigned) and the byte at +0xD5; then 8003E1C8 runs with r3 = the stored +0xD4 byte,
// r4 = b's byte and r5 = a's byte (not capped), as the original leaves them. r3 is
// left as the callee leaves it (INT). Callers: 8003E1A0, 8003E1B0 (in 8003E164),
// 801212F4, 8012130C (in 80121298), 801222F0 (in 801220C8). Time: 7, + 1 when a's byte
// is not 0, 5, + 1 when b's byte is not 0, 3, 4 on either side of the cap, 5 before the
// call; 5 after. Frame: 0x10 bytes, the back chain and the return address only.
void SetCountsD4D5_8003DEA4(void) {
    uint32_t a = G_ARG(0) & 0xFF, b = G_ARG(1) & 0xFF;
    uint32_t sp = enter(0x10);
    g_set_gpr(1, sp - 0x10);
    unsigned t = 7;
    uint32_t ca = 1;
    if (!(a < 1)) {
        ca = a;
        t += 1;
    }
    t += 5;
    uint32_t cb = 1;
    if (!(b < 1)) {
        cb = b;
        t += 1;
    }
    t += 3 + 4 + 5;
    g_charge(t);
    g_write8(G_803E7C0C + 0xD4, (uint8_t)(ca > 4 ? 4 : ca));
    g_write8(G_803E7C0C + 0xD5, (uint8_t)cb);
    g_set_gpr(3, g_read8(G_803E7C0C + 0xD4));
    g_set_gpr(4, cb);
    g_set_gpr(5, ca);
    g_call(CALLEE_8003E1C8);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8003E0D0 (): node = GetWord803E8210_8003CE2C (with r3 as it came); for i = 0, 1, ...
// while the low byte of i is below the byte at +0xD4 of the globals (unsigned, read
// again each pass) and node is not 0: SetEntryWordD8_8003DF2C (i, GetField04 (node)),
// and when the word at +0x614 is 0, node = GetField08 (node). A walk over a list,
// giving each of the first +0xD4 entries a value (a guess). r3 is left at the low byte
// of i at the end, as the original leaves it (INT). Callers: 8003E1B4 (in 8003E164),
// 801222F4 (in 801220C8). Time: 7, 5; per pass 4 + 2 + 2 + 3 + 3 (+ 2 + 1 when +0x614
// is 0) + 1; the last test 4 (or 4 + 2 when node is 0); 8 at the end.
// Frame: 0x20 bytes; r31 at +0x1C, r30 at +0x18, r29 at +0x14; during the loop's calls
// r31 = 803E7C0C, r30 = node, r29 = i (during the first call, the caller's).
void ForEachEntry_SetD8_8003E0D0(void) {
    uint32_t sp = enter(0x20), fr = sp - 0x20;
    uint32_t s31 = save(fr, 0x1C, 31), s30 = save(fr, 0x18, 30), s29 = save(fr, 0x14, 29);
    g_set_gpr(1, fr);
    g_charge(7);
    g_call(GET_WORD_803E8210_8003CE2C);
    g_charge(5);
    uint32_t node = g_gpr(3);
    g_set_gpr(4, 0x803E0000);
    g_set_gpr(30, node);
    g_set_gpr(29, 0);
    g_set_gpr(31, G_803E7C0C);
    uint32_t i = 0;
    for (;;) {
        g_charge(4);
        uint32_t n = g_read8(G_803E7C0C + 0xD4);
        uint32_t i8 = i & 0xFF;
        g_set_gpr(3, i8);
        if (!(i8 < n))
            break;
        g_charge(2);
        if (node == 0)
            break;
        g_charge(2);
        g_set_gpr(3, node);
        g_call(GET_FIELD04_8003CE24);
        g_charge(3);
        g_set_gpr(4, g_gpr(3));
        g_set_gpr(3, i);
        g_call(SET_ENTRY_WORD_D8_8003DF2C);
        g_charge(3);
        if (g_read32(G_803E7C0C + 0x614) == 0) {
            g_charge(2);
            g_set_gpr(3, node);
            g_call(GET_FIELD08_8003CE3C);
            g_charge(1);
            node = g_gpr(3);
            g_set_gpr(30, node);
        }
        g_charge(1);
        i++;
        g_set_gpr(29, i);
    }
    g_charge(8);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(1, sp);
}

// 8003E164 (): zeroes the words at +0xD8, +0xDC, +0xE0 and +0xE4 of the globals (after
// reading the word at +0x614); then SetCountsD4D5_8003DEA4 with the bytes at +0xD4 and
// +0xD5 when that word was 0, else with (2, 1); then ForEachEntry_SetD8_8003E0D0. r5 = 0
// as the original leaves it for the first call. r3 is left as the last callee leaves it
// (INT). Callers: 8003B738 (in 8003B6C4), 8003B9C8 (in 8003B750). Time: 13, then 3 + 1
// (word 0) or 3, 1, and 5 at the end. Frame: 0x10 bytes, the back chain and the
// return address only.
void ResetD8AndRecount_8003E164(void) {
    uint32_t sp = enter(0x10);
    g_set_gpr(1, sp - 0x10);
    g_charge(13);
    uint32_t w614 = g_read32(G_803E7C0C + 0x614);
    g_write32(G_803E7C0C + 0xD8, 0);
    g_write32(G_803E7C0C + 0xDC, 0);
    g_write32(G_803E7C0C + 0xE0, 0);
    g_write32(G_803E7C0C + 0xE4, 0);
    g_set_gpr(5, 0);
    if (w614 == 0) {
        g_charge(3);
        uint32_t a = g_read8(G_803E7C0C + 0xD4);
        uint32_t b = g_read8(G_803E7C0C + 0xD5);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_call(SET_COUNTS_8003DEA4);
        g_charge(1);
    } else {
        g_charge(3);
        g_set_gpr(3, 2);
        g_set_gpr(4, 1);
        g_call(SET_COUNTS_8003DEA4);
    }
    g_charge(1);
    g_call(FOR_EACH_SET_D8_8003E0D0);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 8003E54C (a, b, c): for slot = 0 and 1, 8003ECEC twice: (a, slot, 1, the words at b
// and b + 4, 0, 0, 0) with the three stack words 0, 0, 0, and (a, slot, 5, 0, 0, 0, 0,
// 0) with the stack words 0, the word at c, the word at c + 4. The stack words are the
// callee's ninth to eleventh arguments, at the frame's +8, +0xC and +0x10, written in
// the original's order. r3 is left as the last call leaves it (INT). Callers: 8003653C
// (in 80036458), 801222B4 (in 801220C8). Time: 11; per slot 13, 15 and 3; 9 at the end.
// Frame: 0x30 bytes; r31 at +0x2C, r30 at +0x28, r29 at +0x24, r28 at +0x20; during
// the calls r31 = slot, r30 = c, r29 = b, r28 = a.
void SetUpTwoSlotsVia8003ECEC_8003E54C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter(0x30), fr = sp - 0x30;
    uint32_t s31 = save(fr, 0x2C, 31), s30 = save(fr, 0x28, 30), s29 = save(fr, 0x24, 29),
             s28 = save(fr, 0x20, 28);
    g_set_gpr(1, fr);
    g_set_gpr(31, 0);
    g_set_gpr(30, c);
    g_set_gpr(29, b);
    g_set_gpr(28, a);
    g_charge(11);
    for (uint32_t slot = 0; slot < 2; slot++) {
        g_charge(13);
        g_write32(fr + 8, 0);
        g_write32(fr + 0xC, 0);
        g_write32(fr + 0x10, 0);
        uint32_t b0 = g_read32(b);
        uint32_t b4 = g_read32(b + 4);
        g_set_gpr(3, a);
        g_set_gpr(4, slot);
        g_set_gpr(5, 1);
        g_set_gpr(6, b0);
        g_set_gpr(7, b4);
        g_set_gpr(8, 0);
        g_set_gpr(9, 0);
        g_set_gpr(10, 0);
        g_call(CALLEE_8003ECEC);
        g_charge(15);
        g_write32(fr + 8, 0);
        uint32_t c0 = g_read32(c);
        g_write32(fr + 0xC, c0);
        uint32_t c4 = g_read32(c + 4);
        g_write32(fr + 0x10, c4);
        g_set_gpr(3, a);
        g_set_gpr(4, slot);
        g_set_gpr(5, 5);
        g_set_gpr(6, 0);
        g_set_gpr(7, 0);
        g_set_gpr(8, 0);
        g_set_gpr(9, 0);
        g_set_gpr(10, 0);
        g_call(CALLEE_8003ECEC);
        g_charge(3);
        g_set_gpr(31, slot + 1);
    }
    g_charge(9);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(28, s28);
    g_set_gpr(1, sp);
}

// 8003EC7C (): for i = 0, 1, ... while the low byte of i is below the byte at +0xD4 of
// the globals (unsigned, read again each pass): 8013DDAC (the half at +0xE8, the half
// at +0xEA + 2i, both sign-extended, the word at +0x324 + 4i). r3 is left at the low
// byte of i at the end (INT). Caller: 8003C950 (in 8003C624). Time: 9; per pass 4, 8
// and 1; the last test 4; 7 at the end. Frame: 0x10 bytes; r31 at +0xC, r30 at +8;
// during the calls r31 = 803E7C0C, r30 = i.
void ForEachEntry_Call8013DDAC_8003EC7C(void) {
    uint32_t sp = enter(0x10), fr = sp - 0x10;
    uint32_t s31 = save(fr, 0xC, 31), s30 = save(fr, 8, 30);
    g_set_gpr(1, fr);
    g_set_gpr(31, G_803E7C0C);
    g_set_gpr(30, 0);
    g_charge(9);
    uint32_t i = 0;
    for (;;) {
        g_charge(4);
        uint32_t n = g_read8(G_803E7C0C + 0xD4);
        uint32_t i8 = i & 0xFF;
        g_set_gpr(3, i8);
        if (!(i8 < n))
            break;
        g_charge(8);
        uint32_t o2 = (i << 1) & 0x1FE, o4 = (i << 2) & 0x3FC;
        int32_t e8 = (int16_t)g_read16(G_803E7C0C + 0xE8);
        int32_t h = (int16_t)g_read16(G_803E7C0C + o2 + 0xEA);
        uint32_t w = g_read32(G_803E7C0C + o4 + 0x324);
        g_set_gpr(3, (uint32_t)e8);
        g_set_gpr(4, (uint32_t)h);
        g_set_gpr(5, w);
        g_call(CALLEE_8013DDAC);
        g_charge(1);
        i++;
        g_set_gpr(30, i);
    }
    g_charge(7);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
}

// 8003F004 (): for i = 0, 1, ... while the low byte of i is below the byte at +0xD4 of
// the globals (unsigned, read again each pass), for each of the halves at +0xEA + 2i
// and +0x338 + 0xEA + 2i (sign-extended, read again before each call): w =
// CopyTableSlotWord68_8013DE20 (the half at +0xE8, that half, &w), w being a temporary
// at the frame's +8; when w is not 0, 8013DF38 (the half at +0xE8, that half, w). r3 is
// left at the low byte of i at the end (INT). Callers: 8003598C (in 8003598C, by
// tools/blocks.py), 8003C388 (in 8003C160). Time: 11; per pass 4, then for each half 7
// (4 for the second) + 3, + 3 when w is not 0; 1; the last test 4; 9 at the end.
// Frame: 0x20 bytes; r31 at +0x1C, r30 at +0x18, r29 at +0x14, r28 at +0x10; during the
// calls r31 = 803E7C0C, r30 = 803E7C0C + 2i + 0xEA, r29 = 803E7C0C + 2i (+ 0x338 from the
// second half's call on, as the original's lhau leaves it), r28 = i.
void ForEachEntry_CopyTwoSlots_8003F004(void) {
    uint32_t sp = enter(0x20), fr = sp - 0x20;
    uint32_t s31 = save(fr, 0x1C, 31), s30 = save(fr, 0x18, 30), s29 = save(fr, 0x14, 29),
             s28 = save(fr, 0x10, 28);
    g_set_gpr(1, fr);
    g_set_gpr(31, G_803E7C0C);
    g_set_gpr(28, 0);
    g_charge(11);
    uint32_t i = 0;
    for (;;) {
        g_charge(4);
        uint32_t n = g_read8(G_803E7C0C + 0xD4);
        uint32_t i8 = i & 0xFF;
        g_set_gpr(3, i8);
        if (!(i8 < n))
            break;
        g_charge(7);
        uint32_t o2 = (i << 1) & 0x1FE;
        int32_t e8 = (int16_t)g_read16(G_803E7C0C + 0xE8);
        uint32_t p29 = G_803E7C0C + o2;
        int32_t h = (int16_t)g_read16(p29 + 0xEA);
        uint32_t p30 = p29 + 0xEA;
        g_set_gpr(29, p29);
        g_set_gpr(30, p30);
        g_set_gpr(3, (uint32_t)e8);
        g_set_gpr(4, (uint32_t)h);
        g_set_gpr(5, fr + 8);
        g_call(COPY_SLOT_WORD68_8013DE20);
        g_charge(3);
        uint32_t w = g_read32(fr + 8);
        g_set_gpr(5, w);
        if (w != 0) {
            g_charge(3);
            e8 = (int16_t)g_read16(G_803E7C0C + 0xE8);
            h = (int16_t)g_read16(p30);
            g_set_gpr(3, (uint32_t)e8);
            g_set_gpr(4, (uint32_t)h);
            g_call(CALLEE_8013DF38);
        }
        g_charge(4);
        e8 = (int16_t)g_read16(G_803E7C0C + 0xE8);
        h = (int16_t)g_read16(p29 + 0x338);
        p29 += 0x338;
        g_set_gpr(3, (uint32_t)e8);
        g_set_gpr(5, fr + 8);
        g_set_gpr(4, (uint32_t)h);
        g_set_gpr(29, p29);
        g_call(COPY_SLOT_WORD68_8013DE20);
        g_charge(3);
        w = g_read32(fr + 8);
        g_set_gpr(5, w);
        if (w != 0) {
            g_charge(3);
            e8 = (int16_t)g_read16(G_803E7C0C + 0xE8);
            h = (int16_t)g_read16(p29);
            g_set_gpr(3, (uint32_t)e8);
            g_set_gpr(4, (uint32_t)h);
            g_call(CALLEE_8013DF38);
        }
        g_charge(1);
        i++;
        g_set_gpr(28, i);
    }
    g_charge(9);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(28, s28);
    g_set_gpr(1, sp);
}

// 8003F3D0 (): walks the records from the word at +8 of the record the word at
// 805D859C points to, the next one being Field14OrNull_8009681C (record), fetched
// before the record is handled. A record whose word 0 is 2 and whose word at +4 points
// to an object whose word at +4 points to a word equal (signed compare, so equality) to
// FindLastIndexByName_800409C4 (805D70E0) goes to 8004E02C. r3 is left as the last
// Field14OrNull_8009681C call leaves it (INT). Caller: 8003C93C (in 8003C624). Time: 10,
// 2; per record 2, 3, (3, 4, + 2 when equal, when word 0 is 2), 3, 1; the last test 2; 8
// at the end. Frame: 0x20 bytes; r31 at +0x1C, r30 at +0x18, r29 at +0x14; during the
// calls r30 = the record, r29 = the next record (the caller's during the first call),
// r31 = the record's word at +4 from the first record of kind 2 on (the caller's
// before).
void ForEachRecord_MatchName_8003F3D0(void) {
    uint32_t sp = enter(0x20), fr = sp - 0x20;
    uint32_t s31 = save(fr, 0x1C, 31), s30 = save(fr, 0x18, 30), s29 = save(fr, 0x14, 29);
    g_set_gpr(1, fr);
    g_charge(10);
    uint32_t node = g_read32(g_read32(WORD_805D859C) + 8);
    g_set_gpr(30, node);
    g_set_gpr(3, node);
    g_call(FIELD14_OR_NULL_8009681C);
    g_charge(2);
    uint32_t next = g_gpr(3);
    g_set_gpr(29, next);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(3);
        if (g_read32(node) == 2) {
            g_charge(3);
            uint32_t obj = g_read32(node + 4);
            g_set_gpr(31, obj);
            g_set_gpr(3, NAME_805D70E0);
            g_call(FIND_BY_NAME_800409C4);
            g_charge(4);
            uint32_t idx = g_gpr(3);
            uint32_t q = g_read32(obj + 4);
            g_set_gpr(4, q);
            uint32_t w = g_read32(q);
            if ((int32_t)w == (int32_t)idx) {
                g_charge(2);
                g_set_gpr(3, node);
                g_call(CALLEE_8004E02C);
            }
        }
        g_charge(3);
        node = next;
        g_set_gpr(30, node);
        g_set_gpr(3, next);
        g_call(FIELD14_OR_NULL_8009681C);
        g_charge(1);
        next = g_gpr(3);
        g_set_gpr(29, next);
    }
    g_charge(8);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(1, sp);
}

// 800408EC (p) -> 800031EC (the word at p + 0xC, the word at p + 0x10, the half at
// p + 0x14 (unsigned) * 0x14): copies that many 0x14-byte entries (read in that order:
// +0x14, +0xC, +0x10). r3 is left as the copy leaves it (INT). Callers: 80046D64 (in
// 80046ABC), 80051264 (in 800511A0), 8011E214 (in 8011E170). Time: 11 (the mulli counts
// 3), 5. Frame: 0x10 bytes, the back chain and the return address only.
void CopyEntries14_800408EC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter(0x10);
    g_set_gpr(1, sp - 0x10);
    g_charge(11);
    uint32_t n = g_read16(p + 0x14);
    uint32_t dst = g_read32(p + 0xC);
    uint32_t src = g_read32(p + 0x10);
    g_set_gpr(3, dst);
    g_set_gpr(4, src);
    g_set_gpr(5, n * 0x14);
    g_call(COPY_800031EC);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 800409C4 (name) -> the index of the last record of the list at 803E7BD8 (linked by
// word 0) whose word at +0xC (a string) StrICmp_800270F0 finds equal to name, counting
// from 0; -1 when none (INT). Callers: 8003F414 (in 8003F3D0), 8003F4D4 (in 8003F464).
// Time: 13; per record 2, 3, 2, + 1 when equal, 2; the last test 2; 10 at the end.
// Frame: 0x20 bytes; r31 at +0x1C, r30 at +0x18, r29 at +0x14, r28 at +0x10; during the
// calls r31 = the index found so far (-1), r30 = the record, r29 = its index, r28 = name.
void FindLastIndexByName_800409C4(void) {
    uint32_t name = G_ARG(0);
    uint32_t sp = enter(0x20), fr = sp - 0x20;
    uint32_t s31 = save(fr, 0x1C, 31), s30 = save(fr, 0x18, 30), s29 = save(fr, 0x14, 29),
             s28 = save(fr, 0x10, 28);
    g_set_gpr(1, fr);
    uint32_t found = 0xFFFFFFFFu, i = 0;
    g_set_gpr(31, found);
    g_set_gpr(29, 0);
    g_set_gpr(28, name);
    uint32_t node = g_read32(LIST_803E7BD8);
    g_set_gpr(30, node);
    g_charge(13);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(3);
        g_set_gpr(4, g_read32(node + 0xC));
        g_set_gpr(3, name);
        g_call(STRICMP_800270F0);
        g_charge(2);
        if (g_gpr(3) == 0) {
            g_charge(1);
            found = i;
            g_set_gpr(31, found);
        }
        g_charge(2);
        node = g_read32(node);
        g_set_gpr(30, node);
        i++;
        g_set_gpr(29, i);
    }
    g_charge(10);
    G_RETURN(found);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(28, s28);
    g_set_gpr(1, sp);
}

// 80041288 (p, -, a, b, c): unless the word at p + 0xC has bit 0x80, 80079EB0 (q, a, b,
// c) for q = p + 0xCC and p + 0x78, and then, when that word (read again) has bit 4, for
// p + 0x280 and p + 0x2D4. r4 is set to a for each call, as the original leaves it. r3
// is left at p when bit 0x80 is set, else as the last call leaves it (INT). Callers:
// 800413A0 (in 8004133C), 801258A4 (in 80125614). Time: 14; 5 before each call; 3 after
// the second; 9 at the end. Frame: 0x20 bytes; r31 at +0x1C, r30 at +0x18, r29 at
// +0x14, r28 at +0x10; during the calls r31 = c, r30 = b, r29 = a, r28 = p.
void Call80079EB0OnParts_80041288(void) {
    uint32_t p = G_ARG(0), a = G_ARG(2), b = G_ARG(3), c = G_ARG(4);
    uint32_t sp = enter(0x20), fr = sp - 0x20;
    uint32_t s31 = save(fr, 0x1C, 31), s30 = save(fr, 0x18, 30), s29 = save(fr, 0x14, 29),
             s28 = save(fr, 0x10, 28);
    g_set_gpr(1, fr);
    g_set_gpr(31, c);
    g_set_gpr(30, b);
    g_set_gpr(29, a);
    g_set_gpr(28, p);
    g_charge(14);
    if ((g_read32(p + 0xC) & 0x80) == 0) {
        static const uint32_t first[2] = {0xCC, 0x78}, second[2] = {0x280, 0x2D4};
        for (int k = 0; k < 2; k++) {
            g_charge(5);
            g_set_gpr(4, a);
            g_set_gpr(5, b);
            g_set_gpr(6, c);
            g_set_gpr(3, p + first[k]);
            g_call(CALLEE_80079EB0);
        }
        g_charge(3);
        if ((g_read32(p + 0xC) & 4) != 0) {
            for (int k = 0; k < 2; k++) {
                g_charge(5);
                g_set_gpr(4, a);
                g_set_gpr(5, b);
                g_set_gpr(6, c);
                g_set_gpr(3, p + second[k]);
                g_call(CALLEE_80079EB0);
            }
        }
    }
    g_charge(9);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(28, s28);
    g_set_gpr(1, sp);
}

// 80041B4C (p, r4): q = the word at p + 0x24; 80075F08 (q, r4 as it came, q);
// 80078AC8 (q); the word at p + 0x28 = the word at 805D8B10; 80096A54 (p). r3 is left as
// the last call leaves it (INT). Caller: 80041C00 (in 80041BDC). Time: 10, 2, 4, 7.
// Frame: 0x10 bytes; r31 at +0xC, r30 at +8; during the calls r31 = q, r30 = p.
void UpdateObjectMatrix_80041B4C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter(0x10), fr = sp - 0x10;
    uint32_t s31 = save(fr, 0xC, 31), s30 = save(fr, 8, 30);
    g_set_gpr(1, fr);
    g_set_gpr(30, p);
    uint32_t q = g_read32(p + 0x24);
    g_set_gpr(31, q);
    g_charge(10);
    g_set_gpr(3, q);
    g_set_gpr(5, q);
    g_call(CALLEE_80075F08);
    g_charge(2);
    g_set_gpr(3, q);
    g_call(CALLEE_80078AC8);
    g_charge(4);
    uint32_t w = g_read32(WORD_805D8B10);
    g_set_gpr(3, p);
    g_write32(p + 0x28, w);
    g_call(CALLEE_80096A54);
    g_charge(7);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
}

// 80041BDC (p): 80041A18 (p) when the word at +8 of the word at p + 4 is not 0, else
// UpdateObjectMatrix_80041B4C (p); r5 = the word at p + 4 for either, as the original
// leaves it. r3 as the callee leaves it (INT). Caller: 8012FF18 (in 8012FC8C). Time: 7;
// 1 + 1 or 1; 5. Frame: 0x10 bytes, the back chain and the return address only.
void UpdateObject_80041BDC(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter(0x10);
    g_set_gpr(1, sp - 0x10);
    g_charge(7);
    uint32_t q = g_read32(p + 4);
    g_set_gpr(5, q);
    if (g_read32(q + 8) != 0) {
        g_charge(1);
        g_call(CALLEE_80041A18);
        g_charge(1);
    } else {
        g_charge(1);
        g_call(UPDATE_80041B4C);
    }
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80043884 (): for each of the 30 records of 0x14 bytes at 803F27E4: fills it with 0
// (80003100 (record, 0, 0x14)), then its word 0 = 1, the word at 803F2A3C + 4i = 1 and
// the word at 803F2AB4 + 4i = 0, in that order. r3 is left as the last fill leaves it
// (INT). Callers: 8003B734 (in 8003B6C4), 8003BBCC (in 8003BA34). Time: 23 (the stmw
// counts 11); per record 4 and 9; 16 at the end (lmw 11, mtlr 2). Frame: 0x20 bytes;
// r26 to r31 at +8 to +0x1C (stmw); during the calls r26 = i, r27 = 803F2AB4 + 4i, r28 =
// 803F2A3C + 4i, r29 = 803F27E4 + 0x14i, r30 = 1, r31 = 0.
void ResetTable803F27E4_80043884(void) {
    uint32_t sp = enter(0x20), fr = sp - 0x20;
    uint32_t s[6];
    for (int n = 26; n <= 31; n++)
        s[n - 26] = save(fr, 8 + 4 * (uint32_t)(n - 26), n);
    g_set_gpr(1, fr);
    g_set_gpr(26, 0);
    g_set_gpr(29, TABLE_803F27E4);
    g_set_gpr(28, TABLE_803F2A3C);
    g_set_gpr(27, TABLE_803F2AB4);
    g_set_gpr(30, 1);
    g_set_gpr(31, 0);
    g_charge(23);
    for (uint32_t i = 0; i < 30; i++) {
        uint32_t rec = TABLE_803F27E4 + 0x14 * i;
        g_charge(4);
        g_set_gpr(3, rec);
        g_set_gpr(4, 0);
        g_set_gpr(5, 0x14);
        g_call(FILL_80003100);
        g_charge(9);
        g_write32(rec, 1);
        g_write32(TABLE_803F2A3C + 4 * i, 1);
        g_write32(TABLE_803F2AB4 + 4 * i, 0);
        g_set_gpr(26, i + 1);
        g_set_gpr(29, rec + 0x14);
        g_set_gpr(28, TABLE_803F2A3C + 4 * (i + 1));
        g_set_gpr(27, TABLE_803F2AB4 + 4 * (i + 1));
    }
    g_charge(16);
    for (int n = 26; n <= 31; n++)
        g_set_gpr(n, s[n - 26]);
    g_set_gpr(1, sp);
}

// The word at +0xC of the node reached by following word 0 of the word list
// Field4_14_WordByKind_80049DF4 (b, a) returns, k times, k counted as a signed 16-bit
// number up to n (signed). Time: 3 + 3, 2 per step, 2 (as the generated loop charges).
static uint32_t nth_word0C(uint32_t a, uint32_t b, uint32_t n, unsigned before) {
    g_charge(3);
    g_set_gpr(3, b);
    g_set_gpr(4, a);
    g_call(FIELD4_14_WORD_BY_KIND_80049DF4);
    g_charge(before);
    uint32_t node = g_read32(g_gpr(3));
    g_charge(3);
    for (uint32_t k = 0; (int32_t)(int16_t)k < (int32_t)n; k++) {
        g_charge(2);
        node = g_read32(node);
    }
    g_charge(2);
    return g_read32(node + 0xC);
}

// 800445F4 (a, b, c) -> a word: s = StateOfWord14_800464E0 (b, a, c & 0xFF), as a byte.
// s = 1: the word at +0xC of the (c & 0xFF)-th node (from 0) of the list from
// Field4_14_WordByKind_80049DF4 (b, a). s = 0: r = Word20ByKindOfField4_14_800448FC (b,
// a); when r is not 0, its list (word 0 of r, count at r + 8) is searched for the first
// node whose GetHalf0C_80044FA4 is not below c & 0xFF (signed compares); when there is
// one and the half equals c & 0xFF, the result is as for s = 1 (80049DF4 called again),
// else 0. Any other s: 0. A lookup of an entry by number, with a check that the entry
// exists in the second case (a guess). INT. Callers: 80045060 (in 80045004), 800457EC
// (in 800456F8), 80046208 (in 800461A8), 80112E20 (in 80112DAC). Time: 21 (the stmw
// counts 11), 3; s = 1: 3, 4, 3 + 2 per step + 2; s = 0: 2, 3, 2, then (r not 0) 5,
// per node 2 + 2 + 3 (+ 2 when below), 2, (one left) 2 + 3, (equal) 3, 3, 3 + 2 per
// step + 2; every 0 result 1; 16 at the end (lmw 11, mtlr 2). Frame: 0x20 bytes; r26 to
// r31 at +8 to +0x1C (stmw); during the calls r26 = a, r27 = b, r28 = c, then (s = 0,
// from the search on) r28 = the count, r29 = the node's number, r30 = the node, r31 =
// c & 0xFF (r29 to r31 the caller's before).
void NthEntryWord0C_800445F4(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1), c = G_ARG(2);
    uint32_t sp = enter(0x20), fr = sp - 0x20;
    uint32_t s[6];
    for (int n = 26; n <= 31; n++)
        s[n - 26] = save(fr, 8 + 4 * (uint32_t)(n - 26), n);
    g_set_gpr(1, fr);
    g_set_gpr(28, c);
    g_set_gpr(26, a);
    g_set_gpr(27, b);
    g_charge(21);
    g_set_gpr(3, b);
    g_set_gpr(5, c & 0xFF);
    g_set_gpr(4, a);
    g_call(STATE_OF_WORD14_800464E0);
    g_charge(3);
    uint32_t st = g_gpr(3) & 0xFF;
    uint32_t c8 = c & 0xFF;
    uint32_t result;
    if (st == 1) {
        result = nth_word0C(a, b, c8, 4);
        goto done;
    }
    g_charge(2);
    if (st == 0) {
        g_charge(3);
        g_set_gpr(3, b);
        g_set_gpr(4, a);
        g_call(WORD20_BY_KIND_800448FC);
        g_charge(2);
        uint32_t r = g_gpr(3);
        if (r != 0) {
            g_charge(5);
            uint32_t node = g_read32(r);
            uint32_t count = g_read32(r + 8);
            g_set_gpr(30, node);
            g_set_gpr(31, c8);
            g_set_gpr(28, count);
            g_set_gpr(29, 0);
            int32_t j = 0;
            for (;;) {
                g_charge(2);
                if (j >= (int32_t)count)
                    break;
                g_charge(2);
                g_set_gpr(3, node);
                g_call(GET_HALF0C_80044FA4);
                g_charge(3);
                uint32_t h = g_gpr(3) & 0xFFFF;
                if (!((int32_t)c8 > (int32_t)h))
                    break;
                g_charge(2);
                node = g_read32(node);
                g_set_gpr(30, node);
                j++;
                g_set_gpr(29, (uint32_t)j);
            }
            g_charge(2);
            if (j < (int32_t)count) {
                g_charge(2);
                g_set_gpr(3, node);
                g_call(GET_HALF0C_80044FA4);
                g_charge(3);
                uint32_t h = g_gpr(3) & 0xFFFF;
                if (c8 == h) {
                    result = nth_word0C(a, b, c8, 3);
                    goto done;
                }
            }
        }
    }
    g_charge(1);
    result = 0;
done:
    g_charge(16);
    G_RETURN(result);
    for (int n = 26; n <= 31; n++)
        g_set_gpr(n, s[n - 26]);
    g_set_gpr(1, sp);
}

// 80044880 (a, -, c) -> 0, or 80028874 (&v, a): when bit 4 of the byte at +0x29 of the
// word at +4 of the word at c + 4 is set: 80075964 fills a temporary m at the frame's
// +0x14, Vec3_ThroughTransformByKind_8007568C (&v, &m, the word at c + 0x24, + 0x34)
// gives a vector v at the frame's +8, and r3 is left as 80028874 (&v, a) leaves it;
// else 0 (INT). A position put through a transform and then tested (a guess).
// Callers: 80045D84 (in 80045D48), 80045E58, 80045F24 (in 80045DA4), 800460A0, 80046150
// (in 80046030). Time: 13; bit clear 2; set 2, 5 and 3; 7 at the end. Frame: 0x70
// bytes; r31 at +0x6C, r30 at +0x68, the temporaries at +8 (12 bytes) and +0x14; during
// the calls r31 = c, r30 = a.
void TransformedPointTest_80044880(void) {
    uint32_t a = G_ARG(0), c = G_ARG(2);
    uint32_t sp = enter(0x70), fr = sp - 0x70;
    uint32_t s31 = save(fr, 0x6C, 31);
    g_set_gpr(31, c);
    uint32_t s30 = save(fr, 0x68, 30);
    g_set_gpr(30, a);
    g_set_gpr(1, fr);
    g_charge(13);
    uint32_t q = g_read32(g_read32(c + 4) + 4);
    uint32_t bit = (g_read8(q + 0x29) >> 2) & 1;
    if (bit != 1) {
        g_charge(2);
        G_RETURN(0);
    } else {
        g_charge(2);
        g_set_gpr(3, fr + 0x14);
        g_call(CALLEE_80075964);
        g_charge(5);
        uint32_t w = g_read32(c + 0x24);
        g_set_gpr(3, fr + 8);
        g_set_gpr(4, fr + 0x14);
        g_set_gpr(5, w + 0x34);
        g_call(VEC3_THROUGH_TRANSFORM_8007568C);
        g_charge(3);
        g_set_gpr(4, a);
        g_set_gpr(3, fr + 8);
        g_call(CALLEE_80028874);
    }
    g_charge(7);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
}

// 80047120 (pp, qq): r = the word at pp; the words at r + 0x94, + 0xA0, + 0x9C, + 0xC4
// and the half at r + 0x82 are kept (read in that order); 800031EC copies
// Return1B8_800470C0 () = 0x1B8 bytes from the word at qq to the word at pp; then the
// kept values are written back at the word at pp (read again before each write) + 0x94,
// + 0xA0, + 0x9C, + 0xC4 and (a half) + 0x82. A record copied over another with five of
// its fields kept. r3 is left at the word at pp (INT). No direct caller (called through
// a pointer). Time: 23 (the stmw counts 11), 4, 26 (lmw 11, mtlr 2). Frame: 0x30 bytes;
// r25 to r31 at +0x14 to +0x2C (stmw); during the calls r25 = pp, r26 = qq, r27 = the
// word from +0xC4, r28 from +0x9C, r29 from +0xA0, r30 from +0x94, r31 = the half.
void CopyRecordKeepFields_80047120(void) {
    uint32_t pp = G_ARG(0), qq = G_ARG(1);
    uint32_t sp = enter(0x30), fr = sp - 0x30;
    uint32_t s[7];
    for (int n = 25; n <= 31; n++)
        s[n - 25] = save(fr, 0x14 + 4 * (uint32_t)(n - 25), n);
    g_set_gpr(1, fr);
    g_set_gpr(25, pp);
    g_set_gpr(26, qq);
    uint32_t r = g_read32(pp);
    uint32_t w94 = g_read32(r + 0x94), wA0 = g_read32(r + 0xA0), w9C = g_read32(r + 0x9C),
             wC4 = g_read32(r + 0xC4);
    uint32_t h82 = g_read16(r + 0x82);
    g_set_gpr(30, w94);
    g_set_gpr(29, wA0);
    g_set_gpr(28, w9C);
    g_set_gpr(27, wC4);
    g_set_gpr(31, h82);
    g_set_gpr(3, r);
    g_charge(23);
    g_call(RETURN_1B8_800470C0);
    g_charge(4);
    g_set_gpr(5, g_gpr(3));
    uint32_t dst = g_read32(pp);
    uint32_t src = g_read32(qq);
    g_set_gpr(3, dst);
    g_set_gpr(4, src);
    g_call(COPY_800031EC);
    g_charge(26);
    g_write32(g_read32(pp) + 0x94, w94);
    g_write32(g_read32(pp) + 0xA0, wA0);
    g_write32(g_read32(pp) + 0x9C, w9C);
    g_write32(g_read32(pp) + 0xC4, wC4);
    uint32_t last = g_read32(pp);
    g_write16(last + 0x82, (uint16_t)h82);
    G_RETURN(last);
    for (int n = 25; n <= 31; n++)
        g_set_gpr(n, s[n - 25]);
    g_set_gpr(1, sp);
}

// 8004825C (a, b) -> 80134748 (x, y): r3 = x = the word at (the word at
// b + 0xC), r4 = y = the word at (the word at a + 0xC), r5 = the word at b + 0xC as the
// original leaves it; read in the order b + 0xC, a + 0xC, then the two words. r3 as
// the callee leaves it (INT). No direct caller (called through a pointer). Time: 8, 5.
// Frame: 0x10 bytes, the back chain and the return address only.
void Call80134748OnWords0C_8004825C(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter(0x10);
    g_set_gpr(1, sp - 0x10);
    g_charge(8);
    uint32_t pb = g_read32(b + 0xC);
    uint32_t pa = g_read32(a + 0xC);
    uint32_t x = g_read32(pb);
    uint32_t y = g_read32(pa);
    g_set_gpr(5, pb);
    g_set_gpr(3, x);
    g_set_gpr(4, y);
    g_call(CALLEE_80134748);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80048860 (p): nothing when the byte at 805D8580 is not 0. Else the singles at p + 0x10
// to + 0x5C and + 0x64 to + 0x70 are set to the single at 805DA1D8 (0.0; a 32-bit copy,
// as lfs then stfs), the word at + 0x60 to 0, the bytes at + 0x74, + 0x75, + 0x76 to 0
// and the byte at + 0x17C to 1, in that order; then ResetBlocksAndAxes_80048928 (p, with
// r4 = 0 as the original leaves it), ClearRecords180_80049568 (p) and
// CopyBlock7C_80048C04 (p). r3 is left at p, or as the last call leaves it (INT).
// Float registers: f0 = the single at 805DA1D8 (both halves, as lfs leaves it) when it
// is loaded, before the calls; after them f0 and the others are as the callees leave
// them. Callers: 80048AA8, 80048B08 (in 800489F0), 800F4810 (in 800F46EC), 800F7718
// (in 800F76DC), 800FB6B8 (in 800FB61C). Time: 8; flag set 6; else 33, 2, 2, 6.
// Frame: 0x10 bytes; r31 at +0xC; during the calls r31 = p.
void ResetState_80048860(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter(0x10), fr = sp - 0x10;
    uint32_t s31 = save(fr, 0xC, 31);
    g_set_gpr(31, p);
    g_set_gpr(1, fr);
    g_charge(8);
    if (g_read8(FLAG_805D8580) == 0) {
        g_charge(33);
        uint32_t zero = g_read32(ZERO_805DA1D8);
        g_set_fpr_single(0, load_single(ZERO_805DA1D8));
        for (uint32_t off = 0x10; off <= 0x5C; off += 4)
            g_write32(p + off, zero);
        g_write32(p + 0x60, 0);
        for (uint32_t off = 0x64; off <= 0x70; off += 4)
            g_write32(p + off, zero);
        g_write8(p + 0x74, 0);
        g_write8(p + 0x75, 0);
        g_write8(p + 0x76, 0);
        g_write8(p + 0x17C, 1);
        g_set_gpr(4, 0);
        g_set_gpr(3, p);
        g_call(RESET_BLOCKS_AND_AXES_80048928);
        g_charge(2);
        g_set_gpr(3, p);
        g_call(CLEAR_RECORDS_180_80049568);
        g_charge(2);
        g_set_gpr(3, p);
        g_call(COPY_BLOCK_7C_80048C04);
    }
    g_charge(6);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
}

// 80048C04 (p): when the byte at 805D8580 is not 0, v = GetField68_80048BEC (the word
// at p + 4) (else v = 0); 800031EC copies 0x7C bytes from the word at p to the word at
// p + 4 (read in the order p + 4, p); the byte at p + 0x74 gets bit 2; and when the byte
// at 805D8580 (read again) is not 0, SetWord68_80049560 (the word at p + 4, v): the copy
// keeps the destination's word at +0x68. r3 is left as the last call leaves it (INT).
// Caller: 80048910 (in 80048860). Time: 10; flag 2 + 1; 4; 6; flag 3; 7.
// Frame: 0x10 bytes; r31 at +0xC, r30 at +8; during the calls r31 = v (0 during the
// first), r30 = p.
void CopyBlock7C_80048C04(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter(0x10), fr = sp - 0x10;
    uint32_t s31 = save(fr, 0xC, 31);
    g_set_gpr(31, 0);
    uint32_t s30 = save(fr, 8, 30);
    g_set_gpr(30, p);
    g_set_gpr(1, fr);
    g_charge(10);
    uint32_t keep = 0;
    if (g_read8(FLAG_805D8580) != 0) {
        g_charge(2);
        g_set_gpr(3, g_read32(p + 4));
        g_call(GET_FIELD68_80048BEC);
        g_charge(1);
        keep = g_gpr(3);
        g_set_gpr(31, keep);
    }
    g_charge(4);
    uint32_t dst = g_read32(p + 4);
    uint32_t src = g_read32(p);
    g_set_gpr(3, dst);
    g_set_gpr(4, src);
    g_set_gpr(5, 0x7C);
    g_call(COPY_800031EC);
    g_charge(6);
    g_write8(p + 0x74, (uint8_t)(g_read8(p + 0x74) | 2));
    if (g_read8(FLAG_805D8580) != 0) {
        g_charge(3);
        g_set_gpr(3, g_read32(p + 4));
        g_set_gpr(4, keep);
        g_call(SET_WORD68_80049560);
    }
    g_charge(7);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
}

// 80048CC8 (p): unless the byte at p + 0x75 has bit 2, 800031EC copies 0x7C bytes from
// the word at p + 4 to the word at p + 8 (read in the order p + 8, p + 4) and the byte at
// p + 0x75 (read again) gets bit 2: a copy made once. r3 is left at p or as the copy
// leaves it (INT). Caller: 80102FB8 (in 80102F8C). Time: 8; bit set 6; else 4, 3, 6.
// Frame: 0x10 bytes; r31 at +0xC; during the call r31 = p.
void CopyBlock7COnce_80048CC8(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter(0x10), fr = sp - 0x10;
    uint32_t s31 = save(fr, 0xC, 31);
    g_set_gpr(31, p);
    g_set_gpr(1, fr);
    g_charge(8);
    if ((g_read8(p + 0x75) & 2) == 0) {
        g_charge(4);
        uint32_t dst = g_read32(p + 8);
        uint32_t src = g_read32(p + 4);
        g_set_gpr(3, dst);
        g_set_gpr(4, src);
        g_set_gpr(5, 0x7C);
        g_call(COPY_800031EC);
        g_charge(3);
        g_write8(p + 0x75, (uint8_t)(g_read8(p + 0x75) | 2));
    }
    g_charge(6);
    g_set_gpr(31, s31);
    g_set_gpr(1, sp);
}

// 8004B4B4 and 8004B6A8 (id, out) -> 1 when out was written, else 0: e =
// IdList803F2CC0_Find (id) (r4 = out as it came), o = GetField0COrZero (the word at
// e + 4), q = the word at +0x24 of the word at o + 4; when out, e, o and q are all not
// 0, 80079644 splits the matrix at o + 0x24 into three vectors (A at the frame's +0x44,
// B at +0x38, C at +0x2C) and the one at the word at q into three more (at +0x20, +0x14
// and +8); out = v.x * A + v.y * B + v.z * C, per component C * v.z + (A * v.x + B * v.y)
// (a single product, then two fused multiply-adds), where v is the vector at the
// frame's +0x20 for 8004B4B4 and +0x14 for 8004B6A8. A direction of one object turned
// into another's frame (a guess). Float registers, as the original leaves them on that
// path (all both halves): f0 = out.z, f1 = A.z * v.x + B.z * v.y, f2 = out.y, f3 = A.z, f4 = C.z, f5 = A.y * v.x + B.y * v.y, f6 = C.y, f7 = v.x,
// f8 = v.z; on the other paths the float registers are not touched. Time: 8; out 0: 8;
// then 1, 2, (e) 2, 2, (o) 4, (q) 6, 5, 25; 8 at the end. Frame: 0x60 bytes; r31 at
// +0x5C, r30 at +0x58, the six vectors at +8 to +0x50; during the calls r31 = 0 (the
// word at q during the two 80079644 calls), r30 = out.
static void vector_times_axes(uint32_t voff) {
    uint32_t out = G_ARG(1);
    uint32_t sp = enter(0x60), fr = sp - 0x60;
    uint32_t s31 = save(fr, 0x5C, 31);
    g_set_gpr(31, 0);
    uint32_t s30 = save(fr, 0x58, 30);
    g_set_gpr(30, out);
    g_set_gpr(1, fr);
    g_charge(8);
    uint32_t result = 0;
    if (out != 0) {
        g_charge(1);
        g_call(ID_LIST_FIND_8004B0A0);
        g_charge(2);
        uint32_t e = g_gpr(3);
        if (e != 0) {
            g_charge(2);
            g_set_gpr(3, g_read32(e + 4));
            g_call(GET_FIELD0C_OR_ZERO_8004ED44);
            g_charge(2);
            uint32_t o = g_gpr(3);
            if (o != 0) {
                g_charge(4);
                uint32_t q = g_read32(g_read32(o + 4) + 0x24);
                g_set_gpr(4, q);
                if (q != 0) {
                    g_charge(6);
                    uint32_t m2 = g_read32(q);
                    g_set_gpr(31, m2);
                    uint32_t m1 = g_read32(o + 0x24);
                    g_set_gpr(4, fr + 0x44);
                    g_set_gpr(3, m1);
                    g_set_gpr(5, fr + 0x38);
                    g_set_gpr(6, fr + 0x2C);
                    g_call(CALLEE_80079644);
                    g_charge(5);
                    g_set_gpr(3, m2);
                    g_set_gpr(4, fr + 0x20);
                    g_set_gpr(5, fr + 0x14);
                    g_set_gpr(6, fr + 8);
                    g_call(CALLEE_80079644);
                    g_charge(25);
                    float vy = read_float(fr + voff + 4);
                    float b0 = read_float(fr + 0x38);
                    float b1 = read_float(fr + 0x3C);
                    float f0 = g_single((double)b0 * vy);
                    float vx = read_float(fr + voff);
                    float a0 = read_float(fr + 0x44);
                    float f4 = g_single((double)b1 * vy);
                    float b2 = read_float(fr + 0x40);
                    float a1 = read_float(fr + 0x48);
                    f0 = g_fmadds(a0, vx, f0);
                    float vz = read_float(fr + voff + 8);
                    float c0 = read_float(fr + 0x2C);
                    float f2 = g_single((double)b2 * vy);
                    float a2 = read_float(fr + 0x4C);
                    float f5 = g_fmadds(a1, vx, f4);
                    float c1 = read_float(fr + 0x30);
                    f0 = g_fmadds(c0, vz, f0);
                    float c2 = read_float(fr + 0x34);
                    float f1 = g_fmadds(a2, vx, f2);
                    f2 = g_fmadds(c1, vz, f5);
                    write_float(out, f0);
                    f0 = g_fmadds(c2, vz, f1);
                    write_float(out + 4, f2);
                    write_float(out + 8, f0);
                    g_set_fpr_single(0, (double)f0);
                    g_set_fpr_single(1, (double)f1);
                    g_set_fpr_single(2, (double)f2);
                    g_set_fpr_single(3, load_single(fr + 0x4C));
                    g_set_fpr_single(4, load_single(fr + 0x34));
                    g_set_fpr_single(5, (double)f5);
                    g_set_fpr_single(6, load_single(fr + 0x30));
                    g_set_fpr_single(7, load_single(fr + voff));
                    g_set_fpr_single(8, load_single(fr + voff + 8));
                    result = 1;
                }
            }
        }
    }
    g_charge(8);
    G_RETURN(result);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
}

// See vector_times_axes. Callers: 8004B5C4 (in 8004B5AC), 8004B618 (in 8004B600),
// 8004B66C (in 8004B654).
void VectorTimesAxes20_8004B4B4(void) { vector_times_axes(0x20); }

// See vector_times_axes. Callers: 8004B7B8 (in 8004B7A0), 8004B80C (in 8004B7F4),
// 8004B860 (in 8004B848).
void VectorTimesAxes14_8004B6A8(void) { vector_times_axes(0x14); }

// 8004CC1C (p): 0 unless the word at p is 2; then o = the word at +0x1C of the word at
// p + 4, and when o is not 0 and 8004C538 (o) is not 0 as a byte, r3 is left as
// 8004C528 (o) leaves it; else 0 (INT). Callers: 80093A6C (in 80093A14), 800944E0 (in
// 80093EE4), 80094C6C (in 80094AB0). Time: 8; not 2: 1; else 1 + 1, 4, (o) 2 and 2,
// (+ 1 when the byte is not 0), 2, then 2 + 1 with the second call or 2; 7 at the end.
// Frame: 0x10 bytes; r31 at +0xC, r30 at +8; during the calls r30 = o, r31 = 0 (1
// during the second call).
// NOT LISTED in natives.def: every compared call of the recorded runs returns 0 and its two calls never run, so no test has seen it do anything (docs/NATIVE.md, "Known limits").
void CheckedCall8004C528_8004CC1C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter(0x10), fr = sp - 0x10;
    uint32_t s31 = save(fr, 0xC, 31), s30 = save(fr, 8, 30);
    g_set_gpr(1, fr);
    g_charge(8);
    bool called = false;
    if (g_read32(p) != 2) {
        g_charge(1);
    } else {
        g_charge(2);
        uint32_t q = g_read32(p + 4);
        g_charge(4);
        uint32_t o = g_read32(q + 0x1C);
        g_set_gpr(30, o);
        g_set_gpr(31, 0);
        bool ok = false;
        if (o != 0) {
            g_charge(2);
            g_set_gpr(3, o);
            g_call(CALLEE_8004C538);
            g_charge(2);
            if ((g_gpr(3) & 0xFF) != 0) {
                g_charge(1);
                ok = true;
                g_set_gpr(31, 1);
            }
        }
        g_charge(2);
        if (ok) {
            g_charge(2);
            g_set_gpr(3, o);
            g_call(CALLEE_8004C528);
            g_charge(1);
            called = true;
        } else {
            g_charge(2);
        }
    }
    g_charge(7);
    if (!called)
        G_RETURN(0);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(1, sp);
}

// 8004DEE4 (a, b): n = the word at +0x20 of the word at b + 4; ListNode_Unlink_80091F10
// (the word at n + 4) (r4 = b as it came); then List_MoveToFront_800920BC (a, the word
// at n + 4) when the byte at +0x28 of the word at +4 of the word at b + 4 is not 0,
// else ListNode_MoveToTail_80091F94 (a, the word at n + 4); then 8004DF7C (a, b) when
// the word at +0x1C of the word at b + 4 is not 0. A node moved within list a (a guess
// from the callees' names). r3 is left at the word at b + 4 or as the last call leaves
// it (INT). Callers: 80031B00 (in 80031A88), 800369B0 (in 800366F0), 8003727C (in
// 80037078), 8004DCDC (in 8004DB90), 8004DEC0 (in 8004DE30), 8004E4C8 (in 8004E16C),
// 8012E3CC (in 8012E300). Time: 12, 5, 3 + 1 (front) or 3, 4, + 3 with the last call, 8.
// Frame: 0x20 bytes; r31 at +0x1C, r30 at +0x18, r29 at +0x14; during the calls r31 =
// n, r30 = b, r29 = a.
void MoveNodeInList_8004DEE4(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    uint32_t sp = enter(0x20), fr = sp - 0x20;
    uint32_t s31 = save(fr, 0x1C, 31), s30 = save(fr, 0x18, 30);
    g_set_gpr(30, b);
    uint32_t s29 = save(fr, 0x14, 29);
    g_set_gpr(29, a);
    g_set_gpr(1, fr);
    uint32_t n = g_read32(g_read32(b + 4) + 0x20);
    g_set_gpr(31, n);
    g_set_gpr(3, g_read32(n + 4));
    g_charge(12);
    g_call(LIST_UNLINK_80091F10);
    g_charge(5);
    uint32_t flag = g_read8(g_read32(g_read32(b + 4) + 4) + 0x28);
    if (flag != 0) {
        g_charge(3);
        g_set_gpr(4, g_read32(n + 4));
        g_set_gpr(3, a);
        g_call(LIST_MOVE_TO_FRONT_800920BC);
        g_charge(1);
    } else {
        g_charge(3);
        g_set_gpr(4, g_read32(n + 4));
        g_set_gpr(3, a);
        g_call(LIST_MOVE_TO_TAIL_80091F94);
    }
    g_charge(4);
    uint32_t r = g_read32(b + 4);
    g_set_gpr(3, r);
    if (g_read32(r + 0x1C) != 0) {
        g_charge(3);
        g_set_gpr(3, a);
        g_set_gpr(4, b);
        g_call(CALLEE_8004DF7C);
    }
    g_charge(8);
    g_set_gpr(31, s31);
    g_set_gpr(30, s30);
    g_set_gpr(29, s29);
    g_set_gpr(1, sp);
}
