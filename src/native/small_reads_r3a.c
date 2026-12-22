// Small reads, round 3 of decision 0004 (batch r3a): a global halfword, fields reached
// through one or more pointers, and two that pass a pointer chain to a function that is
// already native. What the structures are is not known unless a comment says so.
#include "guest/guest.h"
#include "native.h"

enum {
    HALF_805D8410 = 0x805D8410,                // .sbss, r13-relative
    GET_FIELD7C = 0x80041FE8,                  // GetField7C_80041FE8
    TABLE5D8_ENTRY_ADDRESS = 0x80043CA0,       // Table5D8_EntryAddress
    WORD_TABLE_802593E8_IS_ZERO = 0x8006F5A8,  // WordTable802593E8_IsZero
};

// The original's 0x10-byte stack frame of the three functions here that call (docs/
// NATIVE.md, "The stack frame"): the back chain at sp - 0x10, g_lr() at sp + 4, no saved
// register; r1 lowered to the frame. Returns the caller's sp.
static uint32_t enter_frame_10(void) {
    uint32_t sp = g_gpr(1);
    g_write32(sp - 0x10, sp);
    g_write32(sp + 4, g_lr());
    g_set_gpr(1, sp - 0x10);
    return sp;
}

// 8000FAB8: returns the signed halfword at 805D8410, sign-extended. Takes nothing.
void GetS16_805D8410(void) {
    g_charge(2);
    G_RETURN((int32_t)(int16_t)g_read16(HALF_805D8410));
}

// 8003AE94: takes a pointer (r3) and returns the byte at +0x1E of the structure its word
// at +4 points to, zero-extended.
void GetField04Byte1E_8003AE94(void) {
    g_charge(3);
    G_RETURN(g_read8(g_read32(G_ARG(0) + 4) + 0x1E));
}

// 8003AF68: follows r3 -> word at +4 -> word at +0 -> word at +4. If that last word is
// 0, returns 0; otherwise returns GetField7C_80041FE8 of it (its word at +0x7C), passed
// on as it comes.
// Time: 8 to the test; then 2 + 5 (null), or 1 before the call and 5 after it.
// Frame 0x10 bytes (on both paths): the back chain and the return address.
void ChainGetField7C_8003AF68(void) {
    uint32_t sp = enter_frame_10();
    uint32_t p = g_read32(g_read32(g_read32(G_ARG(0) + 4)) + 4);
    if (p == 0) {
        g_charge(8 + 2 + 5);
        g_set_gpr(1, sp);
        G_RETURN(0);
        return;
    }
    g_charge(8 + 1);
    g_set_gpr(3, p);
    g_call(GET_FIELD7C);
    g_set_gpr(1, sp);
    g_charge(5);
}

// 80043CD0: takes an index (r3), passes it on unchanged to Table5D8_EntryAddress (which
// gives the address of 16-byte entry r3 of the table that the word at 803E81E4 points
// to, or 0 when r3 is outside 0..4) and returns the word at the address it gives. The
// read happens even for 0, as in the original (address 0 is outside RAM: both get 0). Time: 4 before the call, 6 after.
// Frame 0x10 bytes: the back chain and the return address.
void Table5D8_EntryWord0_80043CD0(void) {
    uint32_t sp = enter_frame_10();
    g_charge(4);
    g_call(TABLE5D8_ENTRY_ADDRESS);
    g_set_gpr(1, sp);
    g_charge(6);
    G_RETURN(g_read32(g_gpr(3)));
}

// 8006FF90: takes a pointer (r3) to a record that starts with an unsigned halfword kind.
// For kind 0x10, passes the signed halfword at +2 to WordTable802593E8_IsZero and
// returns its result sign-extended from 16 bits; for any other kind returns -1.
// Time: 6 to the test; then 1 + 6 (other kinds), or 2 before the call and 2 + 6 after.
// Frame 0x10 bytes (on both paths): the back chain and the return address.
void Kind10_WordTableIsZero_8006FF90(void) {
    uint32_t record = G_ARG(0);
    uint32_t sp = enter_frame_10();
    if (g_read16(record) != 0x10) {
        g_charge(6 + 1 + 6);
        g_set_gpr(1, sp);
        G_RETURN(-1);
        return;
    }
    g_charge(6 + 2);
    g_set_gpr(3, (uint32_t)(int32_t)(int16_t)g_read16(record + 2));
    g_call(WORD_TABLE_802593E8_IS_ZERO);
    g_set_gpr(1, sp);
    g_charge(2 + 6);
    G_RETURN((int32_t)(int16_t)g_gpr(3));
}
