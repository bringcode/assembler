#include "assembler.h"
#include <string.h>

/* opcode, funct3, funct7 are kept independent of the operand parser. */
static const Instruction instructions[] = {
    {"add",R_REG,0x33,0,0}, {"sub",R_REG,0x33,0,0x20}, {"sll",R_REG,0x33,1,0},
    {"slt",R_REG,0x33,2,0}, {"sltu",R_REG,0x33,3,0}, {"xor",R_REG,0x33,4,0},
    {"srl",R_REG,0x33,5,0}, {"sra",R_REG,0x33,5,0x20}, {"or",R_REG,0x33,6,0},
    {"and",R_REG,0x33,7,0},
    {"mul",R_REG,0x33,0,1}, {"mulh",R_REG,0x33,1,1}, {"mulhsu",R_REG,0x33,2,1},
    {"mulhu",R_REG,0x33,3,1}, {"div",R_REG,0x33,4,1}, {"divu",R_REG,0x33,5,1},
    {"rem",R_REG,0x33,6,1}, {"remu",R_REG,0x33,7,1},
    {"addi",I_IMM,0x13,0,0}, {"slti",I_IMM,0x13,2,0}, {"sltiu",I_IMM,0x13,3,0},
    {"xori",I_IMM,0x13,4,0}, {"ori",I_IMM,0x13,6,0}, {"andi",I_IMM,0x13,7,0},
    {"slli",I_SHIFT,0x13,1,0}, {"srli",I_SHIFT,0x13,5,0}, {"srai",I_SHIFT,0x13,5,0x20},
    {"lb",I_LOAD,0x03,0,0}, {"lh",I_LOAD,0x03,1,0}, {"lw",I_LOAD,0x03,2,0},
    {"lbu",I_LOAD,0x03,4,0}, {"lhu",I_LOAD,0x03,5,0},
    {"sb",S_STORE,0x23,0,0}, {"sh",S_STORE,0x23,1,0}, {"sw",S_STORE,0x23,2,0},
    {"beq",B_BRANCH,0x63,0,0}, {"bne",B_BRANCH,0x63,1,0},
    {"blt",B_BRANCH,0x63,4,0}, {"bge",B_BRANCH,0x63,5,0},
    {"bltu",B_BRANCH,0x63,6,0}, {"bgeu",B_BRANCH,0x63,7,0},
    {"lui",U_UPPER,0x37,0,0}, {"auipc",U_UPPER,0x17,0,0},
    {"jal",J_JAL,0x6f,0,0}, {"jalr",I_JALR,0x67,0,0},
    {"csrrw",I_CSR,0x73,1,0}, {"csrrs",I_CSR,0x73,2,0}, {"csrrc",I_CSR,0x73,3,0},
    {"csrrwi",I_CSRI,0x73,5,0}, {"csrrsi",I_CSRI,0x73,6,0}, {"csrrci",I_CSRI,0x73,7,0},
    {"ecall",FIXED_WORD,0x00000073,0,0}, {"ebreak",FIXED_WORD,0x00100073,0,0},
    {"mret",FIXED_WORD,0x30200073,0,0}, {"wfi",FIXED_WORD,0x10500073,0,0},
    {"fence",FIXED_WORD,0x0ff0000f,0,0}, {"fence.i",FIXED_WORD,0x100f,0,0}
};

const Instruction *instruction(const char *name) {
    for (size_t i = 0; i < sizeof(instructions) / sizeof(*instructions); ++i)
        if (strcmp(instructions[i].name, name) == 0) return &instructions[i];
    return NULL;
}
