// Functions of round 8 batch d that call nothing: reads of one field, tests of one bit,
// a choice of one word out of four, a return of the second argument, three setters of
// one byte and a bare return. What the structures are is not known unless a comment
// says so; callers named are all direct callers (tools/blocks.py --callers) unless a
// comment says otherwise.
#include "guest/guest.h"
#include "native.h"

enum {
    LIST_TAIL_805D8A68 = 0x805D8A68,  // .sbss (r13 - 0x6518): see list_calls_r8d.c
};

// 800856A8 (p) -> 1 when bit 0x4 of the word at p + 0x28 is set, else 0. Callers:
// 8008218C (in 80081C74), 800868D0 (in 800867E8), 80088E14 (in 80088DB4). Time: 6.
void Flags28_HasBit4_800856A8(void) {
    g_charge(6);
    G_RETURN((g_read32(G_ARG(0) + 0x28) & 0x4) != 0 ? 1 : 0);
}

// 8008E574 (which, p) -> one of the four words at p, chosen by the low byte of which:
// 0 the word at p + 4, 1 at p + 0, 2 at p + 8, 3 at p + 0xC; anything else gives 0.
// (The original compares the byte as a signed number, but a byte is never negative, so
// its branch for a value below 0 cannot be taken.) Next to ReadFieldC_8008E564. Callers:
// 80035184 (in 80035148), 800457C4 (in 800456F8). Time: 8 for 0, 9 for 1, 5 for 2, 9
// for 3, 8 for the rest.
void PickWordOfFour_8008E574(void) {
    uint32_t which = G_ARG(0) & 0xFF, p = G_ARG(1);
    switch (which) {
    case 0:
        g_charge(8);
        G_RETURN(g_read32(p + 4));
        break;
    case 1:
        g_charge(9);
        G_RETURN(g_read32(p + 0));
        break;
    case 2:
        g_charge(5);
        G_RETURN(g_read32(p + 8));
        break;
    case 3:
        g_charge(9);
        G_RETURN(g_read32(p + 0xC));
        break;
    default:
        g_charge(8);
        G_RETURN(0);
        break;
    }
}

// 80090240 () -> the word at 805D8A68: the last object of the list that
// List_PushFront_80090078 and List_Remove_80090140 keep (list_calls_r8d.c), 0 when it
// is empty. Callers: 80037FDC (in 80037FD0), 80038294 (in 80038280). Time: 2.
void List_Tail_80090240(void) {
    g_charge(2);
    G_RETURN(g_read32(LIST_TAIL_805D8A68));
}

// 80092668 (p) -> the word at p + 4. Callers: 80091E68 and 80091ED8 (in 80091DA4),
// 80100F18 (in 80100EBC), 801013F0 and 801014B0 (in 8010106C). Time: 2.
void GetWord4_80092668(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 4));
}

// 80092670 (p) -> the word at p. Callers: 80091E14 and 80091E9C (in 80091DA4), 80100EFC
// (in 80100EBC), 8010137C and 80101428 (in 8010106C). Time: 2.
void GetWord0_80092670(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 800937B0 (p) -> the word at p + 0x30 with all bits but 0x10 cleared (0x10 or 0).
// Callers: 80094838 (in 800947EC), 80095CBC (in 80095C3C). Time: 3.
void Flags30_Bit10_800937B0(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0) + 0x30) & 0x10);
}

// 80094FA0 (p) -> the byte at p + 0x168. Callers: 800943B4 and 80094418 (in 80093EE4).
// Time: 2.
void GetByte168_80094FA0(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x168));
}

// 80094FA8 (p) -> the byte at p + 0x169. Callers: 800943C0 and 80094424 (in 80093EE4).
// Time: 2.
void GetByte169_80094FA8(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x169));
}

// 8009612C (p) -> the word at p + 0x30 with all bits but 0x4 cleared (4 or 0). Beside
// Flags30_Bit2 and its neighbours (flags30_bits83.c). Callers: 80095EA8 (in 80095C3C),
// 80126894 (in 8012688C). Time: 3.
void Flags30_Bit4_8009612C(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0) + 0x30) & 0x4);
}

// 800DE4F8, 800E86C8, 800EB774 (p): each stores the byte 1 at p + 0x18 and leaves r3 as
// it came. Three copies of one function; no `bl` in the game goes to any of them, so
// they are reached through pointers (entries of tables of functions, by the look of
// the code around them: a guess). Time: 3.
void SetByte18ToOne_800DE4F8(void) {
    g_charge(3);
    g_write8(G_ARG(0) + 0x18, 1);
}

void SetByte18ToOne_800E86C8(void) {
    g_charge(3);
    g_write8(G_ARG(0) + 0x18, 1);
}

void SetByte18ToOne_800EB774(void) {
    g_charge(3);
    g_write8(G_ARG(0) + 0x18, 1);
}

// 800EB8E8: a single return instruction, as the functions of empty_functions.c (where
// it belongs). Leaves every register and all memory as they were. No `bl` goes to it:
// it is reached through a pointer. Time: 1.
void Nothing_800EB8E8(void) { g_charge(1); }

// 800EB97C (unused, p) -> p: returns its second argument. All 30 direct callers are in
// 800E9868. (A function that hands back the address it is given, with a first argument
// it ignores, is what C++'s placement `operator new (size, address)` compiles to; that
// reading is a guess.) Time: 2.
void ReturnSecondArgument_800EB97C(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}
