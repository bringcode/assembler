#include "assembler.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

const char *input_name = "assembler";
size_t current_line;

_Noreturn void fail(const char *format, ...) {
    va_list args;
    fprintf(stderr, "%s", input_name);
    if (current_line) fprintf(stderr, ":%zu", current_line);
    fputs(": ", stderr);
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

void *resize(void *p, size_t count, size_t item_size) {
    if (count > SIZE_MAX / item_size) fail("input is too large");
    p = realloc(p, count * item_size);
    if (!p) fail("out of memory");
    return p;
}

char *trim(char *s) {
    while (isspace((unsigned char)*s)) ++s;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) --end;
    *end = 0;
    return s;
}

bool name_start(char c) { return isalpha((unsigned char)c) || c == '_' || c == '.'; }
bool name_part(char c) { return name_start(c) || isdigit((unsigned char)c); }
bool valid_name(const char *s) {
    if (!name_start(*s) || strcmp(s, ".") == 0) return false;
    while (name_part(*++s)) {}
    return *s == 0;
}

void expect_args(const Line *line, size_t count) {
    if (line->argc != count)
        fail("%s expects %zu operand(s), got %zu", line->op, count, line->argc);
}

int64_t signed32(uint32_t v) {
    return (int64_t)(v & UINT32_C(0x7fffffff)) - (v & UINT32_C(0x80000000));
}

uint32_t field(uint32_t v, int64_t min, int64_t max, const char *description) {
    int64_t n = signed32(v);
    if (n < min || n > max) fail("%s out of range (%lld)", description, (long long)n);
    return v;
}

unsigned literal_byte(const char **cursor) {
    const char *p = *cursor;
    unsigned c = (unsigned char)*p++;
    if (c == '\\') {
        c = (unsigned char)*p++;
        switch (c) {
        case 'n': c = '\n'; break;
        case 'r': c = '\r'; break;
        case 't': c = '\t'; break;
        case 'b': c = '\b'; break;
        case 'f': c = '\f'; break;
        case 'v': c = '\v'; break;
        case 'a': c = '\a'; break;
        case '\\': case '\'': case '"': break;
        case 'x':
            if (!isxdigit((unsigned char)*p)) fail("expected hex digit after \\x");
            c = 0;
            while (isxdigit((unsigned char)*p)) {
                int d = tolower((unsigned char)*p++);
                c = c * 16 + (unsigned)(d <= '9' ? d - '0' : d - 'a' + 10);
                if (c > 255) fail("hex escape exceeds one byte");
            }
            break;
        default:
            if (c < '0' || c > '7') fail("unknown escape in literal");
            c -= '0';
            for (int i = 1; i < 3 && *p >= '0' && *p <= '7'; ++i)
                c = c * 8 + (unsigned)(*p++ - '0');
            if (c > 255) fail("octal escape exceeds one byte");
        }
    }
    *cursor = p;
    return c;
}
