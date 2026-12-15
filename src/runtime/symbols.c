// Function names for the game binary, read from config/GRHE41.sym.
// Format: one "ADDRESS name" pair per line; '#' starts a comment.
#include "runtime.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t addr;
    char name[60];
} Symbol;

static Symbol *symbols;
static size_t symbol_count;

bool r3_symbols_load(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    char line[256];
    size_t capacity = 0;
    while (fgets(line, sizeof line, f)) {
        char *hash = strchr(line, '#');
        if (hash)
            *hash = 0;
        Symbol s;
        if (sscanf(line, "%x %59s", &s.addr, s.name) != 2)
            continue;
        if (symbol_count == capacity) {
            capacity = capacity ? capacity * 2 : 64;
            symbols = realloc(symbols, capacity * sizeof *symbols);
        }
        symbols[symbol_count++] = s;
    }
    fclose(f);
    return true;
}

uint32_t r3_symbol_address(const char *name) {
    for (size_t i = 0; i < symbol_count; i++)
        if (strcmp(symbols[i].name, name) == 0)
            return symbols[i].addr;
    return 0;
}

const char *r3_symbol_name(uint32_t addr) {
    for (size_t i = 0; i < symbol_count; i++)
        if (symbols[i].addr == addr)
            return symbols[i].name;
    return NULL;
}

void r3_symbols_each(void (*visit)(uint32_t addr, const char *name)) {
    for (size_t i = 0; i < symbol_count; i++)
        visit(symbols[i].addr, symbols[i].name);
}
