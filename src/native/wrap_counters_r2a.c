// Two byte counters that count up and wrap to 0, kept in a structure reached from the
// argument through two pointers: p -> word at +0x04 -> word at +0x00 -> the structure.
// The first counter is the byte at +0x157 with its limit at +0x156; the second is the
// byte at +0x16B with its limit at +0x16A. What the structure and the counters are is not
// established.
//
// Originals: 800472D8 (17 instructions), 80047374 (17), next to each other in the code.
// Neither calls another function. Both leave scratch values in r3; their only callers
// (8003B068 and 800944A0, found by scanning main.dol for branches to them) set r3 again
// before reading it, so they are listed as VOID.
#include "guest/guest.h"
#include "native.h"

// Finds the structure: 0 if p is null or the pointer at *(p + 4) is null. `charge` is
// set to the time the original takes when it returns there.
static uint32_t counter_owner(uint32_t p, unsigned *charge) {
    if (p == 0) {
        *charge = 2;
        return 0;
    }
    uint32_t owner = g_read32(g_read32(p + 0x04));
    *charge = 6;
    return owner;
}

// 800472D8: (p): adds 1 to the byte at +0x157; if the new value, read as signed, is not
// less than the unsigned byte at +0x156, sets it to 0. Nothing happens when p or the
// structure pointer is null. Returns nothing.
void WrapCounter157_Step(void) {
    unsigned charge;
    uint32_t owner = counter_owner(G_ARG(0), &charge);
    if (owner == 0) {
        g_charge(charge);
        return;
    }
    uint8_t value = (uint8_t)(g_read8(owner + 0x157) + 1);
    g_write8(owner + 0x157, value);
    bool wrap = (int32_t)(int8_t)value >= (int32_t)g_read8(owner + 0x156);
    g_charge(wrap ? 17 : 14);
    if (wrap)
        g_write8(owner + 0x157, 0);
}

// 80047374: (p): adds 1 to the byte at +0x16B; if the new value, read as signed, equals
// the unsigned byte at +0x16A, sets it to 0. Nothing happens when p or the structure
// pointer is null. Returns nothing.
void WrapCounter16B_Step(void) {
    unsigned charge;
    uint32_t owner = counter_owner(G_ARG(0), &charge);
    if (owner == 0) {
        g_charge(charge);
        return;
    }
    uint8_t value = (uint8_t)(g_read8(owner + 0x16B) + 1);
    g_write8(owner + 0x16B, value);
    bool wrap = (int32_t)(int8_t)value == (int32_t)g_read8(owner + 0x16A);
    g_charge(wrap ? 17 : 14);
    if (wrap)
        g_write8(owner + 0x16B, 0);
}
