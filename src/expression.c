#include "assembler.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    Assembly *assembly;
    const Line *line;
    const char *p;
} Expression;

static void skip_space(Expression *e) {
    while (isspace((unsigned char)*e->p)) ++e->p;
}

static Value location(Assembly *a, const Line *line) {
    return (Value){a->base[line->section] + line->offset, 1, a->placed};
}

static Value parse_binary(Expression *e, int min_precedence);

static Value primary(Expression *e) {
    skip_space(e);
    char c = *e->p;
    if (c == '-' || c == '+' || c == '~') {
        ++e->p;
        Value v = primary(e);
        if (c == '-') { v.bits = 0u - v.bits; v.address_terms = -v.address_terms; }
        if (c == '~') { v.bits = ~v.bits; v.address_terms = 0; }
        return v;
    }
    if (c == '(') {
        ++e->p;
        Value v = parse_binary(e, 1);
        skip_space(e);
        if (*e->p != ')') fail("expected ')' in expression");
        ++e->p;
        return v;
    }
    if (c == '\'') {
        ++e->p;
        if (!*e->p || *e->p == '\'') fail("empty character literal");
        uint32_t b = literal_byte(&e->p);
        if (*e->p != '\'') fail("expected one byte in character literal");
        ++e->p;
        return (Value){b, 0, true};
    }
    if (isdigit((unsigned char)c)) {
        const char *start = e->p;
        int base = 10;
        if (start[0] == '0' && (start[1] == 'x' || start[1] == 'X')) { base = 16; start += 2; }
        else if (start[0] == '0' && (start[1] == 'b' || start[1] == 'B')) { base = 2; start += 2; }
        if (!isxdigit((unsigned char)*start)) fail("missing digit in integer literal");
        char *end;
        errno = 0;
        unsigned long long n = strtoull(start, &end, base);
        if (end == start || errno || n > UINT32_MAX) fail("invalid 32-bit literal near '%s'", start);
        e->p = end;
        return (Value){(uint32_t)n, 0, true};
    }
    if (name_start(c)) {
        const char *start = e->p++;
        while (name_part(*e->p)) ++e->p;
        size_t len = (size_t)(e->p - start);
        if (len == 1 && c == '.') return location(e->assembly, e->line);
        Symbol *sym = find_symbol(e->assembly, start, len);
        if (!sym) {
            if (e->assembly->placed) fail("undefined symbol '%.*s'", (int)len, start);
            return (Value){0};
        }
        return symbol_value(e->assembly, sym);
    }
    fail("expected an expression near '%s'", e->p);
}

static int precedence(const char *op) {
    switch (*op) {
    case '|': return 1;
    case '^': return 2;
    case '&': return 3;
    case '<': case '>': return op[1] == op[0] ? 4 : 0;
    case '+': case '-': return 5;
    case '*': case '/': case '%': return 6;
    default: return 0;
    }
}

static Value combine(char op, Value left, Value right) {
    if (!left.known || !right.known) return (Value){0};
    uint32_t x = left.bits, y = right.bits;
    Value v = {0, 0, true};
    switch (op) {
    case '+': v.bits = x + y; v.address_terms = left.address_terms + right.address_terms; break;
    case '-': v.bits = x - y; v.address_terms = left.address_terms - right.address_terms; break;
    case '*': v.bits = x * y; break;
    case '/': case '%':
        if (!y) fail("division by zero");
        v.bits = (uint32_t)(op == '/' ? signed32(x) / signed32(y) : signed32(x) % signed32(y));
        break;
    case '<': case '>':
        if (y > 31) fail("shift count must be 0..31");
        v.bits = op == '<' ? x << y : x >> y;
        break;
    case '&': v.bits = x & y; break;
    case '^': v.bits = x ^ y; break;
    case '|': v.bits = x | y; break;
    }
    return v;
}

static Value parse_binary(Expression *e, int min_precedence) {
    Value result = primary(e);
    for (;;) {
        skip_space(e);
        int level = precedence(e->p);
        if (level < min_precedence) return result;
        char op = *e->p;
        e->p += op == '<' || op == '>' ? 2 : 1;
        result = combine(op, result, parse_binary(e, level + 1));
    }
}

Value evaluate(Assembly *a, const Line *line, const char *text) {
    Expression e = {a, line, text};
    Value result = parse_binary(&e, 1);
    if (*e.p) fail("unexpected '%s' in expression", e.p);
    return result;
}

uint32_t constant(Assembly *a, const Line *line, const char *text) {
    Value v = evaluate(a, line, text);
    if (!v.known) fail("value must be known during layout: %s", text);
    return v.bits;
}
