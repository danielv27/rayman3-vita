// Functions of 8008C1C0-8009C120 that call nothing: a global getter and setters, four
// functions that return 0, a list unlink by key and a reset of a table's flags. What the
// globals and records are is not known unless a comment says so; the names say what is
// read and written. Callers named are all the direct callers (tools/blocks.py --callers).
//
// Time: each block as the generated code charges it (tools/blocks.py).
#include "guest/guest.h"
#include "native.h"

enum {
    BYTE_805D85B5 = 0x805D85B5,   // r13 - 0x69CB
    WORD_805D8A58 = 0x805D8A58,   // r13 - 0x6528
    HALF_805D8AB0 = 0x805D8AB0,   // r13 - 0x64D0: the number of entries of TABLE_80436B34
    HALF_805D8AB2 = 0x805D8AB2,   // r13 - 0x64CE
    BYTE_805D8B08 = 0x805D8B08,   // r13 - 0x6478
    WORD_805D8B10 = 0x805D8B10,   // r13 - 0x6470
    WORD_805D8B5C = 0x805D8B5C,   // r13 - 0x6424
    WORD_805D8B80 = 0x805D8B80,   // r13 - 0x6400
    WORD_805D8B84 = 0x805D8B84,   // r13 - 0x63FC
    WORD_805D8BA0 = 0x805D8BA0,   // r13 - 0x63E0
    TABLE_80436B34 = 0x80436B34,  // object addresses, one word each
};

// 8008C1C0 () -> the word at 805D8A58. Caller: 800EC814 (in 800EC780). Time: 2.
void GetWord805D8A58_8008C1C0(void) {
    g_charge(2);
    G_RETURN(g_read32(WORD_805D8A58));
}

// 8008EC04 (list, key): unlinks every node whose byte at +0x12 equals the low byte of
// key from a singly linked list (next pointer at node + 0) whose head is the word at
// list + 4 and whose tail is the word at list + 8. An unlinked node's own next pointer
// is left as it was, and the walk goes on from it. When an unlinked node was the last
// (its next is 0), the tail becomes the node before it (0 when there is none). Keys
// compare unsigned as bytes. r3 is left as it came. Caller: 8008EB70 (in 8008EB54).
// Time: 4, then 2 for each test of the node pointer; per node 3, and for a match 2
// and 3 (a node before it) or 2 (none), then 3, and 2 when it was the last, then 1;
// for no match 1 + 1; 1 at the end.
void ListUnlinkByByte12_8008EC04(void) {
    uint32_t list = G_ARG(0);
    uint32_t key = G_ARG(1) & 0xFF;
    g_charge(4);
    uint32_t node = g_read32(list + 4);
    uint32_t before = 0;
    for (;;) {
        g_charge(2);
        if (node == 0)
            break;
        g_charge(3);
        if (g_read8(node + 0x12) == key) {
            g_charge(2);
            if (before != 0) {
                g_charge(3);
                g_write32(before, g_read32(node));
            } else {
                g_charge(2);
                g_write32(list + 4, g_read32(node));
            }
            g_charge(3);
            if (g_read32(node) == 0) {
                g_charge(2);
                g_write32(list + 8, before);
            }
        } else {
            g_charge(1);
            before = node;
        }
        g_charge(1);
        node = g_read32(node);
    }
    g_charge(1);
}

// 80096160 () -> r3 as below: for each of the first n words of the table at 80436B34, n
// being the signed halfword at 805D8AB0 (read again before each step), clears bits
// 0x21 of the word at (that word) + 0x30; then the halfwords at 805D8AB0 and 805D8AB2
// and the byte at 805D8B08 are set to 0 (in the order 805D8AB0, 805D8B08, 805D8AB2).
// r3 is left at the count of entries done, sign-extended from its low halfword, as the
// original leaves it. Callers: 8003BBA8 (in 8003BA34), 8003C690 (in 8003C624).
// Time: 5 and 4, then 6 per entry (the loop is charged per pass), 5.
void ClearTableFlags21_80096160(void) {
    g_charge(5 + 4);
    uint32_t i = 0;
    while ((int32_t)(int16_t)i < (int32_t)(int16_t)g_read16(HALF_805D8AB0)) {
        g_charge(6);
        uint32_t obj = g_read32(TABLE_80436B34 + 4 * i);
        i++;
        g_write32(obj + 0x30, g_read32(obj + 0x30) & 0xFFFFFFDEu);
    }
    g_charge(5);
    g_write16(HALF_805D8AB0, 0);
    g_write8(BYTE_805D8B08, 0);
    g_write16(HALF_805D8AB2, 0);
    G_RETURN((int32_t)(int16_t)i);
}

