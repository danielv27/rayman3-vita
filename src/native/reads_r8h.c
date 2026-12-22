// Small reads of records of 801A0xxx-801D1xxx: the word at a pointer, that word plus a
// small offset (an address inside the record the pointer names), a word at a fixed
// offset, the second argument handed back, two fixed addresses, and one read that goes
// through another native function. What the records are is not known. Many come in
// groups of the same shapes (801BF114/801BF120/801BF2D0 and 801CDBE4/801CDBF0/801CDDA8,
// for instance), which looks like one piece of generic code built for several types: a
// guess from the shape, nothing in the code says so.
//
// Callers named are all the direct `bl` sites in the binary (tools/blocks.py --callers);
// 801B3240 and 801CF5E0 have none (they are reached through a pointer). All return a
// value in r3 (INT). Every function has one path. Time: what the generated code charges.
#include "guest/guest.h"
#include "native.h"

enum {
    GET_FIELD10_801D932C = 0x801D932C,  // native: GetField10_801D932C (p) -> word at p + 0x10
    ADDRESS_803B5D9C = 0x803B5D9C,      // in .bss; what is there is not known
    ADDRESS_803B625C = 0x803B625C,      // in .bss; what is there is not known
};

// 801A045C (p): the word at p, plus 4. 3 instructions. Callers: 801A037C, 801AA380.
void GetWordPlus4_801A045C(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801A2A70 (unused, x): x, the second argument, as it is (no memory read). The first
// argument is not read. 2 instructions. Callers: 801A2510, 801A2558 (both in 801A24DC).
void ReturnSecondArg_801A2A70(void) {
    g_charge(2);
    G_RETURN(G_ARG(1));
}

// 801A8DEC (p): the word at p. 2 instructions. Callers: 801A8D64, 801A8D7C, 801A9468,
// 801ABE64, 801AD7C8, 801AD86C, 801AD884, 801ADF38, 801ADF9C.
void GetWord_801A8DEC(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801B31B4 (p): the word at p. 2 instructions. Callers: 801B5F8C, 801B5FB0, 801BC00C,
// 801BCC84.
void GetWord_801B31B4(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801B3240 (): the address 803B5D9C (no memory read; no argument is read).
// 3 instructions. No direct caller (called through a pointer).
void Address803B5D9C_801B3240(void) {
    g_charge(3);
    G_RETURN(ADDRESS_803B5D9C);
}

// 801BF114 (p): the word at p, plus 8. 3 instructions. Callers: 801BF0E8, 801BF5FC.
void GetWordPlus8_801BF114(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 8);
}

// 801BF120 (p): the word at p. 2 instructions. Callers: 801BF0D0, 801BF5E4.
void GetWord_801BF120(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801BF2D0 (p): the word at p, plus 4. 3 instructions. Callers: 801BF090, 801BF5A4.
void GetWordPlus4_801BF2D0(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801C569C (p): the word at p + 0x30 (the word 801C5690 clears; both are called from
// 801C0BC8). 2 instructions. Caller: 801C0C08.
void GetField30_801C569C(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 0x30));
}

// 801CDBE4 (p): the word at p, plus 8. 3 instructions. Caller: 801CDBB8.
void GetWordPlus8_801CDBE4(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 8);
}

// 801CDBF0 (p): the word at p. 2 instructions. Callers: 801CDB94, 801CDBAC, 801CEA58.
void GetWord_801CDBF0(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801CDBF8 (p): the word at p. 2 instructions. Caller: 801CDBA0.
void GetWord_801CDBF8(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0)));
}

// 801CDDA8 (p): the word at p, plus 4. 3 instructions. Caller: 801CDB60.
void GetWordPlus4_801CDDA8(void) {
    g_charge(3);
    G_RETURN(g_read32(G_ARG(0)) + 4);
}

// 801CDEF4 (p): the word at p + 8. 2 instructions. Caller: 801CDAC8.
void GetField8_801CDEF4(void) {
    g_charge(2);
    G_RETURN(g_read32(G_ARG(0) + 8));
}

// 801CF5E0 (): the address 803B625C (no memory read; no argument is read).
// 3 instructions. No direct caller (called through a pointer).
void Address803B625C_801CF5E0(void) {
    g_charge(3);
    G_RETURN(ADDRESS_803B625C);
}

// 801D1FA4 (p) -> GetField10_801D932C (q) as it comes, where q is the word at p + 0x18:
// so the word at q + 0x10. The call is made whatever q is. Frame 0x10, as the
// original's: back chain and return address, r1 at the frame during the call.
// Time: 5 before the call, 5 after it
// (four instructions, one of them the restore of the link register, which counts 2);
// the callee passes its own 2. Caller: 801C5F1C (in 801C56A4).
void Field18Field10_801D1FA4(void) {
    uint32_t p = G_ARG(0);
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    g_charge(5);
    g_set_gpr(3, g_read32(p + 0x18));
    g_call(GET_FIELD10_801D932C);
    g_set_gpr(1, sp);
    g_charge(5);
}
