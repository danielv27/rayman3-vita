// 80096C78: does a structure's word at +0x28 equal a global value, or -1?
//
// Takes a structure pointer (r3) and returns 1 if its signed word at +0x28 equals the
// word at 805D8B10 (in .sbss, r13-relative) or is -1, and 0 otherwise. The result is a
// byte (the original clears the upper 24 bits). Its caller (800969D0) branches on it.
// What the structure, the field and the global are is not known; -1 looks like a
// "none/any" value, but that is a guess.
#include "guest/guest.h"
#include "native.h"

enum { CURRENT_VALUE = 0x805D8B10 };

void Field28_IsCurrentOrMinusOne(void) {
    int32_t value = (int32_t)g_read32(G_ARG(0) + 0x28);
    bool current = value == (int32_t)g_read32(CURRENT_VALUE);
    g_charge(current ? 8 : value == -1 ? 10 : 9);
    G_RETURN(current || value == -1);
}
