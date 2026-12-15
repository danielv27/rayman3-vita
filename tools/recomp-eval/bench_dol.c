// DolRecomp C-backend benchmark harness.
#include "common.h"
#include "generated.h"
#ifndef BENCH_PROGRESS  // optional progress hook (the Vita build defines it)
#define BENCH_PROGRESS(...)
#endif
static void run(CPUState* c, uint32_t fn){
  c->pc=fn; c->lr=SENTINEL;
  while(c->pc!=SENTINEL){ c->downcount=(s64)1<<40; if(!dolrecomp_call(c,c->pc)){ fprintf(stderr,"dispatch failed pc=%08X\n",c->pc); return; } if(c->exception){ fprintf(stderr,"exception %x at %08X\n",c->exception,c->pc); return; } }
}
static void args(CPUState* c){ for(int i=3;i<=10;i++) c->gpr[i]=BUF+0x1000u*(i-2); c->gpr[1]=BUF+0xF0000u; c->gpr[2]=SDA2_BASE; c->gpr[13]=SDA_BASE; }
int main(int argc,char**argv){
  CPUState c; if(!cpu_init(&c)) return 1; if(!load_dol(c.ram,argv[1])) return 2;
  c.msr=0x00002000u; c.hid2=0xA0000000u; // FP on; paired singles + LSQE on, as the SDK sets them
  long scale=argc>2?atol(argv[2]):1; double t; uint64_t h;
  BENCH_PROGRESS("bench: loaded\n");
  fill_bufs(c.ram); BENCH_PROGRESS("bench: buffers filled\n"); t=now(); for(long i=0;i<2000*scale;i++){ if(i%200==0) BENCH_PROGRESS("bench: memcpy_64k %ld at %.2f s\n",i,now()-t); c.gpr[3]=BUF+0x80000u; c.gpr[4]=BUF; c.gpr[5]=65536; run(&c,FN_MEMCPY);} t=now()-t; h=sum_bufs(c.ram); printf("memcpy_64k  %8.3f s  sum %016llx\n",t,(unsigned long long)h);
  fill_bufs(c.ram); t=now(); for(long i=0;i<5000000*scale;i++){ c.gpr[3]=BUF+0x80000u; c.gpr[4]=BUF+(i&0xFFF0); c.gpr[5]=16; run(&c,FN_MEMCPY);} t=now()-t; h=sum_bufs(c.ram); printf("memcpy_16   %8.3f s  sum %016llx\n",t,(unsigned long long)h);
  fill_bufs(c.ram); t=now(); for(long i=0;i<5000000*scale;i++){ args(&c); c.fpr[1]=1.5; c.ps1[1]=1.5; run(&c,FN_FP);} t=now()-t; h=sum_bufs(c.ram); printf("float_fn    %8.3f s  sum %016llx f1 %a\n",t,(unsigned long long)h,c.fpr[1]);
  fill_bufs(c.ram); t=now(); for(long i=0;i<5000000*scale;i++){ args(&c); run(&c,FN_PS);} t=now()-t; h=sum_bufs(c.ram); printf("paired_fn   %8.3f s  sum %016llx f1 %a\n",t,(unsigned long long)h,c.fpr[1]);
  return 0;
}
