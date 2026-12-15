// Three functions that return a global value and take no arguments.
//
// 803E7C0C is the start of a large structure that other native functions also read
// (GetWord803E7C70 in small_reads.c reads its +0x64); what it is, and what the values
// read here mean, is not established. 805D84F4 is in the r13 small-data area.
//
// Originals: 80032BC0 (3 instructions), 80032E78 (4), 8003BD8C (4). None calls another
// function; none writes memory.
#include "guest/guest.h"
#include "native.h"

// 80032BC0: (): returns the low 16 bits of the word at 805D84F4, zero-extended. In the
// scripted run it is called from 8005F1C8 only.
void GetWord805D84F4Low16_80032BC0(void) {
    g_charge(3);
    G_RETURN(g_read32(0x805D84F4) & 0xFFFF);
}

// 80032E78: (): returns the byte at 803E82D8 (+0x6CC of the structure at 803E7C0C),
// zero-extended. Callers seen in the scripted run: 800370B0, 8006EE44, 800A2378,
// 800C900C, 800C945C, 800C9490, 800CFCE0.
void GetByte803E82D8_80032E78(void) {
    g_charge(4);
    G_RETURN(g_read8(0x803E7C0C + 0x6CC));
}

// 8003BD8C: (): returns the byte at 803E9748 (+0x1B3C of the structure at 803E7C0C),
// zero-extended. Callers seen in the scripted run: 800C9468, 800C949C, 800CFCD4.
void GetByte803E9748_8003BD8C(void) {
    g_charge(4);
    G_RETURN(g_read8(0x803E7C0C + 0x1B3C));
}