// 800969A4 (value): the word at 805D8B10 = value, or 0 when value is -1. r3 is left as
// it came. Caller: 8003B6E4 (in 8003B6C4). Time: 5 for -1, 6 otherwise.
void SetWord805D8B10_800969A4(void) {
    uint32_t value = G_ARG(0);
    g_charge(3);
    uint32_t stored = value + 1;
    if ((int32_t)value != -1) {
        g_charge(1);
        stored = value;
    }
    g_charge(2);
    g_write32(WORD_805D8B10, stored);
}

// 800973E4 () -> 0. Caller: 8009DE78 (in 8009DE54). Time: 2.
void ReturnZero_800973E4(void) {
    g_charge(2);
    G_RETURN(0);
}

// 800973EC (value): the word at 805D8B5C = value. r3 is left as it came. Callers:
// 800636BC (in 8006353C), 80063E98, 8006439C, 80064544, 80064578, 80064654 (in
// 80063BBC), 80068840 (in 80068820), 800688B8 (in 800688A8), 80154CB8 (in 80154C80).
// Time: 2.
void SetWord805D8B5C_800973EC(void) {
    g_charge(2);
    g_write32(WORD_805D8B5C, G_ARG(0));
}

// 800996F8 (value): the word at 805D8BA0 = value, then the byte at 805D85B5 = 5 (a state
// number, perhaps; a guess from 80099708 and 80099720 setting 6 and 8 there). r3 is
// left as it came. Caller: 8009DBA0 (in 8009DB70). Time: 4.
void SetWord805D8BA0State5_800996F8(void) {
    g_charge(4);
    g_write32(WORD_805D8BA0, G_ARG(0));
    g_write8(BYTE_805D85B5, 5);
}

// 80099708 (value): the byte at 805D85B5 = 6, the word at 805D8BA0 = value and the word
// at 805D8B80 = 0, in that order. r3 is left as it came. Callers: 80063854 (in
// 80063844), 800688C0 (in 800688A8). Time: 6.
void SetWord805D8BA0State6_80099708(void) {
    g_charge(6);
    g_write8(BYTE_805D85B5, 6);
    g_write32(WORD_805D8BA0, G_ARG(0));
    g_write32(WORD_805D8B80, 0);
}

// 80099720 (value): the byte at 805D85B5 = 8, the word at 805D8BA0 = value and the word
// at 805D8B84 = 0, in that order. r3 is left as it came. Caller: 80063890 (in
// 80063870). Time: 6.
void SetWord805D8BA0State8_80099720(void) {
    g_charge(6);
    g_write8(BYTE_805D85B5, 8);
    g_write32(WORD_805D8BA0, G_ARG(0));
    g_write32(WORD_805D8B84, 0);
}

// 8009C110 () -> 0. Caller: 80054428 (in 800543F8). Time: 2.
void ReturnZero_8009C110(void) {
    g_charge(2);
    G_RETURN(0);
}

// 8009C118 () -> 0. Callers: 80053E40 (in 80053E20), 80053F10 (in 80053EFC), 80054414
// (in 800543F8), 8009E578 (in 8009E55C), 8009E6E4 (in 8009E6C8). Time: 2.
void ReturnZero_8009C118(void) {
    g_charge(2);
    G_RETURN(0);
}

// 8009C120 () -> 0. Callers: 8009DF50, 8009DFB8 (in 8009DEC8). Time: 2.
void ReturnZero_8009C120(void) {
    g_charge(2);
    G_RETURN(0);
}
