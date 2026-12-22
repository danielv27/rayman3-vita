// Round 14 batch e: functions of 8005FE10-8006A6C4 that call other game functions. They
// work on the menu state words around 805D87A0-805D8970 and on the table of 0x250-byte
// menu pages at 80427B98 (the page index is the word at 805D883C, the cursor the word at
// 805D884C; each page has a count at +0x244, a second count at +0x248, a scroll offset at
// +0x24C and a byte per entry from +0x22E that marks an entry to be skipped). That these
// are menus is a guess from the runs that call them (the pause menu and the front-end
// options), not shown by the code; what the callees do is not known unless a comment
// says so.
//
// Time (docs/NATIVE.md, "A function that calls other functions"): each function's own
// blocks only, as the generated code charges them; the block with a call is charged
// before it, the callee passes its own time; `mtlr` counts 2, `mulli` 3, `divwu` 40,
// `lmw`/`stmw` 11. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers).
//
// Stack frames: every function builds its original's frame around its calls, on every
// path: the back chain at sp - size, the return address g_lr() at sp + 4, each register
// the original saves written to its slot, r1 at the frame during the calls, each
// callee-saved register holding during a call what the original has in it there; at
// the end the saved registers are loaded back from their slots and r1 is put back.
// Functions whose r3 is whatever the last callee leaves are declared INT and leave it so.
#include <stdint.h>

#include "guest/guest.h"
#include "native.h"

enum {
    CALL_80034F78 = 0x80034F78,
    CALL_80060240 = 0x80060240,
    SELF_80061568 = 0x80061568,
    SELF_80061660 = 0x80061660,
    CALL_8006A628 = 0x8006A628,     // (n): reads r3 only; n < 11 with a word at 801FB5B4
                                    // + 4n not 0 calls 8018F17C
    SET_FLAG_80074630 = 0x80074630,  // CallSetFlag805D89B0_80074630 (native)
    CLEAR_FLAG_80074650 = 0x80074650,  // CallClearFlag805D89B0_80074650 (native)
    CALL_8018550C = 0x8018550C,
    CALL_8018E6D8 = 0x8018E6D8,     // (handle, level 0..0x7F): not native
    CALL_8019027C = 0x8019027C,
    CALL_80195738 = 0x80195738,     // (word) -> word: not native

    PAGES_80427B98 = 0x80427B98,    // 0x250-byte pages
    PAGE_SIZE = 0x250,
    PAGE_INDEX_805D883C = 0x805D883C,
    CURSOR_805D884C = 0x805D884C,
    STATE_803E7C0C = 0x803E7C0C,
    SOURCES_801FB588 = 0x801FB588,  // 11 words, each passed to 80195738
    RESULTS_801FB5B4 = 0x801FB5B4,  // 11 words, its results
};

// ---------------------------------------------------------------------------------
// Frames

// The prologue's stwu and saved return address: the back chain at sp - size, g_lr() at
// sp + 4, r1 lowered to the frame. Returns the caller's sp.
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

// ---------------------------------------------------------------------------------

