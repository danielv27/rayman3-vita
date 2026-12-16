// Functions of 8004D588-80064A74 that call nothing: a search of a list by key, setters
// and getters of single globals, clears of global tables and a conversion of three
// global words into bytes. What the tables and globals are for is not known unless a
// comment says so; the names say what is read and written. Callers named are all the
// direct callers (tools/blocks.py --callers).
//
// Time: each block as the generated code charges it (tools/blocks.py).
#include "guest/guest.h"
#include "native.h"

enum {
    TABLE_803F2EA8 = 0x803F2EA8,  // a global area; 80053C70, 80053594 and 8006012C use parts
    TABLE_80427B98 = 0x80427B98,  // records of 0x250 bytes (80061ABC, 80063B94)
    AREA_8042CE78 = 0x8042CE78,   // 20 words cleared by 8005F450
    AREA_8042CEC8 = 0x8042CEC8,   // 12 words cleared by 8005F450
    BYTES_805D7304 = 0x805D7304,  // three bytes written by 8006012C (r13 - 0x7C7C)
    WORD_805D71C0 = 0x805D71C0,   // r13 - 0x7DC0
    WORD_805D71C8 = 0x805D71C8,   // r13 - 0x7DB8
    BYTE_805D8778 = 0x805D8778,   // r13 - 0x6808
    BYTE_805D8779 = 0x805D8779,   // r13 - 0x6807
    BYTE_805D877A = 0x805D877A,   // r13 - 0x6806
    BYTE_805D877F = 0x805D877F,   // r13 - 0x6801
    WORD_805D8814 = 0x805D8814,   // r13 - 0x676C
    WORD_805D88E0 = 0x805D88E0,   // r13 - 0x66A0
    WORD_805D8910 = 0x805D8910,   // r13 - 0x6670
};

// 8004D588 (p, key) -> i: the list is the word at p (none when p is null), its count
// the word at list + 8, its first node the word at list + 0 and each node's next the
// word at node + 0. The nodes are walked from the first; at the first node whose word
// at + 0xC equals key (all 32 bits) the result is count - 1 - n, n being the node's
// position (0 for the first); -1 when p or the list is null or no node matches. So it
// counts positions from the end of the list. Callers: 80114650 (in 80114634), 80114684
// (in 80114668). Time: 4 for a null p, 7 for a null list; else 9, then 7 for each node
// that does not match, then 8 for a match or 4 at the end of the list.
void ListPositionFromEndOfKey_8004D588(void) {
    uint32_t p = G_ARG(0), key = G_ARG(1);
    g_charge(2);
    if (p == 0) {
        g_charge(2);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    g_charge(3);
    uint32_t list = g_read32(p);
    if (list == 0) {
        g_charge(2);
        G_RETURN(0xFFFFFFFFu);
        return;
    }
    g_charge(4);
    uint32_t count = g_read32(list + 8);
    uint32_t n = 0;
    uint32_t node = g_read32(list);
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(3);
        if (key == g_read32(node + 0xC)) {
            g_charge(3);
            G_RETURN(count - n - 1);
            return;
        }
        g_charge(2);
        node = g_read32(node);
        n++;
    }
    g_charge(2);
    G_RETURN(0xFFFFFFFFu);
}

// 8004EE88 (p, i, value): for i 0 or 1 (compared signed), the word at r + 0x44 + 4 * i =
// value, r being the word at (the word at p + 4) + 4. Other i do nothing. r3 is left at
// p for those, at r after the store. Caller: 80123EFC (in 80123E1C). Time: 2 for i of 2
// and above, 4 for i below 0, 10 for a store.
void SetWord44OfField04_04_8004EE88(void) {
    uint32_t p = G_ARG(0), value = G_ARG(2);
    int32_t i = (int32_t)G_ARG(1);
    g_charge(2);
    if (i >= 2)
        return;
    g_charge(2);
    if (i < 0)
        return;
    g_charge(6);
    uint32_t q = g_read32(p + 4);
    uint32_t r = g_read32(q + 4);
    g_write32(r + ((uint32_t)i << 2) + 0x44, value);
    G_RETURN(r);
}

// 80053594 (value): the word at 803F3A18 (803F2EA8 + 0xB70) = value. r3 is unchanged.
// Callers: 80053540 (in 80053528), 80127374 (in 8012723C). Time: 4.
void SetWord803F3A18_80053594(void) {
    g_charge(4);
    g_write32(TABLE_803F2EA8 + 0xB70, G_ARG(0));
}

