// DolRecomp CPU header override: inline base+offset big-endian memory (our rule-8 model)
// instead of the stock out-of-line, range-checked accessors.
#include "cpu/cpu.h"
#define GM(a) (ctx_ram + ((a) & 0x01FFFFFFu))
static inline u8  fast_r8 (CPUState*c,u32 a){ return c->ram[a&0x01FFFFFFu]; }
static inline u16 fast_r16(CPUState*c,u32 a){ u16 v; memcpy(&v,c->ram+(a&0x01FFFFFFu),2); return __builtin_bswap16(v); }
static inline u32 fast_r32(CPUState*c,u32 a){ u32 v; memcpy(&v,c->ram+(a&0x01FFFFFFu),4); return __builtin_bswap32(v); }
static inline u64 fast_r64(CPUState*c,u32 a){ u64 v; memcpy(&v,c->ram+(a&0x01FFFFFFu),8); return __builtin_bswap64(v); }
static inline void fast_w8 (CPUState*c,u32 a,u8 v){ c->ram[a&0x01FFFFFFu]=v; }
static inline void fast_w16(CPUState*c,u32 a,u16 v){ v=__builtin_bswap16(v); memcpy(c->ram+(a&0x01FFFFFFu),&v,2); }
static inline void fast_w32(CPUState*c,u32 a,u32 v){ v=__builtin_bswap32(v); memcpy(c->ram+(a&0x01FFFFFFu),&v,4); }
static inline void fast_w64(CPUState*c,u32 a,u64 v){ v=__builtin_bswap64(v); memcpy(c->ram+(a&0x01FFFFFFu),&v,8); }
#define mem_read8 fast_r8
#define mem_read16 fast_r16
#define mem_read32 fast_r32
#define mem_read64 fast_r64
#define mem_write8 fast_w8
#define mem_write16 fast_w16
#define mem_write32 fast_w32
#define mem_write64 fast_w64
