// Lookups in five constant tables of function pointers, indexed by a small number.
//
// Each function takes an index (r3) and returns the word at a fixed table in .data:
//
//   80106A98  table at 80228B60, 8-byte entries, pointer in the first word
//   80106B38  table at 80229220, 8-byte entries, pointer in the first word
//   80106B4C  table at 8022A138, 4-byte entries
//   80106B60  table at 8022A1D0, 4-byte entries
//   80106BA0  table at 8022BE00, 12-byte entries, pointer in the second word
//
// The index is not range-checked. In the scripted run the first four are called by code
// around 80135D00-80135E90 that reads the index from the first word of a 12-byte record
// and calls the returned pointer with (its own r3, the address of the next record, its
// r5); the fifth is called from 80134DC0 and 80134E3C, which also call what it returns.
// The second word of the 8-byte entries, and the first and third words of the 12-byte
// entries, are not read here; what they mean is not known. The names are ours: "A" to
// "E" only tell the tables apart.
#include "guest/guest.h"
#include "native.h"

// Index arithmetic wraps at 32 bits, as the shift and multiply in the originals do.
static uint32_t entry(uint32_t table, uint32_t stride, uint32_t offset) {
    return g_read32(table + G_ARG(0) * stride + offset);
}

void HandlerTableA_Get(void) { g_charge(5); G_RETURN(entry(0x80228B60, 8, 0)); }
void HandlerTableB_Get(void) { g_charge(5); G_RETURN(entry(0x80229220, 8, 0)); }
void HandlerTableC_Get(void) { g_charge(5); G_RETURN(entry(0x8022A138, 4, 0)); }
void HandlerTableD_Get(void) { g_charge(5); G_RETURN(entry(0x8022A1D0, 4, 0)); }
void HandlerTableE_Get(void) { g_charge(8); G_RETURN(entry(0x8022BE00, 12, 4)); }
