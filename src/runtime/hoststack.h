// Host stacks: further stacks for the program's one thread, so that code which is in
// the middle of something can be left where it is and gone back to later. guest.c uses
// them for native functions that are inside a call into guest code when the game's OS
// switches threads (docs/NATIVE.md, "A callee that switches threads").
#ifndef R3_HOSTSTACK_H
#define R3_HOSTSTACK_H

typedef struct HostStack HostStack;

// The stack the program started on. Call it from that stack.
HostStack *hoststack_first(void);
// A new stack. `entry` starts on it at the first switch to it and must never return.
// NULL when there is no memory for it.
HostStack *hoststack_new(void (*entry)(void));
// Leaves the running code where it is, on `from`, and goes on where `to` was left.
void hoststack_switch(HostStack *from, HostStack *to);

#endif
