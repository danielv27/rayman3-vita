// 800F0B20: brings two tagged values (the records of tagged_values.c: a 32-bit value at
// +0x00 and a type tag at +0x0C) to a common float form before an operation on both.
//
// (a r3, b r4) -> 1 if either tag is 8, else 0. If a's tag is 8 and b's is not, b's
// value is replaced by its signed integer value converted to a single (round to
// nearest); if a's tag is not 8 and b's is, a's value is converted the same way. If both
// or neither are 8, nothing is written. The tags are left as they are. Called from
// 8011B740 and 8011C74C. That 8 means "float" is the reading of tagged_values.c, and it
// fits the conversion here; what operation follows is not established.
//
// The original converts through a double on its stack frame (below the caller's stack
// pointer, which is dead after the return); an int32 to float conversion rounds the
// same way in one step.
#include <string.h>

#include "guest/guest.h"
#include "native.h"

enum { VALUE = 0x00, TAG = 0x0C, TAG_FLOAT = 8 };

static void convert_to_float(uint32_t record) {
    float value = (float)(int32_t)g_read32(record + VALUE);
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    g_write32(record + VALUE, bits);
}

void TaggedValue_PairToFloat(void) {
    uint32_t a = G_ARG(0), b = G_ARG(1);
    if (g_read32(a + TAG) == TAG_FLOAT) {
        if (g_read32(b + TAG) == TAG_FLOAT) {
            g_charge(12);
        } else {
            g_charge(22);
            convert_to_float(b);
        }
        G_RETURN(1);
        return;
    }
    if (g_read32(b + TAG) != TAG_FLOAT) {
        g_charge(14);
        G_RETURN(0);
        return;
    }
    g_charge(23);
    convert_to_float(a);
    G_RETURN(1);
}