// 8005FE10 () -> r3: 805D88A4 = 0 (the word at 805D87A0 read first). When that word is
// not 0: when the word at 805D8920 is not 0, 8018550C (0) and 805D8920 = 0; 80060240;
// when the byte at 803E7C0C + 0x1B3C is not 0, 80034F78; that byte = 0 and 805D87A0 = 0;
// then 80074650 (the word at 803E7C0C + 0x6C, 0) when the word at 805D71C8 (read before
// those stores) is not 0, else 80074630 (the same). r3 = 0 when 805D87A0 was 0, else as
// the last callee leaves it. Frame 0x10: r31 saved at +0xC, = 803E7C0C during the last
// two calls. Callers: 80032260, 800326B4, 8005FF44, 80063830.
// Time: 9; [3, [1, 2], 1, 5, [1], 9, 1 + 1 or 1]; 6.
// NOT LISTED in natives.def: the one call the test could compare takes the early exit;
// every call that does the work reaches hardware through 80060240 and is not compared
// (round 14; read against the original by the writer and a reviewer).
void MenuClose_8005FE10(void) {
    uint32_t sp = enter_frame(0x10), frame = sp - 0x10;
    save_reg(31, frame + 0xC);
    g_charge(9);
    g_set_gpr(3, 0);
    uint32_t open = g_read32(0x805D87A0);
    g_write32(0x805D88A4, 0);
    if ((int32_t)open != 0) {
        g_charge(3);
        if ((int32_t)g_read32(0x805D8920) != 0) {
            g_charge(1);
            g_call(CALL_8018550C);
            g_charge(2);
            g_write32(0x805D8920, 0);
        }
        g_charge(1);
        g_call(CALL_80060240);
        g_charge(5);
        g_set_gpr(31, STATE_803E7C0C);
        if (g_read8(STATE_803E7C0C + 0x1B3C) != 0) {
            g_charge(1);
            g_set_gpr(3, 0x803E0000u);  // the lis that builds the state's address
            g_call(CALL_80034F78);
        }
        g_charge(9);
        uint32_t which = g_read32(0x805D71C8);
        g_write8(STATE_803E7C0C + 0x1B3C, 0);
        g_write32(0x805D87A0, 0);
        g_set_gpr(4, 0);
        g_set_gpr(3, g_read32(STATE_803E7C0C + 0x6C));
        if ((int32_t)which != 0) {
            g_charge(1);
            g_call(CLEAR_FLAG_80074650);
            g_charge(1);
        } else {
            g_charge(1);
            g_call(SET_FLAG_80074630);
        }
    }
    g_charge(6);
    load_reg(31, frame + 0xC);
    g_set_gpr(1, sp);
}

// The byte that marks entry `cursor` of page `index` as one to skip (signed).
static int8_t skip_byte(uint32_t index, uint32_t cursor) {
    return (int8_t)g_read8(PAGES_80427B98 + index * PAGE_SIZE + cursor + 0x22E);
}