// 80053BF8 () -> 0. Caller: 8003C3C8 (in 8003C160). Time: 2.
void ReturnZero_80053BF8(void) {
    g_charge(2);
    G_RETURN(0);
}

// 80053C00 () -> 0. (The code after its return, 80053C08, is another function: a
// comparison of two words, not part of this one.) Caller: 8003C3B0 (in 8003C160).
// Time: 2.
void ReturnZero_80053C00(void) {
    g_charge(2);
    G_RETURN(0);
}

// 80053C70 (): the first word of each of the 100 records of 0x18 bytes from 803F30B0
// (803F2EA8 + 0x208) = 0, in order, then the word at 803F3A10 (803F2EA8 + 0xB68) = 0.
// r3 is left at 803F2EA8. Caller: 80053F0C (in 80053EFC). Time: one path, 133: 8, two
// passes of an unrolled loop of 48 stores at 51 each, 6, four passes of 3, 5.
void ClearRecords803F30B0_80053C70(void) {
    g_charge(8 + 2 * 51 + 6 + 4 * 3 + 5);
    uint32_t record = TABLE_803F2EA8 + 0x208;
    for (int n = 0; n < 100; n++, record += 0x18)
        g_write32(record, 0);
    g_write32(TABLE_803F2EA8 + 0xB68, 0);
    G_RETURN(TABLE_803F2EA8);
}

// 80054480 (a, b, c, p): the byte at p (the fourth argument) = 0. r3 is unchanged.
// Caller: 8003C4A4 (in 8003C160). Time: 3.
void ClearByteOfArg4_80054480(void) {
    g_charge(3);
    g_write8(G_ARG(3), 0);
}

// 8005E9A4 (value): the byte at 805D8778 = value. r3 is unchanged. Callers: 80032270
// (in 80032234), 800326BC (in 80032688), 8005EDF8 (in 8005EDD4). Time: 2.
void SetByte805D8778_8005E9A4(void) {
    g_charge(2);
    g_write8(BYTE_805D8778, (uint8_t)G_ARG(0));
}

// 8005E9B4 (): the byte at 805D8779 = 0. r3 is unchanged. Caller: 8012286C (in
// 80122858). Time: 3.
void ClearByte805D8779_8005E9B4(void) {
    g_charge(3);
    g_write8(BYTE_805D8779, 0);
}

// 8005E9C0 (value): the byte at 805D877A = value. r3 is unchanged. Callers: 8005ED84
// (in 8005ED68), 8005F330 (in 8005F320). Time: 2.
void SetByte805D877A_8005E9C0(void) {
    g_charge(2);
    g_write8(BYTE_805D877A, (uint8_t)G_ARG(0));
}

// 8005E9C8 () -> the byte at 805D877A (zero-extended). Callers: 8005F400 (in 8005F348),
// 80106954 (in 80106938). Time: 2.
void GetByte805D877A_8005E9C8(void) {
    g_charge(2);
    G_RETURN(g_read8(BYTE_805D877A));
}

// 8005E9E0 (value): the byte at 805D877F = value. r3 is unchanged. Caller: 80046610 (in
// 800465FC). Time: 2.
void SetByte805D877F_8005E9E0(void) {
    g_charge(2);
    g_write8(BYTE_805D877F, (uint8_t)G_ARG(0));
}

// 8005F450 (): clears a state: the 20 words from 8042CE78 and the 12 words from
// 8042CEC8 (stored interleaved, in the original's order), the words at 805D886C,
// 805D8870, 805D8878, 805D887C, 805D885C, 805D8854, 805D8858, 805D8888, 805D88C0 and
// 805D88BC and the bytes at 805D8950 and 805D8951 = 0, and the word at 805D71C0 = 1. The
// words at 805D8854-805D887C are the ones 8005F724 and 8005F7D0 save and restore. r3 is
// left at 8042CEC8. Callers: 80060708 (in 800606E4), 8006229C (in 8006228C), 800622F0
// (in 800622D4). Time: 51.
void ResetState8042CE78_8005F450(void) {
    uint32_t a = AREA_8042CE78, b = AREA_8042CEC8;
    g_charge(51);
    for (uint32_t off = 0; off <= 0x20; off += 4)
        g_write32(a + off, 0);
    g_write32(b, 0);
    for (uint32_t off = 0x24; off <= 0x48; off += 4) {
        g_write32(a + off, 0);
        g_write32(b + off - 0x20, 0);
    }
    g_write32(a + 0x4C, 0);
    g_write32(0x805D886C, 0);
    g_write32(0x805D8870, 0);
    g_write32(0x805D8878, 0);
    g_write32(0x805D887C, 0);
    g_write32(0x805D885C, 0);
    g_write32(0x805D8854, 0);
    g_write32(0x805D8858, 0);
    g_write32(0x805D8888, 0);
    g_write32(WORD_805D71C0, 1);
    g_write8(0x805D8950, 0);
    g_write32(b + 0x2C, 0);
    g_write32(0x805D88C0, 0);
    g_write32(0x805D88BC, 0);
    g_write8(0x805D8951, 0);
    G_RETURN(AREA_8042CEC8);
}

