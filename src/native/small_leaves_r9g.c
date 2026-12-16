// Leaves of round 9 batch g, 801A1BB0-801A94B8: one-word readers, readers through a
// pointer, word copies, a store, and one fixed address. None calls another function
// and none has a float instruction; each runs one path (801A769C two, of equal time).
//
// They sit in groups next to the functions that call them (801A24DC/801A31B0/801A3404,
// 801A3AAC/801A46C0, 801A8798/801AD8B8, 801A8C60/801AD758, 801A9414/801ADD88), each
// group a reader of +8, a reader of +0, a reader of (+0) + 4 or + 8, a copy of a word
// and a copy through a pointer: the shape of small accessors of iterators and handles
// over linked records (801A3AAC walks an ordered tree whose end node is 80238FC8, as
// in list_calls_r3d.c, and reads each node's key through 801A4040). What the records
// are is not known; only the offsets are. Callers named are every direct `bl` site in
// the binary (tools/blocks.py --callers).
//
// The copies and the store leave r3 as it came (VOID); the readers return in r3 (INT).
#include "guest/guest.h"
#include "native.h"

enum {
    RECORD_803B5A6C = 0x803B5A6C,  // .data: the record 801A4B24 hands out (not known)
};

// 801A1BB0 (p) -> the word at p + 4. 53 callers, in 801AF4D4-801B30EC, 801BB3FC-801BB928
// and 801CCA78-801CCBB0; the first of them compares the result with 4, so +4 holds a
// kind. Time: 2.
void ReadWord4_801A1BB0(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 4));
}

