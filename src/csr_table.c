#include "assembler.h"
#include <string.h>

uint32_t csr_number(Assembly *a, const Line *line, const char *name) {
    static const struct { const char *name; unsigned number; } csrs[] = {
        {"mstatus",0x300}, {"misa",0x301}, {"mie",0x304}, {"mtvec",0x305},
        {"mscratch",0x340}, {"mepc",0x341}, {"mcause",0x342}, {"mtval",0x343},
        {"mip",0x344}, {"cycle",0xc00}, {"time",0xc01}, {"instret",0xc02},
        {"cycleh",0xc80}, {"timeh",0xc81}, {"instreth",0xc82}, {"mhartid",0xf14}
    };
    for (size_t i = 0; i < sizeof(csrs) / sizeof(*csrs); ++i)
        if (strcmp(name, csrs[i].name) == 0) return csrs[i].number;
    return field(constant(a, line, name), 0, 4095, "CSR number");
}
