// Getters and setters for fields of a table of 0xFC-byte records at 8042F620 (.bss),
// indexed by the low byte of the first argument; the fields sit at +0x22A-+0x254 of the
// record. 8042F620 + 0x22A is the first one used, so the records may begin earlier and
// the index be biased; what they are is not known. The getters copy fields to the
// addresses given in r4-r8 (always slots in the caller's stack frame at the sites in the
// binary); the setters store bytes from r4 and r5. None calls another function; each
// has one path, and its time is that of its instructions, `mulli` counting 3.
//
// Callers (every `bl` site in the binary; none reads r3 after a VOID one):
//   8007478C: 8010A580, 8010A620, 8012A8A0, 8012C38C, 8012C528
//   800747B4: 8012A8BC                      800747F4: 8012A8F4
//   80074810: 8012A8CC, 8012BD24, 8012C39C, 8012C538
//   80074838: 8012A8DC, 8012BD34, 8012C3AC, 8012C548
//   80074860: 8012A8EC, 8012BD44
//   80074888: 8012AD98, 8012C004, 8012C474, 8012C600
//   800748A8: 8012ADA8, 8012C014, 8012C484, 8012C610
#include "guest/guest.h"
#include "native.h"

enum { TABLE = 0x8042F620, RECORD_SIZE = 0xFC };

static uint32_t record(void) { return TABLE + (G_ARG(0) & 0xFF) * RECORD_SIZE; }

// (i, out_a, out_b): *out_a = byte at +a, *out_b = byte at +a + 1, read and written in
// turn. 12.
static void get_byte_pair(uint32_t a) {
    g_charge(12);
    uint32_t r = record();
    g_write8(G_ARG(1), g_read8(r + a));
    g_write8(G_ARG(2), g_read8(r + a + 1));
}

// (i, a, b): byte at +off = a, byte at +off + 1 = b (low bytes of r4 and r5). 10.
static void set_byte_pair(uint32_t off) {
    g_charge(10);
    uint32_t r = record();
    g_write8(r + off, (uint8_t)G_ARG(1));
    g_write8(r + off + 1, (uint8_t)G_ARG(2));
}

// 8007478C (i, a, b): *a = word at +0x230, *b = word at +0x234. 12.
void SlotGetWords230_8007478C(void) {
    g_charge(12);
    uint32_t r = record();
    g_write32(G_ARG(1), g_read32(r + 0x230));
    g_write32(G_ARG(2), g_read32(r + 0x234));
}

// 800747B4 (i, a, b, c, d, e): *c = word at +0x240, *d = +0x244, *a = +0x248,
// *b = +0x24C, *e = +0x250, in that order (r6, r7, r4, r5, r8). 18.
void SlotGetWords240_800747B4(void) {
    g_charge(18);
    uint32_t r = record();
    g_write32(G_ARG(3), g_read32(r + 0x240));
    g_write32(G_ARG(4), g_read32(r + 0x244));
    g_write32(G_ARG(1), g_read32(r + 0x248));
    g_write32(G_ARG(2), g_read32(r + 0x24C));
    g_write32(G_ARG(5), g_read32(r + 0x250));
}

// 800747F4 (i) -> the byte at +0x254. 9.
void SlotGetByte254_800747F4(void) {
    g_charge(9);
    G_RETURN(g_read8(record() + 0x254));
}

// 80074810 (i, a, b): bytes +0x22A, +0x22B.
void SlotGetBytes22A_80074810(void) { get_byte_pair(0x22A); }

// 80074838 (i, a, b): bytes +0x22C, +0x22D.
void SlotGetBytes22C_80074838(void) { get_byte_pair(0x22C); }

// 80074860 (i, a, b): bytes +0x22E, +0x22F.
void SlotGetBytes22E_80074860(void) { get_byte_pair(0x22E); }

// 80074888 (i, a, b): sets bytes +0x22A, +0x22B (the pair 80074810 reads).
void SlotSetBytes22A_80074888(void) { set_byte_pair(0x22A); }

// 800748A8 (i, a, b): sets bytes +0x22C, +0x22D (the pair 80074838 reads).
void SlotSetBytes22C_800748A8(void) { set_byte_pair(0x22C); }
