// Round 13 batch d: functions of 80061A3C-8006DC54 that call other game functions,
// 34 of the batch's 40 (the six left out draw, and every call of them reaches hardware
// registers, so the test cannot compare them: 80064BDC, 80064C3C, 80065CA4, 80068FB4,
// 80069AD8, 80069FA4),
// several of whose callees can make the thread sleep or switch to another
// (tools/g_call_check.py: `switch`). Most are menu code (they read the menu state at
// 805D883C, 805D8828, 805D896C and the 0x250-byte records at 80427B98; 80066ED0 passes
// rectangles and colours to 80155DB4, which by its float arguments draws a box: a
// guess), a table of slots (8006BC1C-8006C0B8), and a family at 8006D4F4-8006DC54 that brackets a change of the
// table at 8042D98C with 8006DE7C and 8006DEB4 (by their use, the lock and unlock of
// that table: a guess; what the table is for is not known).
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2 and `mulli` 3. Callers
// named are every direct `bl` site in the binary (tools/blocks.py --callers).
//
// Frames: every function builds its original's frame around its calls, on every path:
// the back chain at sp - size, the return address g_lr() at sp + 4, each register the
// original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there,
// temporaries in the frame written where the original writes them; at the end the
// saved registers are loaded back from their slots and r1 is put back. Each callee
// gets the argument registers the original sets; the others are left as they come.
// Functions whose r3 is a callee's result on some path are declared INT and leave r3
// as the original does on every path.
#include <stdint.h>
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum {
    ALLOC_800105E4 = 0x800105E4,            // (size) -> block or 0, by its use here
    FREE_80010688 = 0x80010688,             // (block), by its use here
    IS_THREAD_80010CCC = 0x80010CCC,        // IsThread803D0DB8_80010CCC (native)
    CALL_80034ED8 = 0x80034ED8,
    CALL_80039688 = 0x80039688,
    CALL_8005F724 = 0x8005F724,
    CALL_8005FE10 = 0x8005FE10,
    CLEAR_BYTES_80061240 = 0x80061240,      // ClearRecordBytes22E_80061240 (native)
    CALL_80063B94 = 0x80063B94,
    NAME_IN_TABLE_80064A7C = 0x80064A7C,    // NameInTable801FAB40_80064A7C (native)
    PLAY_MENU_SOUND_8006A628 = 0x8006A628,  // in this batch
    CALL_8006A6C4 = 0x8006A6C4,
    CALL_8006BCBC = 0x8006BCBC,
    NEW_SLOT_TABLE_8006BE88 = 0x8006BE88,   // in this batch
    RESET_8006BF3C = 0x8006BF3C,            // ClearHalves10AndReset_8006BF3C (native)
    ALLOC_8006D044 = 0x8006D044,            // (size, 0) -> block, by its use here
    LOCK_8006DE7C = 0x8006DE7C,
    UNLOCK_8006DEB4 = 0x8006DEB4,           // Call80010BC0With8042E9FC_8006DEB4 (native)
    CALL_8008B368 = 0x8008B368,
    CALL_8008B570 = 0x8008B570,
    CALL_80099720 = 0x80099720,
    CALL_800997CC = 0x800997CC,
    DRAW_BOX_80155DB4 = 0x80155DB4,         // (r3, r4, f1-f8)
    CALL_8018F17C = 0x8018F17C,
    CALL_801902B8 = 0x801902B8,

    MENU_RECORDS = 0x80427B98,              // 0x250-byte records, indexed by 805D883C
    MENU_INDEX = 0x805D883C,
    LOCKED_TABLE = 0x8042D98C,              // words +0, +4, then bytes +8.., +0x11..
    HI_80430000 = 0x80430000,               // a `lis` value left in r3 for 8006DEB4
    SLOT_TABLE_80431860 = 0x80431860,       // words, indexed by the byte at 805D7380
    SLOT_INDEX_805D7380 = 0x805D7380,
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

// stw rN to its slot / lwz rN back from it, as the epilogue does.
static void save_reg(int n, uint32_t slot) { g_write32(slot, g_gpr(n)); }
static void load_reg(int n, uint32_t slot) { g_set_gpr(n, g_read32(slot)); }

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

// lfs fN from addr: both halves of the register. Returns the value.
static double lfs(int n, uint32_t addr) {
    double v = load_single(addr);
    g_set_fpr_single(n, v);
    return v;
}

// ---------------------------------------------------------------------------------
// Menu code

// 80061A3C (p): when p is the word at 805D883C already, 8006A628 (10); otherwise
// 8006A628 (4), then 805D8840 = p, 805D87AC = 1, 805D8848 = 2, 805D7158 = -1,
// 805D888C = 805D8890 = 805D8898 = 0, 805D7168 = 1 (in that order) and 80061240 (p, -1,
// 2, 1). That 805D883C is the current menu page and p the page to go to is a guess.
// r3 as the last callee leaves it. Frame 0x10: r31 saved at +0xC, = p during the calls.
// Caller: 80062524 (in 80062308). Time: 8, then 2 + 6, or 2, 14, 1 + 6.
void GoToMenuPage_80061A3C(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(8);
    if (g_read32(MENU_INDEX) == p) {
        g_charge(2);
        g_set_gpr(3, 0xA);
        g_call_from(PLAY_MENU_SOUND_8006A628, 0x80061AA4u);
    } else {
        g_charge(2);
        g_set_gpr(3, 4);
        g_call_from(PLAY_MENU_SOUND_8006A628, 0x80061A60u);
        g_charge(14);
        g_write32(0x805D8840, p);
        g_write32(0x805D87AC, 1);
        g_write32(0x805D8848, 2);
        g_write32(0x805D7158, 0xFFFFFFFFu);
        g_write32(0x805D888C, 0);
        g_write32(0x805D8890, 0);
        g_write32(0x805D8898, 0);
        g_write32(0x805D7168, 1);
        g_set_gpr(3, p);
        g_set_gpr(4, 0xFFFFFFFFu);
        g_set_gpr(5, 2);
        g_set_gpr(6, 1);
        g_call(CLEAR_BYTES_80061240);
        g_charge(1);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 80063800 (): when the word at 805D88A0 is not 0, it is set to 0 and 80034ED8 () is
// called; then, when the word at 805D88A4 is not 0, 8005FE10 (). Two pending requests,
// by the look (a guess). r3 as it comes or as the last callee leaves it. Frame 0x10, no
// saved register. Caller: 80035D4C (in 80035BD4). Time: 6, [3], 3, [1], 5.
void RunPendingRequests_80063800(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if (g_read32(0x805D88A0) != 0) {
        g_charge(3);
        g_write32(0x805D88A0, 0);
        g_call(CALL_80034ED8);
    }
    g_charge(3);
    if (g_read32(0x805D88A4) != 0) {
        g_charge(1);
        g_call(CALL_8005FE10);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80063870 (): 80063B94 () when the word at 805D8B5C is 0; then 80099720 (0) and
// 800997CC (0). r3 as the last callee leaves it. Frame 0x10, no saved register.
// Callers: 80063064, 80063454, 80063CC4, 80063DA4, 80063E14, 80063F2C. Time: 6, [1], 2,
// 2, 5.
void Call80099720And800997CC_80063870(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if (g_read32(0x805D8B5C) == 0) {
        g_charge(1);
        g_call(CALL_80063B94);
    }
    g_charge(2);
    g_set_gpr(3, 0);
    g_call(CALL_80099720);
    g_charge(2);
    g_set_gpr(3, 0);
    g_call(CALL_800997CC);
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80064AFC (args as they come): when 80064A7C (as they come) gives a low byte of 0 and
// the word at 805D8820 is not 0, 8005F724 () and 80039688 (805D7308); then 805D8820 = 0
// on every path. r3 as the last callee leaves it. Frame 0x10, no saved register.
// Caller: 800ED40C (in 800ED3D0). Time: 4, 2, [3, [1, 3]], 7.
void ClearFlag805D8820_80064AFC(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(NAME_IN_TABLE_80064A7C);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) == 0) {
        g_charge(3);
        if (g_read32(0x805D8820) != 0) {
            g_charge(1);
            g_call(CALL_8005F724);
            g_charge(3);
            g_set_gpr(3, 0x805D7308);
            g_call(CALL_80039688);
        }
    }
    g_charge(7);
    g_write32(0x805D8820, 0);
    g_set_gpr(1, sp);
}

// 800667E4 (): the byte at 805D7304 + i (i the word at 805D884C) goes up by one while
// below 10 (unsigned); then, when the current record's word +4 is 6, 8006A6C4 (i, the
// byte read again, 10). An option value raised by one step, by the look (a guess). r3 is
// i, or as the callee leaves it. Frame 0x10, no saved register. Caller: 800627F0 (in
// 80062308). Time: 8, [2], 10 (mulli 3), [3], 5.
void RaiseOptionByte_800667E4(void) {
    enum { BYTES = 0x805D7304 };
    uint32_t sp = enter_frame(0x10);
    g_charge(8);
    uint32_t i = g_read32(0x805D884C);
    g_set_gpr(3, i);
    uint32_t b = g_read8(BYTES + i);
    if (b < 10) {
        g_charge(2);
        g_write8(BYTES + i, (uint8_t)(b + 1));
    }
    g_charge(10);
    uint32_t index = g_read32(MENU_INDEX);
    if ((int32_t)g_read32(MENU_RECORDS + index * 0x250 + 4) == 6) {
        g_charge(3);
        g_set_gpr(4, g_read8(BYTES + i));
        g_set_gpr(5, 10);
        g_call(CALL_8006A6C4);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80066848 (): the byte at 805D7304 + i (i the word at 805D884C) goes down by one when
// not 0; only then, when the current record's word +4 is 6, 8006A6C4 (i, the byte read
// again, 10). r3 is i, or as the callee leaves it. Frame 0x10, no saved register.
// Caller: 80062620 (in 80062308). Time: 8, then 5 when the byte is 0; else 12 (mulli
// 3), [3], 5.
void LowerOptionByte_80066848(void) {
    enum { BYTES = 0x805D7304 };
    uint32_t sp = enter_frame(0x10);
    g_charge(8);
    uint32_t i = g_read32(0x805D884C);
    g_set_gpr(3, i);
    uint32_t b = g_read8(BYTES + i);
    if (b != 0) {
        g_charge(12);
        g_write8(BYTES + i, (uint8_t)(b - 1));
        uint32_t index = g_read32(MENU_INDEX);
        if ((int32_t)g_read32(MENU_RECORDS + index * 0x250 + 4) == 6) {
            g_charge(3);
            g_set_gpr(4, g_read8(BYTES + i));
            g_set_gpr(5, 10);
            g_call(CALL_8006A6C4);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80066ED0 (): with the current record's words +0x244 (a), +0x248 (b), +0x24C (c):
// nothing when b < a (unsigned); else, when c is not 0, 80155DB4 (the word at 805D896C,
// the word at 805D8828, f1-f8 from 805DA508, 805DA50C, 805DA4E8, 805DA474, 805DA4D0,
// 805DA4D4, 805DA4D8, 805DA4DC); then, the words read again, when c + a < b (unsigned),
// 80155DB4 (the same words, f1-f8 from 805DA508, 805DA510, 805DA4E8, 805DA514, 805DA3F8,
// 805DA4D4, 805DA4EC, 805DA4F0). By the look two arrows of a scrolled list, shown when
// there is more above or below (a guess). r3: b on the first exit, c + a on the second,
// else as the callee leaves it. Frame 0x20: r31 saved at +0x1C (= 80427DDC, records +
// 0x244, during the calls), r30 at +0x18 (= 80427DE4), r29 at +0x14 (= 80427DE0).
// Callers: 80067220, 80067540, 80067884, 80068428. Time: 18 (mulli 3); then 8 when b <
// a; else 4, [11], 10 (mulli 3), [11], 8.
void DrawScrollArrows_80066ED0(void) {
    uint32_t a_base = MENU_RECORDS + 0x244, b_base = MENU_RECORDS + 0x248;
    uint32_t c_base = MENU_RECORDS + 0x24C;
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, a_base);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, b_base);
    g_charge(18);
    uint32_t off = g_read32(MENU_INDEX) * 0x250;
    uint32_t b = g_read32(b_base + off);
    uint32_t a = g_read32(a_base + off);
    g_set_gpr(3, b);
    if (b >= a) {
        g_charge(4);
        g_set_gpr(30, c_base);
        if (g_read32(c_base + off) != 0) {
            g_charge(11);
            g_set_gpr(3, g_read32(0x805D896C));
            lfs(1, 0x805DA508);
            lfs(2, 0x805DA50C);
            lfs(3, 0x805DA4E8);
            lfs(4, 0x805DA474);
            lfs(5, 0x805DA4D0);
            lfs(6, 0x805DA4D4);
            lfs(7, 0x805DA4D8);
            lfs(8, 0x805DA4DC);
            g_set_gpr(4, g_read32(0x805D8828));
            g_call_from(DRAW_BOX_80155DB4, 0x80066F48u);
        }
        g_charge(10);
        off = g_read32(MENU_INDEX) * 0x250;
        uint32_t c = g_read32(c_base + off);
        a = g_read32(a_base + off);
        b = g_read32(b_base + off);
        uint32_t end = c + a;
        g_set_gpr(3, end);
        if (end < b) {
            g_charge(11);
            g_set_gpr(3, g_read32(0x805D896C));
            lfs(1, 0x805DA508);
            lfs(2, 0x805DA510);
            lfs(3, 0x805DA4E8);
            lfs(4, 0x805DA514);
            lfs(5, 0x805DA3F8);
            lfs(6, 0x805DA4D4);
            lfs(7, 0x805DA4EC);
            lfs(8, 0x805DA4F0);
            g_set_gpr(4, g_read32(0x805D8828));
            g_call_from(DRAW_BOX_80155DB4, 0x80066F94u);
        }
    }
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// 8006866C () -> 1, or 0 when an allocation fails: when the word at 805D8954 is 0, it
// becomes 800105E4 (0x118000) and, when not 0, is also stored at 8042D85C (a 0 result
// returns 0 at once); then, when the word at 805D9430 is 0, 800105E4 (the word at
// 805D78B8 + 0x5040) gives a block whose address rounded up to 32 bytes goes to 805D9430
// and that plus 0x5040 to 805D942C (a 0 result returns 0). Two buffers allocated once
// (what for is not known). Frame 0x10, no saved register. Caller: 800EE274 (in
// 800ED3D0). Time: 6; [3, 3, then 2 (failed) or 2]; 3; [3, 2, then 2 (failed) or 5];
// 1; 5.
void AllocateBuffers_8006866C(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    if (g_read32(0x805D8954) == 0) {
        g_charge(3);
        g_set_gpr(3, 0x118000);
        g_call_from(ALLOC_800105E4, 0x8006868Cu);
        g_charge(3);
        uint32_t block = g_gpr(3);
        g_write32(0x805D8954, block);
        if (block == 0) {
            g_charge(2 + 5);
            G_RETURN(0);
            g_set_gpr(1, sp);
            return;
        }
        g_charge(2);
        g_write32(0x8042D85C, block);
    }
    g_charge(3);
    if (g_read32(0x805D9430) == 0) {
        g_charge(3);
        g_set_gpr(3, g_read32(0x805D78B8) + 0x5040);
        g_call_from(ALLOC_800105E4, 0x800686C0u);
        g_charge(2);
        uint32_t block = g_gpr(3);
        if (block == 0) {
            g_charge(2 + 5);
            G_RETURN(0);
            g_set_gpr(1, sp);
            return;
        }
        g_charge(5);
        uint32_t aligned = (block + 0x1F) & ~0x1Fu;
        g_write32(0x805D9430, aligned);
        g_write32(0x805D942C, aligned + 0x5040);
    }
    g_charge(1 + 5);
    G_RETURN(1);
    g_set_gpr(1, sp);
}

// 800686FC (): frees what 8006866C allocated: when the word at 805D8954 is not 0,
// 80010688 (it) and the word = 0; when the word at 805D9430 is not 0, 80010688 (it) and
// 805D9430 = 805D942C = 0. (The block 805D9430 holds was rounded up from what
// 800105E4 gave; it is passed as it is.) r3 is the word read at 805D9430, or as the
// callee leaves it. Frame 0x10, no saved register. Caller: 800EE31C (in 800EE310).
// Time: 6, [1, 2], 3, [1, 3], 5.
void FreeBuffers_800686FC(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    uint32_t block = g_read32(0x805D8954);
    g_set_gpr(3, block);
    if (block != 0) {
        g_charge(1);
        g_call_from(FREE_80010688, 0x80068714u);
        g_charge(2);
        g_write32(0x805D8954, 0);
    }
    g_charge(3);
    block = g_read32(0x805D9430);
    g_set_gpr(3, block);
    if (block != 0) {
        g_charge(1);
        g_call_from(FREE_80010688, 0x8006872Cu);
        g_charge(3);
        g_write32(0x805D9430, 0);
        g_write32(0x805D942C, 0);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8006A5E4 (p): 8006A628 (1), 8006A628 (9), then 801902B8 () when p is 1. r3 as the
// last callee leaves it. Frame 0x10: r31 saved at +0xC, = p during the calls. Caller:
// 80060274 (in 80060240). Time: 7, 2, 2, [1], 6.
void PlaySounds1And9_8006A5E4(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(7);
    g_set_gpr(3, 1);
    g_call_from(PLAY_MENU_SOUND_8006A628, 0x8006A5FCu);
    g_charge(2);
    g_set_gpr(3, 9);
    g_call_from(PLAY_MENU_SOUND_8006A628, 0x8006A604u);
    g_charge(2);
    if (p == 1) {
        g_charge(1);
        g_call(CALL_801902B8);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// 8006A628 (n): for n below 11 (unsigned) whose word w in the table at 801FB5B4 is not
// 0, 8018F17C (-1, -1, v, frame + 8, 0, 0) with w written at frame + 0xC and frame + 8
// (in that order) and v the word at 805D70C0 for n = 6, 805D70B8 for n = 5, 805D70B4
// for n = 7, else 805D70BC. That w names a sound and 8018F17C plays it is a guess from
// the callers (menu moves). r3 is n on the paths without the call, else as the callee
// leaves it. Frame 0x10, no saved register, the two words at +8 and +0xC. 35 callers in
// 800612D0-8006A6C4. Time: 5; then 5 (n >= 11); or 6, then 5 (w = 0); or 6, 2, then
// n = 6: 2; n = 7: 1 + 2 + 1 + 2; n > 7: 1 + 2 + 1; n = 5: 1 + 2 + 2; n < 5: 1 + 2 + 1 +
// 1; then 8, 5.
void PlayMenuSound_8006A628(void) {
    uint32_t n = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    g_charge(5);
    if (n < 11) {
        g_charge(6);
        uint32_t w = g_read32(0x801FB5B4 + 4 * n);
        if (w != 0) {
            g_charge(2);
            uint32_t from;
            int32_t s = (int32_t)n;
            if (s == 6) {
                g_charge(2);
                from = 0x805D70C0;
            } else if (s > 6) {
                g_charge(1 + 2);
                if (s >= 8) {
                    g_charge(1);
                    from = 0x805D70BC;
                } else {
                    g_charge(1 + 2);
                    from = 0x805D70B4;
                }
            } else {
                g_charge(1 + 2);
                if (s >= 5) {
                    g_charge(2);
                    from = 0x805D70B8;
                } else {
                    g_charge(1 + 1);
                    from = 0x805D70BC;
                }
            }
            g_set_gpr(5, g_read32(from));
            g_charge(8);
            g_write32(frame + 0xC, w);
            g_set_gpr(6, frame + 8);
            g_set_gpr(3, 0xFFFFFFFFu);
            g_set_gpr(4, 0xFFFFFFFFu);
            g_write32(frame + 8, w);
            g_set_gpr(7, 0);
            g_set_gpr(8, 0);
            g_call(CALL_8018F17C);
        }
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// A table of slots (8006BC1C-8006C0B8): a record with a count of slots (signed half at
// +0x26), a second count (half at +0x24), a word +0x10 pointing at the slots' in-use
// halves and +0x14 at their words, +0 and +4 at two arrays of 12-byte entries, a word
// +0x18 and a half +0x28. What the slots hold is not known.

// 8006BC1C (t, out, a, b, c): finds the first slot of t whose half (t + 0x10)[i] is 0;
// when there is one, it is marked 1, i goes to the half at out (sth), and the word
// (t + 0x14)[i] = 8006BCBC (a, b, c). r3: t when the count is 0 (a negative count takes slot 0), the word at
// t + 0x10 when every slot is in use, else the callee's result. Frame 0x10: r31 saved at
// +0xC (= i, sign-extended, during the call), r30 at +8 (= t). At the call r8 = the
// word at t + 0x10, r9 = 1, r10 = i. Caller: 800927E0 (in 800926C0). Time: 10, then
// per slot tested 3 + 4 (+ 2 when in use), 3 for the last test when none is free; 3;
// then 7 when none is free, else 9, 3, 7.
void TakeFreeSlot_8006BC1C(void) {
    uint32_t t = G_ARG(0), out = G_ARG(1), a = G_ARG(2), b = G_ARG(3), c = G_ARG(4);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    save_reg(30, frame + 8);
    g_set_gpr(30, t);
    g_charge(10);
    int32_t count = (int16_t)g_read16(t + 0x26);
    uint32_t i = 0;
    for (;;) {
        g_charge(3);
        if (!((int32_t)(int16_t)i < count)) break;
        g_charge(4);
        uint32_t halves = g_read32(t + 0x10);
        g_set_gpr(3, halves);
        if ((int16_t)g_read16(halves + 2 * i) == 0) break;
        g_charge(2);
        i++;
    }
    g_charge(3);
    int32_t slot = (int16_t)i;
    g_set_gpr(31, (uint32_t)slot);
    if (slot != count) {
        g_charge(9);
        uint32_t halves = g_read32(t + 0x10);
        g_set_gpr(8, halves);
        g_set_gpr(9, 1);
        g_set_gpr(10, i);
        g_set_gpr(3, a);
        g_write16(halves + ((uint32_t)slot << 1), 1);
        g_set_gpr(5, c);
        g_write16(out, (uint16_t)i);
        g_set_gpr(4, b);
        g_call(CALL_8006BCBC);
        g_charge(3);
        g_write32(g_read32(t + 0x14) + ((uint32_t)slot << 2), g_gpr(3));
    }
    g_charge(7);
    load_reg(31, frame + 0xC);
    load_reg(30, frame + 8);
    g_set_gpr(1, sp);
}

// 8006BE88 (n2, n1) -> t: t = 8006D044 (0x84, 0); half t + 0x26 = n1, half t + 0x24 =
// n2; word +0x10 = 8006D044 (2 * n1, 0), +0x14 = 8006D044 (4 * n1, 0), +0 and +4 = two
// blocks of 12 * n2 bytes each (8006D044 (12 * n2, 0)), +0x18 = 0. n1 and n2 are taken
// as signed halves (extsh) for the sizes. Frame 0x20: r31 saved at +0x1C (= n1 sign-
// extended during the second and third calls, 12 * n2 during the last two), r30 at
// +0x18 (= t from the second call on), r29 at +0x14 (= n1), r28 at +0x10 (= n2).
// Caller: 8006C078 (in 8006C04C). Time: 12, 7, 4, 8 (mulli 3), 4, 13.
void NewSlotTable_8006BE88(void) {
    uint32_t n2 = G_ARG(0), n1 = G_ARG(1);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, n1);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, n2);
    g_charge(12);
    g_set_gpr(4, 0);
    g_set_gpr(3, 0x84);
    g_call_from(ALLOC_8006D044, 0x8006BEB4u);
    g_charge(7);
    uint32_t t = g_gpr(3);
    g_write16(t + 0x26, (uint16_t)n1);
    g_set_gpr(30, t);
    uint32_t n1s = (uint32_t)(int32_t)(int16_t)n1;
    g_set_gpr(31, n1s);
    g_set_gpr(4, 0);
    g_write16(t + 0x24, (uint16_t)n2);
    g_set_gpr(3, n1s << 1);
    g_call_from(ALLOC_8006D044, 0x8006BED0u);
    g_charge(4);
    g_write32(t + 0x10, g_gpr(3));
    g_set_gpr(3, n1s << 2);
    g_set_gpr(4, 0);
    g_call_from(ALLOC_8006D044, 0x8006BEE0u);
    g_charge(8);
    g_write32(t + 0x14, g_gpr(3));
    uint32_t size = (uint32_t)((int32_t)(int16_t)n2 * 12);
    g_set_gpr(31, size);
    g_set_gpr(4, 0);
    g_set_gpr(3, size);
    g_call_from(ALLOC_8006D044, 0x8006BEF8u);
    g_charge(4);
    g_write32(t, g_gpr(3));
    g_set_gpr(3, size);
    g_set_gpr(4, 0);
    g_call_from(ALLOC_8006D044, 0x8006BF08u);
    g_charge(13);
    g_write32(t + 4, g_gpr(3));
    g_write32(t + 0x18, 0);
    G_RETURN(t);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 8006C04C (out, n2, n1) -> the table: the word at out = 8006BE88 (n2, n1); then
// 8006BF3C (the word at out read again, n2, n1) and the half at (the word at out, read
// again) + 0x28 = 0. Frame 0x20: r31 saved at +0x1C (= n1), r30 at +0x18 (= n2), r29 at
// +0x14 (= out), during both calls. Caller: 800927C8 (in 800926C0). Time: 12, 5, 11.
void CreateSlotTable_8006C04C(void) {
    uint32_t out = G_ARG(0), n2 = G_ARG(1), n1 = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    g_set_gpr(31, n1);
    save_reg(30, frame + 0x18);
    g_set_gpr(30, n2);
    g_set_gpr(4, n1);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, out);
    g_set_gpr(3, n2);
    g_charge(12);
    g_call(NEW_SLOT_TABLE_8006BE88);
    g_charge(5);
    g_write32(out, g_gpr(3));
    g_set_gpr(4, n2);
    g_set_gpr(5, n1);
    g_set_gpr(3, g_read32(out));
    g_call(RESET_8006BF3C);
    g_charge(11);
    uint32_t t = g_read32(out);
    G_RETURN(t);
    g_write16(t + 0x28, 0);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}

// ---------------------------------------------------------------------------------
// The locked table at 8042D98C (8006D4F4-8006DC54): each function calls 8006DE7C ()
// first and 8006DEB4 () last (by their use a lock and an unlock: a guess), and changes
// the table between. The word table at 80431860 is indexed by the byte at 805D7380.

// 8006D4F4, 8006D56C, 8006D5E4, 8006D65C, 8006D938, 8006D9B0, 8006DA28, 8006DAA0 (p):
// under the lock, 8008B368 (k, the byte at 805D7380, the table word for it, p, 100000,
// 4, mode), then byte 8042D98C + 8 + k = 0 and byte + 0x11 + k = 1, and 8006DEB4 with r3 =
// 8042D98C, r4 = 0. r3 as the last callee leaves it. Frame 0x10: r31 saved at +0xC, = p
// during the calls. Time: 6, 12, 7, 6.
static void start_channel(uint32_t k, uint32_t mode) {
    uint32_t p = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, p);
    g_charge(6);
    g_call(LOCK_8006DE7C);
    g_charge(12);
    uint32_t index = g_read8(SLOT_INDEX_805D7380);
    g_set_gpr(4, index);
    g_set_gpr(6, p);
    g_set_gpr(5, g_read32(SLOT_TABLE_80431860 + ((index << 2) & 0x3FC)));
    g_set_gpr(7, 100000);
    g_set_gpr(3, k);
    g_set_gpr(8, 4);
    g_set_gpr(9, mode);
    g_call(CALL_8008B368);
    g_charge(7);
    g_set_gpr(3, LOCKED_TABLE);
    g_set_gpr(4, 0);
    g_write8(LOCKED_TABLE + 8 + k, 0);
    g_write8(LOCKED_TABLE + 0x11 + k, 1);
    g_call(UNLOCK_8006DEB4);
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// Callers: 8003C138 (in 8003C0D0).
void StartChannel0_8006D4F4(void) { start_channel(0, 0xD); }
// Callers: 8003C140 (in 8003C0D0).
void StartChannel1_8006D56C(void) { start_channel(1, 0xC); }
// Callers: 800ED6BC (in 800ED3D0).
void StartChannel2_8006D5E4(void) { start_channel(2, 0xD); }
// Callers: 800ED6C4 (in 800ED3D0).
void StartChannel3_8006D65C(void) { start_channel(3, 0xC); }
void StartChannel4_8006D938(void) { start_channel(4, 0xD); }
void StartChannel5_8006D9B0(void) { start_channel(5, 0xC); }
void StartChannel6_8006DA28(void) { start_channel(6, 0xD); }
void StartChannel7_8006DAA0(void) { start_channel(7, 0xC); }

// 8006D6D4, 8006DB18, 8006DB94 (): under the lock, 8008B570 (k, the byte at 805D7380,
// its table word), byte 8042D98C + 0x11 + k = 0, 8008B570 (k + 1, the byte read
// again, its table word, r6 = 0), byte 8042D98C + 0x12 + k = 0, and 8006DEB4 with
// r3 = 8042D98C. r3 as the last callee leaves it. Frame 0x10, no saved register.
// Time: 4, 7, 11, 5, 5.
static void stop_channels(uint32_t k, uint32_t first_site, uint32_t second_site) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(LOCK_8006DE7C);
    g_charge(7);
    uint32_t index = g_read8(SLOT_INDEX_805D7380);
    g_set_gpr(4, index);
    g_set_gpr(3, k);
    g_set_gpr(5, g_read32(SLOT_TABLE_80431860 + ((index << 2) & 0x3FC)));
    g_call_from(CALL_8008B570, first_site);
    g_charge(11);
    index = g_read8(SLOT_INDEX_805D7380);
    g_set_gpr(4, index);
    g_set_gpr(6, 0);
    g_write8(LOCKED_TABLE + 0x11 + k, 0);
    g_set_gpr(5, g_read32(SLOT_TABLE_80431860 + ((index << 2) & 0x3FC)));
    g_set_gpr(3, k + 1);
    g_call_from(CALL_8008B570, second_site);
    g_charge(5);
    g_set_gpr(3, LOCKED_TABLE);
    g_write8(LOCKED_TABLE + 0x12 + k, 0);
    g_call(UNLOCK_8006DEB4);
    g_charge(5);
    g_set_gpr(1, sp);
}

// Caller: 800EE344 (in 800EE310).
void StopChannels23_8006D6D4(void) { stop_channels(2, 0x8006D6FCu, 0x8006D728u); }
void StopChannels45_8006DB18(void) { stop_channels(4, 0x8006DB40u, 0x8006DB6Cu); }
void StopChannels67_8006DB94(void) { stop_channels(6, 0x8006DBBCu, 0x8006DBE8u); }

// 8006D750, 8006D794, 8006DC10 (): when 80010CCC () gives a low byte that is not 0:
// under the lock, word 8042D98C = a and word 8042D990 = b, then 8006DEB4 with r3 =
// 8042D98C, r4 = a. r3 as the last callee leaves it. Frame 0x10, no saved register.
// Time: 4, 2, then 5; or 1, 6, 5.
static void set_pair(uint32_t a, uint32_t b) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(IS_THREAD_80010CCC);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        g_call(LOCK_8006DE7C);
        g_charge(6);
        g_set_gpr(4, a);
        g_write32(LOCKED_TABLE, a);
        g_set_gpr(3, LOCKED_TABLE);
        g_write32(LOCKED_TABLE + 4, b);
        g_call(UNLOCK_8006DEB4);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 18 callers in 80032C54-800ED3D0.
void SetPair01_8006D750(void) { set_pair(0, 1); }
// 15 callers in 80032C84-800ED3D0.
void SetPair23_8006D794(void) { set_pair(2, 3); }
void SetPair45_8006DC10(void) { set_pair(4, 5); }

// 8006D7D8 (v) and 8006D820 (v): when 80010CCC () gives a low byte that is not 0: under
// the lock, the word at 8042D98C (8006D7D8) or 8042D990 (8006D820) = the low byte of v;
// 8006DEB4 gets r3 = 80430000 (8006D7D8, the `lis` half only) or 8042D98C (8006D820).
// r3 as the last callee leaves it. Frame 0x10: r31 saved at +0xC, = v during the calls.
// Time: 6, 2, then 6; or 1, 4 (8006D7D8) or 5 (8006D820), 6.
static void set_word(uint32_t at, uint32_t r3, uint32_t time) {
    uint32_t v = G_ARG(0);
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_set_gpr(31, v);
    g_charge(6);
    g_call(IS_THREAD_80010CCC);
    g_charge(2);
    if ((g_gpr(3) & 0xFF) != 0) {
        g_charge(1);
        g_call(LOCK_8006DE7C);
        g_charge(time);
        g_set_gpr(3, r3);
        g_write32(at, v & 0xFF);
        g_call(UNLOCK_8006DEB4);
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// Callers: 8005F19C (in 8005F15C), 8005F294 (in 8005F258), 80092818 (in 800926C0).
void SetWord0_8006D7D8(void) { set_word(LOCKED_TABLE, HI_80430000, 4); }
void SetWord4_8006D820(void) { set_word(LOCKED_TABLE + 4, LOCKED_TABLE, 5); }

// 8006D86C () and 8006D8A8 () -> the low byte of the word at 8042D98C (8006D86C) or
// 8042D990 (8006D8A8), read under the lock. 8006DEB4 gets r3 = 80430000 (8006D86C) or
// 8042D98C (8006D8A8). Frame 0x10: r31 saved at +0xC, unchanged during the first call,
// = the result during the second. Time: 5, 4 or 5, 7.
static void get_word(uint32_t at, uint32_t r3, uint32_t time) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_charge(5);
    g_call(LOCK_8006DE7C);
    g_charge(time);
    g_set_gpr(3, r3);
    uint32_t v = g_read32(at) & 0xFF;
    g_set_gpr(31, v);
    g_call(UNLOCK_8006DEB4);
    g_charge(7);
    G_RETURN(v);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

void GetWord0Byte_8006D86C(void) { get_word(LOCKED_TABLE, HI_80430000, 4); }
void GetWord4Byte_8006D8A8(void) { get_word(LOCKED_TABLE + 4, LOCKED_TABLE, 5); }

// 8006D8E8 () -> 0 and 8006D910 () -> 2: 8006DE7C () then 8006DEB4 (), arguments as
// they come. Frame 0x10, no saved register. Time: 4, 1, 6.
static void lock_and_unlock(uint32_t result) {
    uint32_t sp = enter_frame(0x10);
    g_charge(4);
    g_call(LOCK_8006DE7C);
    g_charge(1);
    g_call(UNLOCK_8006DEB4);
    g_charge(6);
    G_RETURN(result);
    g_set_gpr(1, sp);
}

void LockedZero_8006D8E8(void) { lock_and_unlock(0); }
void LockedTwo_8006D910(void) { lock_and_unlock(2); }
