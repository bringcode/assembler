#include "assembler.h"
#include <string.h>

Symbol *find_symbol(Assembly *a, const char *name, size_t length) {
    for (size_t i = 0; i < a->symbol_count; ++i) {
        const char *s = a->symbols[i].name;
        if (strlen(s) == length && memcmp(s, name, length) == 0) return &a->symbols[i];
    }
    return NULL;
}

void add_symbol(Assembly *a, const char *name, const Line *line, SymbolKind kind) {
    if (!valid_name(name)) fail("invalid symbol '%s'", name);
    Symbol *old = find_symbol(a, name, strlen(name));
    if (old && !old->definition) fail("cannot redefine predefined symbol '%s'", name);
    if (old) fail("duplicate symbol '%s' (first defined on line %zu)", name, old->definition->number);
    if (a->symbol_count == a->symbol_capacity) {
        a->symbol_capacity = a->symbol_capacity ? a->symbol_capacity * 2 : 64;
        a->symbols = resize(a->symbols, a->symbol_capacity, sizeof(*a->symbols));
    }
    a->symbols[a->symbol_count++] = (Symbol){.name = name, .definition = line, .kind = kind};
}

void define_layout_symbols(Assembly *a) {
    add_symbol(a, "TEXT_START", NULL, IMAGE_START);
    add_symbol(a, "_data_start", NULL, DATA_START);
    add_symbol(a, "_bss_start", NULL, BSS_START);
    add_symbol(a, "_bss_end", NULL, BSS_END);
    add_symbol(a, "_stack_top", NULL, STACK_TOP);
}

Value symbol_value(Assembly *a, Symbol *sym) {
    const Line *line = sym->definition;
    uint32_t address = 0;
    switch (sym->kind) {
    case IMAGE_START: return (Value){LOAD_ADDRESS, 1, true};
    case STACK_TOP:   return (Value){0x00040000, 1, true};
    case DATA_START:  address = a->base[DATA]; break;
    case BSS_START:   address = a->base[BSS]; break;
    case BSS_END:     address = a->base[BSS] + a->length[BSS]; break;
    case LABEL:       address = a->base[line->section] + line->offset; break;
    case EQU: {
        if (sym->resolving) fail("circular .equ definition for '%s'", sym->name);
        sym->resolving = true;
        Value v = evaluate(a, line, line->args[1]);
        sym->resolving = false;
        return v;
    }
    }
    return (Value){address, 1, a->placed};
}
