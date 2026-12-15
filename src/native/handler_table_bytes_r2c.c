// 80106A80 and 80106B20: (index) -> the byte at +4 of entry index of the 8-byte tables at
// 80228B60 and 80229220, zero-extended. Those are the tables whose first word
// HandlerTableA_Get and HandlerTableB_Get (handler_tables.c) return, so these belong with
// that file (or with table_lookups.c, which reads the same field of another table).
//
// The index is not range-checked; index arithmetic wraps at 32 bits, as the shift in the
// originals does. In the scripted run 80106A80 is called from 801058D4, and 80106B20 from
// 8010786C, 80113750 and 80114A90. What the byte means is not established.
//
// Originals: 6 instructions each; neither calls another function.
#include "guest/guest.h"
#include "native.h"

void HandlerTableA_Byte4(void) {
    g_charge(6);
    G_RETURN(g_read8(0x80228B60 + (G_ARG(0) << 3) + 4));
}

void HandlerTableB_Byte4(void) {
    g_charge(6);
    G_RETURN(g_read8(0x80229220 + (G_ARG(0) << 3) + 4));
}
