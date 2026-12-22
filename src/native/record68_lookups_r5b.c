// Lookups in a table of 0x68-byte entries reached from an object's word at +0x10: that
// word points to a header with the table's address at +0, the entry count (a byte) at
// +4, a flag byte at +5 and a byte at +6 used as a row index. Each 0x68-byte entry has
// a word at +0x60, a flag byte at +0x64, a key byte at +0x65 and two bytes at +0x66 and
// +0x67. Their meaning is not known.
//
// Time: each path's blocks as the generated code charges them
// (gen/dolrecomp/generated/chunks/); the block with a `bl` is charged before the call,
// and the callee passes its own time.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_WORD4_8006C4CC = 0x8006C4CC,   // (p) -> the word at p + 4
    READ_WORD0_800FF5F8 = 0x800FF5F8,  // (p) -> the word at p
    BYTE_805D9290 = 0x805D9290,        // two bytes in .sbss, set by 80133E68
    BYTE_805D9291 = 0x805D9291,
};

// 801336B4 (i, obj) -> a word: q = ReadWord0(the word at GetWord4(obj) + 0xC); when the
// byte at q + 0x14 is not 0 the same two calls are made again and h is the word at
// (their result) + 4, otherwise the word at (their result) + 8. Then, with t the word at
// h + 0x10, the result is the word at (the word at t) + (byte at t + 6) * 0x68 +
// (i & 0xFF) * 0xC. The calls are made again rather than their result kept, as the
// original does. Time: 9, call, 2, call, 3; then, byte not 0, 2, call, 2, call, 2; byte
// 0, 2, call, 2, call, 1; then 19. 36 direct callers in 800EE82C-800F23C8.
// The original's frame (docs/NATIVE.md, "The stack frame"): 0x10 bytes, the back chain,
// the return address at sp + 4, r31 and r30 saved at sp - 4 and sp - 8 and holding obj
// and i during the four calls; each call named by its site, the second pair being on
// one of two branches.
void Record68_RowWord_801336B4(void) {
    uint32_t i = G_ARG(0), obj = G_ARG(1);
    g_charge(9);
    uint32_t sp = g_gpr(1), saved30 = g_gpr(30), saved31 = g_gpr(31);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_write32(sp - 4, saved31);
    g_set_gpr(31, obj);
    g_write32(sp - 8, saved30);
    g_set_gpr(30, i);
    g_set_gpr(1, sp - 0x10);
    g_set_gpr(3, obj);
    g_call_from(GET_WORD4_8006C4CC, 0x801336D4);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call_from(READ_WORD0_800FF5F8, 0x801336DC);
    g_charge(3);
    bool flag = g_read8(g_gpr(3) + 0x14) != 0;
    g_charge(2);
    g_set_gpr(3, obj);
    g_call_from(GET_WORD4_8006C4CC, flag ? 0x801336F0 : 0x80133708);
    g_charge(2);
    g_set_gpr(3, g_read32(g_gpr(3) + 0xC));
    g_call_from(READ_WORD0_800FF5F8, flag ? 0x801336F8 : 0x80133710);
    g_set_gpr(31, saved31);
    g_set_gpr(30, saved30);
    g_set_gpr(1, sp);
    uint32_t h = g_read32(g_gpr(3) + (flag ? 4 : 8));
    g_charge((flag ? 2 : 1) + 19);
    uint32_t t = g_read32(h + 0x10);
    uint32_t row = g_read8(t + 6);
    uint32_t table = g_read32(t + 0);
    G_RETURN(g_read32(table + row * 0x68 + (i & 0xFF) * 0xC));
}

// 80133A74 (obj, key, value) -> the index of the first entry with its flag byte (+0x64)
// not 0, its key byte (+0x65) equal to the low byte of key and its word at +0x60 equal
// to value; the entry count when none is, or when the header's flag byte at +5 is 0
// (then no entry is looked at). Time: 5; flag 0, 2; otherwise 4 + 3, then 8 for each
// entry with its flag 0, 11 for each with another key, 14 for each with another value;
// then found, 3 + 3 + 3; not found, 2. Its only direct caller: 80136100.
void Record68_Find_80133A74(void) {
    uint32_t header = g_read32(G_ARG(0) + 0x10);
    uint32_t key = G_ARG(1) & 0xFF, value = G_ARG(2);
    uint32_t enabled = g_read8(header + 5);
    uint32_t count = g_read8(header + 4);
    if (enabled == 0) {
        g_charge(5 + 2);
        G_RETURN(count);
        return;
    }
    uint32_t e = g_read32(header + 0);
    unsigned charge = 5 + 4 + 3;
    for (uint32_t i = 0; (i & 0xFF) < count; i++, e += 0x68) {
        if (g_read8(e + 0x64) == 0) {
            charge += 8;
            continue;
        }
        if (g_read8(e + 0x65) != key) {
            charge += 11;
            continue;
        }
        if (g_read32(e + 0x60) != value) {
            charge += 14;
            continue;
        }
        g_charge(charge + 9);
        G_RETURN(i);
        return;
    }
    g_charge(charge + 2);
    G_RETURN(count);
}

// 80133E68 (obj, i) -> the word at +0x60 of entry i (low byte) of the table; before
// that its bytes at +0x66 and +0x67 are copied to 805D9290 and 805D9291. The table's
// address is read again from obj for each access, as the original does. No call; 19.
// Its direct callers: 801356F0, 801357C4, 80136494, 8013659C, 80136648.
void Record68_SelectEntry_80133E68(void) {
    uint32_t obj = G_ARG(0), offset = (G_ARG(1) & 0xFF) * 0x68;
    g_charge(19);
    g_write8(BYTE_805D9290, g_read8(g_read32(g_read32(obj + 0x10)) + offset + 0x66));
    g_write8(BYTE_805D9291, g_read8(g_read32(g_read32(obj + 0x10)) + offset + 0x67));
    G_RETURN(g_read32(g_read32(g_read32(obj + 0x10)) + offset + 0x60));
}
