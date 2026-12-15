// Shared benchmark plan for the recompiler evaluation (docs/decisions/0001-recompiler.md).
// Guest functions from GRHE41 main.dol, found by instruction pattern:
#define FN_MEMCPY 0x800031ECu  // CodeWarrior memcpy (.init)
#define FN_FP     0x80078944u  // straight-line scalar float routine, 97 instrs
#define FN_PS     0x800BEB1Cu  // straight-line paired-single routine, 51 instrs
#define SDA_BASE  0x805DEF80u
#define SDA2_BASE 0x805E19E0u
#define BUF       0x80700000u  // free RAM above the static image
#define SENTINEL  0x81234564u
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec + t.tv_nsec*1e-9; }
static uint32_t be32(const uint8_t* p){ return (uint32_t)p[0]<<24|p[1]<<16|p[2]<<8|p[3]; }
// Load DOL sections into ram (ram[0] == guest 0x80000000).
static int load_dol(uint8_t* ram, const char* path){
  FILE* f=fopen(path,"rb"); if(!f) return 0; static uint8_t d[4<<20]; size_t n=fread(d,1,sizeof d,f); fclose(f); (void)n;
  for(int i=0;i<18;i++){ uint32_t off=be32(d+i*4), addr=be32(d+0x48+i*4), size=be32(d+0x90+i*4); if(size) memcpy(ram+(addr-0x80000000u), d+off, size); }
  return 1;
}
static void fill_bufs(uint8_t* ram){ // deterministic floats (big-endian) in 1 MiB at BUF
  uint8_t* p=ram+(BUF-0x80000000u);
  for(uint32_t i=0;i<(1u<<20)/4;i++){ float v=0.25f+(float)((i*2654435761u)>>20)/4096.0f; uint32_t b; memcpy(&b,&v,4); p[i*4]=b>>24;p[i*4+1]=b>>16;p[i*4+2]=b>>8;p[i*4+3]=b; }
}
static uint64_t sum_bufs(const uint8_t* ram){ const uint8_t* p=ram+(BUF-0x80000000u); uint64_t h=1469598103934665603ull; for(uint32_t i=0;i<(1u<<20);i++){ h^=p[i]; h*=1099511628211ull; } return h; }
