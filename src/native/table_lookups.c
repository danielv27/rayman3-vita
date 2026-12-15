// Lookups in constant tables in .data, indexed by a small number. Six more of the kind in
// handler_tables.c (they sit next to those in the code, 80106AAC-80106BCC); a new file
// only so that parallel work does not edit the same one.
//
// Each takes an index (r3) and returns one field of entry r3:
//
//   80106AAC  table at 802291E0, 12-byte entries, word +4
//   80106ADC  table at 802290F0, 12-byte entries, word +0
//   80106AF0  table at 802290F0, 12-byte entries, word +4
//   80106B74  table at 8022A248,  8-byte entries, byte +4 (zero-extended)
//   80106B8C  table at 8022A248,  8-byte entries, word +0
//   80106BB8  table at 8022BE00, 12-byte entries, word +8 (the table of
//             HandlerTableE_Get, which returns word +4 of the same entries)
//
// The index is not range-checked. In the scripted run 80106ADC, 80106AF0 and 80106AAC are
// called one after the other from 801355E4-80135604 with the same index; 80106B8C from
// 80135F04 and 80106B74 from 80123CC0, 801260B0 and 8012A808; 80106BB8 from 8013539C.
// What the fields mean (function pointers, sizes, flags) is not established; the names
// only say which table and which field.
#include "guest/guest.h"
#include "native.h"

// Index arithmetic wraps at 32 bits, as the shift and multiply in the originals do.
static uint32_t field_address(uint32_t table, uint32_t stride, uint32_t offset) {
    return table + G_ARG(0) * stride + offset;
}

void Table802291E0_Word1(void) { g_charge(8); G_RETURN(g_read32(field_address(0x802291E0, 12, 4))); }
void Table802290F0_Word0(void) { g_charge(7); G_RETURN(g_read32(field_address(0x802290F0, 12, 0))); }
void Table802290F0_Word1(void) { g_charge(8); G_RETURN(g_read32(field_address(0x802290F0, 12, 4))); }
void Table8022A248_Byte4(void) { g_charge(6); G_RETURN(g_read8(field_address(0x8022A248, 8, 4))); }
void Table8022A248_Word0(void) { g_charge(5); G_RETURN(g_read32(field_address(0x8022A248, 8, 0))); }
void HandlerTableE_Word2(void) { g_charge(8); G_RETURN(g_read32(field_address(0x8022BE00, 12, 8))); }
