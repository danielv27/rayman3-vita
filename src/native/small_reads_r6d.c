// Small leaf functions of 80195168-8019BC80: field reads, constants, a pointer equality
// and a walk along a chain. None calls another function; each charges its blocks as the
// generated code does. Callers named are every direct `bl` site in the binary
// (tools/blocks.py --callers). What the structures read here are is not known.
#include "guest/guest.h"
#include "native.h"

// 80195168 (p) -> the byte at p + 0x24 (zero-extended). Callers: 80194CE4, 80194E58.
// Time 2.
void ReadByte24_80195168(void) {
    g_charge(2);
    G_RETURN(g_read8(G_ARG(0) + 0x24));
}

// 801965F4 (a, b) -> b. Caller: 80195EB4. Time 2.
void ReturnSecondArg_801965F4(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 801965FC (p) -> the word at p. Callers: 801956FC, 80195708. Time 2.
void ReadWord_801965FC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 8019769C () -> 805D6F1C, the address of a global (in .sdata). Caller: 801D1478.
// Time 3.
void Address805D6F1C_8019769C(void) {
    g_charge(3);
    G_RETURN(0x805D6F1C);
}

// 801976A8 () -> 0. Callers: 801D13F0, 801D151C. Time 2.
void ReturnZero_801976A8(void) {
    g_charge(2);
    G_RETURN(0);
}

// 8019B964 (p) -> p + 0x10. Callers: 8019B694, 8019B744, 8019BAA0. Time 2.
void AddressPlus10_8019B964(void) {
    g_charge(2);
    G_RETURN(G_ARG(0) + 0x10);
}

// 8019BC58 (p, target) -> 1 if target is p or is reached from p by following the word
// at +0x2C until 0, else 0 (a singly linked chain; what links it is not known).
// Time: 1 to enter, then per element 2 for the test of 0, 2 for the compare and 1 for
// the step; 2 to return 1 when found, 2 to return 0 at the end of the chain. Callers:
// 801A9AE8, 801AA83C, 801AAA38.
void ChainContains2C_8019BC58(void) {
    uint32_t p = G_ARG(0), target = G_ARG(1);
    unsigned charge = 1;
    for (;;) {
        charge += 2;
        if (p == 0) {
            g_charge(charge + 2);
            G_RETURN(0);
            return;
        }
        charge += 2;
        if (p == target) {
            g_charge(charge + 2);
            G_RETURN(1);
            return;
        }
        charge += 1;
        p = g_read32(p + 0x2C);
    }
}

// 8019BC80 (a, b) -> 1 if a equals b, else 0. Callers: 801AA818, 801AAA14, 801AAC94.
// Time 4.
void WordsEqual_8019BC80(void) {
    g_charge(4);
    G_RETURN(G_ARG(0) == G_ARG(1));
}
