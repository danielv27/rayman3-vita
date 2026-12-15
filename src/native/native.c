#include "native.h"

#include <string.h>

#include "guest/guest.h"
#include "runtime/runtime.h"

void r3_native_install(unsigned first, unsigned count, bool originals) {
    unsigned index = 0;
#define NATIVE(address, name, returns)                                                                             \
    if (index >= first && index - first < count && !r3_replace_game_at(address, originals ? r3_atomic_original : name)) \
        r3_log("warning: native " #name ": %08X is not a function start", (unsigned)address); \
    index++;
#include "natives.def"
#undef NATIVE
}

int r3_native_difftest(const char *names) {
    int found = 0;
    size_t length;
    const char *at;
#define VOID 'V'
#define INT 'I'
#define FLOAT 'F'
#define NATIVE(address, name, returns)                                                                     \
    length = strlen(#name), at = names;                                                                    \
    while (at && (at = strstr(at, #name)) && !((at == names || at[-1] == ',') && (at[length] == ',' || !at[length]))) \
        at += length;                                                                                      \
    if (!names || at) {                                                                                    \
        if (r3_difftest_add(address, name, #name, returns))                                                \
            found++;                                                                                       \
        else                                                                                               \
            r3_log("warning: native " #name ": %08X is not a function start", (unsigned)address);         \
    }
#include "natives.def"
#undef NATIVE
#undef VOID
#undef INT
#undef FLOAT
    return found;
}
