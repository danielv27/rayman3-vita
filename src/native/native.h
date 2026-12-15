// Native game code: hand-written C that replaces recompiled functions one at a time
// (CLAUDE.md, "Goal"). Each function takes its arguments and returns its result through
// guest/guest.h, exactly as the original does, so it can stand in for it anywhere and be
// compared with it on the same input (tools/difftest.py).
#ifndef R3_NATIVE_H
#define R3_NATIVE_H

// Installs every function in natives.def over its recompiled original.
// Installs the native functions of natives.def, or only `count` of them from the one
// numbered `first` (from 0, in the file's order): for finding which one changes a run.
// With `originals`, each is replaced by its recompiled original run in one piece, as a
// native function runs (no interrupt inside it): the reference for a whole-run comparison.
#include <stdbool.h>
void r3_native_install(unsigned first, unsigned count, bool originals);
// Puts functions of natives.def under the differential test of a run instead (not
// installed: the game runs the originals). `names`: comma-separated, or NULL for all.
// Returns how many were found.
int r3_native_difftest(const char *names);

#define NATIVE(address, name, returns) void name(void);
#include "natives.def"
#undef NATIVE

#endif
