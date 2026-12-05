#include "assembler.h"
#include <string.h>

static uint32_t encode_r(uint32_t op, uint32_t f3, uint32_t f7,
                         uint32_t rd, uint32_t rs1, uint32_t rs2) {
    return f7 << 25 | rs2 << 20 | rs1 << 15 | f3 << 12 | rd << 7 | op;
}
static uint32_t encode_i(uint32_t op, uint32_t f3, uint32_t rd, uint32_t rs1, uint32_t imm) {
    return imm << 20 | rs1 << 15 | f3 << 12 | rd << 7 | op;
}
static uint32_t encode_s(uint32_t op, uint32_t f3, uint32_t rs1, uint32_t rs2, uint32_t imm) {
    return (imm & 0xfe0) << 20 | rs2 << 20 | rs1 << 15 | f3 << 12 | (imm & 31) << 7 | op;
}
static uint32_t encode_b(uint32_t op, uint32_t f3, uint32_t rs1, uint32_t rs2, uint32_t imm) {
    return (imm & 0x1000) << 19 | (imm & 0x7e0) << 20 | rs2 << 20 | rs1 << 15 |
           f3 << 12 | (imm & 0x1e) << 7 | (imm & 0x800) >> 4 | op;
}
static uint32_t encode_u(uint32_t op, uint32_t rd, uint32_t imm20) {
    return imm20 << 12 | rd << 7 | op;
}
static uint32_t encode_j(uint32_t op, uint32_t rd, uint32_t imm) {
    return (imm & 0x100000) << 11 | (imm & 0x7fe) << 20 | (imm & 0x800) << 9 |
           (imm & 0xff000) | rd << 7 | op;
}

/* Each nonnegative slot selects a source operand. Negative slots insert literals. */
enum { ZERO = -1, RA = -2, IMM0 = -3, MINUS1 = -4 };
typedef struct {
    const char *name, *base;
    unsigned argc, slots;
    int operand[3];
} Alias;
static const Alias aliases[] = {
    {"nop","addi",0,3,{ZERO,ZERO,IMM0}}, {"mv","addi",2,3,{0,1,IMM0}},
    {"neg","sub",2,3,{0,ZERO,1}}, {"not","xori",2,3,{0,1,MINUS1}},
    {"j","jal",1,2,{ZERO,0}}, {"jr","jalr",1,3,{ZERO,0,IMM0}},
    {"ret","jalr",0,3,{ZERO,RA,IMM0}}, {"call","jal",1,2,{RA,0}},
    {"beqz","beq",2,3,{0,ZERO,1}}, {"bnez","bne",2,3,{0,ZERO,1}},
    {"bltz","blt",2,3,{0,ZERO,1}}, {"bgez","bge",2,3,{0,ZERO,1}},
    {"bgtz","blt",2,3,{ZERO,0,1}}, {"blez","bge",2,3,{ZERO,0,1}},
    {"bgt","blt",3,3,{1,0,2}}, {"ble","bge",3,3,{1,0,2}},
    {"bgtu","bltu",3,3,{1,0,2}}, {"bleu","bgeu",3,3,{1,0,2}},
    {"csrr","csrrs",2,3,{0,1,ZERO}}, {"csrw","csrrw",2,3,{ZERO,0,1}},
    {"csrs","csrrs",2,3,{ZERO,0,1}}, {"csrc","csrrc",2,3,{ZERO,0,1}},
    {"csrwi","csrrwi",2,3,{ZERO,0,1}}, {"csrsi","csrrsi",2,3,{ZERO,0,1}},
    {"csrci","csrrci",2,3,{ZERO,0,1}}
};

static const Alias *alias(const char *op) {
    for (size_t i = 0; i < sizeof(aliases) / sizeof(*aliases); ++i)
        if (strcmp(op, aliases[i].name) == 0) return &aliases[i];
    return NULL;
}

static bool fits_i(uint32_t value) { return signed32(value) >= -2048 && signed32(value) <= 2047; }

uint32_t instruction_size(Assembly *a, const Line *line) {
    if (strcmp(line->op, "la") == 0 || strcmp(line->op, "li") == 0) {
        expect_args(line, 2);
        if (strcmp(line->op, "la") == 0) return 8;
        Value v = evaluate(a, line, line->args[1]);
        if (v.known && fits_i(v.bits)) return 4;
        return 8;
    }
    if (!instruction(line->op) && !alias(line->op)) fail("unknown instruction '%s'", line->op);
    return 4;
}

static uint32_t immediate(Assembly *a, const Line *line, const char *text) {
    return field(constant(a, line, text), -2048, 2047, "12-bit immediate");
}

static uint32_t displacement(Assembly *a, const Line *line, const char *text, int bound) {
    Value v = evaluate(a, line, text);
    if (v.address_terms == 1) v.bits -= a->base[line->section] + line->offset;
    else if (v.address_terms != 0) fail("invalid branch target '%s'", text);
    if (v.bits & 1) fail("branch/jump displacement must be even");
    return field(v.bits, -bound, bound - 2, "branch/jump displacement");
}