// 80061568 () -> r3: moves the cursor (805D884C) one entry on in the current page (index
// at 805D883C): when it is not on the last of the page's count (+0x244) entries, plus 1;
// on the last, when the count equals the word at +0x248 the cursor goes to 0, else when
// the scroll word at +0x24C equals (+0x248) - count the scroll goes to 0 and the cursor
// to 0, else the scroll goes up by 1. Then, when the count is not 0 and the new entry's
// skip byte is 0, 8006A628 (2) (the step's sound, a guess); and when the new entry's skip
// byte (index and cursor read again) is not 0, itself again. r3 is the address of that
// byte - 0x22E when it returns without the second call, else as that call leaves it.
// Frame 0x10, no saved register. Callers: 8006164C (itself), 80062C5C (in 80062308).
// Time: 15, then 4 + 3, 4 + 4 + 4, 4 + 4 + 4 or 2; 3, [8, [2]], 12, [1], 5.
void MenuCursorNext_80061568(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(15);
    uint32_t index = g_read32(PAGE_INDEX_805D883C);
    uint32_t cursor = g_read32(CURSOR_805D884C);
    uint32_t offset = index * PAGE_SIZE;
    uint32_t page = PAGES_80427B98 + offset;
    uint32_t count = g_read32(page + 0x244);
    if (cursor == count - 1) {
        g_charge(4);
        uint32_t total = g_read32(page + 0x248);
        if (count == total) {
            g_charge(3);
            g_write32(CURSOR_805D884C, 0);
        } else {
            g_charge(4);
            uint32_t scroll = g_read32(page + 0x24C);
            if (scroll == total - count) {
                g_charge(4);
                g_write32(page + 0x24C, 0);
                g_write32(CURSOR_805D884C, 0);
            } else {
                g_charge(4);
                g_write32(page + 0x24C, g_read32(page + 0x24C) + 1);
            }
        }
    } else {
        g_charge(2);
        g_write32(CURSOR_805D884C, cursor + 1);
    }
    g_charge(3);
    if (g_read32(page + 0x244) != 0) {
        g_charge(8);
        if (skip_byte(index, g_read32(CURSOR_805D884C)) == 0) {
            g_charge(2);
            g_set_gpr(3, 2);
            g_call(CALL_8006A628);
        }
    }
    g_charge(12);
    index = g_read32(PAGE_INDEX_805D883C);
    cursor = g_read32(CURSOR_805D884C);
    g_set_gpr(3, PAGES_80427B98 + index * PAGE_SIZE + cursor);
    g_set_gpr(4, PAGES_80427B98);
    if (skip_byte(index, cursor) != 0) {
        g_charge(1);
        g_call(SELF_80061568);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 80061660 () -> r3: moves the cursor (805D884C) one entry back: when it is not 0, minus
// 1; at 0, when the page's count (+0x244) equals the word at +0x248 the cursor goes to
// count - 1, else when the scroll word (+0x24C) is 0 it goes to (+0x248) - count and the
// cursor to count - 1, else the scroll goes down by 1. Then as 80061568: 8006A628 (2)
// when the count is not 0 and the new entry's skip byte is 0, and itself again when that
// byte (read again) is not 0. r3 as in 80061568. Frame 0x10, no saved register.
// Callers: 80061754 (itself), 80062A9C (in 80062308).
// Time: 6, then 2 or 13 + 3, 13 + 4 + 6, 13 + 4 + 4; 10, [5, [2]], 12, [1], 5.
void MenuCursorPrevious_80061660(void) {
    uint32_t sp = enter_frame(0x10);
    g_charge(6);
    uint32_t cursor = g_read32(CURSOR_805D884C);
    if (cursor != 0) {
        g_charge(2);
        g_write32(CURSOR_805D884C, cursor - 1);
    } else {
        g_charge(13);
        uint32_t page = PAGES_80427B98 + g_read32(PAGE_INDEX_805D883C) * PAGE_SIZE;
        uint32_t count = g_read32(page + 0x244);
        uint32_t total = g_read32(page + 0x248);
        if (count == total) {
            g_charge(3);
            g_write32(CURSOR_805D884C, count - 1);
        } else {
            g_charge(4);
            if (g_read32(page + 0x24C) == 0) {
                g_charge(6);
                g_write32(page + 0x24C, total - count);
                g_write32(CURSOR_805D884C, g_read32(page + 0x244) - 1);
            } else {
                g_charge(4);
                g_write32(page + 0x24C, g_read32(page + 0x24C) - 1);
            }
        }
    }
    g_charge(10);
    uint32_t index = g_read32(PAGE_INDEX_805D883C);
    if (g_read32(PAGES_80427B98 + index * PAGE_SIZE + 0x244) != 0) {
        g_charge(5);
        if (skip_byte(index, g_read32(CURSOR_805D884C)) == 0) {
            g_charge(2);
            g_set_gpr(3, 2);
            g_call(CALL_8006A628);
        }
    }
    g_charge(12);
    index = g_read32(PAGE_INDEX_805D883C);
    cursor = g_read32(CURSOR_805D884C);
    g_set_gpr(3, PAGES_80427B98 + index * PAGE_SIZE + cursor);
    g_set_gpr(4, PAGES_80427B98);
    if (skip_byte(index, cursor) != 0) {
        g_charge(1);
        g_call(SELF_80061660);
    }
    g_charge(5);
    g_set_gpr(1, sp);
}

// 8006A540 (mode) -> r3: the first time (the word at 805D8970 not 1), the 11 words at
// 801FB5B4 become 80195738 (each word at 801FB588), and 805D8970 = 1; then 8019027C
// (r3 as it stands) when mode is 1; then 8006A628 (3) and 8006A628 (8). r3 as the last
// callee leaves it. Frame 0x20: r31 at +0x1C, r30 at +0x18, r29 at +0x14, r28 at +0x10
// (r28 = mode; r31, r30 the two pointers and r29 the count in the loop). Callers:
// 8005FA88, 8005FB18, 8005FB80, 8005FD28, 8005FD98.
// Time: 11, [5, 11 x (2, call, 6), 2], 2, [1], 2, 2, 9.
void MenuSoundsInit_8006A540(void) {
    uint32_t mode = G_ARG(0);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    save_reg(28, frame + 0x10);
    g_set_gpr(28, mode);
    g_charge(11);
    if (g_read32(0x805D8970) != 1) {
        g_charge(5);
        uint32_t from = SOURCES_801FB588, to = RESULTS_801FB5B4;
        g_set_gpr(4, 0x80200000u);  // the lis that builds the sources' address
        g_set_gpr(31, from);
        g_set_gpr(29, 0);
        g_set_gpr(30, to);
        for (int32_t i = 0; i < 0xB;) {
            g_charge(2);
            g_set_gpr(3, g_read32(from));
            g_call_from(CALL_80195738, 0x8006A584);
            g_charge(6);
            i++;
            g_set_gpr(29, (uint32_t)i);
            g_write32(to, g_gpr(3));
            from += 4;
            to += 4;
            g_set_gpr(31, from);
            g_set_gpr(30, to);
        }
        g_charge(2);
        g_write32(0x805D8970, 1);
    }
    g_charge(2);
    if (mode == 1) {
        g_charge(1);
        g_call(CALL_8019027C);
    }
    g_charge(2);
    g_set_gpr(3, 3);
    g_call_from(CALL_8006A628, 0x8006A5B8);
    g_charge(2);
    g_set_gpr(3, 8);
    g_call_from(CALL_8006A628, 0x8006A5C0);
    g_charge(9);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    load_reg(28, frame + 0x10);
    g_set_gpr(1, sp);
}

// 8006A6C4 (which, value, range) -> r3: a level of 0..0x7F, 0x7F when value equals range
// else value * 0x7F / range (unsigned; 0 when range is 0, as the reference divides), is
// set with 8018E6D8 on the handle at 805D70C8 (which 2), 805D70D0 (which 0) or 805D70CC
// (any other); for which 1 also on the handles at 805D70D4 and 805D70D8. Then 8006A628
// (5, 6 or 7, by the same choice). That these are volume settings of the options menu
// is a guess. r3 as 8006A628 leaves it. Frame 0x20: r31 at +0x1C (= the level during the
// calls), r30 at +0x18 (= 5, 6 or 7), r29 at +0x14 (= which). Callers: 80066834 (in
// 800667E4), 80066898 (in 80066848).
// Time: 9, then which 1: -, 2 and up: 1 + 2 [+ 3 for 2], 0: 1 + 2 + 3, below 0: 1 + 2 + 1;
// [2 for which 1 and 3 and up]; 2 + 2 or 2 + 43; 2, 2, [3, 3], 2, 8.
void OptionsSetLevel_8006A6C4(void) {
    uint32_t which = G_ARG(0), value = G_ARG(1), range = G_ARG(2);
    uint32_t sp = enter_frame(0x20), frame = sp - 0x20;
    save_reg(31, frame + 0x1C);
    save_reg(30, frame + 0x18);
    save_reg(29, frame + 0x14);
    g_set_gpr(29, which);
    g_charge(9);
    int32_t w = (int32_t)which;
    uint32_t handle_at, sound;
    if (w == 1) {
        handle_at = 0x805D70CC;
        sound = 7;
        g_charge(2);
    } else if (w > 1) {
        g_charge(1 + 2);
        if (w >= 3) {
            handle_at = 0x805D70CC;
            sound = 7;
            g_charge(2);
        } else {
            handle_at = 0x805D70C8;
            sound = 5;
            g_charge(3);
        }
    } else {
        g_charge(1 + 2);
        if (w >= 0) {
            handle_at = 0x805D70D0;
            sound = 6;
            g_charge(3);
        } else {
            handle_at = 0x805D70CC;
            sound = 7;
            g_charge(1 + 2);
        }
    }
    g_set_gpr(3, g_read32(handle_at));
    g_set_gpr(30, sound);
    g_charge(2);
    uint32_t level;
    if (value == range) {
        g_charge(2);
        level = 0x7F;
    } else {
        g_charge(43);
        uint32_t scaled = value * 0x7F;
        g_set_gpr(0, scaled);
        level = range == 0 ? 0 : scaled / range;
    }
    g_set_gpr(31, level);
    g_charge(2);
    g_set_gpr(4, level);
    g_call_from(CALL_8018E6D8, 0x8006A73C);
    g_charge(2);
    if (which == 1) {
        g_charge(3);
        g_set_gpr(3, g_read32(0x805D70D4));
        g_set_gpr(4, level);
        g_call_from(CALL_8018E6D8, 0x8006A750);
        g_charge(3);
        g_set_gpr(3, g_read32(0x805D70D8));
        g_set_gpr(4, level);
        g_call_from(CALL_8018E6D8, 0x8006A75C);
    }
    g_charge(2);
    g_set_gpr(3, sound);
    g_call(CALL_8006A628);
    g_charge(8);
    load_reg(31, frame + 0x1C);
    load_reg(30, frame + 0x18);
    load_reg(29, frame + 0x14);
    g_set_gpr(1, sp);
}
