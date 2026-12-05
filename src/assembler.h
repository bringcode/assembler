#ifndef ASSEMBLER_H
#define ASSEMBLER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define LOAD_ADDRESS UINT32_C(0x10000)
typedef enum { TEXT, DATA, BSS, SECTION_COUNT } Section;
typedef enum { LABEL, EQU, IMAGE_START, DATA_START, BSS_START, BSS_END, STACK_TOP } SymbolKind;

/* Operand and label strings point into the line's owned source buffer. */
typedef struct {
    char *source, *original, *label, *op;
    char **args;
    size_t argc, number;
    Section section;
    uint32_t offset, size;
} Line;

typedef struct {
    const char *name;
    const Line *definition;
    SymbolKind kind;
    bool resolving, global;
} Symbol;

typedef struct {
    Line *lines;
    size_t count;
    Symbol *symbols;
    size_t symbol_count, symbol_capacity;
    uint32_t base[SECTION_COUNT], length[SECTION_COUNT];
    bool placed, jal_a0;
} Assembly;

typedef struct { uint32_t bits; int address_terms; bool known; } Value;
typedef enum {
    R_REG, I_IMM, I_SHIFT, I_LOAD, I_JALR, S_STORE, B_BRANCH, U_UPPER, J_JAL,
    I_CSR, I_CSRI, FIXED_WORD
} Format;
typedef struct {
    const char *name;
    Format format;
    uint32_t opcode, funct3, funct7;
} Instruction;

extern const char *input_name;
extern size_t current_line;
_Noreturn void fail(const char *format, ...);
void *resize(void *p, size_t count, size_t item_size);
char *trim(char *s);
bool valid_name(const char *s);
bool name_start(char c);
bool name_part(char c);
void expect_args(const Line *line, size_t count);
int64_t signed32(uint32_t value);
uint32_t field(uint32_t value, int64_t min, int64_t max, const char *description);
unsigned literal_byte(const char **p);
void read_source(Assembly *a, FILE *source);
void free_assembly(Assembly *a);
void add_symbol(Assembly *a, const char *name, const Line *line, SymbolKind kind);
void define_layout_symbols(Assembly *a);
Value symbol_value(Assembly *a, Symbol *symbol);
Symbol *find_symbol(Assembly *a, const char *name, size_t length);
Value evaluate(Assembly *a, const Line *line, const char *text);
uint32_t constant(Assembly *a, const Line *line, const char *text);
uint32_t reg_number(const char *name);
uint32_t csr_number(Assembly *a, const Line *line, const char *name);
const Instruction *instruction(const char *name);
uint32_t instruction_size(Assembly *a, const Line *line);
void encode(Assembly *a, const Line *line, uint8_t *out);
uint32_t directive_size(Assembly *a, const Line *line);
void emit_directive(Assembly *a, const Line *line, uint8_t *out);
void little_endian(uint8_t *out, uint32_t value, size_t width);
uint8_t *assemble(Assembly *a, size_t *size);

#ifdef _WIN32
#include <wchar.h>
typedef wchar_t PathChar;
#else
typedef char PathChar;
#endif
void write_binary(const PathChar *path, const uint8_t *image, size_t size);
void write_listing(const PathChar *path, Assembly *a, const uint8_t *image);
#endif
