// Small leaves of round 8 batch b: constants, addresses of fields, bits of a flag byte,
// single stores, and tests of fields reached through a short chain of pointers.
//
// What the structures are is not known for any of them; the names say what is read or
// written. Time: the original's instruction count on each path.
#include "guest/guest.h"
#include "native.h"

// 800470C0 () -> 0x1B8 (440). Callers (all direct): 800467B0, 80047150. Next to
// functions that work on a structure with fields up to + 0x170, so perhaps its size; a
// guess. Time: 2.
void Return1B8_800470C0(void) {
    g_charge(2);
    G_RETURN(0x1B8);
}

// 80048EA4 (p) -> p + 0x158: the address of the three words SetVec158_80048EAC
// stores. Callers (all direct, all in 80048F10): 80048F3C, 80048F4C, 80048F5C. Time: 2.
void AddressOf158_80048EA4(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x158);
}

// 80048EC8 (p) -> p + 0x164: the address of the three words SetVec164_80048ED0
// stores. Callers (all direct, all in 80048F10): 80048F6C, 80048F7C, 80048F8C. Time: 2.
void AddressOf164_80048EC8(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x164);
}

// 80048EEC (p) -> p + 0x170: the address of the three words SetVec170_80048EF4
// stores. Callers (all direct, all in 80048F10): 80048F9C, 80048FAC, 80048FBC. Time: 2.
void AddressOf170_80048EEC(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x170);
}

// 80049F0C (p) -> the byte at p + 0x42 masked with 1 (0 or 1). Callers (all direct):
// 800356A8, 80106450. With Byte42Bit1_80049F18 and Byte42Bit2_80049F24
// (small_getters_r7a.c). Time: 3.
void Byte42Bit0_80049F0C(void) {
    g_charge(3);
    G_RETURN(g_read8(G_ARG(0) + 0x42) & 1);
}

// 80049F30 (p) -> the byte at p + 0x42 masked with 8 (0 or 8). Callers (all direct):
// 80035298, 800352FC, 800355F4, 80106480. Time: 3.
void Byte42Bit3_80049F30(void) {
    g_charge(3);
    G_RETURN(g_read8(G_ARG(0) + 0x42) & 8);
}

// 80049F3C (p) -> the byte at p + 0x42 masked with 0x20 (0 or 0x20). Callers (all
// direct): 8003563C, 800356E0, 80106490. Time: 3.
void Byte42Bit5_80049F3C(void) {
    g_charge(3);
    G_RETURN(g_read8(G_ARG(0) + 0x42) & 0x20);
}

// 8004A084 (p) -> the byte at p + 0x40, or 1 when p is null. Callers (all direct):
// 8004A0CC, 80110888. Time: 6 for a read, 5 for a null p.
void Byte40OrOne_8004A084(void) {
    uint32_t p = G_ARG(0);
    if (p != 0) {
        g_charge(6);
        G_RETURN(g_read8(p + 0x40));
    } else {
        g_charge(5);
        G_RETURN(1);
    }
}

// 8004AC54 (p, value): stores value at p + 0. r3 is not changed. Callers (all direct):
// 8004A7A8, 8004A8C4. The store that GetField00 (8004AC4C) reads back. Time: 2.
void SetField0_8004AC54(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}

// 8004DB4C (p): stores 0 at the word at p + 0x20. r3 is not changed. No direct caller:
// it is reached through a pointer. Time: 3.
void ClearWord20_8004DB4C(void) {
    g_charge(3);
    g_write32(G_ARG(0) + 0x20, 0);
}

// 8004E5A8 () -> 0x64 (100). Callers (all direct): 8004E65C, 8004ED18. Time: 2.
void Return64_8004E5A8(void) {
    g_charge(2);
    G_RETURN(0x64);
}

// 8004ED5C (p, q): stores q at p + 0xC; then, when q is not null, copies the word at
// q + 0x24 to + 0x6C of the structure that the word at (the word at q + 4) points to.
// The store comes first and the three reads after it, as in the original. r3 is left
// as the original leaves it: p for a null q, else the address of that structure (not a
// result as far as is known: the only direct caller, 80031528, loads r3 again at once).
// GetField0COrZero (8004ED44) reads the word stored first. Time: 3 for a null q, 8
// otherwise.
void SetFieldCAndPassWord24_8004ED5C(void) {
    uint32_t p = G_ARG(0), q = G_ARG(1);
    g_charge(3);
    g_write32(p + 0xC, q);
    if (q == 0)
        return;
    g_charge(5);
    uint32_t link = g_read32(q + 4);
    uint32_t value = g_read32(q + 0x24);
    uint32_t target = g_read32(link);
    g_write32(target + 0x6C, value);
    G_RETURN(target);
}

// 8005856C (p, value) -> 1 when the word at s + 8 equals value, else 0, where s is the
// word at (the word at p + 4). Callers (all direct): 800EE990, 80105FC0. Time: 7.
void ChainWord8Equals_8005856C(void) {
    uint32_t p = G_ARG(0), value = G_ARG(1);
    uint32_t s = g_read32(g_read32(p + 4));
    g_charge(7);
    G_RETURN(g_read32(s + 8) == value ? 1 : 0);
}

// 80058C64 (p) -> 1 when, with s the word at (the word at p + 4), the byte at s + 0x90
// is not 0 and the word at s + 4 equals the word at s + 0x88; else 0. The two words are
// not read when the byte is 0. Callers (all direct): 80031C64, 8003B294, 800EE9A8,
// 800EE9E0, 80105F90. Time: 7 for a zero byte, 11 otherwise (equal or not).
void ChainByte90AndWord4Is88_80058C64(void) {
    uint32_t s = g_read32(g_read32(G_ARG(0) + 4));
    if (g_read8(s + 0x90) == 0) {
        g_charge(7);
        G_RETURN(0);
        return;
    }
    uint32_t a = g_read32(s + 4);
    uint32_t b = g_read32(s + 0x88);
    g_charge(11);
    G_RETURN(a == b ? 1 : 0);
}

// 80058C98 (p) -> 1 when the byte at s + 0x91 is not 0, else 0, where s is the word at
// (the word at p + 4). Callers (all direct): 800EEA10, 80105F7C. Time: 7.
void ChainByte91NonZero_80058C98(void) {
    uint32_t s = g_read32(g_read32(G_ARG(0) + 4));
    g_charge(7);
    G_RETURN(g_read8(s + 0x91) != 0 ? 1 : 0);
}
