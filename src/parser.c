#include "assembler.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* Skip a complete quoted token before considering separators or comments. */
static char *after_literal(char *p) {
    char quote = *p++;
    while (*p && *p != quote) {
        if (*p++ == '\\' && *p) ++p;
    }
    if (!*p) fail("unterminated quoted literal");
    return p + 1;
}

static void parse_line(Line *line) {
    char *p = line->source;
    if (line->number == 1 && strncmp(p, "\xef\xbb\xbf", 3) == 0) p += 3;
    for (char *s = p; *s;) {
        if (*s == '\'' || *s == '"') s = after_literal(s);
        else if (*s == '#') { *s = 0; break; }
        else ++s;
    }
    p = trim(p);
    char *end = p;
    while (name_part(*end)) ++end;
    char *colon = end;
    while (isspace((unsigned char)*colon)) ++colon;
    if (*colon == ':') {
        *end = 0;
        if (!valid_name(p)) fail("invalid label '%s'", p);
        line->label = p;
        p = trim(colon + 1);
    }
    if (!*p) return;
    line->op = p;
    while (*p && !isspace((unsigned char)*p)) {
        *p = (char)tolower((unsigned char)*p);
        ++p;
    }
    if (!*p) return;
    *p++ = 0;
    p = trim(p);
    size_t capacity = 0;
    for (;;) {
        end = p;
        while (*end && *end != ',') {
            if (*end == '\'' || *end == '"') end = after_literal(end);
            else ++end;
        }
        bool more = *end != 0;
        *end = 0;
        p = trim(p);
        if (!*p) fail("missing operand");
        if (line->argc == capacity) {
            capacity = capacity ? capacity * 2 : 4;
            line->args = resize(line->args, capacity, sizeof(*line->args));
        }
        line->args[line->argc++] = p;
        if (!more) break;
        p = end + 1;
    }
}

void read_source(Assembly *a, FILE *source) {
    size_t capacity = 0;
    for (;;) {
        current_line = a->count + 1;
        int c = fgetc(source);
        if (c == EOF) break;
        size_t n = 0, bytes = 128;
        char *s = resize(NULL, bytes, 1);
        while (c != '\n' && c != EOF) {
            if (!c) fail("unexpected NUL byte");
            if (n + 1 == bytes) s = resize(s, bytes *= 2, 1);
            s[n++] = (char)c;
            c = fgetc(source);
        }
        s[n] = 0;
        if (a->count == capacity) {
            capacity = capacity ? capacity * 2 : 64;
            a->lines = resize(a->lines, capacity, sizeof(*a->lines));
        }
        Line *line = &a->lines[a->count++];
        *line = (Line){.source = s, .number = a->count};
        line->original = resize(NULL, n + 1, 1);
        memcpy(line->original, s, n + 1);
        if (n && line->original[n-1] == '\r') line->original[n-1] = 0;
        parse_line(line);
    }
    if (ferror(source)) fail("cannot read input");
}

void free_assembly(Assembly *a) {
    for (size_t i = 0; i < a->count; ++i) {
        free(a->lines[i].args);
        free(a->lines[i].original);
        free(a->lines[i].source);
    }
    free(a->lines);
    free(a->symbols);
}
