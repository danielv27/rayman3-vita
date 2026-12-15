// gcrecomp-output benchmark harness with a minimal base+offset runtime (our rule-8 model).
#include "common.h"
#include "recomp_common.h"
#include "recomp_funcs.h"
namespace gcrecomp {
PPCContext g_ctx; Memory g_mem; FuncTable g_func_table;
#define P(a) (ram + ((a) & 0x01FFFFFFu))
uint8_t  Memory::read8(uint32_t a) const { return *P(a); }
uint16_t Memory::read16(uint32_t a) const { uint16_t v; memcpy(&v,P(a),2); return __builtin_bswap16(v); }
uint32_t Memory::read32(uint32_t a) const { uint32_t v; memcpy(&v,P(a),4); return __builtin_bswap32(v); }
uint64_t Memory::read64(uint32_t a) const { uint64_t v; memcpy(&v,P(a),8); return __builtin_bswap64(v); }
float    Memory::readf32(uint32_t a) const { uint32_t b=read32(a); float f; memcpy(&f,&b,4); return f; }
double   Memory::readf64(uint32_t a) const { uint64_t b=read64(a); double f; memcpy(&f,&b,8); return f; }
void Memory::write8(uint32_t a,uint8_t v){ *P(a)=v; }
void Memory::write16(uint32_t a,uint16_t v){ v=__builtin_bswap16(v); memcpy(P(a),&v,2); }
void Memory::write32(uint32_t a,uint32_t v){ v=__builtin_bswap32(v); memcpy(P(a),&v,4); }
void Memory::write64(uint32_t a,uint64_t v){ v=__builtin_bswap64(v); memcpy(P(a),&v,8); }
void Memory::writef32(uint32_t a,float f){ uint32_t b; memcpy(&b,&f,4); write32(a,b); }
void Memory::writef64(uint32_t a,double f){ uint64_t b; memcpy(&b,&f,8); write64(a,b); }
uint8_t* Memory::translate(uint32_t a){ return P(a); }
void FuncTable::call(uint32_t a, PPCContext*, Memory*) const { fprintf(stderr,"indirect call %08X\n",a); }
}
using namespace gcrecomp;
static void args(PPCContext* c){ for(int i=3;i<=10;i++) c->r[i]=BUF+0x1000u*(i-2); c->r[1]=BUF+0xF0000u; c->r[2]=SDA2_BASE; c->r[13]=SDA_BASE; }
int main(int argc,char**argv){
  static uint8_t ram[24<<20]; g_mem.ram=ram; if(!load_dol(ram,argv[1])) return 2;
  PPCContext* c=&g_ctx; c->reset(); long scale=argc>2?atol(argv[2]):1; double t; uint64_t h;
  fill_bufs(ram); t=now(); for(long i=0;i<2000*scale;i++){ c->r[3]=BUF+0x80000u; c->r[4]=BUF; c->r[5]=65536; func_800031EC(c,&g_mem);} t=now()-t; h=sum_bufs(ram); printf("memcpy_64k  %8.3f s  sum %016llx\n",t,(unsigned long long)h);
  fill_bufs(ram); t=now(); for(long i=0;i<5000000*scale;i++){ c->r[3]=BUF+0x80000u; c->r[4]=BUF+(i&0xFFF0); c->r[5]=16; func_800031EC(c,&g_mem);} t=now()-t; h=sum_bufs(ram); printf("memcpy_16   %8.3f s  sum %016llx\n",t,(unsigned long long)h);
  fill_bufs(ram); t=now(); for(long i=0;i<5000000*scale;i++){ args(c); c->f[1]=1.5; c->ps[1][0]=1.5f; c->ps[1][1]=1.5f; func_80078944(c,&g_mem);} t=now()-t; h=sum_bufs(ram); printf("float_fn    %8.3f s  sum %016llx f1 %a\n",t,(unsigned long long)h,c->f[1]);
  fill_bufs(ram); t=now(); for(long i=0;i<5000000*scale;i++){ args(c); func_800BEB1C(c,&g_mem);} t=now()-t; h=sum_bufs(ram); printf("paired_fn   %8.3f s  sum %016llx f1 %a ps1 %a\n",t,(unsigned long long)h,c->f[1],(double)c->ps[1][0]);
  return 0;
}
