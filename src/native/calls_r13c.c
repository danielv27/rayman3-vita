// Round 13 batch c: short functions of 8004D424-8006176C that call other game
// functions, most of them not native yet, some of which can make the thread sleep or
// give way to another (tools/g_call_check.py: `switch`), or call through a pointer
// (`pointer`). Among them: a family of setters that clamp a value to 0..127, store it in
// a block at 803F2EA8 and pass it on to 8018E6D8 with a word from .sbss (by the range a
// guess: volume settings); lookups in a table of 14-byte records at the word 805D875C;
// two start-up functions that keep what a callee returns in .sbss; and steps through a
// menu's entries (the words of 805D87AC-805D8904; that it is the pause menu is a guess
// from the recorded runs that call them). What the records and words mean is not known
// unless a comment says so. Seventeen more functions of the batch were written and taken
// out again: in thirteen every call in the recorded runs reaches hardware registers or
// makes the thread sleep, so the test cannot compare them; four never do anything in
// any run (the batch report lists them).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them (tools/blocks.py); the block that
// ends in a call is charged before the call, the callee passes its own time; `mtlr`
// counts 2, `mulli` 3, `lmw`/`stmw` 11. Callers named are every direct `bl` site in the
// binary (tools/blocks.py --callers).
//
// Stack frames: every function builds its original's frame on every path (the prologue
// runs on every path, also on one that makes no call): the back chain at sp - size, the
// return address g_lr() at sp + 4, each register the original saves written to its
// slot, r1 at the frame during the calls, each callee-saved register holding during a
// call what the original has in it there, temporaries in the frame written where and
// when the original writes them; at the end the saved registers are loaded back from
// their slots, as the original does, and r1 is put back. Each callee gets the argument
// registers the original sets before the call; registers it does not set are left as
// the previous callee left them. Every function here is declared INT and leaves r3 as
// the original does on every path (mostly what the last callee left).
#include <stdbool.h>
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_80011098 = 0x80011098,
    CALL_800105E4 = 0x800105E4,          // (0x80, 0xE) -> a word kept at 805D86FC
    PUSH_STATE_AND_SET_80032D0C = 0x80032D0C,  // PushStateAndSet_80032D0C (native)
    RETURN18_8004DA6C = 0x8004DA6C,      // Return18_8004DA6C () -> 0x18 (native)
    RECORD_8005AF98 = 0x8005AF98,        // (half, half) -> a record with halves at +0x1C, +0x34
    CALL_8005C8D0 = 0x8005C8D0,
    SLOT_RELEASE_8005E96C = 0x8005E96C,  // Slot_Release_8005E96C (native)
    SET_FROM_WORD_OR_ZERO_8005F1B0 = 0x8005F1B0,  // SetFromWordOrZero_8005F1B0 (native)
    CALL_8005F300 = 0x8005F300,          // in this batch
    CALL_80061240 = 0x80061240,
    CALL_80061768 = 0x80061768,
    CALL_8006A628 = 0x8006A628,
    ALLOC_8006D044 = 0x8006D044,         // (size, 0) -> a block, by the calls here
    CALL_8006D160 = 0x8006D160,          // (&word, 1), by the calls here
    CALL_8006D7D8 = 0x8006D7D8,
    CALL_8006D820 = 0x8006D820,
    CALL_8006DC98 = 0x8006DC98,
    CALL_8006DCC0 = 0x8006DCC0,
    CALL_8008CE64 = 0x8008CE64,
    CALL_8008F30C = 0x8008F30C,
    CALL_8008F444 = 0x8008F444,
    CALL_80091AC0 = 0x80091AC0,
    SET_WORD_805D74D0_8009F4A0 = 0x8009F4A0,  // CallSetWord805D74D0_8009F4A0 (native)
    RELEASE_80137C40 = 0x80137C40,
    NEW_OBJECT_80139B04 = 0x80139B04,    // (&out): writes a word at out, by the calls here
    CALL_80139D20 = 0x80139D20,
    CALL_80139D54 = 0x80139D54,
    CALL_8013A6C8 = 0x8013A6C8,
    CALL_8013B454 = 0x8013B454,
    APPLY_8018E6D8 = 0x8018E6D8,

    SETTINGS_803F2EA8 = 0x803F2EA8,      // a block; words +0xB80-+0xB90 are 0..127
    STACK_803E5BC0 = 0x803E5BC0,         // bytes, a stack whose depth is 805D8784
    OBJECTS_8042D308 = 0x8042D308,       // words, as many as 805D87A8 counts
    HISTORY_8042CEF8 = 0x8042CEF8,       // words, indexed by 805D7158 (0..4)
};

