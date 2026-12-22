// The guest: the GameCube program and its memory, as native code sees them.
//
// Native code and tests use only this header to reach the game. Nothing here names the
// recompiler, so it can be swapped (docs/decisions/0001-recompiler.md) by rewriting
// src/runtime/guest.c alone.
//
// Guest addresses are 32-bit GameCube virtual addresses (0x80000000-based), never host
// pointers (CLAUDE.md rule 8). Multi-byte values in guest memory are big-endian; the
// g_read/g_write functions convert.
#ifndef R3_GUEST_H
#define R3_GUEST_H

#include <stdbool.h>
#include <stdint.h>

// --- Registers. A native replacement reads its arguments from r3.. and f1.., and
// returns in r3 (or f1), as the PowerPC EABI passes them.
uint32_t g_gpr(int n);
void g_set_gpr(int n, uint32_t value);
double g_fpr(int n);
void g_set_fpr(int n, double value);
// A single-precision result (what lfs and the single-precision arithmetic leave): this
// CPU keeps a second copy of it in the register's other half, and so must native code.
void g_set_fpr_single(int n, double value);
uint32_t g_lr(void);  // return address of the current guest call

// --- The result of a single-precision instruction (fadds, fsubs, fmuls, fdivs, frsp),
// from its value worked out in double: rounded once to single, and in the float unit's
// non-IEEE mode (FPSCR[NI], which this game runs in) made a zero of the same sign when
// it is below the smallest normal single. So: g_single((double)a * b), not a * b, when
// a result that small is possible. The fused operations below are not treated so by
// the reference, and do not go through this.
float g_single(double value);

// --- PowerPC's fused single-precision operations on single values: the product and the
// sum with one rounding, and for the two negated ones the sign changed after the
// rounding (so a zero result has the opposite sign to the un-negated operation's).
// Use these, not fmaf with a minus sign in front: a compiler may turn -fmaf(a, c, b)
// into an instruction that computes (-a*c) - b, whose zero has the other sign.
float g_fmadds(float a, float c, float b);   // a*c + b
float g_fmsubs(float a, float c, float b);   // a*c - b
float g_fnmadds(float a, float c, float b);  // -(a*c + b)
float g_fnmsubs(float a, float c, float b);  // -(a*c - b)
#define G_ARG(n) g_gpr(3 + (n))
#define G_RETURN(value) g_set_gpr(3, (uint32_t)(value))

// --- Memory.
void *g_ptr(uint32_t addr, uint32_t size);  // host pointer to guest RAM, or NULL if out of range
uint8_t g_read8(uint32_t addr);
uint16_t g_read16(uint32_t addr);
uint32_t g_read32(uint32_t addr);
void g_write8(uint32_t addr, uint8_t value);
void g_write16(uint32_t addr, uint16_t value);
void g_write32(uint32_t addr, uint32_t value);
const char *g_cstr(uint32_t addr);  // NUL-terminated guest string, or "" if out of range

// --- Functions.
typedef void (*GuestNative)(void);
uint32_t g_sym(const char *name);        // address of a named function, 0 if unknown
const char *g_name(uint32_t addr);       // name of the function starting at addr, or NULL
// Run `fn` in place of the guest function. Returns false if the name or address is not
// a known function start.
bool g_replace(const char *name, GuestNative fn);
bool g_replace_at(uint32_t addr, GuestNative fn);
// Run `fn` each time the guest function at addr is entered; the function then runs as usual.
bool g_hook_at(uint32_t addr, GuestNative fn);
// Call a guest function and return when it returns. Set arguments with g_set_gpr first.
// g_call runs the replacement if there is one; g_call_original always runs the
// recompiled code (differential tests compare the two). The callee may make its thread
// sleep or give way to another, and interrupts are taken while it runs (at its function
// entries and loops, about every quarter of a millisecond of the game's time): the call
// returns when the callee has finished, other threads and interrupt handlers having run
// meanwhile (runtime/guest.c, "Host stacks" and call_guest_inside). None is taken in
// the native function's own code, which takes no time.
void g_call(uint32_t addr);
// The callee saves its return address in the caller's frame. g_call leaves there what the
// original has: the address after its own call of `addr`, found in the original's code.
// A function that calls `addr` from two places, on different paths, says which one a
// call stands for: `site` is the address of that bl (or of the b, for a jump at the
// end). The differential test's --stack mode shows where this is needed.
void g_call_from(uint32_t addr, uint32_t site);
// Sets or clears one bit of the condition register, counted from the left as PowerPC
// counts them. The one use so far: before a call of a function with a variable argument
// list the original says with bit 6 whether float arguments are passed (crclr 6: none,
// crset 6: some), and the callee stores f1-f8 in its frame or not by that bit. A native
// caller sets the bit as its original does, just before the g_call.
void g_set_cr_bit(int bit, bool on);
// A dead end: where the original branches to itself for ever (after it has reported a
// fatal error, or on a state it never leaves), at `pc`. The recompiled code would spin
// there, interrupts still being taken, until the run loop's limits end the run. A loop
// in native code would hang the host with nothing said, so the native calls this in
// place of the loop: it names the place and asks the run to end. It returns; the
// native then returns too (its further calls do nothing once the run is ending).
void g_dead_end(uint32_t pc);
// Guest time is counted in executed instructions (runtime/guest.c), and the recompiled
// code counts as it runs. A native function passes as much time as its original would
// have on the same path, so that the game with native functions keeps in step with the
// game without them (disc reads, interrupts and the clock land where they did).
// tools/difftest.py checks the amount on every sampled call. docs/NATIVE.md.
void g_charge(unsigned instructions);
void g_call_original(uint32_t addr);

#endif