// mulhw: the high word of the signed 64-bit product.
static int32_t mulhw(int32_t a, int32_t b) {
    return (int32_t)(uint32_t)((uint64_t)((int64_t)a * b) >> 32);
}

// One step of 8006012C: ((v + 6) * 10) / 127, signed, rounded toward zero, as the
// compiler's multiply by 0x81020409, add, shift by 6 and add of the sign bit. *sign gets
// the sign bit (the value r3 holds after the last step).
static uint32_t scaled_by_10_over_127(uint32_t v, uint32_t *sign) {
    int32_t times = (int32_t)((v + 6) * 10u);
    int32_t high = mulhw((int32_t)0x81020409u, times);
    int32_t shifted = (int32_t)((uint32_t)high + (uint32_t)times) >> 6;
    *sign = (uint32_t)shifted >> 31;
    return (uint32_t)shifted + *sign;
}

// 8006012C (): the bytes at 805D7304, 805D7305 and 805D7306 = ((w + 6) * 10) / 127
// (signed, toward zero; the low byte stored) for w the words at 803F3A30, 803F3A28 and
// 803F3A2C (803F2EA8 + 0xB88, + 0xB80, + 0xB84). Read in that order, the first two
// before the first byte is stored. Perhaps settings of 0-121 made into 0-100 (a guess).
// r3 is left at the sign bit of the last quotient. Caller: 800630E8 (in 800630B0).
// Time: 51.
void ScaleSettingsToBytes_8006012C(void) {
    uint32_t base = TABLE_803F2EA8, sign;
    g_charge(51);
    uint32_t w0 = g_read32(base + 0xB88);
    uint32_t w1 = g_read32(base + 0xB80);
    uint32_t b0 = scaled_by_10_over_127(w0, &sign);
    uint32_t b1 = scaled_by_10_over_127(w1, &sign);
    g_write8(BYTES_805D7304, (uint8_t)b0);
    g_write8(BYTES_805D7304 + 1, (uint8_t)b1);
    uint32_t w2 = g_read32(base + 0xB84);
    uint32_t b2 = scaled_by_10_over_127(w2, &sign);
    g_write8(BYTES_805D7304 + 2, (uint8_t)b2);
    G_RETURN(sign);
}

// 80061ABC (): the byte at e + 0x238 = the low byte of the word at 805D71C8, e being
// record (the word at 805D88E0) of the table of 0x250-byte records at 80427B98 (read in
// that order). r3 is left at e. Caller: 800630D8 (in 800630B0). Time: 10.
void SetRecordByte238_80061ABC(void) {
    g_charge(10);
    uint32_t index = g_read32(WORD_805D88E0);
    uint32_t value = g_read32(WORD_805D71C8);
    uint32_t e = TABLE_80427B98 + index * 0x250;
    g_write8(e + 0x238, (uint8_t)value);
    G_RETURN(e);
}

// 80063B94 (): the words at e + 0x244, + 0x248 and + 0x24C = 0, e being record (the word
// at 805D8910) of the table of 0x250-byte records at 80427B98. r3 is left at e. Callers:
// 80063888 (in 80063870), 80063C3C, 80063D04, 80063D5C, 80063E5C (in 80063BBC).
// Time: 12.
void ClearRecordWords244_80063B94(void) {
    g_charge(12);
    uint32_t e = TABLE_80427B98 + g_read32(WORD_805D8910) * 0x250;
    g_write32(e + 0x244, 0);
    g_write32(e + 0x248, 0);
    g_write32(e + 0x24C, 0);
    G_RETURN(e);
}

// 80064968 () -> the low byte of the word at 805D8814 (the whole word is read). Caller:
// 800618E8 (in 8006183C). Time: 3.
void GetLowByteOfWord805D8814_80064968(void) {
    g_charge(3);
    G_RETURN(g_read32(WORD_805D8814) & 0xFF);
}

// 80064A74 (): does nothing. Caller: 8006353C (a case block of a switch in a larger
// function). Time: 1.
void Nothing_80064A74(void) {
    g_charge(1);
}
