#include "assembler.h"
#include <limits.h>
#include <string.h>

static unsigned data_width(const char *op) {
    if (strcmp(op, ".byte") == 0) return 1;
    if (strcmp(op, ".half") == 0) return 2;
    if (strcmp(op, ".word") == 0) return 4;
    return 0;
}

/* Use the same escape decoder for sizing and emission, including embedded NUL. */
static uint32_t strings(const Line *line, uint8_t *out) {
    size_t n = 0;
    for (size_t i = 0; i < line->argc; ++i) {
        const char *p = line->args[i];
        if (*p++ != '"') fail("expected a double-quoted string");
        while (*p && *p != '"') {
            unsigned c = literal_byte(&p);
            if (out) out[n] = (uint8_t)c;
            ++n;
        }
        if (*p != '"' || p[1]) fail("unexpected characters after string");
        if (strcmp(line->op, ".asciz") == 0) {
            if (out) out[n] = 0;
            ++n;
        }
    }
    if (n > UINT32_MAX) fail("string data too large");
    return (uint32_t)n;
}

uint32_t directive_size(Assembly *a, const Line *line) {
    const char *op = line->op;
    if (strcmp(op, ".text") == 0 || strcmp(op, ".data") == 0 || strcmp(op, ".bss") == 0) {
        expect_args(line, 0);
        return 0;
    }
    if (strcmp(op, ".equ") == 0) return 0;
    if (!line->argc) fail("%s requires an operand", op);
    if (strcmp(op, ".global") == 0 || strcmp(op, ".globl") == 0) return 0;
    if (strcmp(op, ".align") == 0) {
        expect_args(line, 1);
        uint32_t exponent = field(constant(a, line, line->args[0]), 0, 31, ".align exponent");
        uint32_t alignment = UINT32_C(1) << exponent;
        uint32_t address = a->base[line->section] + line->offset;
        return (0u - address) & (alignment - 1);
    }
    if (strcmp(op, ".space") == 0) {
        expect_args(line, 1);
        return field(constant(a, line, line->args[0]), 0, INT32_MAX, ".space count");
    }
    if (line->section == BSS) fail("%s cannot initialize .bss; use .space or .align", op);
    if (strcmp(op, ".ascii") == 0 || strcmp(op, ".asciz") == 0) return strings(line, NULL);
    unsigned width = data_width(op);
    if (!width) fail("unknown directive '%s'", op);
    if (width == 2 && (line->offset & 1))
        fprintf(stderr, "%s:%zu: warning: .half starts at an odd address\n", input_name, line->number);
    if (line->argc > UINT32_MAX / width) fail("data too large");
    return (uint32_t)line->argc * width;
}

void emit_directive(Assembly *a, const Line *line, uint8_t *out) {
    const char *op = line->op;
    unsigned width = data_width(op);
    if (width) {
        for (size_t i = 0; i < line->argc; ++i) {
            uint32_t v = constant(a, line, line->args[i]);
            if (width == 1) field(v, -128, 255, ".byte value");
            if (width == 2) field(v, -32768, 65535, ".half value");
            little_endian(out + i * width, v, width);
        }
    } else if (strcmp(op, ".ascii") == 0 || strcmp(op, ".asciz") == 0) {
        strings(line, out);
    } else if (strcmp(op, ".equ") == 0) {
        (void)constant(a, line, line->args[1]);
    } else if (strcmp(op, ".global") == 0 || strcmp(op, ".globl") == 0) {
        for (size_t i = 0; i < line->argc; ++i) {
            Symbol *symbol = find_symbol(a, line->args[i], strlen(line->args[i]));
            if (!symbol) fail("undefined global '%s'", line->args[i]);
            symbol->global = true;
        }
    }
}