// ---------------------------------------------------------------------------------
// Helpers

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame(uint32_t size) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - size, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - size);
    return sp;
}

// stw rN to its slot / lwz rN from its slot, as the epilogue does.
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

// ---------------------------------------------------------------------------------
// 8004D424-8004EC90 (8004E0D8, 8004EBD8, 8004EC5C left out)

// 8004D424 (p, value, byte): when p and value are both non-zero, the word at p, when
// non-zero, goes to 80137C40 (by the shape a release of what p held), then p's word +0 =
// value, +4 = 0, byte +8 = byte. Frame 0x20, r31 (= byte) at +0x1C, r30 (= value) at
// +0x18, r29 (= p) at +0x14. r3 is p when nothing is done, else the old word or what
// 80137C40 leaves. Callers: 80114114, 801141AC, 80114240, 801142E0. Time: 10; 2; 3, (1,
// the call); 4; 8.
void ReplaceWord0_8004D424(void) {
    uint32_t p = G_ARG(0), value = G_ARG(1), byte = G_ARG(2);
    g_charge(10);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, byte);
    save_reg(30, fr + 0x18);
    g_set_gpr(30, value);
    save_reg(29, fr + 0x14);
    g_set_gpr(29, p);
    if (p != 0) {
        g_charge(2);
        if (value != 0) {
            g_charge(3);
            uint32_t old = g_read32(p);
            G_RETURN(old);
            if (old != 0) {
                g_charge(1);
                g_call(RELEASE_80137C40);
            }
            g_charge(4);
            g_write32(p, value);
            g_write32(p + 4, 0);
            g_write8(p + 8, (uint8_t)byte);
        }
    }
    g_charge(8);
    load_reg(31, fr + 0x1C);
    load_reg(30, fr + 0x18);
    load_reg(29, fr + 0x14);
    g_set_gpr(1, sp);
}