// 801A2734 (p) -> the word at p. Callers: 801A24DC (two), 801A31B0 (two), 801A3404.
// Time: 2.
void ReadWord_801A2734(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801A2A58 (dst, src): the word at dst = the word at (the word at src). Callers:
// 801A24DC (two), 801A31B0 (two), 801A3404. Time: 4.
void CopyThroughPointer_801A2A58(void) {
    uint32_t pointer = g_read32(G_ARG(1));
    g_charge(4);
    g_write32(G_ARG(0), g_read32(pointer));
}

// 801A2A68 (p) -> the word at p + 8. Callers: 801A24DC, 801A31B0. Time: 2.
void ReadWord8_801A2A68(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 801A3CF8 (p) -> (the word at p) + 8. Callers: 801A3AAC, 801A46C0. Time: 3.
void ReadWordPlus8_801A3CF8(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 8);
}

// 801A3D04 (p) -> the word at p. Callers: 801A3AAC (two), 801A46C0 (two). Time: 2.
void ReadWord_801A3D04(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801A3D0C (p) -> the word at p. Callers: 801A3AAC, 801A46C0. Time: 2.
void ReadWord_801A3D0C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801A3EE0 (p) -> (the word at p) + 4. Callers: 801A3AAC, 801A46C0. Time: 3.
void ReadWordPlus4_801A3EE0(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801A401C (dst, src): the word at dst = the word at src. Callers: 801A3AAC, 801A46C0.
// Time: 3.
void CopyWord_801A401C(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801A4028 (dst, src): the word at dst = the word at (the word at src). Callers:
// 801A3AAC (two), 801A46C0 (two). Time: 4.
void CopyThroughPointer_801A4028(void) {
    uint32_t pointer = g_read32(G_ARG(1));
    g_charge(4);
    g_write32(G_ARG(0), g_read32(pointer));
}

// 801A4038 (p) -> the word at p + 8. Callers: 801A3AAC, 801A46C0; both test the result
// against 0 first. Time: 2.
void ReadWord8_801A4038(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 801A4040 (a, b) -> b. The first argument is not read. Callers: 801A3AAC (two), which
// pass a temporary as a and a tree node's +0x10 as b and read the word at the result.
// Time: 2.
void ReturnSecond_801A4040(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 801A4B24 () -> 803B5A6C. No direct call in the binary: it is reached through a
// pointer (the recorded runs call it). Time: 3.
void Address803B5A6C_801A4B24(void) {
    g_charge(3);
    G_RETURN(RECORD_803B5A6C);
}

// 801A7640 (p) -> the word at (the word at p) + 0xC. Caller: 801A68AC. Time: 3.
void ReadWordC_OfWord_801A7640(void) {
    uint32_t q = g_read32(G_ARG(0));
    g_charge(3);
    G_RETURN(g_read32(q + 0xC));
}

// 801A769C (p) -> the word at (the word at p) + 0xC, or 0 when the word at p is null.
// Callers: 801A4B30, 801A68AC. Time: 5 on both paths.
void ReadWordC_OfWordOrZero_801A769C(void) {
    uint32_t q = g_read32(G_ARG(0));
    g_charge(5);
    if (q == 0) {
        G_RETURN(0);
        return;
    }
    G_RETURN(g_read32(q + 0xC));
}

// 801A8918 (p) -> (the word at p) + 8. Callers: 801A8798, 801AD8B8 (two). Time: 3.
void ReadWordPlus8_801A8918(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 8);
}

// 801A8924 (p) -> the word at p. Callers: 801A8798 (two), 801A9128, 801AD8B8 (three),
// 801ADD88. Time: 2.
void ReadWord_801A8924(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801A892C (p) -> the word at p. Callers: 801A8798, 801AD8B8 (two). Time: 2.
void ReadWord_801A892C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801A8B00 (p) -> (the word at p) + 4. Callers: 801A8798, 801AD8B8 (four). Time: 3.
void ReadWordPlus4_801A8B00(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801A8C3C (dst, src): the word at dst = the word at src. Callers: 801A8798, 801A9128,
// 801ADD88. Time: 3.
void CopyWord_801A8C3C(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801A8C48 (dst, src): the word at dst = the word at (the word at src). Callers:
// 801A8798 (two), 801A9128, 801ADD88. Time: 4.
void CopyThroughPointer_801A8C48(void) {
    uint32_t pointer = g_read32(G_ARG(1));
    g_charge(4);
    g_write32(G_ARG(0), g_read32(pointer));
}

// 801A8C58 (p) -> the word at p + 8. Callers: 801A8798, 801AD8B8. Time: 2.
void ReadWord8_801A8C58(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 801A8DE0 (p) -> (the word at p) + 8. Callers: 801A8C60, 801AD758 (two). Time: 3.
void ReadWordPlus8_801A8DE0(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 8);
}

// 801A8DF4 (p) -> the word at p. Callers: 801A8C60, 801AD758 (two). Time: 2.
void ReadWord_801A8DF4(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801A8FC8 (p) -> (the word at p) + 4. Callers: 801A8C60, 801ABE38, 801AD758 (four).
// Time: 3.
void ReadWordPlus4_801A8FC8(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801A8FD4 (dst, src): the word at dst = the word at src. Callers: 801A8C60, 801ABC14
// (two), 801ABE38. Time: 3.
void CopyWord_801A8FD4(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801A9104 (dst, src): the word at dst = the word at src. Callers: 801A8C60, 801A9414,
// 801ADD88 (two). Time: 3.
void CopyWord_801A9104(void) {
    g_charge(3);
    g_write32(G_ARG(0), g_read32(G_ARG(1)));
}

// 801A9110 (dst, src): the word at dst = the word at (the word at src). Callers:
// 801A8C60 (two), 801A9414, 801ABE38, 801ADD88 (two). Time: 4.
void CopyThroughPointer_801A9110(void) {
    uint32_t pointer = g_read32(G_ARG(1));
    g_charge(4);
    g_write32(G_ARG(0), g_read32(pointer));
}

// 801A9120 (p) -> the word at p + 8. Callers: 801A8C60, 801AD758. Time: 2.
void ReadWord8_801A9120(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 801A94B8 (p, value): the word at p = value. Callers: 801A9414, 801ADD88 (two).
// Time: 2.
void StoreWord_801A94B8(void) {
    g_charge(2);
    g_write32(G_ARG(0), G_ARG(1));
}