static void memory_operand(Assembly *a, const Line *line, char *operand,
                           uint32_t *base, uint32_t *offset) {
    /* The final parenthesis pair names the base. Earlier pairs may belong to the offset. */
    char *open = strrchr(operand, '(');
    char *close = operand + strlen(operand) - 1;
    if (!open || open >= close || *close != ')') fail("expected offset(base), got '%s'", operand);
    *close = 0;
    *base = reg_number(trim(open + 1));
    *open = 0;
    char *prefix = trim(operand);
    *offset = *prefix ? immediate(a, line, prefix) : 0;
}

static uint32_t encode_instruction(Assembly *a, const Line *line, const Instruction *ins) {
    char **arg = line->args;
    uint32_t op = ins->opcode, f3 = ins->funct3, f7 = ins->funct7;
    uint32_t base, imm, rd;
    switch (ins->format) {
    case R_REG:
        expect_args(line, 3);
        return encode_r(op, f3, f7, reg_number(arg[0]), reg_number(arg[1]), reg_number(arg[2]));
    case I_IMM: case I_SHIFT:
        expect_args(line, 3);
        imm = ins->format == I_SHIFT ? (f7 << 5) | field(constant(a,line,arg[2]),0,31,"shift")
                                      : immediate(a, line, arg[2]);
        return encode_i(op, f3, reg_number(arg[0]), reg_number(arg[1]), imm);
    case I_LOAD: case S_STORE:
        expect_args(line, 2);
        memory_operand(a, line, arg[1], &base, &imm);
        if (ins->format == S_STORE) return encode_s(op, f3, base, reg_number(arg[0]), imm);
        return encode_i(op, f3, reg_number(arg[0]), base, imm);
    case B_BRANCH:
        expect_args(line, 3);
        imm = displacement(a, line, arg[2], 4096);
        return encode_b(op, f3, reg_number(arg[0]), reg_number(arg[1]), imm);
    case J_JAL:
        if (line->argc != 1) expect_args(line, 2);
        rd = line->argc == 1 ? (a->jal_a0 ? 10 : 1) : reg_number(arg[0]);
        return encode_j(op, rd, displacement(a, line, arg[line->argc - 1], 1048576));
    case I_JALR:
        if (line->argc == 1) return encode_i(op, f3, 1, reg_number(arg[0]), 0);
        if (line->argc == 2) {
            if (strchr(arg[1], '(')) memory_operand(a, line, arg[1], &base, &imm);
            else { base = reg_number(arg[1]); imm = 0; }
        } else {
            expect_args(line, 3);
            base = reg_number(arg[1]);
            imm = immediate(a, line, arg[2]);
        }
        return encode_i(op, f3, reg_number(arg[0]), base, imm);
    case U_UPPER:
        expect_args(line, 2);
        imm = field(constant(a, line, arg[1]), -524288, 1048575, "20-bit immediate");
        return encode_u(op, reg_number(arg[0]), imm);
    case I_CSR: case I_CSRI:
        expect_args(line, 3);
        base = ins->format == I_CSR ? reg_number(arg[2]) : field(constant(a,line,arg[2]),0,31,"CSR immediate");
        return encode_i(op, f3, reg_number(arg[0]), base, csr_number(a,line,arg[1]));
    case FIXED_WORD:
        expect_args(line, 0);
        return op;
    }
    fail("invalid instruction format");
}

void encode(Assembly *a, const Line *line, uint8_t *out) {
    bool la = strcmp(line->op, "la") == 0;
    if (la || strcmp(line->op, "li") == 0) {
        uint32_t rd = reg_number(line->args[0]);
        uint32_t value = constant(a, line, line->args[1]);
        if (la) value -= a->base[line->section] + line->offset;
        if (line->size == 4 && fits_i(value)) {
            little_endian(out, encode_i(0x13, 0, rd, 0, value), 4);
        } else {
            /* ADDI sign-extends bit 11, so round the upper part before splitting. */
            little_endian(out, encode_u(la ? 0x17 : 0x37, rd, (value + 0x800u) >> 12), 4);
            if (line->size == 8) little_endian(out + 4, encode_i(0x13, 0, rd, rd, value), 4);
        }
        return;
    }
    const Alias *p = alias(line->op);
    Line expanded = *line;
    char *args[3];
    if (p) {
        static char *const literals[] = {"zero", "ra", "0", "-1"};
        expect_args(line, p->argc);
        for (unsigned i = 0; i < p->slots; ++i) {
            int slot = p->operand[i];
            args[i] = slot < 0 ? literals[-slot-1] : line->args[slot];
        }
        expanded.args = args;
        expanded.argc = p->slots;
    }
    const Instruction *ins = instruction(p ? p->base : line->op);
    little_endian(out, encode_instruction(a, &expanded, ins), 4);
}
