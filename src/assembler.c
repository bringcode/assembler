#include "assembler.h"
#include <stdlib.h>
#include <string.h>

static void collect_symbols(Assembly *a) {
    Section section = TEXT;
    define_layout_symbols(a);
    for (size_t i = 0; i < a->count; ++i) {
        Line *line = &a->lines[i];
        current_line = line->number;
        line->section = section;
        if (line->label) add_symbol(a, line->label, line, LABEL);
        if (!line->op) continue;
        if (strcmp(line->op, ".equ") == 0) {
            expect_args(line, 2);
            add_symbol(a, line->args[0], line, EQU);
        } else if (strcmp(line->op, ".text") == 0) section = TEXT;
        else if (strcmp(line->op, ".data") == 0) section = DATA;
        else if (strcmp(line->op, ".bss") == 0) section = BSS;
    }
}

static uint64_t layout_section(Assembly *a, Section section, uint64_t start) {
    if (start > UINT32_MAX) fail("section address exceeds RV32 address space");
    a->base[section] = (uint32_t)start;
    uint64_t end = start;
    for (size_t i = 0; i < a->count; ++i) {
        Line *line = &a->lines[i];
        if (line->section != section) continue;
        current_line = line->number;
        line->offset = (uint32_t)(end - start);
        if (!line->op) continue;
        if (line->op[0] == '.') {
            line->size = directive_size(a, line);
        } else {
            if (section != TEXT) fail("instruction outside .text");
            if (line->offset & 3) fail("instruction address is not 4-byte aligned");
            line->size = instruction_size(a, line);
        }
        end += line->size;
        if (end > UINT32_MAX) fail("section exceeds RV32 address space");
    }
    a->length[section] = (uint32_t)(end - start);
    return end;
}

static size_t pass1(Assembly *a) {
    collect_symbols(a);
    uint64_t text_end = layout_section(a, TEXT, LOAD_ADDRESS);
    uint64_t data_end = layout_section(a, DATA, (text_end + 15) & ~UINT64_C(15));
    layout_section(a, BSS, (data_end + 15) & ~UINT64_C(15));
    a->placed = true;
    return (size_t)(data_end - LOAD_ADDRESS);
}

static void pass2(Assembly *a, uint8_t *image) {
    /* Revisit the parsed source in order. Widths from pass 1 never change. */
    for (size_t i = 0; i < a->count; ++i) {
        const Line *line = &a->lines[i];
        current_line = line->number;
        if (!line->op) continue;
        uint8_t *out = NULL;
        if (line->section != BSS)
            out = image + (a->base[line->section] - LOAD_ADDRESS) + line->offset;
        if (line->op[0] == '.') emit_directive(a, line, out);
        else encode(a, line, out);
    }
}

uint8_t *assemble(Assembly *a, size_t *size) {
    *size = pass1(a);
    uint8_t *image = calloc(*size ? *size : 1, 1);
    if (!image) fail("not enough memory for output image");
    pass2(a, image);
    current_line = 0;
    return image;
}