// 8004DB0C () -> block: 8004DA6C () (0x18), 8006D044 (that, 0) (a block, by the look of
// it allocated), then the block's word +4 = 80091AC0 (block); returns the block. Frame
// 0x10, r31 at +0xC (= the block during the last call). Caller: 8004DAF0 (in 8004DA74).
// Time: 5, 2, 2, 8.
void NewRecord_8004DB0C(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_call(RETURN18_8004DA6C);
    g_charge(2);
    g_set_gpr(4, 0);
    g_call(ALLOC_8006D044);
    g_charge(2);
    uint32_t block = g_gpr(3);
    g_set_gpr(31, block);
    g_call(CALL_80091AC0);
    g_charge(8);
    g_write32(block + 4, g_gpr(3));
    G_RETURN(block);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 8004EC10 (p): 8008F30C (p + 0x1D, 0x80), (p + 0x1E, 0x80), (p + 0x1F, 0x80). Frame
// 0x10, r31 (= p) at +0xC. r3 is what the last call leaves. Caller: 8004EA50 (in
// 8004E778). Time: 8, 3, 3, 6.
void ThreeBytesCall8008F30C_8004EC10(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(4, 0x80);
    g_set_gpr(3, p + 0x1D);
    g_call_from(CALL_8008F30C, 0x8004EC2C);
    g_charge(3);
    g_set_gpr(3, p + 0x1E);
    g_set_gpr(4, 0x80);
    g_call_from(CALL_8008F30C, 0x8004EC38);
    g_charge(3);
    g_set_gpr(3, p + 0x1F);
    g_set_gpr(4, 0x80);
    g_call_from(CALL_8008F30C, 0x8004EC44);
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 8004EC90 (p): 8008F444 (p + 0x1D, 0x80), (p + 0x1E, 0x80), (p + 0x1F, 0x80). Frame
// 0x10, r31 (= p) at +0xC. r3 is what the last call leaves. Caller: 8004E760 (in
// 8004E6C4). Time: 8, 3, 3, 6.
void ThreeBytesCall8008F444_8004EC90(void) {
    uint32_t p = G_ARG(0);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, p);
    g_set_gpr(4, 0x80);
    g_set_gpr(3, p + 0x1D);
    g_call_from(CALL_8008F444, 0x8004ECAC);
    g_charge(3);
    g_set_gpr(3, p + 0x1E);
    g_set_gpr(4, 0x80);
    g_call_from(CALL_8008F444, 0x8004ECB8);
    g_charge(3);
    g_set_gpr(3, p + 0x1F);
    g_set_gpr(4, 0x80);
    g_call_from(CALL_8008F444, 0x8004ECC4);
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// 800535A4-80054C08

// The clamp of 800535A4 and its neighbours: v (signed) to 0..127, as the original
// computes it (0x7F when v > 0x7F; else 0 when v < 0; else v). *charge gets the time of
// the blocks after the first: 1 when v <= 0x7F; 2; then 2 when v < 0, else 3 and 1 more
// when v <= 0x7F.
static uint32_t clamp_0_127(int32_t v, unsigned *charge) {
    unsigned c = 0;
    int32_t low = 0x7F;
    if (!(v > 0x7F)) {
        c += 1;
        low = v;
    }
    c += 2;
    uint32_t r4;
    if (low < 0) {
        c += 2;
        r4 = 0;
    } else {
        c += 3;
        r4 = 0x7F;
        if (!(v > 0x7F)) {
            c += 1;
            r4 = (uint32_t)v;
        }
    }
    *charge = c;
    return r4;
}

// 800535A4 (v): v clamped to 0..127 is stored at 803F2EA8 + 0xB88 and passed to
// 8018E6D8 (the word at 805D70D0, it, 803F0000), then read back from there and passed
// to 8009F4A0. Frame 0x10, r31 (= 803F2EA8) at +0xC. r3 is what 8009F4A0 leaves.
// Callers: 8003AC40, 80053560, 800537E0, 800539A8, 800EFFE4. Time: 7, the clamp's
// blocks, 5, the call, 2, the call, 6.
void ClampStoreB88AndApply_800535A4(void) {
    int32_t v = (int32_t)G_ARG(0);
    unsigned c;
    uint32_t r4 = clamp_0_127(v, &c);
    g_charge(7 + c + 5);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    uint32_t word = g_read32(0x805D70D0);
    g_set_gpr(31, SETTINGS_803F2EA8);
    g_write32(SETTINGS_803F2EA8 + 0xB88, r4);
    g_set_gpr(3, word);
    g_set_gpr(4, r4);
    g_set_gpr(5, 0x803F0000);
    g_call(APPLY_8018E6D8);
    g_charge(2);
    g_set_gpr(3, g_read32(SETTINGS_803F2EA8 + 0xB88));
    g_call(SET_WORD_805D74D0_8009F4A0);
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 80053614 and the three after it: v clamped to 0..127 is stored at 803F2EA8 + field
// and passed to 8018E6D8 (the word at `word`, it, 803F2EA8). Frame 0x10, nothing saved.
// r3 is what the callee leaves. Time: 6, the clamp's blocks, 5, the call, 5.
static void clamp_store_apply(uint32_t word_at, uint32_t field) {
    int32_t v = (int32_t)G_ARG(0);
    unsigned c;
    uint32_t r4 = clamp_0_127(v, &c);
    g_charge(6 + c + 5);
    uint32_t sp = enter_frame(0x10);
    uint32_t word = g_read32(word_at);
    g_write32(SETTINGS_803F2EA8 + field, r4);
    g_set_gpr(3, word);
    g_set_gpr(4, r4);
    g_set_gpr(5, SETTINGS_803F2EA8);
    g_call(APPLY_8018E6D8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80053614 (v): field 0xB80, the word at 805D70CC. Callers: 8003AC20, 80053550,
// 800537E8, 8005398C, 800EFFCC.
void ClampStoreB80AndApply_80053614(void) { clamp_store_apply(0x805D70CC, 0xB80); }

// 800536D4 (v): field 0xB8C, the word at 805D70D4. Callers: 8003AC50, 80053570,
// 800537D0, 800EFFF0.
void ClampStoreB8CAndApply_800536D4(void) { clamp_store_apply(0x805D70D4, 0xB8C); }

// 80053734 (v): field 0xB90, the word at 805D70D8. Callers: 8003AC60, 80053580,
// 800537D8, 800EFFFC.
void ClampStoreB90AndApply_80053734(void) { clamp_store_apply(0x805D70D8, 0xB90); }

// 80054C08 (o): a = the word at (the word at o + 4); b = the word at a + 4; r = the
// word at b + 0x5C. When r, the word at r + 0x58 and t = the word at a + 0xA0 are all
// non-zero: for i from 0 while i < the byte at r + 0x53 (signed compare, read again each
// pass), 8008CE64 (o, the byte at t + 6i + 2), t read again each pass. Frame 0x20, r27-
// r31 saved by stmw at +0xC: r27 = o, r28 = i, r29 = r, r30 = a, r31 = 6i during the
// calls. r3 is b, or what the last call leaves. Callers: 80057EF8 (in 80057B94),
// 8011E21C (in 8011E170). Time: 21; 3; 3; 3; per pass 3, 5, the call, 2; the last test
// 3; 16.
void ForEachByteCall8008CE64_80054C08(void) {
    uint32_t o = G_ARG(0);
    g_charge(21);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_regs_from(27, fr + 0xC);
    g_set_gpr(27, o);
    uint32_t a = g_read32(g_read32(o + 4));
    g_set_gpr(30, a);
    uint32_t b = g_read32(a + 4);
    G_RETURN(b);
    uint32_t r = g_read32(b + 0x5C);
    g_set_gpr(29, r);
    if (r != 0) {
        g_charge(3);
        if (g_read32(r + 0x58) != 0) {
            g_charge(3);
            if (g_read32(a + 0xA0) != 0) {
                g_charge(3);
                int32_t i = 0;
                uint32_t off = 0;
                g_set_gpr(28, 0);
                g_set_gpr(31, 0);
                for (;;) {
                    g_charge(3);
                    if (!(i < (int32_t)g_read8(r + 0x53))) break;
                    g_charge(5);
                    uint32_t t = g_read32(a + 0xA0);
                    g_set_gpr(3, o);
                    g_set_gpr(4, g_read8(t + off + 2));
                    g_call_from(CALL_8008CE64, 0x80054C68);
                    g_charge(2);
                    off += 6;
                    i++;
                    g_set_gpr(31, off);
                    g_set_gpr(28, (uint32_t)i);
                }
            }
        }
    }
    g_charge(16);
    load_regs_from(27, fr + 0xC);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// 80056C54, 8005AC78: start-up

// 80056C54 (): 8006D044 (0x15054, 0), its result kept at 805D86DC. Frame 0x10. r3 is
// the result. Caller: 80056D24 (in 80056D18). Time: 7, 6.
void AllocPool15054_80056C54(void) {
    g_charge(7);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(4, 0);
    g_set_gpr(3, 0x15054);
    g_call(ALLOC_8006D044);
    g_charge(6);
    g_write32(0x805D86DC, g_gpr(3));
    g_set_gpr(1, sp);
}

// 8005AC78 (): 805D86F8 = 0, 805D8708 = 0xE, 805D870C = 0x80, then 800105E4 (0x80,
// 0xE), its result kept at 805D86FC. Frame 0x10. r3 is the result. Caller: 8003BE00
// (in 8003BDE4). Time: 11, 6.
void Init805D86F8_8005AC78(void) {
    g_charge(11);
    uint32_t sp = enter_frame(0x10);
    g_write32(0x805D86F8, 0);
    g_write32(0x805D8708, 0xE);
    g_write32(0x805D870C, 0x80);
    g_set_gpr(3, 0x80);
    g_set_gpr(4, 0xE);
    g_call(CALL_800105E4);
    g_charge(6);
    g_write32(0x805D86FC, g_gpr(3));
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// 8005C640-8005D388: records of the table at the word 805D875C (14 bytes each)

// 8005C640 (p, n) -> entry or 0: when the byte at p + 0x5F is non-zero, what 8005C8D0
// (p, n) returns. Otherwise 0 when the low half of n is not below the halfword at p +
// 0x50 (unsigned); else s = 8005AF98 (the halfword at p + 0x5C, n & 0xFFFF), k = the
// halfword at s + 0x34 + ((n - the halfword at s + 0x1C) & 0xFFFF), h = the halfword
// at (the word 805D875C) + 14k + 2: 0 when h is 0xFFFF, else (the word 805D876C) + 12h.
// Frame 0x10, r31 (= n during the calls) at +0xC. Callers: 80055AB4, 80058600,
// 8005866C, 80058734, 8005885C, 800588B8. Time: 8; then 1, the call, 1; or 4 and 2; or
// 4, 2, the call, 13 and 2 or 5; 6.
void LookupEntry_8005C640(void) {
    uint32_t p = G_ARG(0), n = G_ARG(1);
    g_charge(8);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, n);
    if (g_read8(p + 0x5F) != 0) {
        g_charge(1);
        g_call(CALL_8005C8D0);
        g_charge(1);
    } else {
        g_charge(4);
        uint32_t count = g_read16(p + 0x50);
        uint32_t low = n & 0xFFFF;
        g_set_gpr(4, low);
        if (!(low < count)) {
            g_charge(2);
            G_RETURN(0);
        } else {
            g_charge(2);
            g_set_gpr(3, g_read16(p + 0x5C));
            g_call(RECORD_8005AF98);
            g_charge(13);
            uint32_t s = g_gpr(3);
            uint32_t first = g_read16(s + 0x1C);
            uint32_t base = g_read16(s + 0x34);
            uint32_t table = g_read32(0x805D875C);
            uint32_t k = base + ((n - first) & 0xFFFF);
            uint32_t h = g_read16(table + k * 14 + 2);
            if (h == 0xFFFF) {
                g_charge(2);
                G_RETURN(0);
            } else {
                g_charge(5);
                G_RETURN(g_read32(0x805D876C) + h * 12);
            }
        }
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}

// 8005D388 (p): p is kept in the frame (+8); 8005E96C (the halfword at p + 0x5C); then,
// when the word at p + 0x58 is non-zero, 8006D160 (p + 0x58, 1); then 8006D160 (frame +
// 8, 1), the frame word read back first. Frame 0x10, no saved register. r3 is what the
// last call leaves. Callers: 8005626C (in 80055D88), 80059CDC (in 80059AC0). Time: 6,
// 4, (2, the call), 3, 5.
void ReleaseRecord_8005D388(void) {
    uint32_t p = G_ARG(0);
    g_charge(6);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    g_write32(fr + 8, p);
    g_set_gpr(3, g_read16(p + 0x5C));
    g_call(SLOT_RELEASE_8005E96C);
    g_charge(4);
    uint32_t q = g_read32(fr + 8) + 0x58;
    g_set_gpr(3, q);
    if (g_read32(q) != 0) {
        g_charge(2);
        g_set_gpr(4, 1);
        g_call_from(CALL_8006D160, 0x8005D3B4);
    }
    g_charge(3);
    g_set_gpr(3, fr + 8);
    g_set_gpr(4, 1);
    g_call_from(CALL_8006D160, 0x8005D3C0);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// 8005EDAC-8005F300: flags of 805D877B and the calls around them

// 8005EDAC (): byte 805D877B = 0, then 8005F300 (). Frame 0x10. r3 is what the callee
// leaves. Caller: 8005EDF0 (in 8005EDD4). Time: 6, 5.
void ClearByte805D877BCall_8005EDAC(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    g_write8(0x805D877B, 0);
    g_call(CALL_8005F300);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8005F064 (): 8006DCC0 () when the word at 805D7150 is 1, else 8006DC98 (). Frame
// 0x10. r3 is what the callee leaves. Caller: 8013B774 (in 8013B73C). Time: 6, 1 and 1
// or 1, 5.
void CallByMode805D7150_8005F064(void) {
    g_charge(6);
    uint32_t sp = enter_frame(0x10);
    if ((int32_t)g_read32(0x805D7150) == 1) {
        g_charge(1);
        g_call(CALL_8006DCC0);
        g_charge(1);
    } else {
        g_charge(1);
        g_call(CALL_8006DC98);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8005F15C (): pops two bytes off the stack at 803E5BC0 whose depth is the word at
// 805D8784: the depth is lowered by one, the byte at the new depth goes to 8006D820
// (byte, old depth); then again, read anew, to 8006D7D8. Frame 0x10. r3 is what
// 8006D7D8 leaves. Caller: 8005EA5C (in 8005E9F8). Time: 10, 7, 5.
void PopTwoBytes_8005F15C(void) {
    g_charge(10);
    uint32_t sp = enter_frame(0x10);
    uint32_t depth = g_read32(0x805D8784);
    uint32_t top = depth - 1;
    uint32_t byte = g_read8(STACK_803E5BC0 + top);
    g_write32(0x805D8784, top);
    g_set_gpr(3, byte);
    g_set_gpr(4, depth);
    g_call(CALL_8006D820);
    g_charge(7);
    depth = g_read32(0x805D8784);
    top = depth - 1;
    byte = g_read8(STACK_803E5BC0 + top);
    g_write32(0x805D8784, top);
    g_set_gpr(3, byte);
    g_set_gpr(4, depth);
    g_call(CALL_8006D7D8);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8005F20C (p): 80032D0C (0) when p is 0; else 8005F1B0 (the word at p + 4 when the
// word at p is 2, else 0). Frame 0x10. r3 is what the callee leaves. Callers: 14, in
// 80047540-8008E2CC. Time: 5; then 2, the call, 1; or 3, 1 or 2, 1, the call; 5.
void SetFromKind2Word_8005F20C(void) {
    uint32_t p = G_ARG(0);
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    if (p == 0) {
        g_charge(2);
        g_set_gpr(3, 0);
        g_call(PUSH_STATE_AND_SET_80032D0C);
        g_charge(1);
    } else {
        g_charge(3);
        uint32_t v;
        if (g_read32(p) == 2) {
            g_charge(1);
            v = g_read32(p + 4);
        } else {
            g_charge(2);
            v = 0;
        }
        g_charge(1);
        g_set_gpr(3, v);
        g_call(SET_FROM_WORD_OR_ZERO_8005F1B0);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8005F300 (): 80011098 (). Frame 0x10. r3 is what the callee leaves. Caller: 8005EDC0
// (in 8005EDAC). Time: 4, 5.
void Call80011098_8005F300(void) {
    g_charge(4);
    uint32_t sp = enter_frame(0x10);
    g_call(CALL_80011098);
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// 8005FFA4-8006176C: a list of objects at 8042D308, and a menu's entries

// 8005FFA4 and 80060034 (x): 80139B04 (frame + 0xC) leaves an object there; 80139D20
// (it, -9); 8013B454 (frame + 8, 0, x, 0, 0) leaves a word at frame + 8; 80139D54 (the
// object, that word); 8013A6C8 (the object, 0, mode); then the object is appended to
// the words at 8042D308, whose count is the word at 805D87A8. The frame words are read
// back before each use, as the original does. Frame 0x20, r31 (= x) at +0x1C. r3 is
// the object. Time: 7, 3, 6, 3, 4, 14.
static void add_object(uint32_t mode) {
    uint32_t x = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x20), fr = sp - 0x20;
    save_reg(31, fr + 0x1C);
    g_set_gpr(31, x);
    g_set_gpr(3, fr + 0xC);
    g_call(NEW_OBJECT_80139B04);
    g_charge(3);
    g_set_gpr(3, g_read32(fr + 0xC));
    g_set_gpr(4, 0xFFFFFFF7u);
    g_call(CALL_80139D20);
    g_charge(6);
    g_set_gpr(5, x);
    g_set_gpr(3, fr + 8);
    g_set_gpr(4, 0);
    g_set_gpr(6, 0);
    g_set_gpr(7, 0);
    g_call(CALL_8013B454);
    g_charge(3);
    g_set_gpr(3, g_read32(fr + 0xC));
    g_set_gpr(4, g_read32(fr + 8));
    g_call(CALL_80139D54);
    g_charge(4);
    g_set_gpr(3, g_read32(fr + 0xC));
    g_set_gpr(4, 0);
    g_set_gpr(5, mode);
    g_call(CALL_8013A6C8);
    g_charge(14);
    uint32_t count = g_read32(0x805D87A8);
    uint32_t object = g_read32(fr + 0xC);
    g_write32(OBJECTS_8042D308 + count * 4, object);
    g_write32(0x805D87A8, count + 1);
    G_RETURN(object);
    load_reg(31, fr + 0x1C);
    g_set_gpr(1, sp);
}

// 8005FFA4 (x): mode 2. Caller: 800602D4 (in 8006029C).
void AddObjectMode2_8005FFA4(void) { add_object(2); }

// 80060034 (x): mode 3. Callers: 27, all in 8006029C.
void AddObjectMode3_80060034(void) { add_object(3); }

// 800612D0 (): 8006A628 (4); 805D87AC = 1, 805D8848 = 2; s = the word at 805D883C less
// one, or when that word is 0 the word at 805D8838 less one; 805D8840 = s; when s >
// (the word at 805D71BC) - 1 and s <= 8 (signed), 805D8840 = the word at 805D8904 when
// the word at 805D8818 is 3, else that limit. Then 80061240 (the word at 805D8840).
// By the shape a step back through a list that wraps around, a guess. Frame 0x10. r3 is
// what 80061240 leaves. Caller: 8006294C (in 80062308). Time: 5, 8, (2), 5, (2, (3, 3
// or 1)), 2, 5.
void MenuStepBack_800612D0(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, 4);
    g_call(CALL_8006A628);
    g_charge(8);
    uint32_t cur = g_read32(0x805D883C);
    g_write32(0x805D87AC, 1);
    uint32_t s = cur - 1;
    g_write32(0x805D8848, 2);
    if ((int32_t)cur == 0) {
        g_charge(2);
        s = g_read32(0x805D8838) - 1;
    }
    g_charge(5);
    uint32_t limit = g_read32(0x805D71BC) - 1;
    g_write32(0x805D8840, s);
    if ((int32_t)s > (int32_t)limit) {
        g_charge(2);
        if (!((int32_t)s > 8)) {
            g_charge(3);
            if ((int32_t)g_read32(0x805D8818) == 3) {
                g_charge(3);
                g_write32(0x805D8840, g_read32(0x805D8904));
            } else {
                g_charge(1);
                g_write32(0x805D8840, limit);
            }
        }
    }
    g_charge(2);
    g_set_gpr(3, g_read32(0x805D8840));
    g_call(CALL_80061240);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8006135C (): 8006A628 (4); 805D87AC = 0, 805D8848 = 2; when the word at 805D883C is
// the word at 805D8838 less one, 805D8840 = the word at 805D88F8 when the word at
// 805D8818 is 3, else 0; otherwise 805D8840 = the word at 805D883C plus one. Then when
// 805D8840 > (the word at 805D71BC) - 1 and <= 8 (signed), 805D8840 = 9. Then 80061240
// (the word at 805D8840). The step forward to 800612D0's back, a guess. Frame 0x10. r3
// is what 80061240 leaves. Caller: 800629C0 (in 80062308). Time: 5, 9, (3, 3 or 2) or
// 2, 5, (2, (2)), 2, 5.
void MenuStepForward_8006135C(void) {
    g_charge(5);
    uint32_t sp = enter_frame(0x10);
    g_set_gpr(3, 4);
    g_call(CALL_8006A628);
    g_charge(9);
    uint32_t last = g_read32(0x805D8838) - 1;
    uint32_t cur = g_read32(0x805D883C);
    g_write32(0x805D87AC, 0);
    g_write32(0x805D8848, 2);
    if ((int32_t)cur == (int32_t)last) {
        g_charge(3);
        if ((int32_t)g_read32(0x805D8818) == 3) {
            g_charge(3);
            g_write32(0x805D8840, g_read32(0x805D88F8));
        } else {
            g_charge(2);
            g_write32(0x805D8840, 0);
        }
    } else {
        g_charge(2);
        g_write32(0x805D8840, cur + 1);
    }
    g_charge(5);
    uint32_t limit = g_read32(0x805D71BC) - 1;
    uint32_t s = g_read32(0x805D8840);
    if ((int32_t)s > (int32_t)limit) {
        g_charge(2);
        if (!((int32_t)s > 8)) {
            g_charge(2);
            g_write32(0x805D8840, 9);
        }
    }
    g_charge(2);
    g_set_gpr(3, g_read32(0x805D8840));
    g_call(CALL_80061240);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8006176C (x): 8006A628 (4); then, when the word at 805D7158 (n) is below 4 (signed):
// 805D8840 = x, 805D87AC = 1, 805D8848 = 2, 805D7158 = n + 1, the word at 8042CEF8 +
// 4 (n + 1) = the word at 805D883C (a history of up to four entries, by the shape),
// 805D888C-805D8898 = 1; 805D889C = 1 when x is the word at 805D88E0, 805D88DC or
// 805D88E4, or is the word at 805D88F4 with the byte at 805D8951 0 (the word at 805D88E0
// is read before the writes, the others after); then 80061240 (x) and 80061768 (the
// word at 805D87F0). Frame 0x10, r31 (= x) at +0xC. r3 is the word at 805D7158, or what
// 80061768 leaves. Callers: 36, in 80063020-80063BBC. Time: 7, 3; then 19, up to 4
// tests of 3, (2), 2, the call, 2, the call; 6.
void MenuGoTo_8006176C(void) {
    uint32_t x = G_ARG(0);
    g_charge(7);
    uint32_t sp = enter_frame(0x10), fr = sp - 0x10;
    save_reg(31, fr + 0xC);
    g_set_gpr(31, x);
    g_set_gpr(3, 4);
    g_call(CALL_8006A628);
    g_charge(3);
    uint32_t n = g_read32(0x805D7158);
    G_RETURN(n);
    if ((int32_t)n < 4) {
        g_charge(19);
        uint32_t first = g_read32(0x805D88E0);
        uint32_t next = n + 1;
        uint32_t cur = g_read32(0x805D883C);
        g_write32(0x805D8840, x);
        g_write32(0x805D87AC, 1);
        g_write32(0x805D8848, 2);
        g_write32(0x805D7158, next);
        g_write32(HISTORY_8042CEF8 + next * 4, cur);
        g_write32(0x805D888C, 1);
        g_write32(0x805D8890, 1);
        g_write32(0x805D8894, 1);
        g_write32(0x805D8898, 1);
        bool set = x == first;
        if (!set) {
            g_charge(3);
            set = x == g_read32(0x805D88DC);
        }
        if (!set) {
            g_charge(3);
            set = x == g_read32(0x805D88E4);
        }
        if (!set) {
            g_charge(3);
            if (x == g_read32(0x805D88F4)) {
                g_charge(3);
                set = g_read8(0x805D8951) == 0;
            }
        }
        if (set) {
            g_charge(2);
            g_write32(0x805D889C, 1);
        }
        g_charge(2);
        g_set_gpr(3, x);
        g_set_gpr(4, next);
        g_set_gpr(5, cur);
        g_set_gpr(6, 2);
        g_set_gpr(7, 1);
        g_call(CALL_80061240);
        g_charge(2);
        g_set_gpr(3, g_read32(0x805D87F0));
        g_call(CALL_80061768);
    }
    g_charge(6);
    load_reg(31, fr + 0xC);
    g_set_gpr(1, sp);
}
